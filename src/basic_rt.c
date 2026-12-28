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

static uint32_t draw_completed_at = 0;
static uint32_t update_completed_at = 0;

void basic_update() {
    static uint32_t latest_report = 0;
    uint32_t start = prg32_ticks_ms();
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
    update_completed_at = prg32_ticks_ms();
    prg32_debug("update() completed in %u, delay from draw: %u", update_completed_at - start, start - draw_completed_at);
}

void basic_draw() { 
    uint32_t start = prg32_ticks_ms();
    shell_draw(&shell); 
    draw_completed_at = prg32_ticks_ms();
    prg32_debug("draw() completed in %u, delay from update: %u", draw_completed_at - start, start - update_completed_at);
}
