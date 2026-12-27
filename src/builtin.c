//
// Created by Giuseppe Coviello on 11/26/26.
//

#include "builtin.h"

#include <prg32.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "arena.h"
#include "constants.h"
#include "error.h"
#include "fp.h"
#include "math_p4.h"
#include "strconv.h"
#include "types.h"

const uint16_t fn_offsets[FN_COUNT] = {
#define FN_OFFSET_INIT(id, str, offset) offset,
        FN_LIST(FN_OFFSET_INIT)
#undef FN_OFFSET_INIT
};

const char fn_pool[] =
#define FN_POOL_STR(id, str, off) str "\0"
        FN_LIST(FN_POOL_STR);
#undef FN_POOL_STR

#define FUNCTION_NAME(kw) ((const char*)&fn_pool[fn_offsets[(kw)]])

#define BUILTIN_OK() \
    (builtin_result_t) { .has_error = false, .error = NULL }
#define BUILTIN_ERR(msg) ((builtin_result_t){.has_error = false, .error = (msg)})

extern int atoi(const char*);

static error_t builtin_int(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type == VAL_INT) {
        out_val->data.int_val = args[0].data.int_val;
    } else if (args[0].type == VAL_REAL) {
        out_val->data.int_val = (int32_t)args[0].data.real_val;
    } else {
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR INT");
    }
    return SUCCESS();
}

static error_t execute_ticks(runtime_val_t* out_val, runtime_val_t* args) {
    (void)args;
    // FIXME: VAL_INT is too small
    out_val->type = VAL_INT;
    out_val->data.int_val = prg32_ticks_ms();
    return SUCCESS();
}

static error_t execute_rnd(runtime_val_t* out_val, runtime_val_t* args) {
    (void)args;
    out_val->type = VAL_REAL;

#define MAX_RANDOM (UINT32_MAX / 2 - 1)
    int32_t r = prg32_random_number(0, MAX_RANDOM);
    out_val->data.real_val = ((float)r) / ((float)MAX_RANDOM);
#undef MAX_RANDOM

    return SUCCESS();
}

static error_t execute_sqrt(runtime_val_t* out_val, runtime_val_t* args) {
    // if the argument is an INT we convert it to REAL
    if (args[0].type == VAL_INT) {
        args[0].type = VAL_REAL;
        args[0].data.real_val = (float)args[0].data.int_val;
    }

    if (args[0].type != VAL_REAL) {
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR SQR");
    }

    out_val->type = VAL_REAL;
    out_val->data.real_val = p4_sqrtf(args[0].data.real_val);
    return SUCCESS();
}

#define DEG2RAD (3.14159265f / 180.0f)

static error_t builtin_sin(runtime_val_t* out_val, runtime_val_t* args) {
    // if the argument is an INT we convert it to REAL
    if (args[0].type == VAL_INT) {
        args[0].type = VAL_REAL;
        args[0].data.real_val = (float)args[0].data.int_val;
    }

    if (args[0].type != VAL_REAL) {
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR SIN");
    }

    out_val->type = VAL_REAL;
    out_val->data.real_val = p4_sinf(args[0].data.real_val * DEG2RAD);
    return SUCCESS();
}

static error_t builtin_cos(runtime_val_t* out_val, runtime_val_t* args) {
    // if the argument is an INT we convert it to REAL
    if (args[0].type == VAL_INT) {
        args[0].type = VAL_REAL;
        args[0].data.real_val = (float)args[0].data.int_val;
    }

    if (args[0].type != VAL_REAL) {
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR COS");
    }

    out_val->type = VAL_REAL;
    out_val->data.real_val = p4_cosf(args[0].data.real_val * DEG2RAD);
    return SUCCESS();
}

static error_t builtin_abs(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = args[0].type;
    if (out_val->type == VAL_INT) {
        out_val->data.int_val = args[0].data.int_val < 0 ? -args[0].data.int_val : args[0].data.int_val;
    } else if (out_val->type == VAL_REAL) {
        out_val->data.real_val = args[0].data.real_val < 0 ? -args[0].data.real_val : args[0].data.real_val;
    } else {
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR ABS");
    }

    return SUCCESS();
}
static error_t execute_val(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type == VAL_INT || args[0].type == VAL_REAL) {
        *out_val = args[0];
    } else if (args[0].type == VAL_STR) {
        // first we skip leading spaces if any
        const char* s = args[0].data.str_val;
        uint16_t len = strlen(args[0].data.str_val);
        while (len > 0 && (*s == ' ' || *s == '\t')) {
            s++;
            len--;
        }
        if (len == 0) {
            // empty string returning 0
            out_val->type = VAL_INT;
            out_val->data.int_val = 0;
            return SUCCESS();
        }
        // let's look for a .
        bool is_decimal = false;
        for (uint16_t i = 0; i < len; i++) {
            is_decimal |= s[i] == '.';
        }
        if (is_decimal) {
            out_val->type = VAL_REAL;
            out_val->data.real_val = parse_float(s);
        } else {
            out_val->type = VAL_INT;
            out_val->data.int_val = atoi(s);
        }
        return SUCCESS();
    } else {
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR VAL");
    }
    return SUCCESS();
}

static error_t builtin_fopen(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type != VAL_STR) {
        return ERROR_AT_LINE(0, "EXPECTED FILE ARGUMENT");
    }
    if (args[1].type != VAL_STR) {
        return ERROR_AT_LINE(0, "EXPECTED OPEN MODE");
    }

    uint32_t mode = 0;
    for (const char* ptr = args[1].data.str_val; *ptr != 0; ptr++) {
        if (*ptr == 'r' || *ptr == 'R') {
            mode |= PRG32_SD_READ;
        } else if (*ptr == 'w' || *ptr == 'W') {
            mode |= PRG32_SD_WRITE;
        } else if (*ptr == 'a' || *ptr == 'A') {
            mode |= PRG32_SD_APPEND;
        }
    }

    int8_t fd = prg32_sd_open(args[0].data.str_val, mode);
    if (fd < 0) {
        return fs_error(fd);
    }
    out_val->data.int_val = fd;
    return SUCCESS();
}

static error_t builtin_fclose(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type != VAL_INT) {
        return ERROR_AT_LINE(0, "EXPECTED FILE HANDLE");
    }
    return fs_error(prg32_sd_close(args[0].data.int_val));
}

static error_t builtin_eof(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type != VAL_INT) {
        return ERROR_AT_LINE(0, "EXPECTED FILE HANDLE");
    }
    int error_code = prg32_sd_eof(args[0].data.int_val);
    if (error_code < 0) {
        return fs_error(error_code);
    }
    out_val->data.int_val = error_code;
    return SUCCESS();
}

static error_t builtin_freadline(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_STR;
    if (args[0].type != VAL_INT) {
        return ERROR_AT_LINE(0, "EXPECTED FILE HANDLE");
    }
#define READLINE_BLOCK_SIZE 1024

    char* buffer = arena_alloc_temp(READLINE_BLOCK_SIZE);
    if (buffer == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }

    int8_t fd = args[0].data.int_val;

    char c;
    uint16_t buffer_length = 0;
    uint16_t buffer_size = READLINE_BLOCK_SIZE;
    for (;;) {
        int32_t read = prg32_sd_read(fd, &c, 1);
        if (read < 0) {
            arena_free(buffer);
            return fs_error(read);
        }
        if (read == 0 || c == '\n') {
            break;
        }
        buffer[buffer_length] = c;
        buffer_length++;
        if (buffer_length == buffer_size) {
            // realloc
            uint16_t new_size = buffer_size + READLINE_BLOCK_SIZE;
            char* new_buffer = arena_alloc_temp(new_size);
            if (new_buffer == NULL) {
                arena_free(buffer);
                return ERROR_AT_LINE(0, "OUT OF MEMORY");
            }
            memcpy(new_buffer, buffer, buffer_length);
            buffer_size = new_size;
            arena_free(buffer);
            buffer = new_buffer;
        }
        buffer[buffer_length] = '\0';
    }
    char* ptr = arena_alloc(buffer_length + 1);
    if (ptr == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }
    memset(ptr, '\0', buffer_length + 1);
    memcpy(ptr, buffer, buffer_length);
    arena_free(buffer);
    out_val->data.str_val = ptr;
    return SUCCESS();
}

static error_t builtin_asc(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type != VAL_STR) {
        return ERROR_AT_LINE(0, "INVALID TYPE");
    }
    uint16_t len = strlen(args[0].data.str_val);
    if (len != 1) {
        return ERROR_AT_LINE(0, "INVALID LENGTH");
    }
    out_val->data.int_val = (int)args[0].data.str_val[0];
    return SUCCESS();
}

static error_t builtin_str(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_STR;
    char* tmp = arena_alloc_temp(16);
    if (tmp == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }
    if (args[0].type == VAL_INT) {
        int32_to_string(tmp, 16, args[0].data.int_val);
    } else if (args[0].type == VAL_REAL) {
        fmt_float(tmp, 16, args[0].data.real_val, 4);
    } else {
        arena_free(tmp);
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR STR");
    }
    uint16_t size = strlen(tmp) + 1;
    char* s = arena_alloc(size);
    if (s == NULL) {
        arena_free(tmp);
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }
    memset(s, 0, size);
    memcpy(s, tmp, size - 1);
    arena_free(tmp);
    out_val->data.str_val = s;
    return SUCCESS();
}

bool builtin_function_spec(builtin_spec_t* out_spec, enum builtin_fn_id id) {
    switch (id) {
        case FN_ASC:
            out_spec->num_args = 1;
            out_spec->execute = builtin_asc;
            return true;
        case FN_ABS:
            out_spec->num_args = 1;
            out_spec->execute = builtin_abs;
            return true;
        case FN_INT:
            out_spec->num_args = 1;
            out_spec->execute = builtin_int;
            return true;
        case FN_RND:
            out_spec->num_args = 0;
            out_spec->execute = execute_rnd;
            return true;
        case FN_STR:
            out_spec->num_args = 1;
            out_spec->execute = builtin_str;
            return true;
        case FN_EOF:
            out_spec->num_args = 1;
            out_spec->execute = builtin_eof;
            return true;
        case FN_VAL:
            out_spec->num_args = 1;
            out_spec->execute = execute_val;
            return true;
        case FN_SIN:
            out_spec->num_args = 1;
            out_spec->execute = builtin_sin;
            return true;
        case FN_COS:
            out_spec->num_args = 1;
            out_spec->execute = builtin_cos;
            return true;
        case FN_SQR:
            out_spec->num_args = 1;
            out_spec->execute = execute_sqrt;
            return true;
        case FN_OPEN:
            out_spec->num_args = 2;
            out_spec->execute = builtin_fopen;
            return true;
        case FN_CLOSE:
            out_spec->num_args = 1;
            out_spec->execute = builtin_fclose;
            return true;
        case FN_READLINE:
            out_spec->num_args = 1;
            out_spec->execute = builtin_freadline;
            return true;
        case FN_TICKS:
            out_spec->num_args = 0;
            out_spec->execute = execute_ticks;
            return true;
        case FN_COUNT:
            return false;
    }
#if 0
    uint32_t len = strlen(name);
    if (len == 3) {
        if (strncasecmp(name, "ASC", len) == 0) {
            spec->num_args = 1;
            spec->execute = builtin_asc;
            return true;
        }
        if (strncasecmp(name, "ABS", len) == 0) {
            spec->num_args = 1;
            spec->execute = builtin_abs;
            return true;
        }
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
        if (strncasecmp(name, "SIN", len) == 0) {
            spec->num_args = 1;
            spec->execute = builtin_sin;
            return true;
        }
        if (strncasecmp(name, "COS", len) == 0) {
            spec->num_args = 1;
            spec->execute = builtin_cos;
            return true;
        }
        if (strncasecmp(name, "STR", len) == 0) {
            spec->num_args = 1;
            spec->execute = builtin_str;
            return true;
        }
        if (strncasecmp(name, "VAL", len) == 0) {
            spec->num_args = 1;
            spec->execute = execute_val;
            return true;
        }
        if (strncasecmp(name, "EOF", len) == 0) {
            spec->num_args = 1;
            spec->execute = builtin_eof;
            return true;
        }
    } else if (len == 4) {
        if (strncasecmp(name, "OPEN", len) == 0) {
            spec->num_args = 2;
            spec->execute = builtin_fopen;
            return true;
        }
    } else if (len == 5) {
        if (strncasecmp(name, "TICKS", len) == 0) {
            spec->num_args = 0;
            spec->execute = execute_ticks;
            return true;
        }
        if (strncasecmp(name, "CLOSE", len) == 0) {
            spec->num_args = 1;
            spec->execute = builtin_fclose;
            return true;
        }
    } else if (len == 8) {
        if (strncasecmp(name, "READLINE", len) == 0) {
            spec->num_args = 1;
            spec->execute = builtin_freadline;
            return true;
        }
    }
#endif
    return false;
}

bool builtin_function_id(enum builtin_fn_id* id, const char* name) {
    uint32_t length = strlen(name);
    for (int i = 0; i < FN_COUNT; i++) {
        const char* candidate = FUNCTION_NAME(i);
        if (strlen(candidate) == length && strncasecmp(name, candidate, length) == 0) {
            *id = i;
            return true;
        }
    }
    return false;
}
