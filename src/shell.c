//
// Created by Giuseppe Coviello on 12/2/26.
//

#include "shell.h"

#include <prg32.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "arena.h"
#include "ast.h"
#include "console.h"
#include "constants.h"
#include "dir_command.h"
#include "editor.h"
#include "error.h"
#include "gfx.h"
#include "interpreter.h"
#include "shell_command.h"

#define PRG32_MAX_FILENAME_LENGTH 12

typedef struct {
    bool (*is_done)(struct shell_command* cmd);
    error_t (*update)(struct shell_command* cmd);
    error_t (*draw)(struct shell_command* cmd);
    void (*finalize)(struct shell_command* cmd);
    const char* error_tag;
    interpreter_t* interpreter;
} interpreter_wrapper_t;

static void shell_set_bands(void) {
    prg32_band_set_mode(0, PRG32_BAND_MODE_CUSTOM);
    prg32_band_set_mode(1, PRG32_BAND_MODE_CUSTOM);
    prg32_band_set_colors(0, COL_BAND_FG, COL_SHELL_BAND_BG);
    prg32_band_set_colors(1, COL_BAND_FG, COL_SHELL_BAND_BG);
    prg32_band_set_text(0, "PRG32-BASIC | READY");
    prg32_band_set_text(1, "SHELL | DIR  RUN <F>  EDIT <F>");
}

static void history_push(shell_t* shell, const char* cmd) {
    if (cmd == NULL || cmd[0] == '\0') {
        return;
    }
    if (shell->history_count > 0 && strcmp(shell->history[shell->history_count - 1], cmd) == 0) {
        shell->history_index = shell->history_count;
        return;
    }
    if (shell->history_count == SHELL_HISTORY_MAX) {
        memmove(shell->history[0], shell->history[1], (SHELL_HISTORY_MAX - 1) * BASIC_MAX_INPUT_LEN);
        shell->history_count--;
    }
    strncpy(shell->history[shell->history_count], cmd, BASIC_MAX_INPUT_LEN - 1);
    shell->history[shell->history_count][BASIC_MAX_INPUT_LEN - 1] = '\0';
    shell->history_count++;
    shell->history_index = shell->history_count;
}

static const char* shell_history_prev(void* ctx, const char* current) {
    shell_t* shell = (shell_t*)ctx;
    if (shell->history_count == 0 || shell->history_index == 0) {
        return NULL;
    }
    if (shell->history_index == shell->history_count) {
        strncpy(shell->history_draft, current != NULL ? current : "", BASIC_MAX_INPUT_LEN - 1);
        shell->history_draft[BASIC_MAX_INPUT_LEN - 1] = '\0';
    }
    shell->history_index--;
    return shell->history[shell->history_index];
}

static const char* shell_history_next(void* ctx) {
    shell_t* shell = (shell_t*)ctx;
    if (shell->history_index >= shell->history_count) {
        return NULL;
    }
    shell->history_index++;
    if (shell->history_index == shell->history_count) {
        return shell->history_draft;
    }
    return shell->history[shell->history_index];
}

static void shell_print_banner(void) {
    uint32_t available = 0;
    arena_info(&available);
    console_print_string("         **** PRG32-BASIC ****\n");
    console_print_string("          BY GIUSEPPE COVIELLO\n");
    console_print_string("            LICENSE: GPL-2.0\n");
    console_print_string("       github.com/cjg/PRG32-BASIC\n");
    console_print_string("        ");
    console_print_int((int32_t)available);
    console_print_string(" BASIC BYTES FREE\n\n");
}

static void reset(shell_t* shell) {
    // closing all open files
    for (int8_t i = 0; i < 8; i++) {
        prg32_sd_close(i);
    }

    shell_set_bands();

    if (shell->current_command != NULL) {
        shell->current_command->finalize(shell->current_command);
        shell->current_command = NULL;
    }

    arena_reset();
    basic_clear_keys();
    shell->history_index = shell->history_count;
    shell->prompt.data.str_val = arena_strdup("READY.\n");
    input_handler_begin(&shell->input_handler, &shell->prompt, 0, 0, &shell->command, NULL);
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
    }
    ptr = trim(ptr);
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
    return token;
}

static error_t read_script(char** script, const char* filename) {
    int8_t fd = prg32_sd_open(filename, PRG32_SD_READ);
    prg32_debug("open '%s' -> %d", filename, fd);
    if (fd < 0) {
        return fs_error(fd);
    }

    char* buffer = arena_alloc_temp(BASIC_SCRIPT_SIZE);
    if (buffer == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }

    int32_t bytes_read = prg32_sd_read(fd, buffer, BASIC_SCRIPT_SIZE);
    prg32_debug("read '%d' -> %d", BASIC_SCRIPT_SIZE, bytes_read);
    prg32_sd_close(fd);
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

void shell_init(shell_t* shell, void (*exit_funct)(int)) {
    shell->exit_funct = exit_funct;
    shell->history_count = 0;
    shell->history_index = 0;
    shell->history_draft[0] = '\0';
    input_handler_init(&shell->input_handler);
    input_handler_set_history(&shell->input_handler, shell_history_prev, shell_history_next, shell);
    shell->prompt.type = EXPR_STR_LITERAL;
    char* prompt = arena_strdup("READY.\n");
    shell->prompt.data.str_val = prompt;
    shell->command = (symbol_entry_t){.active = true, .name = "", .slot = 0};
    console_clear();
    shell_print_banner();
    reset(shell);
}

static error_t shell_parse_commandline(shell_t* shell, shell_command_t** command) {
    char* cmd = trim(shell->input_handler.buffer);
    uint16_t cmd_len = strlen(cmd);
    if (cmd_len == 0) {
        reset(shell);
        *command = NULL;
        return SUCCESS();
    }
    history_push(shell, cmd);

    if (cmd_len == 3) {
        if (strncasecmp(cmd, "DIR", 3) == 0) {
            shell_command_t* cmd;
            error_t err = dir_command_new(&cmd);
            if (err.is_error) {
                return err;
            }
            *command = cmd;
            return SUCCESS();
            // return dir_command_new(command);
        }
    }

    if (cmd_len > 4 && strncasecmp(cmd, "RUN ", 4) == 0) {
        next_token(cmd);
        const char* filename = next_token(NULL);
        if (filename == NULL || strlen(filename) == 0) {
            return ERROR_AT_LINE(0, "FILE NOT PROVIDED");
        }
        char* script = NULL;
        error_t err = read_script(&script, filename);
        if (err.is_error) {
            return err;
        }
        interpreter_t* interpreter;
        err = interpreter_new(&interpreter);
        if (err.is_error) {
            return err;
        }
        err = interpreter_begin(interpreter, script, strlen(script));
        if (err.is_error) {
            shell->error_tag = "SYNTAX";
            interpreter->finalize(interpreter);
            return err;
        }
        *command = (shell_command_t*)interpreter;
        return SUCCESS();
    }

    if (cmd_len > 6 && strncasecmp(cmd, "EDIT ", 5) == 0) {
        next_token(cmd);
        const char* filename = next_token(NULL);
        if (filename == NULL || strlen(filename) == 0) {
            return ERROR_AT_LINE(0, "FILE NOT PROVIDED");
        }
        return editor_new(command, filename);
    }

    interpreter_t* interpreter;
    error_t err = interpreter_new(&interpreter);
    if (err.is_error) {
        return err;
    }
    err = interpreter_begin(interpreter, cmd, cmd_len);
    if (err.is_error) {
        shell->error_tag = "SYNTAX";
        interpreter->finalize(interpreter);
        return err;
    }
    *command = (shell_command_t*)interpreter;
    return SUCCESS();
}

void shell_update(shell_t* shell) {
    if (shell->current_command != NULL) {
        // run the command if it is set
        shell->err = shell->current_command->update(shell->current_command);
        if (shell->err.is_error) {
            prg32_debug("update() IS ERROR");
            shell->error_tag = shell->current_command->error_tag(shell->current_command);
            return;
        }
        if (shell->current_command->is_done(shell->current_command)) {
            shell->current_command->finalize(shell->current_command);
            shell->current_command = NULL;
            reset(shell);
        }
        return;
    }

    bool handling_input = false;
    shell->err = input_handler_update(&shell->input_handler, &handling_input);
    if (shell->err.is_error || handling_input) {
        return;
    }

    shell->err = shell_parse_commandline(shell, &shell->current_command);
    if (shell->err.is_error) {
        // let shell_update() handle the error
        return;
    }
    if (shell->current_command == NULL) {
        // no valid command but no error ...
        return reset(shell);
    }
}

void shell_draw(shell_t* shell) {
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
        if (shell->err.prefix != NULL) {
            console_print_string(shell->err.prefix);
        }
        console_print_string(shell->err.extended);
        console_print_string(" !!\n");
        shell->err = SUCCESS();
        reset(shell);
    }

    if (shell->current_command != NULL) {
        prg32_band_set_mode(0, PRG32_BAND_MODE_CUSTOM);
        prg32_band_set_mode(1, PRG32_BAND_MODE_DEBUG);
        prg32_band_set_colors(0, COL_BAND_FG, COL_SHELL_BAND_BG);
        prg32_band_set_colors(1, COL_BAND_FG, COL_SHELL_BAND_BG);
        prg32_band_set_text(0, "PRG32-BASIC | RUNNING");
        // run the command if it is set
        shell->err = shell->current_command->draw(shell->current_command);
        if (shell->err.is_error) {
            shell->error_tag = shell->current_command->error_tag(shell->current_command);
        }
        return;
    }

    shell_set_bands();

    if (input_handler_draw(&shell->input_handler)) {
        return;
    }
}
