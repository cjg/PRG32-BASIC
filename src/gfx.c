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

#ifdef PRG32_HOST_SIM
#define COLOR_FROM_PALETTE(c) (((c) >= 0 && (c) < 16) ? palette16_rgb565[(c)] : (c))
#else
#define COLOR_FROM_PALETTE(c) (c)
static inline const uint16_t* get_tagged_fb_ptr(prg32_indexed_sprite_t* fb_sprite) {
    return (const uint16_t*)((uintptr_t)fb_sprite | (uintptr_t)1u);
}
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

void gfx_init() { fb = (FB_TYPE*)mem_get_fb(); }

error_t gfx_clear_command_new(cls_stmt_t* params, symbol_entry_t* symbols) {
    int32_t color = COL_BG;
    if (params->color != NULL) {
        CHECK_ERR(eval_expression_to_int(&color, params->color, symbols));
        color = COLOR_FROM_PALETTE(color);
    }
    for (int i = 0; i < PRG32_GAME_W * PRG32_GAME_H; i++) {
        fb[i] = color;
    }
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
#ifdef PRG32_HOST_SIM
    prg32_sprite_draw_frame(0, 0, PRG32_GAME_W, PRG32_GAME_H, fb, 0, 666);
#else
    prg32_indexed_sprite_t __attribute__((aligned(4))) fb_sprite = {
            .pixels = (const uint8_t*)fb,
            .palette = palette16_rgb565,
            .width = 320,
            .height = 200,
            .frame_count = 1,
            .palette_count = 16,
            .bits_per_pixel = 8,
            .transparent_index = -1 /* No transparent color (all 16 colors opaque) */
    };
    prg32_sprite_draw_frame(0, 0, PRG32_GAME_W, PRG32_GAME_H, get_tagged_fb_ptr(&fb_sprite), 0, 666);
#endif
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
        {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},  // 32 ' '
        {0x18, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x18, 0x00},  // 33 '!'
        {0x6C, 0x6C, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00},  // 34 '"'
        {0x6C, 0x6C, 0xFE, 0x6C, 0xFE, 0x6C, 0x6C, 0x00},  // 35 '#'
        {0x18, 0x3E, 0x60, 0x3C, 0x06, 0x7C, 0x18, 0x00},  // 36 '$'
        {0x00, 0xC6, 0xCC, 0x18, 0x30, 0x66, 0xC6, 0x00},  // 37 '%'
        {0x38, 0x6C, 0x38, 0x76, 0xDC, 0xCC, 0x76, 0x00},  // 38 '&'
        {0x18, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00},  // 39 '''
        {0x0C, 0x18, 0x30, 0x30, 0x30, 0x18, 0x0C, 0x00},  // 40 '('
        {0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00},  // 41 ')'
        {0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00},  // 42 '*'
        {0x00, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00},  // 43 '+'
        {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x30},  // 44 ','
        {0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00},  // 45 '-'
        {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00},  // 46 '.'
        {0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x80, 0x00},  // 47 '/'
        {0x3C, 0x66, 0x6E, 0x76, 0x66, 0x66, 0x3C, 0x00},  // 48 '0'
        {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00},  // 49 '1'
        {0x3C, 0x66, 0x06, 0x1C, 0x30, 0x66, 0x7E, 0x00},  // 50 '2'
        {0x3C, 0x66, 0x06, 0x1C, 0x06, 0x66, 0x3C, 0x00},  // 51 '3'
        {0x0E, 0x1E, 0x36, 0x66, 0x7F, 0x06, 0x0F, 0x00},  // 52 '4'
        {0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00},  // 53 '5'
        {0x1C, 0x30, 0x60, 0x7C, 0x66, 0x66, 0x3C, 0x00},  // 54 '6'
        {0x7E, 0x66, 0x06, 0x0C, 0x18, 0x18, 0x18, 0x00},  // 55 '7'
        {0x3C, 0x66, 0x66, 0x3C, 0x66, 0x66, 0x3C, 0x00},  // 56 '8'
        {0x3C, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38, 0x00},  // 57 '9'
        {0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x00},  // 58 ':'
        {0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x30},  // 59 ';'
        {0x0C, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0C, 0x00},  // 60 '<'
        {0x00, 0x00, 0x7E, 0x00, 0x00, 0x7E, 0x00, 0x00},  // 61 '='
        {0x30, 0x18, 0x0C, 0x06, 0x0C, 0x18, 0x30, 0x00},  // 62 '>'
        {0x3C, 0x66, 0x06, 0x0C, 0x18, 0x00, 0x18, 0x00},  // 63 '?'
        {0x3C, 0x66, 0x6E, 0x6A, 0x6E, 0x60, 0x3C, 0x00},  // 64 '@'
        {0x18, 0x3C, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x00},  // 65 'A'
        {0x7C, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x7C, 0x00},  // 66 'B'
        {0x3C, 0x66, 0x60, 0x60, 0x60, 0x66, 0x3C, 0x00},  // 67 'C'
        {0x78, 0x6C, 0x66, 0x66, 0x66, 0x6C, 0x78, 0x00},  // 68 'D'
        {0x7E, 0x62, 0x68, 0x78, 0x68, 0x62, 0x7E, 0x00},  // 69 'E'
        {0x7E, 0x62, 0x68, 0x78, 0x68, 0x60, 0xF0, 0x00},  // 70 'F'
        {0x3C, 0x66, 0x60, 0x60, 0x6E, 0x66, 0x3E, 0x00},  // 71 'G'
        {0x66, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00},  // 72 'H'
        {0x3C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00},  // 73 'I'
        {0x1E, 0x0C, 0x0C, 0x0C, 0xCC, 0xCC, 0x78, 0x00},  // 74 'J'
        {0xE6, 0x66, 0x6C, 0x78, 0x6C, 0x66, 0xE6, 0x00},  // 75 'K'
        {0xF0, 0x60, 0x60, 0x60, 0x62, 0x66, 0x7E, 0x00},  // 76 'L'
        {0xC6, 0xEE, 0xFE, 0xFE, 0xD6, 0xC6, 0xC6, 0x00},  // 77 'M'
        {0xC6, 0xE6, 0xF6, 0xDE, 0xCE, 0xC6, 0xC6, 0x00},  // 78 'N'
        {0x38, 0x6C, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x00},  // 79 'O'
        {0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60, 0xF0, 0x00},  // 80 'P'
        {0x3C, 0x66, 0x66, 0x66, 0x6E, 0x3C, 0x06, 0x00},  // 81 'Q'
        {0x7C, 0x66, 0x66, 0x7C, 0x6C, 0x66, 0xE6, 0x00},  // 82 'R'
        {0x3C, 0x66, 0x60, 0x3C, 0x06, 0x66, 0x3C, 0x00},  // 83 'S'
        {0x7E, 0x5A, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00},  // 84 'T'
        {0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00},  // 85 'U'
        {0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00},  // 86 'V'
        {0xC6, 0xC6, 0xC6, 0xD6, 0xFE, 0xEE, 0xC6, 0x00},  // 87 'W'
        {0xC6, 0x6C, 0x38, 0x38, 0x6C, 0xC6, 0xC6, 0x00},  // 88 'X'
        {0x66, 0x66, 0x66, 0x3C, 0x18, 0x18, 0x3C, 0x00},  // 89 'Y'
        {0xFE, 0xC6, 0x8C, 0x18, 0x32, 0x66, 0xFE, 0x00},  // 90 'Z'
        {0x3C, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3C, 0x00},  // 91 '['
        {0xC0, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x02, 0x00},  // 92 '\'
        {0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3C, 0x00},  // 93 ']'
        {0x10, 0x38, 0x6C, 0xC6, 0x00, 0x00, 0x00, 0x00},  // 94 '^'
        {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF},  // 95 '_'
        {0x30, 0x18, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00},  // 96 '`'
        {0x00, 0x00, 0x3C, 0x06, 0x3E, 0x66, 0x3E, 0x00},  // 97 'a'
        {0xE0, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x7C, 0x00},  // 98 'b'
        {0x00, 0x00, 0x3C, 0x66, 0x60, 0x66, 0x3C, 0x00},  // 99 'c'
        {0x0E, 0x06, 0x3E, 0x66, 0x66, 0x66, 0x3E, 0x00},  // 100 'd'
        {0x00, 0x00, 0x3C, 0x66, 0x7E, 0x60, 0x3C, 0x00},  // 101 'e'
        {0x1C, 0x36, 0x30, 0x78, 0x30, 0x30, 0x78, 0x00},  // 102 'f'
        {0x00, 0x00, 0x3E, 0x66, 0x66, 0x3E, 0x06, 0x3C},  // 103 'g'
        {0xE0, 0x60, 0x6C, 0x76, 0x66, 0x66, 0xE6, 0x00},  // 104 'h'
        {0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x3C, 0x00},  // 105 'i'
        {0x06, 0x00, 0x0E, 0x06, 0x06, 0x66, 0x66, 0x3C},  // 106 'j'
        {0xE0, 0x60, 0x66, 0x6C, 0x78, 0x6C, 0xE6, 0x00},  // 107 'k'
        {0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00},  // 108 'l'
        {0x00, 0x00, 0xCC, 0xFE, 0xFE, 0xD6, 0xC6, 0x00},  // 109 'm'
        {0x00, 0x00, 0xDC, 0x66, 0x66, 0x66, 0x66, 0x00},  // 110 'n'
        {0x00, 0x00, 0x3C, 0x66, 0x66, 0x66, 0x3C, 0x00},  // 111 'o'
        {0x00, 0x00, 0xDC, 0x66, 0x66, 0x7C, 0x60, 0xF0},  // 112 'p'
        {0x00, 0x00, 0x3E, 0x66, 0x66, 0x3E, 0x06, 0x0F},  // 113 'q'
        {0x00, 0x00, 0xDC, 0x76, 0x66, 0x60, 0xF0, 0x00},  // 114 'r'
        {0x00, 0x00, 0x3E, 0x60, 0x3C, 0x06, 0x7C, 0x00},  // 115 's'
        {0x10, 0x30, 0x7C, 0x30, 0x30, 0x34, 0x18, 0x00},  // 116 't'
        {0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x3E, 0x00},  // 117 'u'
        {0x00, 0x00, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00},  // 118 'v'
        {0x00, 0x00, 0xC6, 0xD6, 0xFE, 0xFE, 0x6C, 0x00},  // 119 'w'
        {0x00, 0x00, 0xC6, 0x6C, 0x38, 0x6C, 0xC6, 0x00},  // 120 'x'
        {0x00, 0x00, 0x66, 0x66, 0x66, 0x3E, 0x06, 0x3C},  // 121 'y'
        {0x00, 0x00, 0x7E, 0x4C, 0x18, 0x32, 0x7E, 0x00},  // 122 'z'
        {0x0E, 0x18, 0x18, 0x70, 0x18, 0x18, 0x0E, 0x00},  // 123 '{'
        {0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},  // 124 '|'
        {0x70, 0x18, 0x18, 0x0E, 0x18, 0x18, 0x70, 0x00},  // 125 '}'
        {0x76, 0xDC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}   // 126 '~'
};

void gfx_text8(int x, int y, const char* s, uint16_t fg, uint16_t bg) {
    int32_t foreground = fg;
    int32_t background = bg;
    gfx_direct_text8(fb, PRG32_GAME_W, PRG32_GAME_H, x, y, s, COLOR_FROM_PALETTE(foreground), COLOR_FROM_PALETTE(background));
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
