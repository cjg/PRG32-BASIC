//
// Created by Giuseppe Coviello on 11/28/26.
//
// executing the INPUT statement is quite tricky:
// - it starts from the draw() by printing the prompt, setting the value of input_var_slot,
//   and setting executing_input as true
// - in update() tries to read a character
//   + if no character was read return
//   + if return is read, copies the value of input_buffer to input_var_slot sets executing_input to false,
//     and advances the pc
//   + if the input_buffer_len has reached BASIC_MAX_INPUT_LEN it sets the error adn sets executing_input to false
//   + finally add the character to input_buffer and sets next_input_char
// - in draw() print next_input_char if it is set

#ifndef PRG32_BASIC_INPUT_HANDLER_H
#define PRG32_BASIC_INPUT_HANDLER_H

#include <stdint.h>

#include "ast.h"
#include "error.h"
#include "expression.h"
#include "symbol_table.h"

typedef struct {
    bool started;
    bool finished;
    uint16_t length;
    uint16_t cursor;
    uint16_t prev_length;
    uint16_t prev_cursor;
    bool dirty;
    char* buffer;
    uint8_t var_slot;
    uint16_t line_number;
    symbol_entry_t* symbols;
    runtime_val_t* locals;

    expr_node_t* prompt_expr;
    bool prompt_evaluated;
    bool prompt_printed;
    char* prompt_string;

    int start_x;
    int start_y;
    uint32_t prev_btn;
    uint32_t suppress_btn_until_ms;

    const char* (*history_prev)(void* ctx, const char* current);
    const char* (*history_next)(void* ctx);
    void* history_ctx;
} input_handler_t;

void input_handler_init(input_handler_t* handler);

void input_handler_set_history(input_handler_t* handler, const char* (*history_prev)(void* ctx, const char* current),
                               const char* (*history_next)(void* ctx), void* history_ctx);

void input_handler_begin(input_handler_t* handler, expr_node_t* prompt_expr, uint8_t var_slot, uint16_t line_number,
                         symbol_entry_t* symbols, runtime_val_t* locals);

error_t input_handler_update(input_handler_t* handle, bool* out_handling_input);
bool input_handler_draw(input_handler_t* handler);

#endif  // PRG32_BASIC_INPUT_HANDLER_H
