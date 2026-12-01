//
// Created by Giuseppe Coviello on 11/18/26.
//

#include "basic_rt.h"

#include "input_handler.h"

#include <ctype.h>
#if defined(PRG32_BASIC_DEBUG)
#else
#include <prg32.h>
#endif

#include <assert.h>
#include <string.h>
#include <stdio.h>

#include "arena.h"
#include "strpool.h"
#include "parser.h"
#include "logging.h"
#include "mini_ctype.h"
#include "expression.h"
#include "console.h"

char basic_script[BASIC_SCRIPT_SIZE] = {0};

// global interpreter execution state residing strictly in .bss
static ast_node_t *program_root = NULL;
static ast_node_t *pc = NULL;
static bool in_draw_phase = false;
static symbol_table_t symbol_table;
static bool interactive = true;


// error handling
static bool has_error = false;
static uint32_t error_line = 0;
static const char *error_msg = NULL;

#define HANDLE_RUNTIME_ERR(statement) \
  do { \
    runtime_result_t __result; \
    __result = (statement); \
    if (__result.has_error) { \
      has_error = true; \
      error_line = __result.line_number; \
      error_msg = __result.error_msg; \
      return; \
    } \
  } while(0)

static const runtime_result_t RUNTIME_OK = (runtime_result_t){false, 0};

// INPUT handler
static input_handler_t input_handler;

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

void basic_init() {
    interactive = true;
    input_handler_init(&input_handler);
#ifdef PRG32_BASIC_DEBUG
    arena_reset();
    symbol_table_init(&symbol_table);
    strpool_init(&symbol_table);

    // parse script
    parser_result_t parser_result;
    parser_parse(&parser_result, basic_script, strlen(basic_script), &symbol_table);
    if (parser_result.has_error) {
        fprintf(stderr, "SYNTAX ERROR LINE %d: %s\n", parser_result.error.line, parser_result.error.message);
        exit(1);
    }
    program_root = parser_result.node;
    pc = program_root;
#endif
}

static bool start_prompt = true;
static bool reading_command = true;
static char command_key = 0;
#define MAX_COMMAND_LEN 20
static char command_line[MAX_COMMAND_LEN];
static uint8_t command_len = 0;
static bool print_script = false;

#ifndef PRG32_BASIC_DEBUG
static const char *read_script(const char *filename) {
    // skip spaces
    while (*filename != '\0' && *filename == ' ') {
        ++filename;
    }
    if (*filename == '\0') {
        return "FILE NOT PROVIDED";
    }

    int8_t fd = prg32_fs_open(filename, "r");
    if (fd < 0) {
        return "ERROR OPENING FILE";
    }
    int32_t bytes_read = prg32_fs_read(fd, basic_script, BASIC_SCRIPT_SIZE);
    prg32_fs_close(fd);
    if (bytes_read < 0) {
        return "ERROR READING FILE";
    }
    if (bytes_read == BASIC_SCRIPT_SIZE) {
        return "FILE TOO BIG";
    }

    basic_script[bytes_read] = 0;

    return NULL;
}

static void interactive_update() {
    error_msg = NULL;
    if (reading_command) {
        uint16_t key = prg32_ps2kbd_read_key();
        if (key != 0) {
            if (isprint(key)) {
                command_key = (char) key;
                command_line[command_len] = command_key;
                command_len++;
                command_line[command_len] = '\0';
                if (command_len + 1 >= MAX_COMMAND_LEN) {
                    error_msg = "COMMAND TOO LONG";
                    command_len = 0;
                    start_prompt = true;
                }
            }
            if (key == '\b') {
                if (command_len > 0) {
                    command_len--;
                    command_line[command_len] = '\0';
                    command_key = (char) key;
                }
            }
            if (key == 0xd) {
                // we need this to make sure the last character is echo-ed
                command_key = '\n';
                reading_command = false;
            }
        }
    } else {
        command_len = 0;
        // parsing command
        if (strncasecmp(command_line, "RUN ", 4) == 0) {
            // RUN <filename>
            error_msg = read_script(command_line + 4);
            if (error_msg != NULL) {
                reading_command = true;
                start_prompt = true;
                return;
            }

            arena_reset();
            symbol_table_init(&symbol_table);
            strpool_init(&symbol_table);

            // parse script
            parser_result_t parser_result;
            parser_parse(&parser_result, basic_script, strlen(basic_script), &symbol_table);
            if (parser_result.has_error) {
                error_msg = "SYNTAX ERROR";
                reading_command = true;
                start_prompt = true;
                return;
            } else {
                program_root = parser_result.node;
                pc = program_root;
                interactive = false;
            }
        } else if (strncasecmp(command_line, "CAT ", 4) == 0) {
            // CAT <filename>
            error_msg = read_script(command_line + 4);
            if (error_msg != NULL) {
                reading_command = true;
                start_prompt = true;
                return;
            }
            print_script = true;
            reading_command = true;
            start_prompt = true;
        } else {
            error_msg = "INVALID COMMAND";
            reading_command = true;
            start_prompt = true;
        }
    }
}


static void do_print_script() {
    prg32_console_putc('\n');
    uint16_t line_number = 1;
    const char *ptr = basic_script;
    char buffer[41] = {0};
    uint16_t len = 0;
    while (*ptr != 0) {
        len = 0;
        // print line_number
        if (line_number < 100) {
            prg32_console_putc(' ');
        }
        if (line_number < 10) {
            prg32_console_putc(' ');
        }
        console_print_int((int) line_number);
        line_number++;
        prg32_console_write("| ");
        while (*ptr != 0) {
            buffer[len++] = *ptr;
            if (len == sizeof(buffer) - 1) {
                buffer[len] = 0;
                prg32_console_write(buffer);
                len = 0;
            }
            bool newline = *ptr == '\n';
            ptr++;
            if (newline) {
                break;
            }
        }
        if (len > 0) {
            buffer[len] = 0;
            prg32_console_write(buffer);
        }
        if (*ptr != 0 && line_number % 20 == 0) {
            prg32_console_write("\n-- PRESS A KEY TO CONTINUE --\n");
            prg32_ps2kbd_read_key();
        }
    }
    prg32_console_putc('\n');
    prg32_console_write("\n-- LINES ");
    console_print_int((int) line_number);
    prg32_console_write(" --\n");
}

static void interactive_draw() {
    if (print_script) {
        do_print_script();
        print_script = false;
        return;
    }
    if (error_msg) {
        prg32_console_write("\n!! ");
        prg32_console_write(error_msg);
        prg32_console_write(" !!\n");
        error_msg = NULL;
    }
    if (start_prompt) {
        prg32_console_write("\n> ");
        start_prompt = false;
    }
    if (command_key != 0) {
        prg32_console_putc(command_key);
        command_key = 0;
    }
}
#endif

static void switch_to_interactive() {
#ifdef PRG32_BASIC_DEBUG
    exit(0);
#endif
    error_msg = NULL;
    command_len = 0;
    interactive = true;
    start_prompt = true;
    reading_command = true;
}

static void script_update() {
    // DEBUG("script_update() -- has_error? %d pc: %p", has_error, pc);
    bool handling_input = false;
    error_t err = input_handler_update(&input_handler, &handling_input);
    if (err.is_error) {
        has_error = true;
        error_line = err.line_number;
        error_msg = err.message;
    } else if (handling_input) {
        in_draw_phase = true;
        return;
    }

    static bool completed_communicated = false;

    if (has_error) {
        in_draw_phase = true;
        // yielding to draw() to print the error and switch back to interactive mode
        return;
    }

    if (!pc) {
        console_print_string("\n-- SCRIPT COMPLETED --\n");
        return switch_to_interactive();
    }
    uint32_t steps = 0;
    // TODO: consider putting a timeout for yielding and avoid the watchdog trigger
    while (pc && steps < BASIC_MAX_STEPS) {
        DEBUG("Executing statement at line %d", pc->line_number);
        steps++;
        switch (pc->type) {
            case NODE_PRINT:
            case NODE_INPUT:
                in_draw_phase = true;
                // DEBUG("Graphic statement, yielding to draw()");
                return;
            case NODE_ASSIGN: {
                runtime_val_t val;
                runtime_result_t result = eval_expression(pc->data.assign.expr, &val, symbol_table.symbols);
                if (result.has_error) {
                    DEBUG("Error evaluating expression: %s", result.error_msg);
                    has_error = true;
                    error_line = pc->line_number;
                    error_msg = result.error_msg;
                    return;
                }
                if (val.type == VAL_INT) {
                    DEBUG("Evaluated expression as INT: %d", val.data.int_val);
                }
                symbol_table.symbols[pc->data.assign.var_slot].val = val;
            }
            break;
            case NODE_WHILE: {
                runtime_val_t cond;
                runtime_result_t result = eval_expression(pc->data.while_stmt.cond, &cond, symbol_table.symbols);
                if (result.has_error) {
                    DEBUG("Error evaluating expression: %s", result.error_msg);
                    has_error = true;
                    error_line = pc->line_number;
                    error_msg = result.error_msg;
                    return;
                }
                if (cond.type != VAL_INT) {
                    has_error = true;
                    error_line = pc->line_number;
                    error_msg = "WHILE CONDITION MUST BE AN INTEGER";
                }
                if (cond.data.int_val != 0) {
                    if (pc->data.while_stmt.body) {
                        pc = pc->data.while_stmt.body;
                        continue;
                    }
                }
                break;
            }
            case NODE_CALL:
                DEBUG("Calling function: %s",
                      DEBUG_STR(pc->data.call.call_expr->data.call.fn_name, pc->data.call.call_expr->data.call.
                          fn_name_len));
                runtime_val_t out_val;
                runtime_result_t r = eval_expression(pc->data.call.call_expr, &out_val, symbol_table.symbols);
                if (r.has_error) {
                    DEBUG("Error evaluating expression: %s", r.error_msg);
                    has_error = true;
                    error_line = r.line_number;
                    error_msg = r.error_msg;
                    return;
                }
                break;
            default:
                DEBUG("Unexpected node type: %d", pc->type);
                // unexpected node type
                has_error = true;
                error_line = pc->line_number;
                error_msg = "UNKNOWN STATEMENT";
                return;
        }
        pc = advance_pc(pc);
    }
}

static char print_buffer[120] = {0};

static void script_draw() {
    if (input_handler_draw(&input_handler)) {
        return;
    }
    static bool error_printed = false;
    if (has_error) {
        console_print_string("\n!! RUNTIME ERROR AT LINE ");
        console_print_int(error_line);
        console_print_string(": ");
        console_print_string(error_msg);
        console_print_string(" !!\n");
        switch_to_interactive();
    }

    if (!in_draw_phase || !pc) {
        return;
    }

    uint32_t steps = 0;
    while (pc && steps < BASIC_MAX_STEPS && in_draw_phase) {
        steps++;
        switch (pc->type) {
            case NODE_PRINT: {
                DEBUG("Executing PRINT at line %d", pc->line_number);
                runtime_val_t val;
                expr_node_t *curr = pc->data.print_stmt.expr;
                while (curr) {
                    HANDLE_RUNTIME_ERR(eval_expression(curr, &val, symbol_table.symbols));
                    DEBUG("Evaluated expression in PRINT type: %d", val.type);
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
                        runtime_result_t err = RUNTIME_ERR(pc, "INVALID VALUE TYPE FOR PRINT");
                        HANDLE_RUNTIME_ERR(err);
                    }
                    curr = curr->next;
                }
                console_print_nl();
            }
            break;
            case NODE_INPUT:
                input_handler_begin(&input_handler,  pc->data.input_stmt.prompt, pc->data.input_stmt.var_slot,
                    pc->line_number, symbol_table.symbols);
                in_draw_phase = false;
                // I don't know ... advancing the PC while still executing the instruction ...
                pc = advance_pc(pc);
                return;
            default:
                // switch to logic phase
                in_draw_phase = false;
                return;
        }
        pc = advance_pc(pc);
    }
}

void lousy_uint32_to_s(char *s, uint32_t val) {
    if (val == 0) {
        s[0] = '0';
        s[1] = 0;
        return;
    }

    char buffer[10] = {0};
    uint16_t len = 0;

    while (val > 0) {
        buffer[len++] = '0' + (val % 10);
        val /= 10;
    }

    while (len > 0) {
        *s = buffer[len - 1];
        s++;
        *s = 0;
        len--;
    }

}

void basic_update() {
#ifndef PRG32_BASIC_DEBUG
    uint32_t used = 0;
    arena_info(&used);
    used = BASIC_ARENA_SIZE - used;
    char log[41] = "MEM FREE ";
    lousy_uint32_to_s(log + 9, used);
    prg32_band_log(log);
    if (interactive) {
        interactive_update();
    } else {
        script_update();
    }
#else
    script_update();
#endif
}

void basic_draw() {
#ifndef PRG32_BASIC_DEBUG
    if (interactive) {
        interactive_draw();
    } else {
        script_draw();
    }
#else
    script_draw();
#endif
}
