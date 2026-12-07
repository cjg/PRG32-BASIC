//
// Created by Giuseppe Coviello on 12/2/26.
//

#include "shell.h"

#include <prg32.h>
#include <string.h>

#include "arena.h"
#include "ast.h"
#include "console.h"
#include "interpreter.h"
#include "strpool.h"

#define PRG32_MAX_FILENAME_LENGTH 12

static void reset(shell_t* shell) {
    // closing all open files
    for (int8_t i = 0; i < 8; i++) {
        prg32_fs_close(i);
    }

    strpool_init(&shell->command, 1);
    arena_reset();
    input_handler_begin(&shell->input_handler, &shell->prompt, 0, 0, &shell->command);
    shell->running_interpreter = false;
    shell->err = SUCCESS();
}

static char* trim(char* s) {
    while (*s != '\0' && (*s == ' ' || *s == '\t')) {
        s++;
    }

    uint32_t len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t')) {
        len--;
    }
    s[len] = '\0';

    return s;
}

static char* next_token(char* s) {
    static char* ptr = NULL;
    if (s != NULL) {
        ptr = s;
        prg32_debug("next_token() start: |%s|", ptr);
    } else {
        prg32_debug("next_token() remaining: |%s|", ptr);
    }
    ptr = trim(ptr);
    prg32_debug("next_token() without spaces: |%s|", ptr);
    if (*ptr == '\0') {
        // no more tokens
        return NULL;
    }
    char* token = ptr;
    while (*ptr != '\0' && *ptr != ' ' && *ptr != '\t') {
        ptr++;
    }
    if (*ptr != '\0') {
        *ptr = '\0';
        ptr++;
    }
    prg32_debug("next_token() token: |%s|", token);
    return token;
}

static error_t read_script(char** script, const char* filename) {
    int8_t fd = prg32_fs_open(filename, "r");
    if (fd < 0) {
        return ERROR_AT_LINE(0, "ERROR OPENING FILE");
    }

    char* buffer = arena_alloc_temp(BASIC_SCRIPT_SIZE);
    if (buffer == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }

    int32_t bytes_read = prg32_fs_read(fd, buffer, BASIC_SCRIPT_SIZE);
    prg32_fs_close(fd);
    if (bytes_read < 0) {
        arena_free(buffer);
        return ERROR_AT_LINE(0, "ERROR READING FILE");
    }
    if (bytes_read == BASIC_SCRIPT_SIZE) {
        arena_free(buffer);
        return ERROR_AT_LINE(0, "FILE TOO BIG");
    }
    *script = arena_alloc(bytes_read + 1);
    if (*script == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }
    memset(*script, 0, bytes_read + 1);
    memcpy(*script, buffer, bytes_read);
    arena_free(buffer);

    return SUCCESS();
}

static void run_interpreter(shell_t* shell) { shell->running_interpreter = true; }

void shell_init(shell_t* shell, void (*exit_funct)(int)) {
    shell->exit_funct = exit_funct;
    input_handler_init(&shell->input_handler);
    shell->prompt.type = EXPR_STR_LITERAL;
    shell->prompt.data.str_val = (string_val_t){.is_literal = true, .ptr = "> ", .len = 2};
    shell->command = (symbol_entry_t){.active = true, .name = "", .slot = 0};
    interpreter_init(&shell->interpreter);
    reset(shell);
    console_print_string("sizeof of expr_node_t ");
    console_print_int(sizeof(expr_node_t));
    console_print_nl();
    console_print_string("sizeof of statement_node_t ");
    console_print_int(sizeof(ast_node_t));
    console_print_nl();
}

void shell_update(shell_t* shell) {
    if (shell->running_interpreter) {
        bool done = false;
        shell->err = interpreter_update(&shell->interpreter, &done);
        if (shell->err.is_error) {
            shell->running_interpreter = false;
        }
        if (done) {
            shell->running_interpreter = false;
            console_print_string("\nDONE\n");
            reset(shell);
        }
        return;
    }
    bool handling_input = false;
    shell->err = input_handler_update(&shell->input_handler, &handling_input);
    if (shell->err.is_error || handling_input) {
        return;
    }

    char* cmd = trim(shell->input_handler.buffer);
    uint16_t cmd_len = strlen(cmd);
    if (cmd_len == 0) {
        reset(shell);
        return;
    }

    if (cmd_len == 4) {
        if (strncasecmp(cmd, "EXIT", 4) == 0) {
            shell->exit_funct(0);
            shell->err = ERROR_AT_LINE(0, "NO EXIT");
        }
    } else if (cmd_len > 4 && strncasecmp(cmd, "RUN ", 4) == 0) {
        next_token(cmd);
        const char* filename = next_token(NULL);
        if (filename == NULL || strlen(filename) == 0) {
            shell->err = ERROR_AT_LINE(0, "FILE NOT PROVIDED");
            return;
        }
        prg32_debug("Filename: |%s|", filename);
        char* script = NULL;
        shell->err = read_script(&script, filename);
        if (shell->err.is_error) {
            return;
        }
        shell->err = interpreter_begin(&shell->interpreter, script, strlen(script));
        if (shell->err.is_error) {
            shell->error_tag = "SYNTAX";
            return;
        }
        run_interpreter(shell);
        return;
    } else if (cmd_len == 0) {
        shell->err = ERROR_AT_LINE(0, "NO COMMAND");
    } else {
        shell->err = interpreter_begin(&shell->interpreter, cmd, cmd_len);
        if (shell->err.is_error) {
            shell->error_tag = "INVALID COMMAND";
            return;
        }
        run_interpreter(shell);
        return;
    }
}

void shell_draw(shell_t* shell) {
    if (shell->running_interpreter) {
        shell->err = interpreter_draw(&shell->interpreter);
        if (shell->err.is_error) {
            console_print_string("\n!! RUNTIME ERROR LINE ");
            console_print_int(shell->err.line_number);
            console_print_string(": ");
            console_print_string(shell->err.message);
            console_print_string(" !!\n");
            reset(shell);
        }
        return;
    }

    if (input_handler_draw(&shell->input_handler)) {
        return;
    }

    if (shell->err.is_error) {
        console_print_string("\n!! ");
        if (shell->error_tag != NULL) {
            console_print_string(shell->error_tag);
            console_print_char(' ');
            shell->error_tag = NULL;
        }
        console_print_string("ERROR ");
        if (shell->err.line_number > 0) {
            console_print_string("AT ");
            console_print_int(shell->err.line_number);
        }
        console_print_string(": ");
        console_print_string(shell->err.message);
        console_print_string(" !!\n");
        shell->err = SUCCESS();
        reset(shell);
    }
}
