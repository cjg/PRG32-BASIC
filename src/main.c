#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "arena.h"
#include "basic_rt.h"
#include "interpreter.h"
#include "libprg32.h"
#include "shell.h"

#define KGFLAGS_IMPLEMENTATION
#include "kgflags.h"

int main(int argc, char** argv) {
    bool headless;
    kgflags_bool("headless", false, "Run in headless mode", false, &headless);

    if (!kgflags_parse(argc, argv)) {
        kgflags_print_errors();
        kgflags_print_usage();
        return 1;
    }

    int non_flag_count = kgflags_get_non_flag_args_count();
    if (non_flag_count > 1) {
        kgflags_print_usage();
        return 1;
    }
    srand(time(NULL));
    libprg32_init(headless);
    basic_init();

    if (non_flag_count == 0) {
        shell_t shell;
        shell_init(&shell, exit);
        for (;;) {
            shell_update(&shell);
            shell_draw(&shell);
            libprg32_draw();
        }
    }

    FILE* f = fopen(kgflags_get_non_flag_arg(0), "r");
    if (f == NULL) {
        fprintf(stderr, "Error opening script file %s\n", argv[1]);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    size_t file_size = ftell(f);
    if (file_size > BASIC_SCRIPT_SIZE) {
        fprintf(stderr, "Script file size is too big\n");
        exit(1);
    }
    fseek(f, 0, SEEK_SET);
    char* script = malloc(file_size + 1);
    memset(script, 0, file_size + 1);
    fread(script, 1, file_size, f);
    fclose(f);
    printf("SCRIPT:\n%s\n", script);
    interpreter_t* interpreter;
    error_t err = interpreter_new(&interpreter);
    if (err.is_error) {
        fprintf(stderr, "ERROR INITIALIZING INTERPRETER: %s%s\n", err.prefix != NULL ? err.prefix : "", err.extended);
        exit(1);
    }
    err = interpreter_begin(interpreter, script, file_size);
    if (err.is_error) {
        fprintf(stderr, "SYNTAX ERROR AT LINE %u: %s%s\n", err.line_number, err.prefix != NULL ? err.prefix : "",
                err.extended);
        exit(1);
    }
    printf("PARSED\n");
    for (;;) {
        bool done = false;
        error_t err = interpreter_update(interpreter);
        if (err.is_error) {
            fprintf(stderr, "RUNTIME ERROR AT LINE %u: %s%s\n", err.line_number, err.prefix != NULL ? err.prefix : "",
                    err.extended);
            exit(1);
        }
        if (interpreter->is_done(interpreter)) {
            printf("DONE\n");
            break;
        }
        err = interpreter_draw(interpreter);
        if (err.is_error) {
            fprintf(stderr, "RUNTIME ERROR AT LINE %u: %s%s\n", err.line_number, err.prefix != NULL ? err.prefix : "",
                    err.extended);
            exit(1);
        }
        libprg32_draw();
    }
}
