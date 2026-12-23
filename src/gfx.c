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

typedef struct {
    gfx_command_type_t type;

    int16_t x1;
    int16_t y1;
    int16_t x2;
    int16_t y2;
    int16_t x3;
    int16_t y3;

    uint16_t fill;
    uint16_t stroke;
    bool filled;
} gfx_tri_command_t;

typedef struct {
    gfx_command_type_t type;

    int16_t x;
    int16_t y;
    int16_t rx;
    int16_t ry;
    uint16_t fill;
    uint16_t stroke;
    bool filled;
} gfx_ellipse_command_t;

typedef struct {
    gfx_command_type_t type;

    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
    uint16_t fill;
    uint16_t stroke;
    bool filled;
} gfx_rect_command_t;

typedef struct {
    gfx_command_type_t type;

    int16_t x1;
    int16_t y1;
    int16_t x2;
    int16_t y2;
    uint16_t stroke;
} gfx_line_command_t;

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
static void handle_tri(gfx_tri_command_t* tri);
static void handle_ellipse(gfx_ellipse_command_t* cmd);
static void handle_rect(gfx_rect_command_t* cmd);
static void hline(int from, int to, int y, uint32_t color);
static void vline(int x, int from, int to, uint32_t color);
static void line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color);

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

error_t gfx_tri_command_new(gfx_command_t** out_cmd, tri_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x1, y1, x2, y2, x3, y3, stroke, fill;
    CHECK_ERR(eval_expression_to_int(&x1, &params->x1, symbols));
    CHECK_ERR(eval_expression_to_int(&y1, &params->y1, symbols));
    CHECK_ERR(eval_expression_to_int(&x2, &params->x2, symbols));
    CHECK_ERR(eval_expression_to_int(&y2, &params->y2, symbols));
    CHECK_ERR(eval_expression_to_int(&x3, &params->x3, symbols));
    CHECK_ERR(eval_expression_to_int(&y3, &params->y3, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));
    if (params->filled) {
        CHECK_ERR(eval_expression_to_int(&fill, &params->fill, symbols));
    }

    gfx_tri_command_t* cmd = arena_alloc(sizeof(gfx_tri_command_t));
    if (cmd == NULL) {
        return ERROR_AT_LINE(params->x1.line_number, "OUT OF MEMORY");
    }
    cmd->type = GFX_TRI;
    cmd->x1 = x1;
    cmd->y1 = y1;
    cmd->x2 = x2;
    cmd->y2 = y2;
    cmd->x3 = x3;
    cmd->y3 = y3;
    cmd->stroke = COLOR_FROM_PALETTE(stroke);
    cmd->fill = COLOR_FROM_PALETTE(fill);
    cmd->filled = params->filled;
    *out_cmd = (gfx_command_t*)cmd;
    return SUCCESS();
}

error_t gfx_ellipse_command_new(gfx_command_t** out_cmd, ellipse_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x, y, rx, ry, stroke, fill;
    CHECK_ERR(eval_expression_to_int(&x, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&y, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&rx, &params->rx, symbols));
    CHECK_ERR(eval_expression_to_int(&ry, &params->ry, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));
    if (params->filled) {
        CHECK_ERR(eval_expression_to_int(&fill, &params->fill, symbols));
    }

    gfx_ellipse_command_t* cmd = arena_alloc(sizeof(gfx_ellipse_command_t));
    if (cmd == NULL) {
        return ERROR_AT_LINE(params->x.line_number, "OUT OF MEMORY");
    }
    cmd->type = GFX_ELLIPSE;
    cmd->x = x;
    cmd->y = y;
    cmd->rx = rx;
    cmd->ry = ry;
    cmd->stroke = COLOR_FROM_PALETTE(stroke);
    cmd->fill = COLOR_FROM_PALETTE(fill);
    cmd->filled = params->filled;
    *out_cmd = (gfx_command_t*)cmd;
    return SUCCESS();
}

error_t gfx_rect_command_new(gfx_command_t** out_cmd, rect_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x, y, w, h, stroke, fill;
    CHECK_ERR(eval_expression_to_int(&x, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&y, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&w, &params->width, symbols));
    CHECK_ERR(eval_expression_to_int(&h, &params->height, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));
    if (params->filled) {
        CHECK_ERR(eval_expression_to_int(&fill, &params->fill, symbols));
    }

    gfx_rect_command_t* cmd = arena_alloc(sizeof(gfx_rect_command_t));
    if (cmd == NULL) {
        return ERROR_AT_LINE(params->x.line_number, "OUT OF MEMORY");
    }
    cmd->type = GFX_RECT;
    cmd->x = x;
    cmd->y = y;
    cmd->width = w;
    cmd->height = h;
    cmd->stroke = COLOR_FROM_PALETTE(stroke);
    cmd->fill = COLOR_FROM_PALETTE(fill);
    cmd->filled = params->filled;
    *out_cmd = (gfx_command_t*)cmd;
    return SUCCESS();
}

error_t gfx_line_command_new(gfx_command_t** out_cmd, line_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x1, y1, x2, y2, stroke;
    CHECK_ERR(eval_expression_to_int(&x1, &params->x1, symbols));
    CHECK_ERR(eval_expression_to_int(&y1, &params->y1, symbols));
    CHECK_ERR(eval_expression_to_int(&x2, &params->x2, symbols));
    CHECK_ERR(eval_expression_to_int(&y2, &params->y2, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));

    gfx_line_command_t* cmd = arena_alloc(sizeof(gfx_line_command_t));
    if (cmd == NULL) {
        return ERROR_AT_LINE(params->x1.line_number, "OUT OF MEMORY");
    }
    cmd->type = GFX_LINE;
    cmd->x1 = x1;
    cmd->y1 = y1;
    cmd->x2 = x2;
    cmd->y2 = y2;
    cmd->stroke = COLOR_FROM_PALETTE(stroke);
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
            case GFX_TRI:
                handle_tri((gfx_tri_command_t*)cmd);
                break;
            case GFX_ELLIPSE:
                handle_ellipse((gfx_ellipse_command_t*)cmd);
                break;
            case GFX_RECT:
                handle_rect((gfx_rect_command_t*)cmd);
                break;
            case GFX_LINE: {
                gfx_line_command_t* line_cmd = (gfx_line_command_t*)cmd;
                line(line_cmd->x1, line_cmd->y1, line_cmd->x2, line_cmd->y2, line_cmd->stroke);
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

#define ABS(x) (((x) < 0) ? -(x) : (x))

static void line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color) {
    int32_t dx = ABS(x1 - x0), sx = (x0 < x1) ? 1 : -1;
    int32_t dy = -ABS(y1 - y0), sy = (y0 < y1) ? 1 : -1;
    int32_t err = dx + dy;

    while (1) {
        prg32_gfx_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void handle_tri(gfx_tri_command_t* tri) {
    int x1 = tri->x1;
    int y1 = tri->y1;
    int x2 = tri->x2;
    int y2 = tri->y2;
    int x3 = tri->x3;
    int y3 = tri->y3;

    if (tri->filled) {
        /* Sort vertices by Y ascending (y1 <= y2 <= y3) */
        if (y1 > y2) {
            int32_t t = y1;
            y1 = y2;
            y2 = t;
            t = x1;
            x1 = x2;
            x2 = t;
        }
        if (y2 > y3) {
            int32_t t = y2;
            y2 = y3;
            y3 = t;
            t = x2;
            x2 = x3;
            x3 = t;
        }
        if (y1 > y2) {
            int32_t t = y1;
            y1 = y2;
            y2 = t;
            t = x1;
            x1 = x2;
            x2 = t;
        }

        int32_t total_h = y3 - y1;
        if (total_h > 0) {
            for (int32_t y = y1; y <= y3; y++) {
                bool second_half = (y > y2) || (y2 == y1);
                int32_t seg_h = second_half ? (y3 - y2) : (y2 - y1);
                if (seg_h == 0) continue;

                int32_t ax = x1 + ((x3 - x1) * (y - y1)) / total_h;
                int32_t bx = second_half ? x2 + ((x3 - x2) * (y - y2)) / seg_h : x1 + ((x2 - x1) * (y - y1)) / seg_h;
                hline(ax, bx, y, tri->fill);
            }
        }
    }

    line(x1, y1, x2, y2, tri->stroke);
    line(x2, y2, x3, y3, tri->stroke);
    line(x3, y3, x1, y1, tri->stroke);
}

static void handle_ellipse(gfx_ellipse_command_t* cmd) {
    int rx = cmd->rx;
    int ry = cmd->ry;
    if (rx <= 0 || ry <= 0) return;

    int cx = cmd->x;
    int cy = cmd->y;

    uint16_t fc = cmd->fill;
    uint16_t sc = cmd->stroke;

    int64_t rx2 = (int64_t)rx * rx;
    int64_t ry2 = (int64_t)ry * ry;
    int64_t two_rx2 = 2 * rx2;
    int64_t two_ry2 = 2 * ry2;
    int32_t x = 0, y = ry;
    int64_t px = 0, py = two_rx2 * y;

    /* Region 1 */
    int64_t p = ry2 - (rx2 * ry) + (rx2 / 4);
    while (px < py) {
        if (cmd->filled) {
            hline(cx - x, cx + x, cy + y, fc);
            hline(cx - x, cx + x, cy - y, fc);
        }
        prg32_gfx_pixel(cx + x, cy + y, sc);
        prg32_gfx_pixel(cx - x, cy + y, sc);
        prg32_gfx_pixel(cx + x, cy - y, sc);
        prg32_gfx_pixel(cx - x, cy - y, sc);
        x++;
        px += two_ry2;
        if (p < 0) {
            p += ry2 + px;
        } else {
            y--;
            py -= two_rx2;
            p += ry2 + px - py;
        }
    }

    /* Region 2 */
    p = ry2 * ((int64_t)x * x + x) + (ry2 / 4) + rx2 * ((int64_t)(y - 1) * (y - 1)) - rx2 * ry2;
    while (y >= 0) {
        if (cmd->filled) {
            hline(cx - x, cx + x, cy + y, fc);
            hline(cx - x, cx + x, cy - y, fc);
        }
        prg32_gfx_pixel(cx + x, cy + y, sc);
        prg32_gfx_pixel(cx - x, cy + y, sc);
        prg32_gfx_pixel(cx + x, cy - y, sc);
        prg32_gfx_pixel(cx - x, cy - y, sc);
        y--;
        py -= two_rx2;
        if (p > 0) {
            p += rx2 - py;
        } else {
            x++;
            px += two_ry2;
            p += rx2 - py + px;
        }
    }
}

static void handle_rect(gfx_rect_command_t* cmd) {
    if (cmd->filled) {
        for (int y = 0; y < cmd->height; y++) {
            hline(cmd->x, cmd->x + cmd->width, y + cmd->y, cmd->fill);
        }
    }

    hline(cmd->x, cmd->x + cmd->width, cmd->y, cmd->stroke);
    hline(cmd->x, cmd->x + cmd->width, cmd->y + cmd->height, cmd->stroke);

    vline(cmd->x, cmd->y, cmd->y + cmd->height, cmd->stroke);
    vline(cmd->x + cmd->width, cmd->y, cmd->y + cmd->height, cmd->stroke);
}

static void hline(int from, int to, int y, uint32_t color) {
    if (to < from) {
        int tmp = to;
        to = from;
        from = tmp;
    }
    for (int x = from; x <= to; x++) {
        prg32_gfx_pixel(x, y, color);
    }
}

static void vline(int x, int from, int to, uint32_t color) {
    if (to < from) {
        int tmp = to;
        to = from;
        from = tmp;
    }
    for (int y = from; y <= to; y++) {
        prg32_gfx_pixel(x, y, color);
    }
}
