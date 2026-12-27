//
// Created by Giuseppe Coviello on 12/20/26.
//

#pragma once

#include <stdint.h>

#include "ast.h"
#include "error.h"
#include "symbol_table.h"

#if defined(PRG32_HOST_SIM) || defined(PRG32_WASM)
#define FB_TYPE uint16_t
#else
#define FB_TYPE uint8_t
#endif

void gfx_init();
error_t gfx_clear_command_new(cls_stmt_t* params, symbol_entry_t* symbols);
error_t gfx_text_command_new(text_stmt_t* params, symbol_entry_t* symbols);
error_t gfx_circle_command_new(circle_stmt_t* params, symbol_entry_t* symbols);
error_t gfx_pset_command_new(pset_stmt_t* params, symbol_entry_t* symbols);
error_t gfx_tri_command_new(tri_stmt_t* params, symbol_entry_t* symbols);
error_t gfx_ellipse_command_new(ellipse_stmt_t* params, symbol_entry_t* symbols);
error_t gfx_rect_command_new(rect_stmt_t* params, symbol_entry_t* symbols);
error_t gfx_line_command_new(line_stmt_t* params, symbol_entry_t* symbols);
error_t gfx_arc(arc_stmt_t* params, symbol_entry_t* symbols);
void gfx_clear(uint16_t color);
void gfx_flush();
void gfx_direct_text8(FB_TYPE *dest, uint32_t dest_width, uint32_t dest_height, int x, int y, const char* s, uint16_t fg, uint16_t bg);
void gfx_text8(int x, int y, const char* s, uint16_t fg, uint16_t bg);
void gfx_text8_immediate(int x, int y, const char* s, uint16_t fg, uint16_t bg);