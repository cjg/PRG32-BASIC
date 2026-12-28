//
// Created by Giuseppe Coviello on 12/20/26.
//

#include "gfx.h"

#include <prg32.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "arena.h"
#include "ast.h"
#include "constants.h"
#include "error.h"
#include "expression.h"
#include "math_p4.h"

static const uint16_t palette16_rgb565[] = {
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
        0xFFFF  /* 15: White         */,
        COL_FG,
        COL_BG,
        COL_CUR_BG,
        ED_COL_BG
};
#define PALETTE_COUNT ((uint16_t)(sizeof(palette16_rgb565) / sizeof(palette16_rgb565[0])))

#if defined(PRG32_HOST_SIM) || defined(PRG32_WASM)
#define COLOR_FROM_PALETTE(c) (((c) >= 0 && (c) < 16) ? palette16_rgb565[(c)] : (c))
#else
static uint8_t color_to_palette_index(int32_t c) {
    if (c >= 0 && c < PALETTE_COUNT) {
        return (uint8_t)c;
    }
    for (int i = 0; i < PALETTE_COUNT; i++) {
        if (palette16_rgb565[i] == (uint16_t)c) {
            return (uint8_t)i;
        }
    }
    return 0;
}
#define COLOR_FROM_PALETTE(c) color_to_palette_index((c))
#endif

static FB_TYPE* fb;

// static void handle_text(gfx_text_command_t* cmd);
static void handle_circle(int32_t cx, int32_t cy, int32_t radius, uint16_t stroke, bool filled, uint16_t fill);
static void handle_tri(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3, uint16_t stroke,
                       bool filled, uint16_t fill);
static void handle_ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t stroke, bool filled, uint16_t fill);
static void handle_rect(int32_t x, int32_t y, int32_t width, int32_t height, uint16_t stroke, bool filled,
                        uint16_t fill);
static void hline(int from, int to, int y, uint32_t color);
static void vline(int x, int from, int to, uint32_t color);
static void line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color);
static void arc(int32_t cx, int32_t cy, int32_t r, int32_t a1, int32_t a2, uint16_t stroke, uint16_t fill, bool filled);

#define PSET(x, y, c) \
    (((x) >= 0 && (x) < PRG32_GAME_W && (y) >= 0 && (y) < PRG32_GAME_H) ? fb[(y) * PRG32_GAME_W + (x)] = (c) : (void)c)

void gfx_init() {
    fb = (FB_TYPE*)mem_get_fb();
    gfx_clear(COL_BG);
}

error_t gfx_clear_command_new(cls_stmt_t* params, symbol_entry_t* symbols) {
    int32_t color = COL_BG;
    if (params->color != NULL) {
        CHECK_ERR(eval_expression_to_int(&color, params->color, symbols));
    }
    gfx_clear(color);
    return SUCCESS();
}

error_t gfx_text_command_new(text_stmt_t* params, symbol_entry_t* symbols) {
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

    gfx_direct_text8(fb, PRG32_GAME_W, PRG32_GAME_H, x, y, text.data.str_val, COLOR_FROM_PALETTE(color),
                     COLOR_FROM_PALETTE(background));

    arena_free(text.data.str_val);

    return SUCCESS();
}

error_t gfx_circle_command_new(circle_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x, y, radius, stroke, fill = 0;
    CHECK_ERR(eval_expression_to_int(&x, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&y, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&radius, &params->radius, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));
    if (params->filled) {
        CHECK_ERR(eval_expression_to_int(&fill, &params->fill, symbols));
    }

    handle_circle(x, y, radius, COLOR_FROM_PALETTE(stroke), params->filled, COLOR_FROM_PALETTE(fill));

    return SUCCESS();
}

error_t gfx_pset_command_new(pset_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x, y, color;
    CHECK_ERR(eval_expression_to_int(&x, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&y, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&color, &params->color, symbols));

    PSET(x, y, COLOR_FROM_PALETTE(color));

    return SUCCESS();
}

error_t gfx_tri_command_new(tri_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x1, y1, x2, y2, x3, y3, stroke, fill = 0;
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

    handle_tri(x1, y1, x2, y2, x3, y3, COLOR_FROM_PALETTE(stroke), params->filled, COLOR_FROM_PALETTE(fill));

    return SUCCESS();
}

error_t gfx_ellipse_command_new(ellipse_stmt_t* params, symbol_entry_t* symbols) {
    int32_t cx, cy, rx, ry, stroke, fill = 0;
    CHECK_ERR(eval_expression_to_int(&cx, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&cy, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&rx, &params->rx, symbols));
    CHECK_ERR(eval_expression_to_int(&ry, &params->ry, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));
    if (params->filled) {
        CHECK_ERR(eval_expression_to_int(&fill, &params->fill, symbols));
    }

    handle_ellipse(cx, cy, rx, ry, COLOR_FROM_PALETTE(stroke), params->filled, COLOR_FROM_PALETTE(fill));

    return SUCCESS();
}

error_t gfx_rect_command_new(rect_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x, y, w, h, stroke, fill = 0;
    CHECK_ERR(eval_expression_to_int(&x, &params->x, symbols));
    CHECK_ERR(eval_expression_to_int(&y, &params->y, symbols));
    CHECK_ERR(eval_expression_to_int(&w, &params->width, symbols));
    CHECK_ERR(eval_expression_to_int(&h, &params->height, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));
    if (params->filled) {
        CHECK_ERR(eval_expression_to_int(&fill, &params->fill, symbols));
    }

    handle_rect(x, y, w, h, COLOR_FROM_PALETTE(stroke), params->filled, COLOR_FROM_PALETTE(fill));

    return SUCCESS();
}

error_t gfx_line_command_new(line_stmt_t* params, symbol_entry_t* symbols) {
    int32_t x1, y1, x2, y2, stroke;
    CHECK_ERR(eval_expression_to_int(&x1, &params->x1, symbols));
    CHECK_ERR(eval_expression_to_int(&y1, &params->y1, symbols));
    CHECK_ERR(eval_expression_to_int(&x2, &params->x2, symbols));
    CHECK_ERR(eval_expression_to_int(&y2, &params->y2, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));

    line(x1, y1, x2, y2, COLOR_FROM_PALETTE(stroke));

    return SUCCESS();
}

error_t gfx_arc(arc_stmt_t* params, symbol_entry_t* symbols) {
    int32_t cx, cy, radius, start, end, stroke, fill = 0;
    CHECK_ERR(eval_expression_to_int(&cx, &params->cx, symbols));
    CHECK_ERR(eval_expression_to_int(&cy, &params->cy, symbols));
    CHECK_ERR(eval_expression_to_int(&radius, &params->radius, symbols));
    CHECK_ERR(eval_expression_to_int(&start, &params->start, symbols));
    CHECK_ERR(eval_expression_to_int(&end, &params->end, symbols));
    CHECK_ERR(eval_expression_to_int(&stroke, &params->stroke, symbols));
    if (params->filled) {
        CHECK_ERR(eval_expression_to_int(&fill, &params->fill, symbols));
    }
    arc(cx, cy, radius, start, end, COLOR_FROM_PALETTE(stroke), COLOR_FROM_PALETTE(fill), params->filled);
    return SUCCESS();
}

void gfx_flush() {
    prg32_indexed_sprite_t sprite = {
            .pixels = (const uint8_t*)fb,
            .palette = palette16_rgb565,
            .width = PRG32_GAME_W,
            .height = PRG32_GAME_H,
            .frame_count = 1,
            .palette_count = PALETTE_COUNT,
            .bits_per_pixel = 8 * sizeof(FB_TYPE),
            .transparent_index = -1,
    };
    prg32_sprite_draw_indexed(0, 0, &sprite, 0);
}

static void handle_circle(int32_t cx, int32_t cy, int32_t radius, uint16_t stroke, bool filled, uint16_t fill) {
    if (filled) {
        int x = 0;
        int y = radius;
        int err = 1 - radius;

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

    if (filled && fill == stroke) {
        return;
    }

    int x = 0;
    int y = radius;
    int err = 1 - radius;
    while (x <= y) {
        // 8-way symmetry
        PSET(cx + x, cy + y, stroke);
        PSET(cx - x, cy + y, stroke);
        PSET(cx + x, cy - y, stroke);
        PSET(cx - x, cy - y, stroke);
        PSET(cx + y, cy + x, stroke);
        PSET(cx - y, cy + x, stroke);
        PSET(cx + y, cy - x, stroke);
        PSET(cx - y, cy - x, stroke);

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
        PSET(x0, y0, color);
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

void handle_tri(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3, uint16_t stroke, bool filled,
                uint16_t fill) {
    if (filled) {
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
                hline(ax, bx, y, fill);
            }
        }
        // if (stroke == fill) {
        //     return;
        // }
    }

    line(x1, y1, x2, y2, stroke);
    line(x2, y2, x3, y3, stroke);
    line(x3, y3, x1, y1, stroke);
}

static void handle_ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t stroke, bool filled,
                           uint16_t fill) {
    if (rx <= 0 || ry <= 0) return;

    uint16_t fc = fill;
    uint16_t sc = stroke;

    int64_t rx2 = (int64_t)rx * rx;
    int64_t ry2 = (int64_t)ry * ry;
    int64_t two_rx2 = 2 * rx2;
    int64_t two_ry2 = 2 * ry2;
    int32_t x = 0, y = ry;
    int64_t px = 0, py = two_rx2 * y;

    /* Region 1 */
    int64_t p = ry2 - (rx2 * ry) + (rx2 / 4);
    while (px < py) {
        if (filled) {
            hline(cx - x, cx + x, cy + y, fc);
            hline(cx - x, cx + x, cy - y, fc);
        }
        PSET(cx + x, cy + y, sc);
        PSET(cx - x, cy + y, sc);
        PSET(cx + x, cy - y, sc);
        PSET(cx - x, cy - y, sc);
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
        if (filled) {
            hline(cx - x, cx + x, cy + y, fc);
            hline(cx - x, cx + x, cy - y, fc);
        }
        PSET(cx + x, cy + y, sc);
        PSET(cx - x, cy + y, sc);
        PSET(cx + x, cy - y, sc);
        PSET(cx - x, cy - y, sc);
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

static void handle_rect(int32_t x, int32_t y, int32_t width, int32_t height, uint16_t stroke, bool filled,
                        uint16_t fill) {
    if (filled) {
        for (int i = 0; i < height; i++) {
            hline(x, x + width, y + i, fill);
        }
        if (stroke == fill) {
            return;
        }
    }

    hline(x, x + width, y, stroke);
    hline(x, x + width, y + height, stroke);

    vline(x, y, y + height, stroke);
    vline(x + width, y, y + height, stroke);
}

static void hline(int from, int to, int y, uint32_t color) {
    if (to < from) {
        int tmp = to;
        to = from;
        from = tmp;
    }
    for (int x = from; x <= to; x++) {
        PSET(x, y, color);
    }
}

static void vline(int x, int from, int to, uint32_t color) {
    if (to < from) {
        int tmp = to;
        to = from;
        from = tmp;
    }
    for (int y = from; y <= to; y++) {
        PSET(x, y, color);
    }
}

static const uint8_t font8x8_ascii[95][8] = {
        [' ' - 32] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        ['!' - 32] = {0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18, 0x00},
        ['"' - 32] = {0x24, 0x24, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00},
        ['#' - 32] = {0x24, 0x7e, 0x24, 0x24, 0x7e, 0x24, 0x00, 0x00},
        ['$' - 32] = {0x18, 0x3e, 0x58, 0x3c, 0x1a, 0x7c, 0x18, 0x00},
        ['%' - 32] = {0x62, 0x64, 0x08, 0x10, 0x26, 0x46, 0x00, 0x00},
        ['&' - 32] = {0x30, 0x48, 0x30, 0x4a, 0x44, 0x3a, 0x00, 0x00},
        ['\'' - 32] = {0x18, 0x18, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00},
        ['(' - 32] = {0x0c, 0x10, 0x20, 0x20, 0x20, 0x10, 0x0c, 0x00},
        [')' - 32] = {0x30, 0x08, 0x04, 0x04, 0x04, 0x08, 0x30, 0x00},
        ['*' - 32] = {0x00, 0x24, 0x18, 0x7e, 0x18, 0x24, 0x00, 0x00},
        ['+' - 32] = {0x00, 0x18, 0x18, 0x7e, 0x18, 0x18, 0x00, 0x00},
        [',' - 32] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x10},
        ['-' - 32] = {0x00, 0x00, 0x00, 0x7e, 0x00, 0x00, 0x00, 0x00},
        ['.' - 32] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00},
        ['/' - 32] = {0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x00, 0x00},
        ['0' - 32] = {0x3c, 0x42, 0x46, 0x4a, 0x52, 0x62, 0x3c, 0x00},
        ['1' - 32] = {0x18, 0x28, 0x08, 0x08, 0x08, 0x08, 0x3e, 0x00},
        ['2' - 32] = {0x3c, 0x42, 0x02, 0x0c, 0x30, 0x40, 0x7e, 0x00},
        ['3' - 32] = {0x3c, 0x42, 0x02, 0x1c, 0x02, 0x42, 0x3c, 0x00},
        ['4' - 32] = {0x0c, 0x14, 0x24, 0x44, 0x7e, 0x04, 0x04, 0x00},
        ['5' - 32] = {0x7e, 0x40, 0x7c, 0x02, 0x02, 0x42, 0x3c, 0x00},
        ['6' - 32] = {0x1c, 0x20, 0x40, 0x7c, 0x42, 0x42, 0x3c, 0x00},
        ['7' - 32] = {0x7e, 0x02, 0x04, 0x08, 0x10, 0x10, 0x10, 0x00},
        ['8' - 32] = {0x3c, 0x42, 0x42, 0x3c, 0x42, 0x42, 0x3c, 0x00},
        ['9' - 32] = {0x3c, 0x42, 0x42, 0x3e, 0x02, 0x04, 0x38, 0x00},
        [':' - 32] = {0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x00},
        [';' - 32] = {0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x10},
        ['<' - 32] = {0x0c, 0x10, 0x20, 0x40, 0x20, 0x10, 0x0c, 0x00},
        ['=' - 32] = {0x00, 0x00, 0x7e, 0x00, 0x7e, 0x00, 0x00, 0x00},
        ['>' - 32] = {0x30, 0x08, 0x04, 0x02, 0x04, 0x08, 0x30, 0x00},
        ['?' - 32] = {0x3c, 0x42, 0x02, 0x0c, 0x10, 0x00, 0x10, 0x00},
        ['@' - 32] = {0x3c, 0x42, 0x5a, 0x56, 0x5e, 0x40, 0x3c, 0x00},
        ['A' - 32] = {0x18, 0x24, 0x42, 0x42, 0x7e, 0x42, 0x42, 0x00},
        ['B' - 32] = {0x7c, 0x42, 0x42, 0x7c, 0x42, 0x42, 0x7c, 0x00},
        ['C' - 32] = {0x3c, 0x42, 0x40, 0x40, 0x40, 0x42, 0x3c, 0x00},
        ['D' - 32] = {0x78, 0x44, 0x42, 0x42, 0x42, 0x44, 0x78, 0x00},
        ['E' - 32] = {0x7e, 0x40, 0x40, 0x78, 0x40, 0x40, 0x7e, 0x00},
        ['F' - 32] = {0x7e, 0x40, 0x40, 0x78, 0x40, 0x40, 0x40, 0x00},
        ['G' - 32] = {0x3c, 0x42, 0x40, 0x4e, 0x42, 0x42, 0x3c, 0x00},
        ['H' - 32] = {0x42, 0x42, 0x42, 0x7e, 0x42, 0x42, 0x42, 0x00},
        ['I' - 32] = {0x3e, 0x08, 0x08, 0x08, 0x08, 0x08, 0x3e, 0x00},
        ['J' - 32] = {0x1e, 0x04, 0x04, 0x04, 0x44, 0x44, 0x38, 0x00},
        ['K' - 32] = {0x42, 0x44, 0x48, 0x70, 0x48, 0x44, 0x42, 0x00},
        ['L' - 32] = {0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x7e, 0x00},
        ['M' - 32] = {0x42, 0x66, 0x5a, 0x5a, 0x42, 0x42, 0x42, 0x00},
        ['N' - 32] = {0x42, 0x62, 0x52, 0x4a, 0x46, 0x42, 0x42, 0x00},
        ['O' - 32] = {0x3c, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3c, 0x00},
        ['P' - 32] = {0x7c, 0x42, 0x42, 0x7c, 0x40, 0x40, 0x40, 0x00},
        ['Q' - 32] = {0x3c, 0x42, 0x42, 0x42, 0x4a, 0x44, 0x3a, 0x00},
        ['R' - 32] = {0x7c, 0x42, 0x42, 0x7c, 0x48, 0x44, 0x42, 0x00},
        ['S' - 32] = {0x3c, 0x42, 0x40, 0x3c, 0x02, 0x42, 0x3c, 0x00},
        ['T' - 32] = {0x7e, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x00},
        ['U' - 32] = {0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3c, 0x00},
        ['V' - 32] = {0x42, 0x42, 0x42, 0x42, 0x24, 0x24, 0x18, 0x00},
        ['W' - 32] = {0x42, 0x42, 0x42, 0x5a, 0x5a, 0x66, 0x42, 0x00},
        ['X' - 32] = {0x42, 0x24, 0x18, 0x18, 0x18, 0x24, 0x42, 0x00},
        ['Y' - 32] = {0x42, 0x24, 0x18, 0x08, 0x08, 0x08, 0x08, 0x00},
        ['Z' - 32] = {0x7e, 0x02, 0x04, 0x18, 0x20, 0x40, 0x7e, 0x00},
        ['[' - 32] = {0x3c, 0x20, 0x20, 0x20, 0x20, 0x20, 0x3c, 0x00},
        ['\\' - 32] = {0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x00, 0x00},
        [']' - 32] = {0x3c, 0x04, 0x04, 0x04, 0x04, 0x04, 0x3c, 0x00},
        ['^' - 32] = {0x18, 0x24, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00},
        ['_' - 32] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7e, 0x00},
        ['`' - 32] = {0x20, 0x10, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00},
        ['a' - 32] = {0x00, 0x00, 0x3c, 0x02, 0x3e, 0x42, 0x3e, 0x00},
        ['b' - 32] = {0x40, 0x40, 0x5c, 0x62, 0x42, 0x62, 0x5c, 0x00},
        ['c' - 32] = {0x00, 0x00, 0x3c, 0x42, 0x40, 0x42, 0x3c, 0x00},
        ['d' - 32] = {0x02, 0x02, 0x3a, 0x46, 0x42, 0x46, 0x3a, 0x00},
        ['e' - 32] = {0x00, 0x00, 0x3c, 0x42, 0x7e, 0x40, 0x3c, 0x00},
        ['f' - 32] = {0x0c, 0x12, 0x10, 0x3c, 0x10, 0x10, 0x10, 0x00},
        ['g' - 32] = {0x00, 0x00, 0x3a, 0x46, 0x46, 0x3a, 0x02, 0x3c},
        ['h' - 32] = {0x40, 0x40, 0x5c, 0x62, 0x42, 0x42, 0x42, 0x00},
        ['i' - 32] = {0x08, 0x00, 0x18, 0x08, 0x08, 0x08, 0x1c, 0x00},
        ['j' - 32] = {0x04, 0x00, 0x0c, 0x04, 0x04, 0x44, 0x44, 0x38},
        ['k' - 32] = {0x40, 0x40, 0x44, 0x48, 0x70, 0x48, 0x44, 0x00},
        ['l' - 32] = {0x18, 0x08, 0x08, 0x08, 0x08, 0x08, 0x1c, 0x00},
        ['m' - 32] = {0x00, 0x00, 0x76, 0x49, 0x49, 0x49, 0x49, 0x00},
        ['n' - 32] = {0x00, 0x00, 0x5c, 0x62, 0x42, 0x42, 0x42, 0x00},
        ['o' - 32] = {0x00, 0x00, 0x3c, 0x42, 0x42, 0x42, 0x3c, 0x00},
        ['p' - 32] = {0x00, 0x00, 0x5c, 0x62, 0x62, 0x5c, 0x40, 0x40},
        ['q' - 32] = {0x00, 0x00, 0x3a, 0x46, 0x46, 0x3a, 0x02, 0x02},
        ['r' - 32] = {0x00, 0x00, 0x5c, 0x62, 0x40, 0x40, 0x40, 0x00},
        ['s' - 32] = {0x00, 0x00, 0x3e, 0x40, 0x3c, 0x02, 0x7c, 0x00},
        ['t' - 32] = {0x10, 0x10, 0x7c, 0x10, 0x10, 0x12, 0x0c, 0x00},
        ['u' - 32] = {0x00, 0x00, 0x42, 0x42, 0x42, 0x46, 0x3a, 0x00},
        ['v' - 32] = {0x00, 0x00, 0x42, 0x42, 0x24, 0x24, 0x18, 0x00},
        ['w' - 32] = {0x00, 0x00, 0x41, 0x49, 0x49, 0x49, 0x36, 0x00},
        ['x' - 32] = {0x00, 0x00, 0x42, 0x24, 0x18, 0x24, 0x42, 0x00},
        ['y' - 32] = {0x00, 0x00, 0x42, 0x42, 0x46, 0x3a, 0x02, 0x3c},
        ['z' - 32] = {0x00, 0x00, 0x7e, 0x04, 0x18, 0x20, 0x7e, 0x00},
        ['{' - 32] = {0x0e, 0x10, 0x10, 0x60, 0x10, 0x10, 0x0e, 0x00},
        ['|' - 32] = {0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},
        ['}' - 32] = {0x70, 0x08, 0x08, 0x06, 0x08, 0x08, 0x70, 0x00},
        ['~' - 32] = {0x00, 0x00, 0x32, 0x4c, 0x00, 0x00, 0x00, 0x00},
};

void gfx_text8(int x, int y, const char* s, uint16_t fg, uint16_t bg) {
    int32_t foreground = fg;
    int32_t background = bg;
    gfx_direct_text8(fb, PRG32_GAME_W, PRG32_GAME_H, x, y, s, COLOR_FROM_PALETTE(foreground),
                     COLOR_FROM_PALETTE(background));
}

void gfx_text8_immediate(int x, int y, const char* s, uint16_t fg, uint16_t bg) {
    gfx_text8(x, y, s, fg, bg);
    FB_TYPE sprite_sb[8 * 8];
    int32_t foreground = fg;
    int32_t background = bg;
    gfx_direct_text8(sprite_sb, 8, 8, 0, 0, s, COLOR_FROM_PALETTE(foreground), COLOR_FROM_PALETTE(background));
    prg32_indexed_sprite_t sprite = {
            .pixels = (const uint8_t*)sprite_sb,
            .palette = palette16_rgb565,
            .width = 8,
            .height = 8,
            .frame_count = 1,
            .palette_count = PALETTE_COUNT,
            .bits_per_pixel = 8 * sizeof(FB_TYPE),
            .transparent_index = -1,
    };
    prg32_sprite_draw_indexed(x, y, &sprite, 0);
}

void gfx_direct_text8(FB_TYPE* dest, uint32_t dest_width, uint32_t dest_height, int x, int y, const char* s,
                      uint16_t fg, uint16_t bg) {
#undef PSET
#define PSET(x, y, c)                                                                    \
    (((x) >= 0 && (uint32_t)(x) < dest_width && (y) >= 0 && (uint32_t)(y) < dest_height) \
             ? dest[(y) * dest_width + (x)] = (c)                                        \
             : (void)c)
    if (!s) return;

    int cx = x;
    int cy = y;
    bool transparent_bg = (fg == bg);

    for (const char* p = s; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;

        if (c == '\n') {
            cx = x;
            cy += 8;
            continue;
        }
        if (c == '\r') {
            cx = x;
            continue;
        }

        // Fall back to '?' for non-printable / out-of-range characters
        if (c < 32 || c > 126) {
            c = '?';
        }

        const uint8_t* glyph = font8x8_ascii[c - 32];
        for (int row = 0; row < 8; row++) {
            uint8_t bits = glyph[row];
            for (int col = 0; col < 8; col++) {
                if (bits & (0x80 >> col)) {
                    PSET(cx + col, cy + row, fg);
                } else if (!transparent_bg) {
                    PSET(cx + col, cy + row, bg);
                }
            }
        }

        cx += 8;
    }
}

static void arc(int32_t cx, int32_t cy, int32_t r, int32_t a1, int32_t a2, uint16_t stroke, uint16_t fill,
                bool filled) {
    if (r <= 0) return;

    if (a2 < a1) {
        int32_t t = a1;
        a1 = a2;
        a2 = t;
    }

    /* Clamp sweep to a full circle */
    if (a2 - a1 > 360) {
        a2 = a1 + 360;
    }

    int32_t step = 1;  // (r > 40) ? 1 : (r > 15 ? 2 : 4);
#define DEG2RAD (3.14159265f / 180.0f)

    int32_t sx = cx + (int32_t)(r * p4_cosf(a1 * DEG2RAD));
    int32_t sy = cy - (int32_t)(r * p4_sinf(a1 * DEG2RAD));
    int32_t px = sx;
    int32_t py = sy;

    for (int32_t a = a1 + step; a <= a2; a += step) {
        int32_t nx = cx + (int32_t)(r * p4_cosf(a * DEG2RAD));
        int32_t ny = cy - (int32_t)(r * p4_sinf(a * DEG2RAD));

        if (filled) {
            handle_tri(cx, cy, px, py, nx, ny, fill, true, fill);
        }
        line(px, py, nx, ny, stroke);
        px = nx;
        py = ny;
    }

    int32_t ex = cx + (int32_t)(r * p4_cosf(a2 * DEG2RAD));
    int32_t ey = cy - (int32_t)(r * p4_sinf(a2 * DEG2RAD));

    if (filled) {
        handle_tri(cx, cy, px, py, ex, ey, fill, true, fill);
    }
    line(px, py, ex, ey, stroke);

    /* Close the pie wedge edges when filled and sweep < 360 degrees */
    if (filled && (a2 - a1) < 360) {
        line(cx, cy, sx, sy, stroke);
        line(cx, cy, ex, ey, stroke);
    }
}

void gfx_clear(uint16_t color) {
    int32_t c = color;
    color = COLOR_FROM_PALETTE(c);
    for (int i = 0; i < PRG32_GAME_W * PRG32_GAME_H; i++) {
        fb[i] = color;
    }
}
