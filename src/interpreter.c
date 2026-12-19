//
// Created by Giuseppe Coviello on 12/2/26.
//

#include "interpreter.h"

#include <prg32.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "arena.h"
#include "ast.h"
#include "basic_rt.h"
#include "console.h"
#include "constants.h"
#include "error.h"
#include "expression.h"
#include "parser.h"
#include "qnum.h"
#include "shell_command.h"
#include "strconv.h"
#include "types.h"

//
// @brief Stackless AST advance logic using parent pointers.
//
// Avoids C call-stack overflow on deep loops and allows seamless step-by-step
// iteration between PRG32 update() and draw() callbacks.
//
static ast_node_t* advance_pc(ast_node_t* cur) {
    if (!cur) return NULL;

    // if current node has a direct sequential next statement, return it
    if (cur->next) {
        return cur->next;
    }

    // otherwise, walk upward through parent containers
    ast_node_t* p = cur->parent;
    while (p) {
        if (p->type == NODE_IF && p->next) {
            return p->next;
        }
        p = p->parent;
    }

    // program completed
    return NULL;
}

static bool is_done(interpreter_t* interpreter) { return interpreter->completed; }

static const char* error_tag(interpreter_t* interpreter) { return "RUNTIME"; }

void interpreter_init(interpreter_t* interpreter) { symbol_table_init(&interpreter->symbol_table); }

error_t interpreter_begin(interpreter_t* interpreter, const char* script, uint32_t script_length) {
    error_t err = parser_parse(&interpreter->program, script, script_length, &interpreter->symbol_table);
    if (err.is_error) {
        return err;
    }
    interpreter->program_counter = interpreter->program;
    input_handler_init(&interpreter->input_handler);
    interpreter->completed = false;

    interpreter->start_time = prg32_ticks_ms();

    return SUCCESS();
}

error_t interpreter_update(interpreter_t* interpreter) {
    static uint32_t latest_report = 0;
    uint32_t available = 0;
    arena_info(&available);
    char log[41] = "MEM FREE ";
    uint32_to_string(log + 9, 12, available);
    prg32_band_log(log);
    uint32_t now = prg32_ticks_ms();
    if (now - latest_report >= 3000) {
        prg32_debug(log);
        latest_report = now;
    }

    bool handling_input = false;
    error_t err = input_handler_update(&interpreter->input_handler, &handling_input);
    if (err.is_error) {
        return err;
    }

    if (handling_input) {
        interpreter->completed = false;
        return SUCCESS();
    }

    interpreter->completed = interpreter->program_counter == NULL;

    if (interpreter->completed) {
        return SUCCESS();
    }
    uint32_t steps = 0;
    uint32_t start = prg32_ticks_ms();
    while (interpreter->program_counter != NULL && steps < BASIC_MAX_STEPS) {
        uint32_t delay = prg32_ticks_ms() - start;
        if (delay > 100) {
            break;
        }
        steps++;
        switch (interpreter->program_counter->type) {
            case NODE_PRINT:
            case NODE_INPUT:
            case NODE_CLS:
            case NODE_TEXT:
            case NODE_CIRCLE:
                // handle in draw
                return SUCCESS();
            case NODE_ASSIGN: {
                bool is_array = interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot]
                                        .val.type == VAL_ARRAY;
                if (is_array) {
                    if (interpreter->program_counter->data.assign.index == NULL) {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, "ASSIGNING SCALAR TO ARRAY");
                    }
                } else if (interpreter->program_counter->data.assign.index != NULL) {
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, "NOT AN ARRAY");
                }

                runtime_val_t index;
                if (interpreter->program_counter->data.assign.index != NULL) {
                    error_t err = eval_expression(interpreter->program_counter->data.assign.index, &index,
                                                  interpreter->symbol_table.symbols);
                    if (err.is_error) {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, err.message);
                    }

                    if (index.type != VAL_INT) {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, "INVALID TYPE FOR INDEX");
                    }
                }

                runtime_val_t val;
                error_t err = eval_expression(interpreter->program_counter->data.assign.expr, &val,
                                              interpreter->symbol_table.symbols);
                if (err.is_error) {
                    prg32_debug("Error evaluating expression: %s", err.message);
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, err.message);
                }
                if (is_array) {
                    if (index.data.int_val >=
                        interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot]
                                .val.data.array_val.size) {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, "INDEX OUT OF BOUND");
                    }
                    if (interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot]
                                .val.type == VAL_STR) {
                        arena_free(interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot]
                                           .val.data.str_val);
                    }
                    interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot]
                            .val.data.array_val.items[index.data.int_val] = val;
                } else {
                    if (interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot]
                                .val.type == VAL_STR) {
                        arena_free(interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot]
                                           .val.data.str_val);
                    }
                    interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot].val = val;
                }
            } break;
            case NODE_WHILE: {
                runtime_val_t cond;
                error_t err = eval_expression(interpreter->program_counter->data.while_stmt.cond, &cond,
                                              interpreter->symbol_table.symbols);
                if (err.is_error) {
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, err.message);
                }
                if (cond.type != VAL_INT) {
                    return ERROR_AT_LINE(interpreter->program_counter->line_number,
                                         "WHILE CONDITION MUST BE AN INTEGER");
                }
                if (cond.data.int_val != 0) {
                    if (interpreter->program_counter->data.while_stmt.body) {
                        interpreter->program_counter = interpreter->program_counter->data.while_stmt.body;
                        continue;
                    }
                }
                break;
            }
            case NODE_IF: {
                runtime_val_t cond;
                error_t err = eval_expression(interpreter->program_counter->data.if_stmt.cond, &cond,
                                              interpreter->symbol_table.symbols);
                if (err.is_error) {
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, err.message);
                }
                if (cond.type != VAL_INT) {
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, "IF CONDITION MUST BE AN INTEGER");
                }
                if (cond.data.int_val != 0) {
                    if (interpreter->program_counter->data.if_stmt.then_body) {
                        interpreter->program_counter = interpreter->program_counter->data.if_stmt.then_body;
                        continue;
                    }
                } else if (interpreter->program_counter->data.if_stmt.else_body) {
                    interpreter->program_counter = interpreter->program_counter->data.if_stmt.else_body;
                    continue;
                }
                break;
            }
            case NODE_EVAL: {
                runtime_val_t out_val;
                error_t err = eval_expression(interpreter->program_counter->data.eval.expr, &out_val,
                                              interpreter->symbol_table.symbols);
                if (err.is_error) {
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, err.message);
                }
                if (out_val.type == VAL_STR) {
                    arena_free(out_val.data.str_val);
                }
            } break;
            default:
                return ERROR_AT_LINE(interpreter->program_counter->line_number, "UNKNOWN STATEMENT");
        }
        interpreter->program_counter = advance_pc(interpreter->program_counter);
    }
    return SUCCESS();
}

static const uint16_t palette16_rgb565[16] = {
        0x0000, /*  0: Black         */
        0x0015, /*  1: Blue          */
        0x0540, /*  2: Green         */
        0x0555, /*  3: Cyan          */
        0xA800, /*  4: Red           */
        0xA815, /*  5: Magenta       */
        0xAAA0, /*  6: Brown         */
        0xAD55, /*  7: Light Gray    */
        0x52AA, /*  8: Dark Gray     */
        0x52BF, /*  9: Light Blue    */
        0x57EA, /* 10: Light Green   */
        0x57FF, /* 11: Light Cyan    */
        0xFAAA, /* 12: Light Red     */
        0xFABF, /* 13: Light Magenta */
        0xFFEA, /* 14: Yellow        */
        0xFFFF  /* 15: White         */
};

static void set_pixel(uint32_t x, uint32_t y, uint16_t color) {
    if (color < 16) {
        color = palette16_rgb565[color];
    }
    prg32_gfx_pixel(x, y, color);
}

#define prg32_gfx_pixel "ERROR USE set_pixel"

static error_t val_to_int(int32_t* int_val, runtime_val_t* val, uint16_t line_number) {
    if (val->type == VAL_INT) {
        *int_val = val->data.int_val;
        return SUCCESS();
    }

    if (val->type == VAL_REAL) {
        *int_val = qnum_to_int(val->data.real_val);
        return SUCCESS();
    }

    return ERROR_AT_LINE(line_number, "EXPECTED NUMBER");
}

static error_t eval_expression_to_int(int32_t* out_val, expr_node_t* expr, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    runtime_val_t val;
    CHECK_RUNTIME_ERR(eval_expression(expr, &val, symbols));
    CHECK_RUNTIME_ERR(val_to_int(out_val, &val, expr->line_number));
    return SUCCESS();
}

static void gfx_hline(uint32_t from, uint32_t to, uint32_t y, uint32_t color) {
    for (uint32_t x = from; x <= to; x++) {
        set_pixel(x, y, color);
    }
}

static error_t execute_text(interpreter_t* interpreter, struct text_params* params) {
    int32_t x, y, color, background;
    background = COL_BG;
    bool with_baground = params->background != NULL;

    CHECK_RUNTIME_ERR(eval_expression_to_int(&x, params->x, interpreter->symbol_table.symbols));
    CHECK_RUNTIME_ERR(eval_expression_to_int(&y, params->y, interpreter->symbol_table.symbols));
    CHECK_RUNTIME_ERR(eval_expression_to_int(&color, params->color, interpreter->symbol_table.symbols));
    if (with_baground) {
        CHECK_RUNTIME_ERR(eval_expression_to_int(&background, params->background, interpreter->symbol_table.symbols));
    }

    runtime_val_t text;
    CHECK_RUNTIME_ERR(eval_expression(params->text, &text, interpreter->symbol_table.symbols));
    if (text.type != VAL_STR) {
        return ERROR_AT_LINE(interpreter->program_counter->line_number, "INVALID TYPE");
    }
    if (color < 16) {
        color = palette16_rgb565[color];
    }
    if (background < 16) {
        background = palette16_rgb565[background];
    }
    prg32_gfx_text8(x, y, text.data.str_val, color, background);
    arena_free(text.data.str_val);
    return SUCCESS();
}

static error_t execute_circle(interpreter_t* interpreter, struct circle_params* params) {
    int32_t x, y, radius, stroke, fill;
    bool with_fill = params->fill != NULL;
    CHECK_RUNTIME_ERR(eval_expression_to_int(&x, params->x, interpreter->symbol_table.symbols));
    CHECK_RUNTIME_ERR(eval_expression_to_int(&y, params->y, interpreter->symbol_table.symbols));
    CHECK_RUNTIME_ERR(eval_expression_to_int(&radius, params->radius, interpreter->symbol_table.symbols));
    CHECK_RUNTIME_ERR(eval_expression_to_int(&stroke, params->stroke, interpreter->symbol_table.symbols));
    if (with_fill) {
        CHECK_RUNTIME_ERR(eval_expression_to_int(&fill, params->fill, interpreter->symbol_table.symbols));
    }

    if (radius < 0) {
        return SUCCESS();
    }

    if (radius == 0) {
        set_pixel(x, y, stroke);
        return SUCCESS();
    }

    uint32_t cx = x, cy = y;

    if (with_fill) {
        x = 0;
        y = radius;
        int err = 1 - radius;

        while (x <= y) {
            gfx_hline(cx - x, cx + x, cy + y, fill);
            gfx_hline(cx - x, cx + x, cy - y, fill);
            gfx_hline(cx - y, cx + y, cy + x, fill);
            gfx_hline(cx - y, cx + y, cy - x, fill);

            x++;
            if (err < 0) {
                err += 2 * x + 1;
            } else {
                y--;
                err += 2 * (x - y) + 1;
            }
        }
    }

    x = 0;
    y = radius;
    int err = 1 - radius;
    while (x <= y) {
        // 8-way symmetry
        set_pixel(cx + x, cy + y, stroke);
        set_pixel(cx - x, cy + y, stroke);
        set_pixel(cx + x, cy - y, stroke);
        set_pixel(cx - x, cy - y, stroke);
        set_pixel(cx + y, cy + x, stroke);
        set_pixel(cx - y, cy + x, stroke);
        set_pixel(cx + y, cy - x, stroke);
        set_pixel(cx - y, cy - x, stroke);

        x++;
        if (err < 0) {
            err += 2 * x + 1;
        } else {
            y--;
            err += 2 * (x - y) + 1;
        }
    }

    return SUCCESS();
}

error_t interpreter_draw(interpreter_t* interpreter) {
    static char print_buffer[256];

    if (input_handler_draw(&interpreter->input_handler)) {
        return SUCCESS();
    }

    if (interpreter->program_counter == NULL) {
        return SUCCESS();
    }

    uint32_t steps = 0;
    while (interpreter->program_counter && steps < BASIC_MAX_STEPS) {
        steps++;
        switch (interpreter->program_counter->type) {
            case NODE_PRINT: {
                runtime_val_t val;
                expr_node_t* curr = interpreter->program_counter->data.print_stmt.expr;
                while (curr) {
                    error_t err = eval_expression(curr, &val, interpreter->symbol_table.symbols);
                    if (err.is_error) {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, err.message);
                    }
                    if (val.type == VAL_INT) {
                        console_print_int(val.data.int_val);
                    } else if (val.type == VAL_REAL) {
                        console_print_fp(val.data.real_val);
                    } else if (val.type == VAL_STR) {
                        uint16_t len = strlen(val.data.str_val);
                        if (len >= sizeof(print_buffer)) {
                            len = sizeof(print_buffer) - 1;
                        }
                        console_print_string(val.data.str_val);
                        arena_free(val.data.str_val);
                    } else {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, "INVALID VALUE TYPE FOR PRINT");
                    }
                    curr = curr->next;
                }
                console_print_nl();
            } break;
            case NODE_INPUT:
                input_handler_begin(&interpreter->input_handler, interpreter->program_counter->data.input_stmt.prompt,
                                    interpreter->program_counter->data.input_stmt.var_slot,
                                    interpreter->program_counter->line_number, interpreter->symbol_table.symbols);
                // I don't know ... advancing the PC while still executing the instruction ...
                interpreter->program_counter = advance_pc(interpreter->program_counter);
                return SUCCESS();
            case NODE_CLS:
                console_clear();
                break;
            case NODE_TEXT:
                CHECK_RUNTIME_ERR(execute_text(interpreter, &interpreter->program_counter->data.text));
                break;
            case NODE_CIRCLE:
                CHECK_RUNTIME_ERR(execute_circle(interpreter, &interpreter->program_counter->data.circle));
                break;
            default:
                // switch to logic phase
                return SUCCESS();
        }
        interpreter->program_counter = advance_pc(interpreter->program_counter);
    }
    return SUCCESS();
}

static void interpreter_finalize(interpreter_t* interpreter) {
    uint32_t time_taken = prg32_ticks_ms() - interpreter->start_time;
    prg32_debug("Execution completed in %u ms", time_taken);
    arena_free(interpreter);
}

error_t interpreter_new(interpreter_t** out_interpreter) {
    interpreter_t* interpreter = arena_alloc(sizeof(interpreter_t));
    if (interpreter == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }
    interpreter_init(interpreter);
    shell_command_init((shell_command_t*)interpreter, (is_done_func)is_done, (draw_func)interpreter_draw,
                       (update_func)interpreter_update, (finalize_func)interpreter_finalize, (error_tag_func)error_tag);
    *out_interpreter = interpreter;
    return SUCCESS();
}
