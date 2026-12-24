//
// Created by Giuseppe Coviello on 11/26/26.
//

#ifndef PRG32_BASIC_BUILTIN_H
#define PRG32_BASIC_BUILTIN_H

#include <stdint.h>

#include "error.h"
#include "types.h"

#define FN_LIST(X)                 \
    X(FN_ASC, "ASC", 0)            \
    X(FN_ABS, "ABS", 4)            \
    X(FN_INT, "INT", 8)            \
    X(FN_RND, "RND", 12)           \
    X(FN_STR, "STR", 16)           \
    X(FN_EOF, "EOF", 20)           \
    X(FN_VAL, "VAL", 24)           \
    X(FN_SIN, "SIN", 28)           \
    X(FN_COS, "COS", 32)           \
    X(FN_SQR, "SQR", 36)           \
    X(FN_OPEN, "OPEN", 40)         \
    X(FN_CLOSE, "CLOSE", 45)       \
    X(FN_READLINE, "READLINE", 51) \
    X(FN_TICKS, "TICKS", 60)

enum builtin_fn_id {
#define FN_ENUM_ID(id, str, offset) id,
    FN_LIST(FN_ENUM_ID)
#undef FN_ENUM_ID
            FN_COUNT
};

typedef error_t (*builtin_function_handler_t)(runtime_val_t* out_val, runtime_val_t* args);

typedef struct {
    uint8_t num_args;
    builtin_function_handler_t execute;
} builtin_spec_t;

//
// Return builtin function from name
//
bool builtin_function_spec(builtin_spec_t* out_spec, enum builtin_fn_id);
bool builtin_function_id(enum builtin_fn_id* id, const char* name);

#endif  // PRG32_BASIC_BUILTIN_H
