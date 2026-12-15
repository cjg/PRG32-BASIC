//
// Created by Giuseppe Coviello on 12/15/26.
//

#pragma once

#include <stdint.h>

#include "error.h"

#define KW_LIST(X)           \
    X(KW_PRINT, "PRINT", 0)  \
    X(KW_IF, "IF", 6)        \
    X(KW_THEN, "THEN", 9)    \
    X(KW_ELSE, "ELSE", 14)   \
    X(KW_END, "END", 19)     \
    X(KW_WHILE, "WHILE", 23) \
    X(KW_INPUT, "INPUT", 29) \
    X(KW_CLS, "CLS", 35)

enum {
#define KW_ENUM_ID(id, str, offset) id,
    KW_LIST(KW_ENUM_ID)
#undef KW_ENUM_ID
            KW_COUNT
};

extern const uint16_t kw_offsets[KW_COUNT];
extern const char kw_pool[];

#define KEYWORD_TEXT(kw) ((const char*)&kw_pool[kw_offsets[(kw)]])

#define ED_COL_BAND_FG 0xFFFF /* Crisp white text on status band */
#define ED_COL_BAND_BG 0x3010 /* Rich purple status band */

error_t fs_error(int error_code);
