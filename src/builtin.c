//
// Created by Giuseppe Coviello on 11/26/26.
//

#include "builtin.h"

#include <ctype.h>

#include "console.h"

#include <string.h>

#include "fp.h"

#ifdef PRG32_BASIC_DEBUG
#include <stdlib.h>
#include <time.h>
#else
#include <prg32.h>
#endif

#define BUILTIN_OK() (builtin_result_t) { .has_error = false, .error = NULL }
#define BUILTIN_ERR(msg) ((builtin_result_t) { .has_error = false, .error = (msg) })

extern int atoi(const char *);

static builtin_result_t execute_int(runtime_val_t *out_val, runtime_val_t *args) {
    out_val->type = VAL_INT;
    if (args[0].type == VAL_INT) {
        out_val->data.int_val = args[0].data.int_val;
    } else if (args[0].type == VAL_REAL) {
        out_val->data.int_val = qnum_to_int(args[0].data.real_val);
    } else {
        return BUILTIN_ERR("INVALID ARGUMENT TYPE FOR INT");
    }
    return BUILTIN_OK();
}

static builtin_result_t execute_ticks(runtime_val_t *out_val, runtime_val_t *args) {
    // FIXME: VAL_INT is too small
    out_val->type = VAL_INT;
#ifdef PRG32_BASIC_DEBUG
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    out_val->data.int_val = (int32_t) ((uint64_t) ts.tv_sec * 1000ULL + (uint64_t) ts.tv_nsec / 1000000ULL);
#else
    out_val->data.int_val = prg32_ticks_ms();
#endif
    return BUILTIN_OK();
}

static builtin_result_t execute_rnd(runtime_val_t *out_val, runtime_val_t *args) {
    out_val->type = VAL_REAL;

#ifdef PRG32_BASIC_DEBUG
    srand(time(NULL));
    int r = rand();
    out_val->data.real_val = float_to_qnum((double) r / RAND_MAX);
#else
#define MAX_RANDOM (UINT32_MAX / 2 - 1)
    int32_t r = prg32_random_number(0, MAX_RANDOM);
    out_val->data.real_val = qnum_div(int_to_qnum(r), int_to_qnum(MAX_RANDOM));
#undef MAX_RANDOM
#endif

    return BUILTIN_OK();
}

static builtin_result_t execute_sqrt(runtime_val_t *out_val, runtime_val_t *args) {
    // if the argument is an INT we convert it to REAL
    if (args[0].type == VAL_INT) {
        args[0].type = VAL_REAL;
        args[0].data.real_val = int_to_qnum(args[0].data.int_val);
    }

    if (args[0].type != VAL_REAL) {
        return BUILTIN_ERR("INVALID ARGUMENT TYPE FOR SQRT");
    }

    out_val->type = VAL_REAL;
    out_val->data.real_val = qnum_sqrt(args[0].data.real_val);
    return BUILTIN_OK();
}

static builtin_result_t execute_val(runtime_val_t * out_val, runtime_val_t * args) {
    out_val->type = VAL_INT;
    if (args[0].type == VAL_INT || args[0].type == VAL_REAL) {
        *out_val = args[0];
    } else if (args[0].type == VAL_STR) {
        // first we skip leading spaces if any
        const char *s = args[0].data.str_val.ptr;
        uint16_t len = args[0].data.str_val.len;
        while (len > 0 && (*s == ' ' || *s == '\t')) {
            s++;
            len--;
        }
        if (len == 0) {
            // empty string returning 0
            out_val->type = VAL_INT;
            out_val->data.int_val = 0;
            return BUILTIN_OK();
        }
        // let's look for a .
        bool is_decimal = false;
        for (uint16_t i = 0; i < len; i++) {
            is_decimal |= s[i] == '.';
        }
        if (is_decimal) {
            out_val->type = VAL_REAL;
            out_val->data.real_val = fp_parse_qnum(s);
        } else {
            out_val->type = VAL_INT;
            out_val->data.int_val = atoi(s);
        }
        return BUILTIN_OK();
    } else {
        return BUILTIN_ERR("INVALID ARGUMENT TYPE FOR VAL");
    }
    return BUILTIN_OK();
}

bool builtin_lookup_function(builtin_spec_t *spec, const char *name, uint16_t len) {
    if (len == 3) {
        if (strncasecmp(name, "INT", len) == 0) {
            spec->num_args = 1;
            spec->execute = execute_int;
            return true;
        }
        if (strncasecmp(name, "RND", len) == 0) {
            spec->num_args = 0;
            spec->execute = execute_rnd;
            return true;
        }
        if (strncasecmp(name, "SQR", len) == 0) {
            spec->num_args = 1;
            spec->execute = execute_sqrt;
            return true;
        }
        if (strncasecmp(name, "VAL", len) == 0) {
            spec->num_args = 1;
            spec->execute = execute_val;
            return true;
        }
    } else if (len == 5) {
        if (strncasecmp(name, "TICKS", len) == 0) {
            spec->num_args = 0;
            spec->execute = execute_ticks;
            return true;
        }
    }
    return false;
}
