//
// WebAssembly (Emscripten) platform backend for PRG32-BASIC.
// No SDL, no pthreads; files are persisted in browser localStorage.
//

#include <emscripten.h>
#include <prg32.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arena.h"
#include "constants.h"
#include "gfx.h"
#include "interpreter.h"

/* -------------------------------------------------------------------------- */
/* Framebuffer & status bands                                                 */
/* -------------------------------------------------------------------------- */

#define FB_W PRG32_LCD_W
#define FB_H PRG32_LCD_H
#define BAND_H 20
#define TOP_BAND_Y 0
#define VIEW_Y 20
#define VIEW_H PRG32_GAME_H
#define BOTTOM_BAND_Y 220

static uint16_t fb[FB_W * FB_H];

static uint16_t top_band_bg = PRG32_COLOR_BLACK;
static uint16_t top_band_fg = PRG32_COLOR_WHITE;
static char top_band_text[PRG32_TEXT_COLS + 1] = {0};

static uint16_t bottom_band_bg = PRG32_COLOR_BLACK;
static uint16_t bottom_band_fg = PRG32_COLOR_WHITE;
static char bottom_band_text[PRG32_TEXT_COLS + 1] = {0};

static void set_pixel(int x, int y, uint16_t color) {
    if ((unsigned)x < FB_W && (unsigned)y < FB_H) {
        fb[y * FB_W + x] = color;
    }
}

static void fill_rect(int x, int y, int w, int h, uint16_t color) {
    for (int cy = 0; cy < h; cy++) {
        int py = y + cy;
        if ((unsigned)py >= FB_H) continue;
        for (int cx = 0; cx < w; cx++) {
            int px = x + cx;
            if ((unsigned)px >= FB_W) continue;
            fb[py * FB_W + px] = color;
        }
    }
}

static void render_bands(void) {
    fill_rect(0, TOP_BAND_Y, FB_W, BAND_H, top_band_bg);
    gfx_direct_text8(fb, FB_W, FB_H, 6, TOP_BAND_Y + 6, top_band_text, top_band_fg, top_band_bg);

    fill_rect(0, BOTTOM_BAND_Y, FB_W, BAND_H, bottom_band_bg);
    gfx_direct_text8(fb, FB_W, FB_H, 6, BOTTOM_BAND_Y + 6, bottom_band_text, bottom_band_fg, bottom_band_bg);
}

void libprg32_init(bool headless) {
    (void)headless;
    memset(fb, 0, sizeof(fb));
}

void libprg32_draw(void) { render_bands(); }

/* Exported to JS: renders status bands and returns pointer to RGB565 fb. */
EMSCRIPTEN_KEEPALIVE
uint16_t* web_get_fb(void) {
    render_bands();
    return fb;
}

void prg32_band_set_mode(uint8_t band, prg32_band_mode_t mode) {
    (void)band;
    (void)mode;
}

void prg32_band_set_colors(uint8_t band, uint16_t fg, uint16_t bg) {
    if (band == PRG32_BAND_TOP) {
        top_band_fg = fg;
        top_band_bg = bg;
    } else if (band == PRG32_BAND_BOTTOM) {
        bottom_band_fg = fg;
        bottom_band_bg = bg;
    }
}

void prg32_band_set_text(uint8_t band, const char* text) {
    if (!text) text = "";
    if (band == PRG32_BAND_TOP) {
        strncpy(top_band_text, text, sizeof(top_band_text) - 1);
        top_band_text[sizeof(top_band_text) - 1] = '\0';
    } else if (band == PRG32_BAND_BOTTOM) {
        strncpy(bottom_band_text, text, sizeof(bottom_band_text) - 1);
        bottom_band_text[sizeof(bottom_band_text) - 1] = '\0';
    }
}

void prg32_band_log(const char* message) { prg32_band_set_text(PRG32_BAND_BOTTOM, message); }

static bool in_text8_flush = false;
static bool sim_enabled = true;
static bool cpu_throttle_enabled = true;
static double sim_time_ms = 0.0;
static uint32_t frame_steps = 0;
static bool frame_flushed = false;

void prg32_sprite_draw_indexed(int x, int y, const prg32_indexed_sprite_t* sprite, uint32_t frame) {
    if (!sprite || frame != 0 || sprite->bits_per_pixel != 16) {
        return;
    }
    if (!in_text8_flush) {
        frame_flushed = true;
    }
    const uint16_t* pixels = (const uint16_t*)sprite->pixels;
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
    in_text8_flush = true;
    gfx_flush();
    in_text8_flush = false;
}

void prg32_gfx_pixel(int x, int y, uint16_t color) { set_pixel(x, y + VIEW_Y, color); }

void prg32_gfx_rect(int x, int y, int w, int h, uint16_t color) { fill_rect(x, y + VIEW_Y, w, h, color); }

/* -------------------------------------------------------------------------- */
/* Keyboard ring buffer & button state (single-threaded)                      */
/* -------------------------------------------------------------------------- */

#define KEY_QUEUE_CAP 64u
static uint16_t key_queue[KEY_QUEUE_CAP];
static uint32_t key_head = 0;
static uint32_t key_tail = 0;
static uint32_t button_state = 0;

/* Exported to JS: enqueue a PRG32_KEY_* or printable ASCII character. */
EMSCRIPTEN_KEEPALIVE
void web_push_key(uint16_t key) {
    uint32_t next = (key_head + 1u) % KEY_QUEUE_CAP;
    if (next == key_tail) {
        return; /* queue full, drop key */
    }
    key_queue[key_head] = key;
    key_head = next;
}

/* Exported to JS: update current PRG32_BTN_* bitmask. */
EMSCRIPTEN_KEEPALIVE
void web_set_buttons(uint32_t mask) { button_state = mask & PRG32_INPUT_BUTTONS_MASK; }

uint16_t prg32_read_key(void) {
    if (key_tail == key_head) {
        return PRG32_KEY_NONE;
    }
    uint16_t key = key_queue[key_tail];
    key_tail = (key_tail + 1u) % KEY_QUEUE_CAP;
    return key;
}

uint32_t prg32_input_read(void) { return button_state; }

/* -------------------------------------------------------------------------- */
/* Time, RNG & logging                                                        */
/* -------------------------------------------------------------------------- */

/* -------------------------------------------------------------------------- */
/* 400 MHz CPU + 15 ms display calibration & virtual clock                    */
/* -------------------------------------------------------------------------- */

/* Calibrated against ESP32-P4 @ 400 MHz: ops.bas (~911k/30s) & winter32.bas (~29-30 fps) */
#define TARGET_STEPS_PER_MS 64.3
#define SIM_FLUSH_MS 11.0

void web_sim_add_steps(uint32_t steps) { frame_steps += steps; }

/* Startup micro-benchmark to detect if this browser is faster than the 400 MHz P4. */
EMSCRIPTEN_KEEPALIVE
int web_calibrate(void) {
    static const char* bench_script =
            "i = 0\n"
            "WHILE i < 2000\n"
            "i = i + 1\n"
            "WEND\n";

    mem_init();
    arena_init();

    bool prev_sim = sim_enabled;
    sim_enabled = false;

    uint32_t total_steps = 0;
    double t0 = emscripten_get_now();
    for (int run = 0; run < 5; run++) {
        interpreter_t* interp = NULL;
        if (interpreter_new(&interp).is_error) break;
        if (interpreter_begin(interp, bench_script, (uint32_t)strlen(bench_script)).is_error) break;
        while (!interp->completed) {
            if (interpreter_update(interp).is_error) break;
        }
        total_steps += 4001u;
        arena_reset();
        if (emscripten_get_now() - t0 >= 25.0) {
            break;
        }
    }

    double elapsed = emscripten_get_now() - t0;
    if (elapsed < 0.05) elapsed = 0.05;
    double host_steps_per_ms = (double)total_steps / elapsed;

    cpu_throttle_enabled = (host_steps_per_ms > TARGET_STEPS_PER_MS);
    sim_enabled = prev_sim;
    frame_steps = 0;
    frame_flushed = false;
    sim_time_ms = emscripten_get_now();

    return (int)host_steps_per_ms;
}

EMSCRIPTEN_KEEPALIVE
void web_set_sim_enabled(int enabled) {
    sim_enabled = (enabled != 0);
    frame_steps = 0;
    frame_flushed = false;
    sim_time_ms = emscripten_get_now();
}

/* Advances the simulated clock and returns ms JS should wait before next frame. */
EMSCRIPTEN_KEEPALIVE
double web_end_frame(double real_exec_ms, double wall_delta_ms) {
    if (!sim_enabled) {
        frame_steps = 0;
        frame_flushed = false;
        sim_time_ms = emscripten_get_now();
        return 0.0;
    }

    if (wall_delta_ms < 0.0) wall_delta_ms = 0.0;
    if (wall_delta_ms > 100.0) wall_delta_ms = 100.0;

    if (frame_steps == 0 && !frame_flushed) {
        /* Idle at shell prompt or editor: advance at real wall-clock speed. */
        sim_time_ms += wall_delta_ms;
        return 0.0;
    }

    double cpu_ms = cpu_throttle_enabled ? ((double)frame_steps / TARGET_STEPS_PER_MS) : real_exec_ms;
    double disp_ms = frame_flushed ? SIM_FLUSH_MS : 0.0;
    double sim_cost = cpu_ms + disp_ms;

    double advance = (sim_cost > real_exec_ms) ? sim_cost : real_exec_ms;
    sim_time_ms += advance;

    frame_steps = 0;
    frame_flushed = false;

    return (sim_cost > real_exec_ms) ? (sim_cost - real_exec_ms) : 0.0;
}

uint32_t prg32_ticks_ms(void) {
    if (sim_enabled) {
        return (uint32_t)sim_time_ms;
    }
    return (uint32_t)emscripten_get_now();
}

uint32_t prg32_random_number(uint32_t min, uint32_t max) {
    if (max <= min) return min;
    double r = (double)rand() / (double)RAND_MAX;
    return min + (uint32_t)(r * (double)(max - min));
}

void prg32_debug(const char* format, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    fprintf(stderr, "%s\n", buf);
}

/* -------------------------------------------------------------------------- */
/* localStorage virtual filesystem (prg32_sd_*)                               */
/* -------------------------------------------------------------------------- */

#define WEB_FS_PREFIX "prg32_fs:"

/* clang-format off */
EM_JS(int, js_fs_get_len, (const char* name), {
    const val = localStorage.getItem("prg32_fs:" + UTF8ToString(name));
    if (val === null) return -1;
    return lengthBytesUTF8(val);
});

EM_JS(int, js_fs_read, (const char* name, char* out_buf, int max_len), {
    const val = localStorage.getItem("prg32_fs:" + UTF8ToString(name));
    if (val === null) return -1;
    return stringToUTF8(val, out_buf, max_len);
});

EM_JS(int, js_fs_write, (const char* name, const char* data, int len), {
    try {
        const key = "prg32_fs:" + UTF8ToString(name);
        const text = UTF8ToString(data, len);
        localStorage.setItem(key, text);
        return 0;
    } catch (e) {
        return -7; /* PRG32_SD_ERR_FULL */
    }
});

EM_JS(int, js_fs_delete, (const char* name), {
    const key = "prg32_fs:" + UTF8ToString(name);
    if (localStorage.getItem(key) === null) return -3; /* PRG32_SD_ERR_NOT_FOUND */
    localStorage.removeItem(key);
    return 0;
});

EM_JS(int, js_fs_list, (uint32_t index, char* out_name, uint32_t capacity), {
    const prefix = "prg32_fs:";
    const names = [];
    for (let i = 0; i < localStorage.length; i++) {
        const k = localStorage.key(i);
        if (k && k.startsWith(prefix)) {
            names.push(k.slice(prefix.length));
        }
    }
    names.sort();
    if (index >= names.length) return -3; /* PRG32_SD_ERR_NOT_FOUND */
    const name = names[index];
    stringToUTF8(name, out_name, capacity);
    const val = localStorage.getItem(prefix + name);
    return val === null ? 0 : lengthBytesUTF8(val);
});
/* clang-format on */

typedef struct {
    bool in_use;
    bool writable;
    bool dirty;
    bool eof_reached;
    char name[PRG32_SD_NAME_MAX];
    char* data;
    uint32_t len;
    uint32_t cap;
    uint32_t pos;
} web_file_t;

static web_file_t open_files[PRG32_SD_MAX_OPEN];

static bool ensure_cap(web_file_t* f, uint32_t needed) {
    if (needed <= f->cap) return true;
    uint32_t new_cap = f->cap ? f->cap : 256u;
    while (new_cap < needed) {
        new_cap *= 2u;
    }
    char* next = (char*)realloc(f->data, new_cap);
    if (!next) return false;
    f->data = next;
    f->cap = new_cap;
    return true;
}

static bool valid_handle(int handle) {
    return handle >= 0 && handle < (int)PRG32_SD_MAX_OPEN && open_files[handle].in_use;
}

static int load_existing_file(web_file_t* f, const char* name) {
    int byte_len = js_fs_get_len(name);
    if (byte_len < 0) {
        return PRG32_SD_ERR_NOT_FOUND;
    }
    if (!ensure_cap(f, (uint32_t)byte_len + 1u)) {
        return PRG32_SD_ERR_IO;
    }
    int copied = js_fs_read(name, f->data, byte_len + 1);
    if (copied < 0) {
        return PRG32_SD_ERR_NOT_FOUND;
    }
    f->len = (uint32_t)copied;
    f->data[f->len] = '\0';
    return 0;
}

int prg32_sd_available(void) { return 1; }

int prg32_sd_open(const char* name, uint32_t mode) {
    if (!name || name[0] == '\0' || strlen(name) >= PRG32_SD_NAME_MAX) {
        return PRG32_SD_ERR_NAME;
    }

    int slot = -1;
    for (int i = 0; i < (int)PRG32_SD_MAX_OPEN; i++) {
        if (!open_files[i].in_use) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return PRG32_SD_ERR_TOO_MANY;
    }

    web_file_t* f = &open_files[slot];
    memset(f, 0, sizeof(*f));
    strncpy(f->name, name, PRG32_SD_NAME_MAX - 1);

    if (mode == PRG32_SD_READ) {
        int err = load_existing_file(f, name);
        if (err < 0) {
            free(f->data);
            memset(f, 0, sizeof(*f));
            return err;
        }
        f->writable = false;
        f->pos = 0;
    } else if (mode == PRG32_SD_WRITE) {
        f->writable = true;
        f->dirty = true;
        f->pos = 0;
        f->len = 0;
    } else if (mode == PRG32_SD_APPEND) {
        int err = load_existing_file(f, name);
        if (err < 0 && err != PRG32_SD_ERR_NOT_FOUND) {
            free(f->data);
            memset(f, 0, sizeof(*f));
            return err;
        }
        f->writable = true;
        f->pos = f->len;
    } else {
        return PRG32_SD_ERR_INVALID;
    }

    f->in_use = true;
    return slot;
}

int prg32_sd_read(int handle, void* buffer, uint32_t size) {
    if (!valid_handle(handle)) return PRG32_SD_ERR_HANDLE;
    if (!buffer) return PRG32_SD_ERR_INVALID;
    web_file_t* f = &open_files[handle];
    if (f->writable) return PRG32_SD_ERR_INVALID;

    if (f->pos >= f->len) {
        f->eof_reached = true;
        return 0;
    }
    uint32_t avail = f->len - f->pos;
    uint32_t to_read = (size < avail) ? size : avail;
    memcpy(buffer, f->data + f->pos, to_read);
    f->pos += to_read;
    if (to_read < size) {
        f->eof_reached = true;
    }
    return (int)to_read;
}

int prg32_sd_eof(int handle) {
    if (!valid_handle(handle)) return PRG32_SD_ERR_HANDLE;
    web_file_t* f = &open_files[handle];
    if (f->writable) return PRG32_SD_ERR_INVALID;
    return f->eof_reached ? 1 : 0;
}

int prg32_sd_write(int handle, const void* data, uint32_t size) {
    if (!valid_handle(handle)) return PRG32_SD_ERR_HANDLE;
    if (!data && size > 0) return PRG32_SD_ERR_INVALID;
    web_file_t* f = &open_files[handle];
    if (!f->writable) return PRG32_SD_ERR_INVALID;

    if (size == 0) return 0;
    uint32_t end = f->pos + size;
    if (!ensure_cap(f, end + 1u)) {
        return PRG32_SD_ERR_FULL;
    }
    if (f->pos > f->len) {
        memset(f->data + f->len, 0, f->pos - f->len);
    }
    memcpy(f->data + f->pos, data, size);
    f->pos = end;
    if (end > f->len) {
        f->len = end;
    }
    f->data[f->len] = '\0';
    f->dirty = true;
    return (int)size;
}

int prg32_sd_seek(int handle, uint32_t offset) {
    if (!valid_handle(handle)) return PRG32_SD_ERR_HANDLE;
    web_file_t* f = &open_files[handle];
    f->pos = offset;
    f->eof_reached = false;
    return 0;
}

int prg32_sd_close(int handle) {
    if (handle < 0 || handle >= (int)PRG32_SD_MAX_OPEN) {
        return PRG32_SD_ERR_HANDLE;
    }
    web_file_t* f = &open_files[handle];
    if (!f->in_use) {
        /* shell.c closes every slot unconditionally on startup */
        return 0;
    }
    int rc = 0;
    if (f->writable && f->dirty) {
        rc = js_fs_write(f->name, f->data ? f->data : "", (int)f->len);
    }
    free(f->data);
    memset(f, 0, sizeof(*f));
    return rc;
}

int prg32_sd_size(const char* name) {
    if (!name || name[0] == '\0') return PRG32_SD_ERR_NAME;
    int len = js_fs_get_len(name);
    return (len < 0) ? PRG32_SD_ERR_NOT_FOUND : len;
}

int prg32_sd_delete(const char* name) {
    if (!name || name[0] == '\0') return PRG32_SD_ERR_NAME;
    for (int i = 0; i < (int)PRG32_SD_MAX_OPEN; i++) {
        if (open_files[i].in_use && strcmp(open_files[i].name, name) == 0) {
            return PRG32_SD_ERR_INVALID;
        }
    }
    return js_fs_delete(name);
}

int prg32_sd_list(uint32_t index, char* name, uint32_t capacity) {
    if (!name || capacity == 0) return PRG32_SD_ERR_INVALID;
    return js_fs_list(index, name, capacity);
}

EM_JS(void, prg32_audio_note, (uint8_t channel, uint8_t instrument, uint8_t note, uint8_t volume, uint32_t duration_ms),
      {
          if (!window._prg32Audio) {
              const AudioCtx = window.AudioContext || window.webkitAudioContext;
              if (!AudioCtx) return;

              const ctx = new AudioCtx();

              /* Pre-generate a reusable 0.5s white noise buffer */
              const len = Math.floor(ctx.sampleRate * 0.5);
              const noiseBuf = ctx.createBuffer(1, len, ctx.sampleRate);
              const data = noiseBuf.getChannelData(0);
              for (let i = 0; i < len; i++) {
                  data[i] = Math.random() * 2.0 - 1.0;
              }

              window._prg32Audio = {ctx, noiseBuf, channels : []};
          }

          const audio = window._prg32Audio;
          const ctx = audio.ctx;

          if (ctx.state === 'suspended') {
              ctx.resume();
          }

          /* Cut off any previous note on this channel */
          const prev = audio.channels[channel];
          if (prev) {
              try { prev.osc.stop(); }
              catch(_) {}
              prev.gain.disconnect();
              audio.channels[channel] = null;
          }

          if (volume === 0 || duration_ms === 0) return;

          const now = ctx.currentTime;
          const end = now + duration_ms / 1000.0;
          const amp = (volume / 255.0) * 0.25;

          const gain = ctx.createGain();
          gain.gain.setValueAtTime(amp, now);
          gain.gain.exponentialRampToValueAtTime(0.0001, end);
          gain.connect(ctx.destination);

          let osc;
          if ((instrument & 3) === 3) {
              osc = ctx.createBufferSource();
              osc.buffer = audio.noiseBuf;
              osc.loop = true;
          } else {
              osc = ctx.createOscillator();
              const waves = [ 'square', 'triangle', 'sawtooth' ];
              osc.type = waves[instrument & 3];
              osc.frequency.setValueAtTime(440.0 * Math.pow(2.0, (note - 69) / 12.0), now);
          }

          osc.connect(gain);
          osc.start(now);
          osc.stop(end);

          audio.channels[channel] = {osc, gain};
      });
