//
// Created by Giuseppe Coviello on 11/18/26.
//

#include "basic_rt.h"

#include <prg32.h>

#include "arena.h"
#include "shell.h"

static shell_t shell;

static void exit_funct(int r) {}

void basic_init() {
    int fd = prg32_sd_open("hello.bas", PRG32_SD_WRITE);
    if (fd < 0) {
        prg32_debug("Error opening file: %d", fd);
    } else {
        prg32_sd_write(fd, "PRINT \"HELLO WORLD\"\n", 21);
        prg32_sd_close(fd);
    }
    arena_init();
    shell_init(&shell, exit_funct);
}

static void lousy_uint32_to_s(char* s, uint32_t val) {
    if (val == 0) {
        s[0] = '0';
        s[1] = 0;
        return;
    }

    char buffer[10] = {0};
    uint16_t len = 0;

    while (val > 0) {
        buffer[len++] = '0' + (val % 10);
        val /= 10;
    }

    while (len > 0) {
        *s = buffer[len - 1];
        s++;
        *s = 0;
        len--;
    }
}

void basic_update() {
    uint32_t available = 0;
    arena_info(&available);
    char log[41] = "MEM FREE ";
    lousy_uint32_to_s(log + 9, available);
    prg32_band_log(log);
    shell_update(&shell);
}

void basic_draw() { shell_draw(&shell); }
