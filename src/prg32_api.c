//
// Created by Giuseppe Coviello on 12/2/26.
//

#include <poll.h>
#include <prg32.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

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
    return (int32_t)((uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL);
}

uint16_t prg32_read_key() {
    init_keyboard();

    struct pollfd pfd = {.fd = STDIN_FILENO, .events = POLLIN, .revents = 0};
    if (poll(&pfd, 1, 0) <= 0 || !(pfd.revents & POLLIN)) {
        return 0;
    }

    unsigned char c = 0;
    if (read(STDIN_FILENO, &c, 1) <= 0) {
        prg32_debug("error");
        return 0;
    }
    prg32_debug("Key: %c", c);
    return (uint16_t)c;
}

#define max_fds 8

static FILE* open_files[max_fds] = {NULL};

int prg32_sd_open(const char* name, uint32_t mode) {
    int8_t fd = -1;
    for (int8_t i = 0; i < max_fds; i++) {
        if (open_files[i] == NULL) {
            fd = i;
        }
    }
    if (fd == max_fds) {
        return PRG32_SD_ERR_TOO_MANY;
    }
    char fopen_mode[4] = {0};
    char* ptr = fopen_mode;
    if (mode & PRG32_SD_APPEND) {
        *ptr = 'a';
        ptr++;
    }
    if (mode & PRG32_SD_READ) {
        *ptr = 'r';
        ptr++;
    }
    if (mode & PRG32_SD_WRITE) {
        *ptr = 'w';
        ptr++;
    }
    open_files[fd] = fopen(name, fopen_mode);
    if (open_files[fd] == NULL) {
        return PRG32_SD_ERR_NOT_FOUND;
    }
    return fd;
}

int prg32_sd_read(int fd, void* buf, uint32_t count) {
    if (open_files[fd] == NULL) {
        return PRG32_SD_ERR_HANDLE;
    }
    return fread(buf, count, 1, open_files[fd]);
}

int32_t prg32_sd_write(int fd, const void* buf, uint32_t count) {
    if (open_files[fd] == NULL) {
        return PRG32_SD_ERR_HANDLE;
    }
    return fwrite(buf, count, 1, open_files[fd]);
}

int prg32_sd_close(int fd) {
    if (open_files[fd] == NULL) {
        return PRG32_SD_ERR_HANDLE;
    }
    fclose(open_files[fd]);
    open_files[fd] = NULL;
    return 0;
}

int prg32_sd_eof(int fd) {
    if (open_files[fd] == NULL) {
        return PRG32_SD_ERR_HANDLE;
    }
    return feof(open_files[fd]);
}

void prg32_band_log(const char* message) { fprintf(stderr, "\n[%s]\n", message); }

void prg32_console_clear() {
    for (int8_t i = 0; i < 100; i++) {
        printf("\n");
    }
}

void prg32_debug(const char* format, ...) {
    va_list ap;
    va_start(ap, format);
    vfprintf(stderr, format, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}

void prg32_band_set_mode(uint8_t band, prg32_band_mode_t mode) {}

void prg32_band_set_colors(uint8_t band, uint16_t fg, uint16_t bg) {}

void prg32_band_set_text(uint8_t band, const char* text) {}

void prg32_gfx_clear(uint16_t color) {}

void prg32_gfx_text8(int x, int y, const char* s, uint16_t fg, uint16_t bg) {}

void prg32_gfx_rect(int x, int y, int w, int h, uint16_t color) {}

uint32_t prg32_input_read() { return 0; }

int prg32_sd_list(uint32_t index, char* name, uint32_t capacity) { return 0; }

uint32_t prg32_random_number(uint32_t min, uint32_t max) {
    float r = (float)rand();
    r /= RAND_MAX;
    r *= (max - min);
    r += min;
    return (uint32_t)r;
}

void prg32_console_putc(int ch) {
    printf("%c", ch);
    fflush(stdout);
}

void prg32_console_write(const char* s) {
    printf("%s", s);
    fflush(stdout);
}
