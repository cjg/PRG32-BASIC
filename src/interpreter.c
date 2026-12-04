//
// Created by Giuseppe Coviello on 12/2/26.
//

#include "interpreter.h"

#include "console.h"
#include "logging.h"
#include "expression.h"

#include <string.h>

//
// @brief Stackless AST advance logic using parent pointers.
//
// Avoids C call-stack overflow on deep loops and allows seamless step-by-step
// iteration between PRG32 update() and draw() callbacks.
//
static ast_node_t *advance_pc(ast_node_t *cur) {
    if (!cur) return NULL;

    // if current node has a direct sequential next statement, return it
    if (cur->next) {
        DEBUG("Advancing PC to line %d type %d", cur->next->line_number, cur->next->type);
        return cur->next;
    }

    // otherwise, walk upward through parent containers
    ast_node_t *p = cur->parent;
    DEBUG("Parent of %p (%u) is %p", cur, cur->line_number, p);
    while (p) {
        // TODO: handle loops and branches
        p = p->parent;
    }

    // program completed
    return NULL;
}

void interpreter_init(interpreter_t *interpreter) {
    symbol_table_init(&interpreter->symbol_table);
}

error_t interpreter_begin(interpreter_t *interpreter, const char *script, uint32_t script_length) {
    // parse script
    parser_result_t parser_result;
    parser_parse(&parser_result, script, script_length, &interpreter->symbol_table);
    if (parser_result.has_error) {
        return ERROR_AT_LINE(parser_result.error.line, parser_result.error.message);
    }
    interpreter->program = parser_result.node;
    interpreter->program_counter = interpreter->program;
    input_handler_init(&interpreter->input_handler);

    return SUCCESS();
}

error_t interpreter_update(interpreter_t *interpreter, bool *completed) {
    bool handling_input = false;
    error_t err = input_handler_update(&interpreter->input_handler, &handling_input);
    if (err.is_error) {
        return err;
    }

    if (handling_input) {
        *completed = false;
        return SUCCESS();
    }

    *completed = interpreter->program_counter == NULL;

    if (*completed) {
        return SUCCESS();
    }
    uint32_t steps = 0;
    // TODO: consider putting a timeout for yielding and avoid the watchdog trigger
    while (interpreter->program_counter != NULL && steps < BASIC_MAX_STEPS) {
        DEBUG("Executing statement at line %d", interpreter->program_counter->line_number);
        steps++;
        switch (interpreter->program_counter->type) {
            case NODE_PRINT:
            case NODE_INPUT:
                // handle in draw
                return SUCCESS();
            case NODE_ASSIGN: {
                runtime_val_t val;
                runtime_result_t result = eval_expression(interpreter->program_counter->data.assign.expr, &val,
                    interpreter->symbol_table.symbols);
                if (result.has_error) {
                    DEBUG("Error evaluating expression: %s", result.error_msg);
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, result.error_msg);
                }
                interpreter->symbol_table.symbols[interpreter->program_counter->data.assign.var_slot].val = val;
            }
            break;
            case NODE_WHILE: {
                runtime_val_t cond;
                runtime_result_t result = eval_expression(interpreter->program_counter->data.while_stmt.cond, &cond,
                    interpreter->symbol_table.symbols);
                if (result.has_error) {
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, result.error_msg);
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
            case NODE_CALL:
                runtime_val_t out_val;
                runtime_result_t r = eval_expression(interpreter->program_counter->data.call.call_expr, &out_val,
                    interpreter->symbol_table.symbols);
                if (r.has_error) {
                    DEBUG("Error evaluating expression: %s", err.message);
                    return ERROR_AT_LINE(interpreter->program_counter->line_number, r.error_msg);
                }
                break;
            default:
                return ERROR_AT_LINE(interpreter->program_counter->line_number, "UNKNOWN STATEMENT");
        }
        interpreter->program_counter = advance_pc(interpreter->program_counter);
    }
    return SUCCESS();
}

error_t interpreter_draw(interpreter_t *interpreter) {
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
                DEBUG("Executing PRINT at line %d", interpreter->program_counter->line_number);
                runtime_val_t val;
                expr_node_t *curr = interpreter->program_counter->data.print_stmt.expr;
                while (curr) {
                    runtime_result_t err = eval_expression(curr, &val, interpreter->symbol_table.symbols);
                    if (err.has_error) {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, err.error_msg);
                    }
                    if (val.type == VAL_INT) {
                        console_print_int(val.data.int_val);
                    } else if (val.type == VAL_REAL) {
                        console_print_fp(val.data.real_val);
                    } else if (val.type == VAL_STR) {
                        uint16_t len = val.data.str_val.len;
                        if (len >= sizeof(print_buffer)) {
                            len = sizeof(print_buffer) - 1;
                        }
                        memcpy(print_buffer, val.data.str_val.ptr, len);
                        print_buffer[len] = '\0';
                        console_print_string(print_buffer);
                    } else {
                        return ERROR_AT_LINE(interpreter->program_counter->line_number, "INVALID VALUE TYPE FOR PRINT");
                    }
                    curr = curr->next;
                }
                console_print_nl();
            }
            break;
            case NODE_INPUT:
                input_handler_begin(&interpreter->input_handler,  interpreter->program_counter->data.input_stmt.prompt,
                    interpreter->program_counter->data.input_stmt.var_slot,
                    interpreter->program_counter->line_number, interpreter->symbol_table.symbols);
                // I don't know ... advancing the PC while still executing the instruction ...
                interpreter->program_counter = advance_pc(interpreter->program_counter);
                return SUCCESS();
            default:
                // switch to logic phase
                return SUCCESS();
        }
        interpreter->program_counter = advance_pc(interpreter->program_counter);
    }
    return SUCCESS();
}