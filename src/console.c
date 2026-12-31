//
// Created by Giuseppe Coviello on 11/24/26.
//

#include "console.h"

#include <prg32.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "constants.h"
#include "fp.h"
#include "gfx.h"

static char g_text[PRG32_TEXT_ROWS][PRG32_TEXT_COLS];
static int g_cx = 0;
static int g_cy = 0;
static bool g_stdout_mirror = false;

void console_set_stdout(bool enabled) { g_stdout_mirror = enabled; }

static void console_redraw_char_styled(int x, int y, uint16_t fg, uint16_t bg) {
    if ((unsigned)x >= PRG32_TEXT_COLS || (unsigned)y >= PRG32_TEXT_ROWS) {
        return;
    }
    char s[2] = {g_text[y][x], 0};
    gfx_text8_immediate(x * 8, y * 8, s, fg, bg);
}

static void console_redraw_char(int x, int y) { console_redraw_char_styled(x, y, COL_FG, COL_BG); }

static void console_redraw_all(void) {
    for (int y = 0; y < PRG32_TEXT_ROWS; ++y) {
        for (int x = 0; x < PRG32_TEXT_COLS; ++x) {
            console_redraw_char(x, y);
        }
    }
}

static void console_scroll(void) {
    memmove(g_text[0], g_text[1], (PRG32_TEXT_ROWS - 1) * PRG32_TEXT_COLS);
    memset(g_text[PRG32_TEXT_ROWS - 1], ' ', PRG32_TEXT_COLS);
    g_cy = PRG32_TEXT_ROWS - 1;
    console_redraw_all();
}

void console_get_cursor(int* x, int* y) {
    if (x) *x = g_cx;
    if (y) *y = g_cy;
}

void console_set_cursor(int x, int y) {
    if (x < 0) x = 0;
    if (x >= PRG32_TEXT_COLS) x = PRG32_TEXT_COLS - 1;
    if (y < 0) y = 0;
    if (y >= PRG32_TEXT_ROWS) y = PRG32_TEXT_ROWS - 1;
    g_cx = x;
    g_cy = y;
}

void console_scroll_lines(int lines) {
    if (lines <= 0) {
        return;
    }
    if (lines >= PRG32_TEXT_ROWS) {
        console_clear();
        return;
    }
    memmove(g_text[0], g_text[lines], (PRG32_TEXT_ROWS - lines) * PRG32_TEXT_COLS);
    memset(g_text[PRG32_TEXT_ROWS - lines], ' ', lines * PRG32_TEXT_COLS);
    g_cy -= lines;
    if (g_cy < 0) {
        g_cy = 0;
    }
    console_redraw_all();
}

void console_put_cell(int x, int y, char c, bool is_cursor) {
    if ((unsigned)x >= PRG32_TEXT_COLS || (unsigned)y >= PRG32_TEXT_ROWS) {
        return;
    }
    if (c < 32 || c > 126) {
        c = '?';
    }
    g_text[y][x] = c;
    if (is_cursor) {
        console_redraw_char_styled(x, y, COL_CUR_FG, COL_CUR_BG);
    } else {
        console_redraw_char_styled(x, y, COL_FG, COL_BG);
    }
}

void console_reset(void) {
    memset(g_text, ' ', sizeof(g_text));
    g_cx = 0;
    g_cy = 0;
}

void console_clear(void) {
    console_reset();
    gfx_clear(COL_BG);
    gfx_flush();
}

void console_putc(int ch) {
    if (ch == 127) {
        ch = '\b';
    }
    if (ch == '\r') {
        g_cx = 0;
        return;
    }
    if (ch == '\n') {
        if (g_stdout_mirror) {
#ifdef PRG32_TARGET_P4
            prg32_console_putc('\n');
#else
            putchar('\n');
#endif
        }
        g_cx = 0;
        g_cy++;
        if (g_cy >= PRG32_TEXT_ROWS) console_scroll();
        return;
    }
    if (ch == '\b') {
        if (g_cx > 0) g_cx--;
        g_text[g_cy][g_cx] = ' ';
        console_redraw_char(g_cx, g_cy);
        return;
    }
    if (ch == '\t') {
        int spaces = 4 - (g_cx & 3);
        while (spaces-- > 0) {
            console_putc(' ');
        }
        return;
    }
    if (ch < 32 || ch > 126) ch = '?';
    if (g_stdout_mirror) {
#ifdef PRG32_TARGET_P4
        prg32_console_putc(ch);
#else
        putchar(ch);
#endif
    }
    g_text[g_cy][g_cx] = (char)ch;
    console_redraw_char(g_cx, g_cy);
    g_cx++;
    if (g_cx >= PRG32_TEXT_COLS) {
        g_cx = 0;
        g_cy++;
        if (g_cy >= PRG32_TEXT_ROWS) console_scroll();
    }
}

void console_print_string(const char* s) {
    if (!s) {
        return;
    }
    while (*s) console_putc((unsigned char)*s++);
}

void console_print_int(int32_t value) {
    if (value == 0) {
        console_putc('0');
        return;
    }
    if (value < 0) {
        console_putc('-');
        value = -value;
    }

    char buffer[10] = {0};
    uint16_t len = 0;

    while (value > 0) {
        buffer[len++] = '0' + (value % 10);
        value /= 10;
    }

    while (len > 0) {
        console_putc(buffer[len - 1]);
        len--;
    }
}

void console_print_fp(float v) {
    static char s[16];
    fmt_float(s, 16, v, 4);
    console_print_string(s);
}

void console_print_nl() { console_putc('\n'); }

void console_print_char(char c) { console_putc(c); }
