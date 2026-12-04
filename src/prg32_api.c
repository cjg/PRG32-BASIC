//
// Created by Giuseppe Coviello on 12/2/26.
//

#include <prg32.h>

#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "logging.h"

static struct termios orig_termios;
static bool termios_saved = false;

static void restore_termios(void) {
    if (termios_saved) {
        tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
    }
}

static void init_keyboard(void) {
    static bool initialized = false;
    if (initialized) {
        return;
    }
    initialized = true;

    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &orig_termios) == 0) {
        termios_saved = true;
        atexit(restore_termios);

        struct termios raw = orig_termios;
        raw.c_lflag &= (tcflag_t) ~(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    }
}

uint32_t prg32_ticks_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int32_t) ((uint64_t) ts.tv_sec * 1000ULL + (uint64_t) ts.tv_nsec / 1000000ULL);
}

uint16_t prg32_ps2kbd_read_key() {
    init_keyboard();

    struct pollfd pfd = {
        .fd = STDIN_FILENO,
        .events = POLLIN,
        .revents = 0
    };
    if (poll(&pfd, 1, 0) <= 0 || !(pfd.revents & POLLIN)) {
        return 0;
    }

    unsigned char c = 0;
    if (read(STDIN_FILENO, &c, 1) <= 0) {
        DEBUG("error");
        return 0;
    }
    DEBUG("Key: %c", c);
    return (uint16_t) c;
}

#define max_fds 8

static FILE *open_files[max_fds] = {NULL};

int8_t prg32_fs_open(const char *filename, const char *mode) {
    int8_t fd = -1;
    for (int8_t i = 0; i < max_fds; i++) {
        if (open_files[i] == NULL) {
            fd = i;
        }
    }
    if (fd == max_fds) {
        return PRG32_FS_ERR_TOO_MANY_OPENFILES;
    }
    open_files[fd] = fopen(filename, mode);
    if (open_files[fd] == NULL) {
        return PRG32_FS_ERR_FILE_NOT_FOUND;
    }
    return fd;
}

int32_t prg32_fs_read(int8_t fd, void *buf, uint16_t count) {
    if (open_files[fd] == NULL) {
        return PRG32_FS_ERR_INVALID_FILE;
    }
    return fread(buf, count, 1, open_files[fd]);
}

int32_t prg32_fs_write(int8_t fd, const void *buf, uint16_t count) {
    if (open_files[fd] == NULL) {
        return PRG32_FS_ERR_INVALID_FILE;
    }
    return fwrite(buf, count, 1, open_files[fd]);
}

prg32_fs_error_t prg32_fs_close(int8_t fd) {
    if (open_files[fd] == NULL) {
        return PRG32_FS_ERR_INVALID_FILE;
    }
    fclose(open_files[fd]);
    open_files[fd] = NULL;
    return PRG32_FS_OK;
}

prg32_fs_error_t prg32_fs_eof(int8_t fd) {
    if (open_files[fd] == NULL) {
        return PRG32_FS_ERR_INVALID_FILE;
    }
    return feof(open_files[fd]);
}

void prg32_band_log(const char *message) {
    fprintf(stderr, "\n[%s]\n", message);
}

void prg32_console_clear() {
    for (int8_t i = 0; i < 100; i++) {
        printf("\n");
    }
}