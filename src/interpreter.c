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
#include "gfx.h"
#include "list.h"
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
                // handle in draw
                return SUCCESS();
            case NODE_TEXT: {
                gfx_command_t* cmd;
                CHECK_ERR(gfx_text_command_new(&cmd, (text_stmt_t*)interpreter->program_counter->data,
                                               interpreter->symbol_table.symbols));
                list_push_back(interpreter->draw_commands, cmd);
            } break;
            case NODE_CIRCLE: {
                gfx_command_t* cmd;
                CHECK_ERR(gfx_circle_command_new(&cmd, (circle_stmt_t*)interpreter->program_counter->data,
                                                 interpreter->symbol_table.symbols));
                list_push_back(interpreter->draw_commands, cmd);
            } break;
            case NODE_PSET: {
                gfx_command_t* cmd;
                CHECK_ERR(gfx_pset_command_new(&cmd, (pset_stmt_t*)interpreter->program_counter->data,
                                               interpreter->symbol_table.symbols));
                list_push_back(interpreter->draw_commands, cmd);
            } break;
            case NODE_TRI: {
                gfx_command_t* cmd;
                CHECK_ERR(gfx_tri_command_new(&cmd, (tri_stmt_t*)interpreter->program_counter->data,
                                              interpreter->symbol_table.symbols));
                list_push_back(interpreter->draw_commands, cmd);
            } break;
            case NODE_ELLIPSE: {
                gfx_command_t* cmd;
                CHECK_ERR(gfx_ellipse_command_new(&cmd, (ellipse_stmt_t*)interpreter->program_counter->data,
                                                  interpreter->symbol_table.symbols));
                list_push_back(interpreter->draw_commands, cmd);
            } break;
            case NODE_RECT: {
                gfx_command_t* cmd;
                CHECK_ERR(gfx_rect_command_new(&cmd, (rect_stmt_t*)interpreter->program_counter->data,
                                               interpreter->symbol_table.symbols));
                list_push_back(interpreter->draw_commands, cmd);
            } break;
            case NODE_LINE: {
                gfx_command_t* cmd;
                CHECK_ERR(gfx_line_command_new(&cmd, (line_stmt_t*)interpreter->program_counter->data,
                                               interpreter->symbol_table.symbols));
                list_push_back(interpreter->draw_commands, cmd);
            } break;
            case NODE_ASSIGN: {
                assign_stmt_t* assign = (assign_stmt_t*)interpreter->program_counter->data;
                bool is_array = interpreter->symbol_table.symbols[assign->var_slot].val.type == VAL_ARRAY;
                if (is_array) {
                    if (assign->index == NULL) {
                        return ERROR(interpreter->program_counter, "ASSIGNING SCALAR TO ARRAY");
                    }
                } else if (assign->index != NULL) {
                    return ERROR(interpreter->program_counter, "NOT AN ARRAY");
                }

                runtime_val_t index;
                if (assign->index != NULL) {
                    CHECK_ERR(eval_expression(assign->index, &index, interpreter->symbol_table.symbols));
                    if (index.type != VAL_INT) {
                        return ERROR(interpreter->program_counter, "INVALID TYPE FOR INDEX");
                    }
                }

                runtime_val_t val;
                CHECK_ERR(eval_expression(&assign->expr, &val, interpreter->symbol_table.symbols));
                if (is_array) {
                    if (index.data.int_val >=
                        interpreter->symbol_table.symbols[assign->var_slot].val.data.array_val.size) {
                        return ERROR(interpreter->program_counter, "INDEX OUT OF BOUND");
                    }
                    if (interpreter->symbol_table.symbols[assign->var_slot].val.type == VAL_STR) {
                        arena_free(interpreter->symbol_table.symbols[assign->var_slot].val.data.str_val);
                    }
                    interpreter->symbol_table.symbols[assign->var_slot].val.data.array_val.items[index.data.int_val] =
                            val;
                } else {
                    if (interpreter->symbol_table.symbols[assign->var_slot].val.type == VAL_STR) {
                        arena_free(interpreter->symbol_table.symbols[assign->var_slot].val.data.str_val);
                    }
                    interpreter->symbol_table.symbols[assign->var_slot].val = val;
                }
            } break;
            case NODE_WHILE: {
                while_stmt_t* while_stmt = (while_stmt_t*)interpreter->program_counter->data;
                runtime_val_t cond;
                CHECK_ERR(eval_expression(&while_stmt->cond, &cond, interpreter->symbol_table.symbols));
                if (cond.type != VAL_INT) {
                    return ERROR(interpreter->program_counter, "WHILE CONDITION MUST BE AN INTEGER");
                }
                if (cond.data.int_val != 0) {
                    if (while_stmt->body) {
                        interpreter->program_counter = while_stmt->body;
                        continue;
                    }
                }
                break;
            }
            case NODE_IF: {
                runtime_val_t cond;
                if_stmt_t* if_stmt = (if_stmt_t*)interpreter->program_counter->data;
                CHECK_ERR(eval_expression(&if_stmt->cond, &cond, interpreter->symbol_table.symbols));
                if (cond.type != VAL_INT) {
                    return ERROR(interpreter->program_counter, "IF CONDITION MUST BE AN INTEGER");
                }
                if (cond.data.int_val != 0) {
                    if (if_stmt->then_body) {
                        interpreter->program_counter = if_stmt->then_body;
                        continue;
                    }
                } else if (if_stmt->else_body) {
                    interpreter->program_counter = if_stmt->else_body;
                    continue;
                }
                break;
            }
            case NODE_EVAL: {
                runtime_val_t out_val;
                eval_stmt_t* eval = (eval_stmt_t*)interpreter->program_counter->data;
                CHECK_ERR(eval_expression(&eval->expr, &out_val, interpreter->symbol_table.symbols));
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

error_t interpreter_draw(interpreter_t* interpreter) {
    static uint32_t latest_flush = 0;

    if (input_handler_draw(&interpreter->input_handler)) {
        return SUCCESS();
    }

    if (interpreter->program_counter == NULL) {
        return SUCCESS();
    }

    uint32_t now = prg32_ticks_ms();
    if (now - latest_flush >= 200) {
        gfx_command_list_execute(interpreter->draw_commands);
        latest_flush = now;
    }

    uint32_t steps = 0;
    while (interpreter->program_counter && steps < BASIC_MAX_STEPS) {
        steps++;
        switch (interpreter->program_counter->type) {
            case NODE_CLS: {
                gfx_command_list_execute(interpreter->draw_commands);
                latest_flush = prg32_ticks_ms();
                gfx_command_t* cmd;
                CHECK_ERR(gfx_clear_command_new(&cmd, (cls_stmt_t*)interpreter->program_counter->data,
                                                interpreter->symbol_table.symbols));
                list_push_back(interpreter->draw_commands, cmd);
            } break;
            case NODE_PRINT: {
                runtime_val_t val;
                print_stmt_t* print = (print_stmt_t*)interpreter->program_counter->data;
                expr_node_t* curr = print->expr;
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
                        console_print_string(val.data.str_val);
                        arena_free(val.data.str_val);
                    } else {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, "INVALID VALUE TYPE FOR PRINT");
                    }
                    curr = curr->next;
                }
                console_print_nl();
            } break;
            case NODE_INPUT: {
                input_stmt_t* input = (input_stmt_t*)interpreter->program_counter->data;
                input_handler_begin(&interpreter->input_handler, input->prompt, input->var_slot,
                                    interpreter->program_counter->line_number, interpreter->symbol_table.symbols);
                // I don't know ... advancing the PC while still executing the instruction ...
                interpreter->program_counter = advance_pc(interpreter->program_counter);

                return SUCCESS();
            }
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
    list_clear(interpreter->draw_commands, NULL);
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
    interpreter->draw_commands = list_create();
    return SUCCESS();
}
