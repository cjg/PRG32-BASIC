//
// Created by Giuseppe Coviello on 12/2/26.
//

#pragma once

#include "input_handler.h"
#include "interpreter.h"
#include "shell_command.h"

typedef struct {
    void (*exit_funct)(int);

    input_handler_t input_handler;

    expr_node_t prompt;
    symbol_entry_t command;

    error_t err;
    const char* error_tag;

    shell_command_t* current_command;
} shell_t;

void shell_init(shell_t* shell, void (*exit_funct)(int));
void shell_update(shell_t* shell);
void shell_draw(shell_t* shell);
void shell_reset(shell_t* shell);
