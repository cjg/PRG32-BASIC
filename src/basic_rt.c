//
// Created by Giuseppe Coviello on 11/18/26.
//

#include "basic_rt.h"

#include <prg32.h>
#include <stdint.h>

#include "arena.h"
#include "console.h"
#include "constants.h"
#include "gfx.h"
#include "shell.h"
#include "strconv.h"

static shell_t shell;

#define KEY_BUF_SIZE 16
static uint16_t key_buf[KEY_BUF_SIZE];
static uint8_t key_head = 0;
static uint8_t key_tail = 0;

static bool is_ctrl_c(uint16_t k) {
    return (k & PRG32_KEY_MOD_CTRL) && ((k & PRG32_KEY_CHAR_MASK) == 'c' || (k & PRG32_KEY_CHAR_MASK) == 'C');
}

void basic_clear_keys(void) {
    key_head = 0;
    key_tail = 0;
}

uint16_t basic_read_key(void) {
    if (key_head != key_tail) {
        uint16_t k = key_buf[key_tail];
        key_tail = (key_tail + 1) % KEY_BUF_SIZE;
        return k;
    }
    return prg32_read_key();
}

bool basic_check_break(void) {
    uint16_t k;
    while ((k = prg32_read_key()) != 0) {
        if (k != 0) {
            prg32_debug("k: %x", k);
        }
        if (is_ctrl_c(k)) {
            prg32_debug("CTRL+C");
            return true;
        }
        uint8_t next = (key_head + 1) % KEY_BUF_SIZE;
        if (next != key_tail) {
            key_buf[key_head] = k;
            key_head = next;
        }
    }
    return false;
}

static void exit_funct(int r) { (void)r; }

void basic_init() {
    mem_init();
    gfx_init();
    arena_init();
    shell_init(&shell, exit_funct);
    prg32_band_set_colors(0, COL_BAND_FG, COL_SHELL_BAND_BG);
    prg32_band_set_colors(1, COL_BAND_FG, COL_SHELL_BAND_BG);
    prg32_band_set_mode(0, PRG32_BAND_MODE_CUSTOM);
    prg32_band_set_mode(1, PRG32_BAND_MODE_CUSTOM);
    prg32_band_set_text(0, "PRG32-BASIC | READY");
    prg32_band_set_text(1, "SHELL | DIR  RUN <F>  EDIT <F>");
}

#if 0
static uint32_t draw_completed_at = 0;
static uint32_t update_completed_at = 0;
#endif

void basic_update() {
    static uint32_t latest_report = 0;
#if 0
    uint32_t start = prg32_ticks_ms();
#endif
    uint32_t available = 0;
    arena_info(&available);
    char log[41] = "MEM FREE ";
    uint32_to_string(log + 9, 12, available);
    prg32_band_log(log);
    uint32_t now = prg32_ticks_ms();
    if (now - latest_report >= 3000) {
        if (!mem_check_guard()) {
            prg32_debug("MEM CHECK GUARD FAILED!!!");
        }
        prg32_debug(log);
        latest_report = now;
    }
    shell_update(&shell);
#if 0
    update_completed_at = prg32_ticks_ms();
    prg32_debug("update() completed in %u, delay from draw: %u", update_completed_at - start,
                start - draw_completed_at);
#endif
}

void basic_draw() {
#if 0
    uint32_t start = prg32_ticks_ms();
#endif
    shell_draw(&shell);
#if 0
    draw_completed_at = prg32_ticks_ms();
    prg32_debug("draw() completed in %u, delay from update: %u", draw_completed_at - start,
                start - update_completed_at);
#endif
}
