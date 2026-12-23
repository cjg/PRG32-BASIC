//
// Created by Giuseppe Coviello on 11/28/26.
//

#ifndef PRG32_BASIC_ERROR_H
#define PRG32_BASIC_ERROR_H

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {
    bool is_error;
    uint16_t line_number;
    const char* prefix;
    const char* extended;
} error_t;

#define SUCCESS() ((error_t){.is_error = false, .line_number = 0, .prefix = NULL, .extended = NULL})
#define ERROR(parent, msg) \
    ((error_t){.is_error = true, .line_number = (parent)->line_number, .prefix = NULL, .extended = (msg)})
#define ERROR_INVALID_VALUE(parent, msg) \
    ((error_t){.is_error = true, .line_number = (parent)->line_number, .prefix = "INVALID VALUE ", .extended = (msg)})
#define ERROR_UNEXPECTED(parent, msg) \
    ((error_t){.is_error = true, .line_number = (parent)->line_number, .prefix = "UNEXPECTED ", .extended = (msg)})
#define ERROR_EXPECTED_TOKEN(parent, msg) \
    ((error_t){.is_error = true, .line_number = (parent)->line_number, .prefix = "EXPECTED ", .extended = (msg)})
#define ERROR_AT_LINE(line_number_, msg) \
    ((error_t){.is_error = true, .line_number = (line_number_), .prefix = NULL, .extended = (msg)})
#define OOM_ERROR(parent) \
    ((error_t){.is_error = true, .line_number = (parent)->line_number, .prefix = NULL, .extended = "OUT OF MEMORY"})
#define ERROR_FROM_ERR(parent, err)                  \
    ((error_t){.is_error = (err).is_error,           \
               .line_number = (parent)->line_number, \
               .prefix = (err).prefix,               \
               .extended = (err).extended})

#define CHECK_ERR(statement)     \
    do {                         \
        error_t __result;        \
        __result = statement;    \
        if (__result.is_error) { \
            return __result;     \
        }                        \
    } while (0)

#define CHECK_ERR_WITH(statement, parent)                 \
    do {                                                  \
        error_t __result;                                 \
        __result = (statement);                           \
        if (__result.is_error) {                          \
            __result.line_number = (parent)->line_number; \
            return __result;                              \
        }                                                 \
    } while (0)

#define CHECK_OOM_ERROR(ptr, parent)    \
    do {                                \
        if ((ptr) == NULL) {            \
            return OOM_ERROR((parent)); \
        }                               \
    } while (0)

#endif  // PRG32_BASIC_ERROR_H
