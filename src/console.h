//
// Created by Giuseppe Coviello on 11/24/26.
//

#ifndef PRG32_BASIC_CONSOLE_H
#define PRG32_BASIC_CONSOLE_H

#include <stdbool.h>
#include <stdint.h>

void console_print_string(const char* str);
void console_print_int(int32_t i);
void console_print_fp(float f);
void console_print_nl();
void console_print_char(char c);
void console_clear(void);
void console_reset(void);
void console_get_cursor(int* x, int* y);
void console_set_cursor(int x, int y);
void console_scroll_lines(int lines);
void console_put_cell(int x, int y, char c, bool is_cursor);
void console_set_stdout(bool enabled);

#endif  // PRG32_BASIC_CONSOLE_H
