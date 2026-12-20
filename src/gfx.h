//
// Created by Giuseppe Coviello on 12/20/26.
//

#pragma once

#include <stdint.h>

#include "ast.h"
#include "error.h"
#include "list.h"
#include "symbol_table.h"

typedef enum {
    GFX_CLEAR,
    GFX_TEXT,
    GFX_CIRCLE,
} gfx_command_type_t;

typedef struct {
    gfx_command_type_t type;
} gfx_command_t;

error_t gfx_clear_command_new(gfx_command_t** out_cmd);
error_t gfx_text_command_new(gfx_command_t** out_cmd, struct text_params* params,
                             symbol_entry_t symbols[BASIC_MAX_VARS]);
error_t gfx_circle_command_new(gfx_command_t** out_cmd, struct circle_params* params,
                               symbol_entry_t symbols[BASIC_MAX_VARS]);
void gfx_command_list_execute(list_t* commands);
