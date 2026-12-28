//
// Created by Giuseppe Coviello on 12/2/26.
//

#pragma once

#include "basic_rt.h"
#include "input_handler.h"
#include "shell_command.h"

#define SHELL_HISTORY_MAX 16

typedef struct {
    void (*exit_funct)(int);

    input_handler_t input_handler;

    expr_node_t prompt;
    symbol_entry_t command;

    error_t err;
    const char* error_tag;

    shell_command_t* current_command;

    char history[SHELL_HISTORY_MAX][BASIC_MAX_INPUT_LEN];
    char history_draft[BASIC_MAX_INPUT_LEN];
    uint8_t history_count;
    uint8_t history_index;
} shell_t;

void shell_init(shell_t* shell, void (*exit_funct)(int));
void shell_update(shell_t* shell);
void shell_draw(shell_t* shell);
void shell_reset(shell_t* shell);
