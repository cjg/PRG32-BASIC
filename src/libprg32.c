//
// Created by Giuseppe Coviello on 12/2/26.
//

#include <SDL3/SDL.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>
#include <assert.h>
#include <poll.h>
#include <prg32.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "constants.h"
#include "gfx.h"
#include "rpa_queue.h"

rpa_queue_t* key_queue;

static bool g_headless_mode;

#define FB_W 320
#define FB_H 240
static uint16_t fb[FB_W * FB_H];

#define BAND_H 20

#define TOP_BAND_Y 0
#define BOTTOM_BAND_Y 220
#define VIEW_Y 20
#define VIEW_H 200  // 240 - (2 * 20) - 20

static SDL_Texture* tex;
static SDL_Renderer* ren;

// bands
static uint16_t top_band_bg = PRG32_COLOR_BLACK;
static uint16_t top_band_fg = PRG32_COLOR_WHITE;
static char top_band_text[PRG32_TEXT_ROWS + 1] = {0};

static uint16_t bottom_band_bg = PRG32_COLOR_BLACK;
static uint16_t bottom_band_fg = PRG32_COLOR_WHITE;
static char bottom_band_text[PRG32_TEXT_ROWS + 1] = {0};

static void rect(int x, int y, int w, int h, uint16_t color);
// static void text8(int x, int y, const char* s, uint16_t fg, uint16_t bg);

void* handle_events(void* p) {
    (void)p;

    SDL_Event e;
    while (true) {
        while (SDL_PollEvent(&e)) {
            if (e.type == 0x400) {
                continue;
            }
            // printf("SDL EVENT: 0x%x\n", e.type);
            if (e.type == SDL_EVENT_KEY_UP) {
                uint16_t key = 0;
                if (e.key.key >= ' ' && e.key.key <= '~') {
                    key = (uint16_t)e.key.key;
                } else if (e.key.key == SDLK_BACKSPACE) {
                    key = PRG32_KEY_BACKSPACE;
                } else if (e.key.key == SDLK_RETURN) {
                    key = PRG32_KEY_ENTER;
                }

                if (e.key.mod == SDL_KMOD_LCTRL || e.key.mod == SDL_KMOD_RCTRL) {
                    key |= PRG32_KEY_MOD_CTRL;
                }

                if (key != 0) {
                    uint16_t* k = malloc(sizeof(uint16_t));
                    *k = key;
                    rpa_queue_push(key_queue, k);
                }
                printf("Key code: %d modifier: %d\n", e.key.key, e.key.mod);
            }
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                exit(0);
            }
        }
    }
    return NULL;
}

void libprg32_init(bool headless) {
    g_headless_mode = headless;
    if (headless) {
    } else {
        for (int y = 0; y < FB_H; y++) {
            for (int x = 0; x < FB_W; x++) {
                fb[y * FB_W + x] = COL_FG;
            }
        }
        rpa_queue_create(&key_queue, 100);

        if (!SDL_Init(SDL_INIT_VIDEO)) {
            SDL_Log("SDL_Init failed: %s", SDL_GetError());
            exit(1);
        }

        SDL_Window* win = SDL_CreateWindow("PRG32 BASIC", FB_W * 3, FB_H * 3, 0);
        if (!win) {
            SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
            exit(1);
        }
        ren = SDL_CreateRenderer(win, NULL);
        SDL_SetRenderVSync(ren, 1);
        // SDL_SetRenderLogicalPresentation(ren, FB_W, FB_H, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);

        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, FB_W, FB_H);
        SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);

        pthread_t tid;
        pthread_create(&tid, NULL, handle_events, NULL);
    }
}

void libprg32_draw() {
    if (!g_headless_mode) {
        // top band
        rect(0, 0, FB_W, BAND_H, top_band_bg);
        gfx_direct_text8(fb, FB_W, FB_H, 6, 6, top_band_text, top_band_fg, top_band_bg);

        // bottom band
        rect(0, BOTTOM_BAND_Y, FB_W, BAND_H, bottom_band_bg);
        gfx_direct_text8(fb, FB_W, FB_H, 6, BOTTOM_BAND_Y + 6, bottom_band_text, bottom_band_fg, bottom_band_bg);

        SDL_UpdateTexture(tex, NULL, fb, FB_W * sizeof(uint16_t));
        SDL_RenderClear(ren);
        SDL_RenderTexture(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
    }
}

static void set_pixel(int x, int y, uint16_t color) {
    if ((unsigned)x < FB_W && (unsigned)y < FB_H) {
        fb[y * FB_W + x] = color;
    }
}

static void rect(int x, int y, int w, int h, uint16_t color) {
    for (int cy = 0; cy < h && y + cy < FB_H; cy++) {
        for (int cx = 0; cx < w && x + cx < FB_W; cx++) {
            fb[(y + cy) * FB_W + cx + x] = color;
        }
    }
}

uint32_t prg32_ticks_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int32_t)((uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL);
}

uint16_t prg32_read_key() {
    uint16_t* k;
    if (!rpa_queue_trypop(key_queue, (void**)&k)) {
        return 0;
    }
    uint16_t key = *k;
    free(k);
    return key;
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
    if (fopen_mode[0] == 0) {
        fopen_mode[0] = 'r';
    }
    prg32_debug("OPEN '%s' mode '%s' (%x)", name, fopen_mode, mode);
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
    return (int)fread(buf, 1, count, open_files[fd]);
}

int32_t prg32_sd_write(int fd, const void* buf, uint32_t count) {
    if (open_files[fd] == NULL) {
        return PRG32_SD_ERR_HANDLE;
    }
    return (int32_t)fwrite(buf, 1, count, open_files[fd]);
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

void prg32_band_log(const char* message) { strncpy(bottom_band_text, message, sizeof(bottom_band_text) - 1); }

void prg32_debug(const char* format, ...) {
    va_list ap;
    va_start(ap, format);
    vfprintf(stderr, format, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}

void prg32_band_set_mode(uint8_t band, prg32_band_mode_t mode) {
    (void)band;
    (void)mode;
}

void prg32_band_set_colors(uint8_t band, uint16_t fg, uint16_t bg) {
    if (band == 0) {
        top_band_fg = fg;
        top_band_bg = bg;
    } else if (band == 1) {
        bottom_band_fg = fg;
        bottom_band_bg = bg;
    }
}

void prg32_band_set_text(uint8_t band, const char* text) {
    if (band == 0) {
        strncpy(top_band_text, text, sizeof(top_band_text) - 1);
    } else if (band == 1) {
        strncpy(bottom_band_text, text, sizeof(bottom_band_text) - 1);
    }
}

void prg32_gfx_clear(uint16_t color) {
    uint16_t* dst = &fb[VIEW_Y * FB_W];
    size_t count = (size_t)FB_W * VIEW_H;
    for (size_t i = 0; i < count; i++) {
        dst[i] = color;
    }
}

void prg32_sprite_draw_bitplanes(int x, int y, const prg32_indexed_sprite_t* sprite, uint32_t frame) {
    prg32_debug("bits_per_pixel: %d", sprite->bits_per_pixel);
    assert(frame == 0);
    assert(sprite->bits_per_pixel == 16);
    uint16_t* pixels = (uint16_t*)sprite->pixels;
    uint16_t w = sprite->width;
    uint16_t h = sprite->height;
    for (int i = 0; i < h; i++) {
        for (int j = 0; j < w; j++) {
            set_pixel(x + j, y + i + VIEW_Y, pixels[i * w + j]);
        }
    }
}

void prg32_gfx_text8(int x, int y, const char* s, uint16_t fg, uint16_t bg) {
    gfx_text8(x, y, s, fg, bg);
    gfx_flush();
}

void prg32_gfx_pixel(int x, int y, uint16_t color) { set_pixel(x, y + VIEW_Y, color); }

void prg32_gfx_rect(int x, int y, int w, int h, uint16_t color) { rect(x, y + VIEW_H, w, h, color); }

uint32_t prg32_input_read() { return 0; }

int prg32_sd_list(uint32_t index, char* name, uint32_t capacity) {
    (void)index;
    (void)name;
    (void)capacity;
    return 0;
}

uint32_t prg32_random_number(uint32_t min, uint32_t max) {
    float r = (float)rand();
    r /= RAND_MAX;
    r *= (max - min);
    r += min;
    return (uint32_t)r;
}

void prg32_gfx_present() {}
