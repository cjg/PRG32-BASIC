#include "basic_rt.h"
#include "interpreter.h"
#include "shell.h"

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <string.h>

#include "arena.h"


int main(int argc, char **argv) {
    arena_init();

    if (argc == 1) {
        shell_t shell;
        shell_init(&shell, exit);
        for (;;) {
            shell_update(&shell);
            shell_draw(&shell);
        }
    }

    if (argc != 2) {
        fprintf(stderr,"Usage: %s script", argv[0]);
        exit(1);
    }

    FILE *f = fopen(argv[1], "r");
    if (f == NULL) {
        fprintf(stderr,"Error opening script file %s\n", argv[1]);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    size_t file_size = ftell(f);
    if (file_size > BASIC_SCRIPT_SIZE) {
        fprintf(stderr,"Script file size is too big\n");
        exit(1);
    }
    fseek(f, 0, SEEK_SET);
    char *script = malloc(file_size + 1);
    memset(script, 0, file_size + 1);
    fread(script, 1, file_size, f);
    fclose(f);
    printf("SCRIPT:\n%s\n", script);
    interpreter_t interpreter;
    interpreter_init(&interpreter);
    error_t err = interpreter_begin(&interpreter, script, file_size);
    if (err.is_error) {
        fprintf(stderr,"SYNTAX ERROR AT LINE %u: %s\n", err.line_number, err.message);
        exit(1);
    }
    for (;;) {
        bool done = false;
        error_t err = interpreter_update(&interpreter, &done);
        if (err.is_error) {
            fprintf(stderr,"RUNTIME ERROR AT LINE %u: %s\n", err.line_number, err.message);
            exit(1);
        }
        if (done) {
            exit(0);
        }
        err = interpreter_draw(&interpreter);
        if (err.is_error) {
            fprintf(stderr,"RUNTIME ERROR AT LINE %u: %s\n", err.line_number, err.message);
            exit(1);
        }
    }
}
