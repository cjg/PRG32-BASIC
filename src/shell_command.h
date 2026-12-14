//
// Created by Giuseppe Coviello on 12/14/26.
//

#pragma once

#include <stdbool.h>

#include "error.h"

struct shell_command;

typedef bool (*is_done_func)(void* cmd);
typedef error_t (*update_func)(void* cmd);
typedef error_t (*draw_func)(void* cmd);
typedef void (*finalize_func)(void* cmd);
typedef const char* (*error_tag_func)(void* cmd);

#define SHELL_COMMAND             \
    bool (*is_done)(void* cmd);   \
    error_t (*update)(void* cmd); \
    error_t (*draw)(void* cmd);   \
    void (*finalize)(void* cmd);  \
    const char* (*error_tag)(void* cmd)

typedef struct {
    SHELL_COMMAND;
} shell_command_t;

void shell_command_init(shell_command_t* cmd, is_done_func is_done, update_func update, draw_func draw,
                        finalize_func finalize, error_tag_func error_tag);
