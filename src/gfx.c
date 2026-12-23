//
// Created by Giuseppe Coviello on 12/20/26.
//

#include "gfx.h"

#include <prg32.h>
#include <stdint.h>

#include "arena.h"
#include "ast.h"
#include "constants.h"
#include "error.h"
#include "expression.h"
#include "list.h"

typedef struct {
    gfx_command_type_t type;

    uint16_t color;
} gfx_clear_command_t;

typedef struct {
    gfx_command_type_t type;

    int16_t x;
    int16_t y;
    char* text;
    uint16_t fg;
    uint16_t bg;
} gfx_text_command_t;

typedef struct {
    gfx_command_type_t type;

    int16_t cx;
    int16_t cy;
    int16_t radius;
    uint16_t fill;
    uint16_t stroke;
    bool filled;
} gfx_circle_command_t;

typedef struct {
    gfx_command_type_t type;

    int16_t x;
    int16_t y;
    uint16_t color;
} gfx_pset_command_t;

static const uint16_t palette16_rgb565[16] = {
        0x0000, /*  0: Black         */
        0x0015, /*  1: Blue          */
        0x0540, /*  2: Green         */
        0x0555, /*  3: Cyan          */
        0xA800, /*  4: Red           */
        0xA815, /*  5: Magenta       */
        0xAAA0, /*  6: Brown         */
        0xAD55, /*  7: Light Gray    */
        0x52AA, /*  8: Dark Gray     */
        0x52BF, /*  9: Light Blue    */
        0x57EA, /* 10: Light Green   */
        0x57FF, /* 11: Light Cyan    */
        0xFAAA, /* 12: Light Red     */
        0xFABF, /* 13: Light Magenta */
        0xFFEA, /* 14: Yellow        */
        0xFFFF  /* 15: White         */
};

#define COLOR_FROM_PALETTE(c) (((c) >= 0 && (c) < 16) ? palette16_rgb565[(c)] : (c))

static void handle_text(gfx_text_command_t* cmd);
static void handle_circle(gfx_circle_command_t* cmd);
static void hline(int from, int to, int y, uint32_t color);

error_t gfx_clear_command_new(gfx_command_t** out_cmd, cls_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    gfx_clear_command_t* cmd = arena_alloc(sizeof(gfx_clear_command_t));
    if (cmd == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }
    cmd->type = GFX_CLEAR;
    cmd->color = COL_BG;
    if (params->color != NULL) {
        int32_t color = COL_BG;
        CHECK_ERR(eval_expression_to_int(&color, params->color, symbols));
        cmd->color = COLOR_FROM_PALETTE(color);
    }
    *out_cmd = (gfx_command_t*)cmd;
    return SUCCESS();
}

error_t gfx_text_command_new(gfx_command_t** out_cmd, text_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    int32_t x, y, color, background;
    background = COL_BG;

    CHECK_ERR(eval_expression_to_int(&x, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&y, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&color, &params->color, symbols));
    if (params->with_background) {
        CHECK_ERR(eval_expression_to_int(&background, &params->background, symbols));
    }

    runtime_val_t text;
    CHECK_ERR(eval_expression(&params->text, &text, symbols));
    if (text.type != VAL_STR) {
        return ERROR_AT_LINE(params->text.line_number, "INVALID TYPE");
    }

    gfx_text_command_t* cmd = arena_alloc(sizeof(gfx_text_command_t));
    if (cmd == NULL) {
        return ERROR_AT_LINE(params->x.line_number, "OUT OF MEMORY");
    }
    cmd->type = GFX_TEXT;
    cmd->x = x;
    cmd->y = y;
    cmd->text = text.data.str_val;
    cmd->fg = COLOR_FROM_PALETTE(color);
    cmd->bg = COLOR_FROM_PALETTE(background);
    *out_cmd = (gfx_command_t*)cmd;
    return SUCCESS();
}

error_t gfx_circle_command_new(gfx_command_t** out_cmd, circle_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x, y, radius, stroke, fill;
    CHECK_ERR(eval_expression_to_int(&x, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&y, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&radius, &params->radius, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));
    if (params->filled) {
        CHECK_ERR(eval_expression_to_int(&fill, &params->fill, symbols));
    }

    gfx_circle_command_t* cmd = arena_alloc(sizeof(gfx_circle_command_t));
    if (cmd == NULL) {
        return ERROR_AT_LINE(params->x.line_number, "OUT OF MEMORY");
    }
    cmd->type = GFX_CIRCLE;
    cmd->cx = x;
    cmd->cy = y;
    cmd->radius = radius;
    cmd->stroke = COLOR_FROM_PALETTE(stroke);
    cmd->fill = COLOR_FROM_PALETTE(fill);
    cmd->filled = params->filled;
    *out_cmd = (gfx_command_t*)cmd;
    return SUCCESS();
}

error_t gfx_pset_command_new(gfx_command_t** out_cmd, pset_stmt_t* params, symbol_entry_t symbols[BASIC_MAX_VARS]) {
    int32_t x, y, color;
    CHECK_ERR(eval_expression_to_int(&x, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&y, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&color, &params->color, symbols));
    gfx_pset_command_t* cmd = arena_alloc(sizeof(gfx_pset_command_t));
    if (cmd == NULL) {
        return ERROR_AT_LINE(params->x.line_number, "OUT OF MEMORY");
    }
    cmd->type = GFX_PSET;
    cmd->x = x;
    cmd->y = y;
    cmd->color = COLOR_FROM_PALETTE(color);
    *out_cmd = (gfx_command_t*)cmd;
    return SUCCESS();
}

void gfx_command_list_execute(list_t* commands) {
    gfx_command_t* cmd;
    while ((cmd = list_pop_front(commands)) != NULL) {
        switch (cmd->type) {
            case GFX_CLEAR:
                prg32_gfx_clear(((gfx_clear_command_t*)cmd)->color);
                break;
            case GFX_TEXT:
                handle_text((gfx_text_command_t*)cmd);
                break;
            case GFX_CIRCLE:
                handle_circle((gfx_circle_command_t*)cmd);
                break;
            case GFX_PSET: {
                gfx_pset_command_t* pset_cmd = (gfx_pset_command_t*)cmd;
                prg32_gfx_pixel(pset_cmd->x, pset_cmd->y, pset_cmd->color);
            } break;
            default:
                prg32_debug("UNKNOWN gfx command type: %d", cmd->type);
                break;
        }
        arena_free(cmd);
    }
}

static void handle_text(gfx_text_command_t* cmd) {
    prg32_gfx_text8(cmd->x, cmd->y, cmd->text, cmd->fg, cmd->bg);
    arena_free(cmd->text);
}

static void handle_circle(gfx_circle_command_t* cmd) {
    int cx = cmd->cx;
    int cy = cmd->cy;
    int radius = cmd->radius;

    if (cmd->filled) {
        int x = 0;
        int y = radius;
        int err = 1 - radius;
        int fill = cmd->fill;

        while (x <= y) {
            hline(cx - x, cx + x, cy + y, fill);
            hline(cx - x, cx + x, cy - y, fill);
            hline(cx - y, cx + y, cy + x, fill);
            hline(cx - y, cx + y, cy - x, fill);

            x++;
            if (err < 0) {
                err += 2 * x + 1;
            } else {
                y--;
                err += 2 * (x - y) + 1;
            }
        }
    }

    int x = 0;
    int y = radius;
    int err = 1 - radius;
    int stroke = cmd->stroke;
    while (x <= y) {
        // 8-way symmetry
        prg32_gfx_pixel(cx + x, cy + y, stroke);
        prg32_gfx_pixel(cx - x, cy + y, stroke);
        prg32_gfx_pixel(cx + x, cy - y, stroke);
        prg32_gfx_pixel(cx - x, cy - y, stroke);
        prg32_gfx_pixel(cx + y, cy + x, stroke);
        prg32_gfx_pixel(cx - y, cy + x, stroke);
        prg32_gfx_pixel(cx + y, cy - x, stroke);
        prg32_gfx_pixel(cx - y, cy - x, stroke);

        x++;
        if (err < 0) {
            err += 2 * x + 1;
        } else {
            y--;
            err += 2 * (x - y) + 1;
        }
    }
}

static void hline(int from, int to, int y, uint32_t color) {
    for (int x = from; x <= to; x++) {
        prg32_gfx_pixel(x, y, color);
    }
}
