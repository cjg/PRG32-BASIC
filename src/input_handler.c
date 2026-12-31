//
// Created by Giuseppe Coviello on 11/28/26.
//

#include "input_handler.h"

#include <prg32.h>
#include <string.h>

#include "arena.h"
#include "basic_rt.h"
#include "console.h"
#include "expression.h"
#include "mini_ctype.h"

static char input_buffer[BASIC_MAX_INPUT_LEN] = {0};

static void input_replace_buffer(input_handler_t* handler, const char* text) {
    size_t len = strlen(text);
    if (len >= BASIC_MAX_INPUT_LEN) {
        len = BASIC_MAX_INPUT_LEN - 1;
    }
    memcpy(handler->buffer, text, len);
    handler->buffer[len] = '\0';
    handler->length = (uint16_t)len;
    handler->cursor = (uint16_t)len;
    handler->dirty = true;
}

void input_handler_init(input_handler_t* handler) {
    handler->started = false;
    handler->finished = false;
    handler->length = 0;
    handler->cursor = 0;
    handler->prev_length = 0;
    handler->prev_cursor = 0;
    handler->dirty = false;
    handler->buffer = input_buffer;
    handler->history_prev = NULL;
    handler->history_next = NULL;
    handler->history_ctx = NULL;
}

void input_handler_set_history(input_handler_t* handler, const char* (*history_prev)(void* ctx, const char* current),
                               const char* (*history_next)(void* ctx), void* history_ctx) {
    handler->history_prev = history_prev;
    handler->history_next = history_next;
    handler->history_ctx = history_ctx;
}

void input_handler_begin(input_handler_t* handler, expr_node_t* prompt_expr, uint8_t var_slot, uint16_t line_number,
                         symbol_entry_t* symbols, runtime_val_t* locals) {
    handler->started = true;
    handler->finished = false;
    handler->length = 0;
    handler->cursor = 0;
    handler->prev_length = 0;
    handler->prev_cursor = 0;
    handler->dirty = false;
    handler->var_slot = var_slot;
    handler->line_number = line_number;
    handler->symbols = symbols;
    handler->locals = locals;

    handler->prompt_expr = prompt_expr;
    handler->prompt_evaluated = false;
    handler->prompt_printed = false;

    handler->start_x = 0;
    handler->start_y = 0;
    handler->prev_btn = 0;
    handler->suppress_btn_until_ms = 0;
    memset(handler->buffer, 0, BASIC_MAX_INPUT_LEN);
}

error_t input_handler_update(input_handler_t* handler, bool* out_handling_input) {
    if (!handler->started) {
        *out_handling_input = false;
        return SUCCESS();
    }

    *out_handling_input = true;

    // so if the prompt has not been evaluated yet, let's do that first
    if (!handler->prompt_evaluated) {
        runtime_val_t prompt_val;
        eval_ctx_t ctx = {.symbols = handler->symbols, .locals = handler->locals, .stack = NULL, .base = 0};
        error_t err = eval_expression_ctx(&ctx, handler->prompt_expr, &prompt_val);
        if (err.is_error) {
            return err;
        }
        if (prompt_val.type != VAL_STR) {
            handler->started = false;
            return ERROR_AT_LINE(handler->line_number, "INPUT PROMPT NOT A STRING");
        }
        handler->prompt_evaluated = true;
        handler->prompt_string = prompt_val.data.str_val;
        return SUCCESS();
    }

    if (!handler->prompt_printed) {
        return SUCCESS();
    }

    uint16_t k = basic_read_key();
    uint32_t btn = prg32_input_read();
    uint32_t now = prg32_ticks_ms();
    uint32_t released = handler->prev_btn & ~btn;
    handler->prev_btn = btn;

    if (k != 0) {
        handler->prev_btn = 0;
        handler->suppress_btn_until_ms = now + 100;

        if (k & PRG32_KEY_MOD_CTRL || k & PRG32_KEY_MOD_ALT) {
            return SUCCESS();
        }

        if (k == 0xa || k == 0xd) {
            // completed the input
            char* s = arena_alloc(handler->length + 1);
            if (s == NULL) {
                handler->started = false;
                return ERROR_AT_LINE(handler->line_number, "OUT OF MEMORY");
            }
            memset(s, 0, handler->length + 1);
            memcpy(s, handler->buffer, handler->length);
            runtime_val_t* dst = VAR_IS_LOCAL(handler->var_slot)
                                         ? &handler->locals[VAR_SLOT_INDEX(handler->var_slot)]
                                         : &handler->symbols[VAR_SLOT_INDEX(handler->var_slot)].val;
            if (dst->type == VAL_STR) {
                arena_free(dst->data.str_val);
            }
            dst->type = VAL_STR;
            dst->data.str_val = s;
            handler->finished = true;
            return SUCCESS();
        }

        if (k == '\b') {
            if (handler->cursor > 0) {
                memmove(handler->buffer + handler->cursor - 1, handler->buffer + handler->cursor,
                        handler->length - handler->cursor);
                handler->length--;
                handler->cursor--;
                handler->buffer[handler->length] = '\0';
                handler->dirty = true;
            }
            return SUCCESS();
        }

        if (k == 127) {
            if (handler->cursor < handler->length) {
                memmove(handler->buffer + handler->cursor, handler->buffer + handler->cursor + 1,
                        handler->length - handler->cursor - 1);
                handler->length--;
                handler->buffer[handler->length] = '\0';
                handler->dirty = true;
            }
            return SUCCESS();
        }

        if (!isprint(k)) {
            return SUCCESS();
        }

        if (handler->length >= BASIC_MAX_INPUT_LEN - 1) {
            handler->started = false;
            return ERROR_AT_LINE(handler->line_number, "OUT OF MEMORY");
        }

        memmove(handler->buffer + handler->cursor + 1, handler->buffer + handler->cursor,
                handler->length - handler->cursor);
        handler->buffer[handler->cursor] = (char)k;
        handler->length++;
        handler->cursor++;
        handler->buffer[handler->length] = '\0';
        handler->dirty = true;
        return SUCCESS();
    }

    // trigger arrow actions only on button release when no key event fired
    // recently, so typing W/A/S/D doesn't move the cursor or history even if
    // prg32_input_read() lags behind prg32_read_key()
    if ((int32_t)(now - handler->suppress_btn_until_ms) < 0) {
        handler->prev_btn = 0;
        return SUCCESS();
    }
    if (released & PRG32_BTN_LEFT) {
        if (handler->cursor > 0) {
            handler->cursor--;
            handler->dirty = true;
        }
    } else if (released & PRG32_BTN_RIGHT) {
        if (handler->cursor < handler->length) {
            handler->cursor++;
            handler->dirty = true;
        }
    } else if ((released & PRG32_BTN_UP) && handler->history_prev != NULL) {
        const char* entry = handler->history_prev(handler->history_ctx, handler->buffer);
        if (entry != NULL) {
            input_replace_buffer(handler, entry);
        }
    } else if ((released & PRG32_BTN_DOWN) && handler->history_next != NULL) {
        const char* entry = handler->history_next(handler->history_ctx);
        if (entry != NULL) {
            input_replace_buffer(handler, entry);
        }
    }
    return SUCCESS();
}

bool input_handler_draw(input_handler_t* handler) {
    if (!handler->started) {
        return false;
    }

    if (!handler->prompt_printed) {
        if (!handler->prompt_evaluated) {
            return true;
        }
        // this is not nice, but I don't want to make a copy just for adding the
        // string terminator
        char last_char = 0;
        for (uint16_t i = 0; i < strlen(handler->prompt_string); i++) {
            last_char = handler->prompt_string[i];
            console_print_char(last_char);
        }
        arena_free(handler->prompt_string);
        if (last_char != 0 && last_char != ' ' && last_char != '\n') {
            console_print_char(' ');
        }
        console_get_cursor(&handler->start_x, &handler->start_y);
        handler->prompt_printed = true;
        handler->dirty = true;
    }

    if (handler->finished) {
        int cur_off = handler->start_x + (int)handler->prev_cursor;
        int cur_col = cur_off % PRG32_TEXT_COLS;
        int cur_row = handler->start_y + (cur_off / PRG32_TEXT_COLS);
        char cur_ch = (handler->prev_cursor < handler->length) ? handler->buffer[handler->prev_cursor] : ' ';
        console_put_cell(cur_col, cur_row, cur_ch, false);

        int end_off = handler->start_x + (int)handler->length;
        int end_col = end_off % PRG32_TEXT_COLS;
        int end_row = handler->start_y + (end_off / PRG32_TEXT_COLS);
        if (end_row >= PRG32_TEXT_ROWS) {
            console_scroll_lines(end_row - PRG32_TEXT_ROWS + 1);
            end_row = PRG32_TEXT_ROWS - 1;
        }
        console_set_cursor(end_col, end_row);
        console_print_nl();
        handler->started = false;
        return false;
    }

    if (handler->dirty) {
        uint16_t max_pos = (handler->length > handler->prev_length) ? handler->length : handler->prev_length;
        int max_off = handler->start_x + (int)max_pos;
        int max_row = handler->start_y + (max_off / PRG32_TEXT_COLS);
        if (max_row >= PRG32_TEXT_ROWS) {
            int scroll = max_row - PRG32_TEXT_ROWS + 1;
            console_scroll_lines(scroll);
            handler->start_y -= scroll;
            if (handler->start_y < 0) {
                handler->start_y = 0;
            }
        }

        for (uint16_t i = 0; i <= max_pos; i++) {
            int off = handler->start_x + (int)i;
            int col = off % PRG32_TEXT_COLS;
            int row = handler->start_y + (off / PRG32_TEXT_COLS);
            char ch = (i < handler->length) ? handler->buffer[i] : ' ';
            bool is_cur = (i == handler->cursor);
            console_put_cell(col, row, ch, is_cur);
        }

        handler->prev_length = handler->length;
        handler->prev_cursor = handler->cursor;
        handler->dirty = false;
    }

    return true;
}
