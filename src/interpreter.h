//
// Created by Giuseppe Coviello on 12/2/26.
//

#ifndef PRG32_BASIC_INTERPRETER_H
#define PRG32_BASIC_INTERPRETER_H

#include <stdint.h>

#include "error.h"
#include "input_handler.h"
#include "list.h"
#include "shell_command.h"
#include "symbol_table.h"

typedef struct {
    ast_node_t* return_pc;
    uint16_t expr_base;
    runtime_val_t* locals;
    uint8_t local_count;
} call_frame_t;

typedef struct interpreter {
    SHELL_COMMAND;

    symbol_table_t symbol_table;
    func_table_t func_table;
    list_t* expr_stack;
    list_t* call_stack;
    input_handler_t input_handler;
    ast_node_t* program;
    ast_node_t* program_counter;
    bool completed;
    uint32_t start_time;

    list_t *draw_commands;
} interpreter_t;

error_t interpreter_new(interpreter_t** out_interpreter);
void interpreter_init(interpreter_t* interpreter);
error_t interpreter_begin(interpreter_t* interpreter, const char* script, uint32_t script_length);
error_t interpreter_update(interpreter_t* interpreter);
error_t interpreter_draw(interpreter_t* interpreter);

#endif  // PRG32_BASIC_INTERPRETER_H
