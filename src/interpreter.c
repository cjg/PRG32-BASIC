//
// Created by Giuseppe Coviello on 12/2/26.
//

#include "interpreter.h"

#include <prg32.h>
#include <stdbool.h>
#include <stdint.h>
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
#include "shell_command.h"
#include "strconv.h"
#include "types.h"

#ifdef PRG32_WASM
extern void web_sim_add_steps(uint32_t steps);
#endif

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

static const char* error_tag(interpreter_t* interpreter) {
    (void)interpreter;
    return "RUNTIME";
}

static eval_ctx_t current_eval_ctx(interpreter_t* interpreter) {
    call_frame_t* top = (interpreter->call_stack && interpreter->call_stack->tail)
                                ? (call_frame_t*)interpreter->call_stack->tail->value
                                : NULL;
    return (eval_ctx_t){
            .symbols = interpreter->symbol_table.symbols,
            .locals = top ? top->locals : NULL,
            .stack = interpreter->expr_stack,
            .base = top ? top->expr_base : 0,
    };
}

static runtime_val_t* resolve_var_ptr(interpreter_t* interpreter, uint8_t var_slot) {
    uint8_t idx = VAR_SLOT_INDEX(var_slot);
    if (VAR_IS_LOCAL(var_slot)) {
        call_frame_t* top = (call_frame_t*)interpreter->call_stack->tail->value;
        return &top->locals[idx];
    }
    return &interpreter->symbol_table.symbols[idx].val;
}

static error_t push_call_frame(interpreter_t* interpreter, user_call_req_t* req) {
    user_func_t* fn = &interpreter->func_table.items[req->fn_id];
    call_frame_t* frame = arena_alloc(sizeof(call_frame_t));
    if (!frame) {
        return ERROR(interpreter->program_counter, "OUT OF MEMORY");
    }
    frame->locals = NULL;
    if (fn->local_count > 0) {
        frame->locals = arena_alloc(sizeof(runtime_val_t) * fn->local_count);
        if (!frame->locals) {
            arena_free(frame);
            return ERROR(interpreter->program_counter, "OUT OF MEMORY");
        }
        for (uint8_t i = 0; i < req->argc; i++) {
            frame->locals[i] = req->args[i];
        }
        for (uint8_t i = req->argc; i < fn->local_count; i++) {
            frame->locals[i].type = VAL_INT;
            frame->locals[i].data.int_val = 0;
        }
    }
    frame->local_count = fn->local_count;
    frame->return_pc = interpreter->program_counter;
    frame->expr_base = interpreter->expr_stack->count;
    if (!list_push_back(interpreter->call_stack, frame)) {
        arena_free(frame->locals);
        arena_free(frame);
        return ERROR(interpreter->program_counter, "OUT OF MEMORY");
    }
    interpreter->program_counter = fn->body;
    return SUCCESS();
}

static void pop_call_frame(interpreter_t* interpreter, runtime_val_t ret_val) {
    call_frame_t* frame = (call_frame_t*)list_pop_back(interpreter->call_stack);
    if (!frame) return;
    for (uint8_t i = 0; i < frame->local_count; i++) {
        if (frame->locals[i].type == VAL_STR) {
            arena_free(frame->locals[i].data.str_val);
        }
    }
    arena_free(frame->locals);
    eval_ctx_deliver_return(interpreter->expr_stack, ret_val);
    interpreter->program_counter = frame->return_pc;
    arena_free(frame);
}

void interpreter_init(interpreter_t* interpreter) {
    symbol_table_init(&interpreter->symbol_table);
    interpreter->func_table = (func_table_t){0};
    interpreter->expr_stack = list_create();
    interpreter->call_stack = list_create();
}

error_t interpreter_begin(interpreter_t* interpreter, const char* script, uint32_t script_length) {
    error_t err = parser_parse(&interpreter->program, script, script_length, &interpreter->symbol_table,
                               &interpreter->func_table);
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

    if (basic_check_break()) {
        uint16_t line = (interpreter->program_counter != NULL) ? interpreter->program_counter->line_number : 0;
        prg32_debug("BREAK");
        return ERROR_AT_LINE(line, "BREAK");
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

    interpreter->completed = interpreter->program_counter == NULL && interpreter->call_stack->count == 0;

    if (interpreter->completed) {
        return SUCCESS();
    }
    uint32_t steps = 0;
    uint32_t start = prg32_ticks_ms();
    while ((interpreter->program_counter != NULL || interpreter->call_stack->count > 0) && steps < BASIC_MAX_STEPS) {
        if (interpreter->program_counter == NULL) {
            pop_call_frame(interpreter, (runtime_val_t){.type = VAL_INT, .data.int_val = 0});
            continue;
        }
        uint32_t delay = prg32_ticks_ms() - start;
        if (delay > 100) {
            break;
        }
        steps++;
        eval_ctx_t ctx = current_eval_ctx(interpreter);
        eval_status_t eval_status = EVAL_DONE;
        user_call_req_t call_req = {0};
        switch (interpreter->program_counter->type) {
            case NODE_PRINT:
            case NODE_INPUT:
            case NODE_CLS:
                // handle in draw
#ifdef PRG32_WASM
                web_sim_add_steps(steps);
#endif
                return SUCCESS();
            case NODE_TEXT: {
                CHECK_ERR(gfx_text_command_new((text_stmt_t*)interpreter->program_counter->data, &ctx));
            } break;
            case NODE_CIRCLE: {
                CHECK_ERR(gfx_circle_command_new((circle_stmt_t*)interpreter->program_counter->data, &ctx));
            } break;
            case NODE_PSET: {
                CHECK_ERR(gfx_pset_command_new((pset_stmt_t*)interpreter->program_counter->data, &ctx));
            } break;
            case NODE_TRI: {
                CHECK_ERR(gfx_tri_command_new((tri_stmt_t*)interpreter->program_counter->data, &ctx));
            } break;
            case NODE_ELLIPSE: {
                CHECK_ERR(gfx_ellipse_command_new((ellipse_stmt_t*)interpreter->program_counter->data, &ctx));
            } break;
            case NODE_RECT: {
                CHECK_ERR(gfx_rect_command_new((rect_stmt_t*)interpreter->program_counter->data, &ctx));
            } break;
            case NODE_LINE: {
                CHECK_ERR(gfx_line_command_new((line_stmt_t*)interpreter->program_counter->data, &ctx));
            } break;
            case NODE_ARC: {
                CHECK_ERR(gfx_arc((arc_stmt_t*)interpreter->program_counter->data, &ctx));
            } break;
            case NODE_ASSIGN: {
                assign_stmt_t* assign = (assign_stmt_t*)interpreter->program_counter->data;
                runtime_val_t* target = resolve_var_ptr(interpreter, assign->var_slot);
                bool is_array = target->type == VAL_ARRAY;
                if (is_array) {
                    if (assign->index == NULL) {
                        return ERROR(interpreter->program_counter, "ASSIGNING SCALAR TO ARRAY");
                    }
                } else if (assign->index != NULL) {
                    return ERROR(interpreter->program_counter, "NOT AN ARRAY");
                }

                runtime_val_t index;
                if (assign->index != NULL) {
                    CHECK_ERR(eval_expression_step(&ctx, assign->index, &index, &eval_status, &call_req));
                    if (eval_status == EVAL_YIELD_CALL) {
                        CHECK_ERR(push_call_frame(interpreter, &call_req));
                        continue;
                    }
                    if (index.type != VAL_INT) {
                        return ERROR(interpreter->program_counter, "INVALID TYPE FOR INDEX");
                    }
                }

                runtime_val_t val;
                CHECK_ERR(eval_expression_step(&ctx, &assign->expr, &val, &eval_status, &call_req));
                if (eval_status == EVAL_YIELD_CALL) {
                    CHECK_ERR(push_call_frame(interpreter, &call_req));
                    continue;
                }
                if (is_array) {
                    if (index.data.int_val < 0 || (uint32_t)index.data.int_val >= target->data.array_val.size) {
                        return ERROR(interpreter->program_counter, "INDEX OUT OF BOUND");
                    }
                    runtime_val_t* slot_item = &target->data.array_val.items[index.data.int_val];
                    if (slot_item->type == VAL_STR) {
                        arena_free(slot_item->data.str_val);
                    }
                    *slot_item = val;
                } else {
                    if (target->type == VAL_STR) {
                        arena_free(target->data.str_val);
                    }
                    *target = val;
                }
            } break;
            case NODE_WHILE: {
                while_stmt_t* while_stmt = (while_stmt_t*)interpreter->program_counter->data;
                runtime_val_t cond;
                CHECK_ERR(eval_expression_step(&ctx, &while_stmt->cond, &cond, &eval_status, &call_req));
                if (eval_status == EVAL_YIELD_CALL) {
                    CHECK_ERR(push_call_frame(interpreter, &call_req));
                    continue;
                }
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
                CHECK_ERR(eval_expression_step(&ctx, &if_stmt->cond, &cond, &eval_status, &call_req));
                if (eval_status == EVAL_YIELD_CALL) {
                    CHECK_ERR(push_call_frame(interpreter, &call_req));
                    continue;
                }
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
                CHECK_ERR(eval_expression_step(&ctx, &eval->expr, &out_val, &eval_status, &call_req));
                if (eval_status == EVAL_YIELD_CALL) {
                    CHECK_ERR(push_call_frame(interpreter, &call_req));
                    continue;
                }
                if (out_val.type == VAL_STR) {
                    arena_free(out_val.data.str_val);
                }
            } break;
            case NODE_RETURN: {
                if (interpreter->call_stack->count == 0) {
                    return ERROR(interpreter->program_counter, "RETURN OUTSIDE FUNCTION");
                }
                return_stmt_t* ret = (return_stmt_t*)interpreter->program_counter->data;
                runtime_val_t ret_val = {.type = VAL_INT, .data.int_val = 0};
                if (ret->has_expr) {
                    CHECK_ERR(eval_expression_step(&ctx, &ret->expr, &ret_val, &eval_status, &call_req));
                    if (eval_status == EVAL_YIELD_CALL) {
                        CHECK_ERR(push_call_frame(interpreter, &call_req));
                        continue;
                    }
                }
                pop_call_frame(interpreter, ret_val);
                continue;
            }
            case NODE_PLAY: {
                play_stmt_t* stmt = (play_stmt_t*)interpreter->program_counter->data;
                uint8_t channel = 0;
                uint8_t instrument = 0;
                uint8_t note;
                uint8_t volume = 100;
                uint32_t duration = 200;
                // PLAY note [, duration_ms [, volume [, instrument [, channel]]]]

                int32_t arg;
                CHECK_ERR(eval_expression_to_int(&arg, &stmt->note, interpreter->symbol_table.symbols));
                note = (uint8_t)arg;

                if (stmt->with_channel) {
                    CHECK_ERR(eval_expression_to_int(&arg, &stmt->channel, interpreter->symbol_table.symbols));
                    channel = (uint8_t)arg;
                }

                if (stmt->with_duration) {
                    CHECK_ERR(eval_expression_to_int(&arg, &stmt->duration, interpreter->symbol_table.symbols));
                    if (arg < 0) {
                        arg = 0;
                    }
                    duration = (uint32_t)arg;
                }

                if (stmt->with_instrument) {
                    CHECK_ERR(eval_expression_to_int(&arg, &stmt->instrument, interpreter->symbol_table.symbols));
                    instrument = (uint8_t)arg;
                }

                if (stmt->with_volume) {
                    CHECK_ERR(eval_expression_to_int(&arg, &stmt->volume, interpreter->symbol_table.symbols));
                    channel = (uint8_t)arg;
                }
                prg32_audio_note(channel, instrument, note, volume, duration);
            } break;
            default:
                return ERROR_AT_LINE(interpreter->program_counter->line_number, "UNKNOWN STATEMENT");
        }
        interpreter->program_counter = advance_pc(interpreter->program_counter);
    }
#ifdef PRG32_WASM
    web_sim_add_steps(steps);
#endif
    return SUCCESS();
}

error_t interpreter_draw(interpreter_t* interpreter) {
    static uint32_t latest_flush = 0;

    if (input_handler_draw(&interpreter->input_handler)) {
        return SUCCESS();
    }

    if (interpreter->program_counter == NULL && interpreter->call_stack->count == 0) {
        return SUCCESS();
    }

    uint32_t now = prg32_ticks_ms();
    if (now - latest_flush >= 200) {
        gfx_flush();
        latest_flush = now;
    }

    uint32_t steps = 0;
    while ((interpreter->program_counter || interpreter->call_stack->count > 0) && steps < BASIC_MAX_STEPS) {
        if (interpreter->program_counter == NULL) {
            pop_call_frame(interpreter, (runtime_val_t){.type = VAL_INT, .data.int_val = 0});
            return SUCCESS();
        }
        steps++;
        eval_ctx_t ctx = current_eval_ctx(interpreter);
        switch (interpreter->program_counter->type) {
            case NODE_CLS: {
                gfx_flush();
                latest_flush = prg32_ticks_ms();
                CHECK_ERR(gfx_clear_command_new((cls_stmt_t*)interpreter->program_counter->data, &ctx));
                console_reset();
            } break;
            case NODE_PRINT: {
                runtime_val_t val;
                print_stmt_t* print = (print_stmt_t*)interpreter->program_counter->data;
                expr_node_t* curr = print->expr;
                while (curr) {
                    eval_status_t eval_status = EVAL_DONE;
                    user_call_req_t call_req = {0};
                    CHECK_ERR(eval_expression_step(&ctx, curr, &val, &eval_status, &call_req));
                    if (eval_status == EVAL_YIELD_CALL) {
                        CHECK_ERR(push_call_frame(interpreter, &call_req));
                        return SUCCESS();
                    }
                    if (val.type == VAL_INT) {
                        console_print_int(val.data.int_val);
                    } else if (val.type == VAL_REAL) {
                        console_print_fp(val.data.real_val);
                    } else if (val.type == VAL_STR) {
                        console_print_string(val.data.str_val);
                        arena_free(val.data.str_val);
                    } else {
                        return ERROR_INVALID_VALUE(interpreter->program_counter, "TYPE FOR PRINT");
                    }
                    curr = curr->next;
                }
                console_print_nl();
            } break;
            case NODE_INPUT: {
                input_stmt_t* input = (input_stmt_t*)interpreter->program_counter->data;
                input_handler_begin(&interpreter->input_handler, input->prompt, input->var_slot,
                                    interpreter->program_counter->line_number, interpreter->symbol_table.symbols,
                                    ctx.locals);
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
#ifdef PRG32_WASM
    web_sim_add_steps(steps);
#endif
    return SUCCESS();
}

static void interpreter_finalize(interpreter_t* interpreter) {
    gfx_flush();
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
    shell_command_init((shell_command_t*)interpreter, (is_done_func)is_done, (update_func)interpreter_update,
                       (draw_func)interpreter_draw, (finalize_func)interpreter_finalize, (error_tag_func)error_tag);
    *out_interpreter = interpreter;
    interpreter->draw_commands = list_create();
    return SUCCESS();
}
