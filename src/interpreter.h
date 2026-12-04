//
// Created by Giuseppe Coviello on 12/2/26.
//

#ifndef PRG32_BASIC_INTERPRETER_H
#define PRG32_BASIC_INTERPRETER_H

#include "error.h"
#include "symbol_table.h"
#include "parser.h"
#include "input_handler.h"

#include <stdint.h>


typedef struct {
    symbol_table_t symbol_table;
    input_handler_t input_handler;
    ast_node_t *program;
    ast_node_t *program_counter;
} interpreter_t;

void interpreter_init(interpreter_t *interpreter);

error_t interpreter_begin(interpreter_t *interpreter, const char *script, uint32_t script_length);
error_t interpreter_update(interpreter_t *interpreter, bool *completed);
error_t interpreter_draw(interpreter_t *interpreter);

#endif //PRG32_BASIC_INTERPRETER_H
