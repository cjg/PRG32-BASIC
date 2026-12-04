//
// Created by cjg on 11/28/26.
//

#include "input_handler.h"

#include "basic_rt.h"
#include "mini_ctype.h"
#include "strpool.h"
#include "console.h"
#include "logging.h"
#include "expression.h"

#include <prg32.h>
#include <string.h>


static char input_buffer[BASIC_MAX_INPUT_LEN] = {0};

void input_handler_init(input_handler_t *handler) {
    handler->started = false;
    handler->finished = false;
    handler->length = 0;
    handler->next_char = 0;
    handler->buffer = input_buffer;
}

void input_handler_begin(input_handler_t *handler, expr_node_t *prompt_expr, uint8_t var_slot, uint16_t line_number,
    symbol_entry_t *symbols) {
    handler->started = true;
    handler->finished = false;
    handler->length = 0;
    handler->next_char = 0;
    handler->var_slot = var_slot;
    handler->line_number = line_number;
    handler->symbols = symbols;

    handler->prompt_expr = prompt_expr;
    handler->prompt_evaluated = false;
    handler->prompt_printed = false;

    handler->cursor_blink = false;
    handler->cursor_blink_time = 0;
    memset(handler->buffer, 0, BASIC_MAX_INPUT_LEN);
}

error_t input_handler_update(input_handler_t *handler, bool *out_handling_input) {
    if (!handler->started) {
        *out_handling_input = false;
        return SUCCESS();
    }

    *out_handling_input = true;

    // so if the prompt has not been evaluated yet, let's do that first
    if (!handler->prompt_evaluated) {
        DEBUG("Evaluating prompt expression");
        runtime_val_t prompt_val;
        runtime_result_t err = eval_expression(handler->prompt_expr, &prompt_val, handler->symbols);
        if (err.has_error) {
            DEBUG("Error evaluating prompt expression: %s", err.error_msg);
            handler->started = false;
            return ERROR_AT_LINE(err.line_number, err.error_msg);
        }
        if (prompt_val.type != VAL_STR) {
            DEBUG("Prompt not a string");
            handler->started = false;
            return ERROR_AT_LINE(handler->line_number, "INPUT PROMPT NOT A STRING");
        }
        handler->prompt_evaluated = true;
        handler->prompt_string = prompt_val.data.str_val;
        strpool_push_root(&handler->prompt_string);
        return SUCCESS();
    }

    if (handler->next_char != 0) {
        // previous character not printed yet
        return SUCCESS();
    }

    uint16_t k = prg32_ps2kbd_read_key();
    if (k == 0) {
        // no input read, just yielding
        return SUCCESS();
    }

    DEBUG("k = 0x%x", k);

    if (k == 0xa || k == 0xd) {
        // completed the input
        const char *s = strpool_alloc(handler->buffer, handler->length + 1);
        if (s == NULL) {
            handler->started = false;
            return ERROR_AT_LINE(handler->line_number, "OUT OF MEMORY");
        }
        handler->symbols[handler->var_slot].val.type = VAL_STR;
        handler->symbols[handler->var_slot].val.data.str_val = (string_val_t){.ptr = s, .len = handler->length,
            .is_literal = false};
        handler->finished = true;
        DEBUG("Input finished");
        return SUCCESS();
    }

    if (!isprint(k) && k != '\b') {
        return SUCCESS();
    }

    if (handler->length >= BASIC_MAX_INPUT_LEN) {
        handler->started = false;
        return ERROR_AT_LINE(handler->line_number, "OUT OF MEMORY");
    }

    handler->next_char = k;
    if (k == '\b') {
        if (handler->length > 0) {
            handler->length--;
        }
    } else {
        handler->buffer[handler->length] = handler->next_char;
        handler->length++;
    }
    return SUCCESS();
}

bool input_handler_draw(input_handler_t *handler) {
    //DEBUG("input_handler_draw() started? %d finished? %d", handler->started, handler->finished);
    if (!handler->started) {
        return false;
    }
    if (handler->finished) {
        DEBUG("Finished");
        console_print_nl();
        handler->started = false;
        return false;
    }

    if (!handler->prompt_printed) {
        if (!handler->prompt_evaluated) {
            return true;
        }
        // this is not nice, but I don't want to make a copy just for adding the string terminator
        char last_char = 0;
        DEBUG("Prompt length: %u", handler->prompt_string.len);
        for (uint16_t i = 0; i < handler->prompt_string.len; i++) {
            last_char = handler->prompt_string.ptr[i];
            console_print_char(last_char);
        }
        strpool_pop_roots(1);
        if (last_char != ' ') {
            console_print_char(' ');
        }
        handler->prompt_printed = true;
        return true;
    }

    uint32_t now = prg32_ticks_ms();
    uint32_t delay = now - handler->cursor_blink_time;
    bool blink = delay > 200;
    if (blink && handler->cursor_blink) {
        console_print_char('\b');
        handler->cursor_blink = !handler->cursor_blink;
        handler->cursor_blink_time = now;
        blink = false;
    }

    if (handler->next_char != 0) {
        if (handler->cursor_blink) {
            console_print_char('\b');
            handler->cursor_blink = false;
            handler->cursor_blink_time = now;
        }
        console_print_char(handler->next_char);
        handler->next_char = 0;
    }

    if (blink) {
        if (!handler->cursor_blink) {
            console_print_char('_');
        }
        handler->cursor_blink = !handler->cursor_blink;
        handler->cursor_blink_time = now;
    }

    return true;
}