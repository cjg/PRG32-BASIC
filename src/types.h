//
// Created by Giuseppe Coviello on 11/27/26.
//
//
// Types are INTEGER, REAL, and STRING
//
// The REAL uses a software fixed-point arithmetic.
//

#ifndef PRG32_BASIC_TYPES_H
#define PRG32_BASIC_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#include "qnum.h"

struct __attribute__((packed)) runtime_val;

//
// @brief Type of runtime variable, just int or string are supported by now
//
typedef enum { VAL_INT, VAL_REAL, VAL_STR, VAL_ARRAY } __attribute__((packed)) val_type_t;

//
// @brief Zero-copy string descriptor pointing directly into source text
// or managed by the ping-pong string poo
//
typedef struct __attribute__((packed)) {
    char* ptr;        // pointer to string character data
    uint16_t len;     // length of the string
    bool is_literal;  // true if ptr references read-only source asset
} string_val_t;

//
// array container
//
typedef struct __attribute__((packed)) {
    uint32_t size;
    struct runtime_val* items;
} array_val_t;

//
// @brief Value container for variable storage.
//
typedef struct __attribute__((packed)) runtime_val {
    val_type_t type;

    union {
        int32_t int_val;
        qnum_t real_val;
        string_val_t str_val;
        array_val_t array_val;
    } data;
} runtime_val_t;

#endif  // PRG32_BASIC_TYPES_H
