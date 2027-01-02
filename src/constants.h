//
// Created by Giuseppe Coviello on 12/15/26.
//

#pragma once

#include <stdint.h>

#include "error.h"

#define KW_LIST(X)                 \
    X(KW_PRINT, "PRINT", 0)        \
    X(KW_IF, "IF", 6)              \
    X(KW_THEN, "THEN", 9)          \
    X(KW_ELSE, "ELSE", 14)         \
    X(KW_END, "END", 19)           \
    X(KW_WHILE, "WHILE", 23)       \
    X(KW_INPUT, "INPUT", 29)       \
    X(KW_CLS, "CLS", 35)           \
    X(KW_PSET, "PSET", 39)         \
    X(KW_TRI, "TRI", 44)           \
    X(KW_ELLIPSE, "ELLIPSE", 48)   \
    X(KW_RECT, "RECT", 56)         \
    X(KW_LINE, "LINE", 61)         \
    X(KW_WEND, "WEND", 66)         \
    X(KW_ARC, "ARC", 71)           \
    X(KW_FUNCTION, "FUNCTION", 75) \
    X(KW_RETURN, "RETURN", 84)     \
    X(KW_SHARED, "SHARED", 91)     \
    X(KW_OR, "OR", 98)             \
    X(KW_AND, "AND", 101)          \
    X(KW_NOT, "NOT", 105)          \
    X(KW_DIM, "DIM", 109)          \
    X(KW_MOD, "MOD", 113)          \
    X(KW_TEXT, "TEXT", 117)        \
    X(KW_INKEY, "INKEY", 122)      \
    X(KW_CIRCLE, "CIRCLE", 128)    \
    X(KW_PLAY, "PLAY", 135)

enum {
#define KW_ENUM_ID(id, str, offset) id,
    KW_LIST(KW_ENUM_ID)
#undef KW_ENUM_ID
            KW_COUNT
};

extern const uint16_t kw_offsets[KW_COUNT];
extern const char kw_pool[];

#define KEYWORD_TEXT(kw) ((const char*)&kw_pool[kw_offsets[(kw)]])

#define COL_BAND_FG 0xFFFF       /* White text on status band */
#define COL_BAND_BG 0x3010       /* Rich purple status band (Editor) */
#define COL_SHELL_BAND_BG 0x1815 /* Royal blue status band (Shell) */

#define COL_BG 0x080E     /* C64-inspired deep navy/indigo */
#define ED_COL_BG 0x0284  /* Retro deep emerald green (Editor) */
#define COL_FG 0xFFFF     /* White text */
#define COL_CUR_FG COL_BG /* Deep navy text inside cursor block */
#define COL_CUR_BG 0xF950 /* Signature neon pink cursor block */

error_t fs_error(int error_code);
