//
// Created by Giuseppe Coviello on 11/26/26.
//

#include "builtin.h"

#include <prg32.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "arena.h"
#include "error.h"
#include "fp.h"

#define BUILTIN_OK() \
    (builtin_result_t) { .has_error = false, .error = NULL }
#define BUILTIN_ERR(msg) ((builtin_result_t){.has_error = false, .error = (msg)})

extern int atoi(const char*);

static error_t execute_int(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type == VAL_INT) {
        out_val->data.int_val = args[0].data.int_val;
    } else if (args[0].type == VAL_REAL) {
        out_val->data.int_val = qnum_to_int(args[0].data.real_val);
    } else {
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR INT");
    }
    return SUCCESS();
}

static error_t execute_ticks(runtime_val_t* out_val, runtime_val_t* args) {
    // FIXME: VAL_INT is too small
    out_val->type = VAL_INT;
    out_val->data.int_val = prg32_ticks_ms();
    return SUCCESS();
}

static error_t execute_rnd(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_REAL;

#ifdef PRG32_BASIC_DEBUG
    srand(time(NULL));
    int r = rand();
    out_val->data.real_val = float_to_qnum((double)r / RAND_MAX);
#else
#define MAX_RANDOM (UINT32_MAX / 2 - 1)
    int32_t r = prg32_random_number(0, MAX_RANDOM);
    out_val->data.real_val = qnum_div(int_to_qnum(r), int_to_qnum(MAX_RANDOM));
#undef MAX_RANDOM
#endif

    return SUCCESS();
}

static error_t execute_sqrt(runtime_val_t* out_val, runtime_val_t* args) {
    // if the argument is an INT we convert it to REAL
    if (args[0].type == VAL_INT) {
        args[0].type = VAL_REAL;
        args[0].data.real_val = int_to_qnum(args[0].data.int_val);
    }

    if (args[0].type != VAL_REAL) {
        return ERROR_AT_LINE(0, "INVALID ARGUMENT TYPE FOR SQRT");
    }

    out_val->type = VAL_REAL;
    out_val->data.real_val = qnum_sqrt(args[0].data.real_val);
    return SUCCESS();
}

static error_t execute_val(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type == VAL_INT || args[0].type == VAL_REAL) {
        *out_val = args[0];
    } else if (args[0].type == VAL_STR) {
        // first we skip leading spaces if any
        const char* s = args[0].data.str_val.ptr;
        uint16_t len = args[0].data.str_val.len;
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
            out_val->data.real_val = fp_parse_qnum(s);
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

static error_t fs_error(int error_code) {
    if (error_code >= 0) {
        return SUCCESS();
    }
    switch (error_code) {
        case PRG32_SD_ERR_UNAVAILABLE:
            return ERROR_AT_LINE(0, "NO SD CARD");
        case PRG32_SD_ERR_NAME:
            return ERROR_AT_LINE(0, "INVALID FILE NAME");
        case PRG32_SD_ERR_NOT_FOUND:
            return ERROR_AT_LINE(0, "FILE NOT FOUND");
        case PRG32_SD_ERR_HANDLE:
            return ERROR_AT_LINE(0, "INVALID FILE HANDLE");
        case PRG32_SD_ERR_TOO_MANY:
            return ERROR_AT_LINE(0, "TOO MANY OPEN FILES");
        case PRG32_SD_ERR_IO:
            return ERROR_AT_LINE(0, "I/O ERROR");
        case PRG32_SD_ERR_FULL:
            return ERROR_AT_LINE(0, "SD CARD FULL");
        case PRG32_SD_ERR_INVALID:
            return ERROR_AT_LINE(0, "INVALID FILE I/O OP");
    }
    return ERROR_AT_LINE(0, "I/O");
}

static error_t builtin_fopen(runtime_val_t* out_val, runtime_val_t* args) {
    out_val->type = VAL_INT;
    if (args[0].type != VAL_STR) {
        return ERROR_AT_LINE(0, "EXPECTED FILE ARGUMENT");
    }
    if (args[1].type != VAL_STR) {
        return ERROR_AT_LINE(0, "EXPECTED OPEN MODE");
    }

    uint32_t mode;
    for (const char* ptr = args[1].data.str_val.ptr; *ptr != 0; ptr++) {
        if (*ptr == 'r' || *ptr == 'R') {
            mode |= PRG32_SD_READ;
        } else if (*ptr == 'w' || *ptr == 'W') {
            mode |= PRG32_SD_WRITE;
        } else if (*ptr == 'a' || *ptr == 'A') {
            mode |= PRG32_SD_APPEND;
        }
    }

    int8_t fd = prg32_sd_open(args[0].data.str_val.ptr, mode);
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
    out_val->data.str_val.ptr = ptr;
    out_val->data.str_val.len = buffer_length;
    return SUCCESS();
}

bool builtin_lookup_function(builtin_spec_t* spec, const char* name) {
    uint32_t len = strlen(name);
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
    return false;
}
