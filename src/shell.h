//
// Created by Giuseppe Coviello on 12/2/26.
//

#ifndef PRG32_BASIC_SHELL_H
#define PRG32_BASIC_SHELL_H

#include "input_handler.h"
#include "interpreter.h"

typedef struct {
    void (*exit_funct)(int);

    input_handler_t input_handler;

    expr_node_t prompt;
    symbol_entry_t command;

    error_t err;
    const char* error_tag;

    interpreter_t interpreter;
    bool running_interpreter;
} shell_t;

void shell_init(shell_t* shell, void (*exit_funct)(int));
void shell_update(shell_t* shell);
void shell_draw(shell_t* shell);
void shell_reset(shell_t* shell);

#endif  // PRG32_BASIC_SHELL_H
