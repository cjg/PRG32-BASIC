//
// Created by Giuseppe Coviello on 12/20/26.
//

#pragma once

#include <stdint.h>

#include "ast.h"
#include "error.h"
#include "list.h"
#include "symbol_table.h"

typedef enum { GFX_CLEAR, GFX_TEXT, GFX_CIRCLE, GFX_PSET, GFX_TRI, GFX_ELLIPSE, GFX_RECT, GFX_LINE } gfx_command_type_t;

typedef struct {
    gfx_command_type_t type;
} gfx_command_t;

error_t gfx_clear_command_new(gfx_command_t** out_cmd, cls_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]);
error_t gfx_text_command_new(gfx_command_t** out_cmd, text_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]);
error_t gfx_circle_command_new(gfx_command_t** out_cmd, circle_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]);
error_t gfx_pset_command_new(gfx_command_t** out_cmd, pset_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]);
error_t gfx_tri_command_new(gfx_command_t** out_cmd, tri_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]);
error_t gfx_ellipse_command_new(gfx_command_t** out_cmd, ellipse_stmt_t* params,
                                symbol_entry_t symbols[BASIC_MAX_VARS]);
error_t gfx_rect_command_new(gfx_command_t** out_cmd, rect_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]);
error_t gfx_line_command_new(gfx_command_t** out_cmd, line_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]);
void gfx_command_list_execute(list_t* commands);
