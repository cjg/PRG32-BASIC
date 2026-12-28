//
// Created by Giuseppe Coviello on 12/15/26.
//

#include "editor.h"

#include <prg32.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "arena.h"
#include "basic_rt.h"
#include "console.h"
#include "constants.h"
#include "error.h"
#include "gfx.h"
#include "mini_ctype.h"
#include "shell_command.h"

#define ED_COLS 40
#define ED_ROWS 25
#define ED_GLYPH_W 8
#define ED_GLYPH_H 8
#define ED_MAX_LINE_LEN 160

// Retro Emerald Green palette (ED_COL_BG is in constants.h)
#define ED_COL_FG 0xFFFF      /* Crisp white code text */
#define ED_COL_KW 0xFFEA      /* CGA yellow for BASIC keywords */
#define ED_COL_NUM 0x57FF     /* CGA light cyan for numbers */
#define ED_COL_STR 0xFABF     /* CGA light magenta for string literals */
#define ED_COL_REM 0xAD55     /* CGA light gray for comments */
#define ED_COL_CUR_FG 0x0000  /* Black text inside cursor block */
#define ED_COL_CUR_BG 0xFFEA  /* CGA yellow cursor block */
#define ED_COL_BAND_FG 0xFFFF /* White text on status band */
#define ED_COL_BAND_BG 0x0407 /* Brighter emerald status band */
#define ED_COL_ERR_BG 0xA800  /* CGA red highlight for error lines */

typedef struct {
    SHELL_COMMAND;

    char filename[PRG32_SD_NAME_MAX + 1];

    char* buf;
    size_t cap;
    size_t gap_start;
    size_t gap_end;

    int cur_row;
    int cur_col;
    int row_off;
    int col_off;
    int err_row;

    bool dirty;
    bool insert_mode;
    bool show_help;

    bool exit;
} editor_t;

static bool ed_is_done(void* ptr) {
    editor_t* ed = (editor_t*)ptr;
    return ed->exit;
}

static size_t ed_buf_text_len(const editor_t* ed) { return ed->cap - (ed->gap_end - ed->gap_start); }

static void ed_insert_byte(editor_t* ed, char ch) {
    /* Leave 1 byte free so ed_export_text() can always append '\0'. */
    if (ed->gap_end - ed->gap_start <= 1) {
        return;
    }
    ed->buf[ed->gap_start++] = ch;
    ed->dirty = true;
    ed->err_row = -1;
}

static void ed_move_gap(editor_t* ed, size_t pos) {
    size_t total = ed_buf_text_len(ed);

    if (pos > total) {
        pos = total;
    }
    if (pos == ed->gap_start) {
        return;
    }

    /* Shift bytes across the gap so gap_start equals the requested offset. */
    if (pos < ed->gap_start) {
        size_t delta = ed->gap_start - pos;
        memmove(ed->buf + ed->gap_end - delta, ed->buf + pos, delta);
        ed->gap_start = pos;
        ed->gap_end -= delta;
    } else {
        size_t delta = pos - ed->gap_start;
        memmove(ed->buf + ed->gap_start, ed->buf + ed->gap_end, delta);
        ed->gap_start += delta;
        ed->gap_end += delta;
    }
}

static char ed_buf_char_at(const editor_t* ed, size_t idx) {
    if (idx < ed->gap_start) {
        return ed->buf[idx];
    }
    return ed->buf[idx + (ed->gap_end - ed->gap_start)];
}

static size_t ed_find_line_start(const editor_t* ed, int target_row) {
    size_t total = ed_buf_text_len(ed);
    int row = 0;
    size_t i;

    if (target_row <= 0) {
        return 0;
    }
    for (i = 0; i < total; i++) {
        if (ed_buf_char_at(ed, i) == '\n') {
            row++;
            if (row == target_row) {
                return i + 1;
            }
        }
    }
    return total;
}

static void ed_move_vertical(editor_t* ed, int delta_row) {
    int target_row = ed->cur_row + delta_row;
    size_t pos;
    size_t total;
    int col = 0;

    if (target_row < 0) {
        target_row = 0;
    }

    pos = ed_find_line_start(ed, target_row);
    total = ed_buf_text_len(ed);
    while (pos < total && ed_buf_char_at(ed, pos) != '\n' && col < ed->cur_col) {
        pos++;
        col++;
    }
    ed_move_gap(ed, pos);
}

static void ed_handle_enter(editor_t* ed) {
    size_t line_start = ed->gap_start;
    int spaces = 0;
    int i;

    while (line_start > 0 && ed->buf[line_start - 1] != '\n') {
        line_start--;
    }
    while (line_start + (size_t)spaces < ed->gap_start && ed->buf[line_start + (size_t)spaces] == ' ') {
        spaces++;
    }

    ed_insert_byte(ed, '\n');
    for (i = 0; i < spaces && i < 16; i++) {
        ed_insert_byte(ed, ' ');
    }
}

static void ed_sync_view(editor_t* ed) {
    int row = 0;
    int col = 0;
    size_t i;

    for (i = 0; i < ed->gap_start; i++) {
        if (ed->buf[i] == '\n') {
            row++;
            col = 0;
        } else {
            col++;
        }
    }

    ed->cur_row = row;
    ed->cur_col = col;

    if (ed->cur_row < ed->row_off) {
        ed->row_off = ed->cur_row;
    }
    if (ed->cur_row >= ed->row_off + ED_ROWS) {
        ed->row_off = ed->cur_row - ED_ROWS + 1;
    }

    if (ed->cur_col < ed->col_off) {
        ed->col_off = ed->cur_col;
    }
    if (ed->cur_col >= ed->col_off + ED_COLS) {
        ed->col_off = ed->cur_col - ED_COLS + 1;
    }
}

static void ed_handle_backspace(editor_t* ed) {
    if (ed->gap_start > 0) {
        ed->gap_start--;
        ed->dirty = true;
        ed->err_row = -1;
    }
}

static void ed_move_home(editor_t* ed) {
    size_t pos = ed->gap_start;
    while (pos > 0 && ed->buf[pos - 1] != '\n') {
        pos--;
    }
    ed_move_gap(ed, pos);
}

static void ed_move_end(editor_t* ed) {
    size_t total = ed_buf_text_len(ed);
    size_t pos = ed->gap_start;
    while (pos < total && ed_buf_char_at(ed, pos) != '\n') {
        pos++;
    }
    ed_move_gap(ed, pos);
}

static void ed_delete_line(editor_t* ed) {
    while (ed->gap_start > 0 && ed->buf[ed->gap_start - 1] != '\n') {
        ed->gap_start--;
    }
    while (ed->gap_end < ed->cap && ed->buf[ed->gap_end] != '\n') {
        ed->gap_end++;
    }
    if (ed->gap_end < ed->cap && ed->buf[ed->gap_end] == '\n') {
        ed->gap_end++;
    }
    ed->dirty = true;
    ed->err_row = -1;
}

static error_t ed_update(void* ptr) {
    editor_t* ed = (editor_t*)ptr;
    // debounce prg32_input_read()
    static uint32_t last_event_ms = 0;
    uint32_t now = prg32_ticks_ms();

    uint16_t key = prg32_read_key();
    if (ed->show_help) {
        if (key != 0) {
            ed->show_help = false;
        }
        return SUCCESS();
    }

    if (key != 0) {
        if (key & PRG32_KEY_MOD_CTRL) {
            key = key & 0xFF;
            if (key == 'x' || key == 'X') {
                ed->exit = true;
            } else if (key == 'g' || key == 'G') {
                ed->show_help = true;
            } else if (key == 'a' || key == 'A') {
                ed_move_home(ed);
                goto sync;
            } else if (key == 'e' || key == 'E') {
                ed_move_end(ed);
                goto sync;
            } else if (key == 'y' || key == 'Y') {
                ed_move_vertical(ed, -ED_ROWS);
                goto sync;
            } else if (key == 'v' || key == 'V') {
                ed_move_vertical(ed, ED_ROWS);
                goto sync;
            } else if (key == 'k' || key == 'K') {
                ed_delete_line(ed);
                goto sync;
            } else if (key == 'o' || key == 'O') {
                int fd = prg32_sd_open(ed->filename, PRG32_SD_WRITE);
                if (fd < 0) {
                    return fs_error(fd);
                }
                if (ed->gap_start > 0) {
                    int written = prg32_sd_write(fd, ed->buf, (uint32_t)ed->gap_start);
                    if (written < 0) {
                        prg32_sd_close(fd);
                        return fs_error(written);
                    }
                    if ((size_t)written != ed->gap_start) {
                        prg32_sd_close(fd);
                        return fs_error(PRG32_SD_ERR_IO);
                    }
                }
                size_t tail_len = ed->cap - ed->gap_end;
                if (tail_len > 0) {
                    int written = prg32_sd_write(fd, ed->buf + ed->gap_end, (uint32_t)tail_len);
                    if (written < 0) {
                        prg32_sd_close(fd);
                        return fs_error(written);
                    }
                    if ((size_t)written != tail_len) {
                        prg32_sd_close(fd);
                        return fs_error(PRG32_SD_ERR_IO);
                    }
                }
                int close_err = prg32_sd_close(fd);
                if (close_err < 0) {
                    return fs_error(close_err);
                }
                ed->dirty = false;
            }

            return SUCCESS();
        }

        if (key == PRG32_KEY_ENTER) {
            ed_handle_enter(ed);
            goto sync;
        }

        if (key == PRG32_KEY_BACKSPACE) {
            ed_handle_backspace(ed);
            goto sync;
        }

        if (key == '\t') {
            ed_insert_byte(ed, ' ');
            ed_insert_byte(ed, ' ');
            goto sync;
        }

        if (key >= 32 && key <= 126) {
            if (!ed->insert_mode && ed->gap_end < ed->cap && ed->buf[ed->gap_end] != '\n') {
                ed->gap_end++;
            }
            ed_insert_byte(ed, (char)key);
            goto sync;
        }
    } else if ((now - last_event_ms > 200) && (key = prg32_input_read()) != 0) {
        if (key & PRG32_BTN_UP) {
            ed_move_vertical(ed, -1);
            goto sync;
        }
        if (key & PRG32_BTN_DOWN) {
            ed_move_vertical(ed, 1);
            goto sync;
        }
        if (key & PRG32_BTN_LEFT) {
            if (ed->gap_start > 0) {
                ed_move_gap(ed, ed->gap_start - 1);
                goto sync;
            }
        }
        if (key & PRG32_BTN_RIGHT) {
            if (ed->gap_start < ed_buf_text_len(ed)) {
                ed_move_gap(ed, ed->gap_start + 1);
                goto sync;
            }
        }
    }

    return SUCCESS();

sync:
    ed_sync_view(ed);
    last_event_ms = now;

    return SUCCESS();
}

static bool is_basic_keyword(const char* word, int len) {
    if (len >= 20) {
        return false;
    }
    char w[20] = {0};
    memcpy(w, word, len);

    for (int i = 0; i < KW_COUNT; i++) {
        if (len > 0 && (uint32_t)len == strlen(KEYWORD_TEXT(i)) && strncasecmp(word, KEYWORD_TEXT(i), len) == 0) {
            return true;
        }
    }
    return false;
}

static void ed_colorize_row(const char* line, int len, uint16_t* fg_out) {
    bool in_string = false;
    int i = 0;

    while (i < len) {
        if (in_string) {
            fg_out[i] = ED_COL_STR;
            if (line[i] == '"') {
                in_string = false;
            }
            i++;
        } else if (line[i] == '"') {
            in_string = true;
            fg_out[i++] = ED_COL_STR;
        } else if (line[i] == '\'' ||
                   (i + 3 <= len && toupper((unsigned char)line[i]) == 'R' &&
                    toupper((unsigned char)line[i + 1]) == 'E' && toupper((unsigned char)line[i + 2]) == 'M' &&
                    (i + 3 == len || !isalnum((unsigned char)line[i + 3])))) {
            while (i < len) {
                fg_out[i++] = ED_COL_REM;
            }
        } else if (isdigit((unsigned char)line[i])) {
            while (i < len && (isdigit((unsigned char)line[i]) || line[i] == '.')) {
                fg_out[i++] = ED_COL_NUM;
            }
        } else if (isalpha((unsigned char)line[i])) {
            int start = i;
            uint16_t col;
            int k;

            while (i < len && (isalnum((unsigned char)line[i]) || line[i] == '$')) {
                i++;
            }
            col = is_basic_keyword(line + start, i - start) ? ED_COL_KW : ED_COL_FG;
            for (k = start; k < i; k++) {
                fg_out[k] = col;
            }
        } else {
            fg_out[i++] = ED_COL_FG;
        }
    }
}

static char* ed_append_uint32(char* s, uint32_t val) {
    if (val == 0) {
        s[0] = '0';
        s[1] = 0;
        return s + 1;
    }

    char buffer[10] = {0};
    uint16_t len = 0;

    while (val > 0) {
        buffer[len++] = '0' + (val % 10);
        val /= 10;
    }
    char* ptr = s + len;

    while (len > 0) {
        *s = buffer[len - 1];
        s++;
        *s = 0;
        len--;
    }
    return ptr;
}

static char* ed_append_string(char* dst, const char* src) {
    for (const char* ptr = src; *ptr != 0; ptr++) {
        *dst = *ptr;
        dst++;
    }
    return dst;
}

static void ed_draw_help_row(int row, const char* key, const char* desc) {
    int y = 40 + row * 16;
    prg32_gfx_text8(16, y, key, ED_COL_KW, ED_COL_BG);
    prg32_gfx_text8(80, y, desc, ED_COL_FG, ED_COL_BG);
}

static void ed_draw_help(void) {
    gfx_clear(ED_COL_BG);
    gfx_flush();
    prg32_gfx_text8(16, 16, "EDDIE - KEYBOARD SHORTCUTS", ED_COL_KW, ED_COL_BG);

    ed_draw_help_row(0, "^G", "Show this help");
    ed_draw_help_row(1, "^O", "Save file");
    ed_draw_help_row(2, "^X", "Exit editor");
    ed_draw_help_row(3, "^K", "Delete current line");
    ed_draw_help_row(4, "^A", "Start of line (Home)");
    ed_draw_help_row(5, "^E", "End of line (End)");
    ed_draw_help_row(6, "^Y", "Page Up");
    ed_draw_help_row(7, "^V", "Page Down");
    ed_draw_help_row(8, "Arrows", "Move cursor");

    prg32_gfx_text8(16, 184, "Press any key to return...", ED_COL_NUM, ED_COL_BG);

    prg32_band_set_mode(0, PRG32_BAND_MODE_CUSTOM);
    prg32_band_set_mode(1, PRG32_BAND_MODE_CUSTOM);
    prg32_band_set_colors(0, ED_COL_BAND_FG, ED_COL_BAND_BG);
    prg32_band_set_text(0, "EDDIE | HELP");
    prg32_band_set_colors(1, ED_COL_BAND_FG, ED_COL_BAND_BG);
    prg32_band_set_text(1, "PRESS ANY KEY TO CLOSE HELP");
}

static error_t ed_draw(void* ptr) {
    editor_t* ed = (editor_t*)ptr;

    if (ed->show_help) {
        ed_draw_help();
        return SUCCESS();
    }

    size_t total = ed_buf_text_len(ed);
    size_t pos = ed_find_line_start(ed, ed->row_off);
    char top_band[48];
    int vis_r;

    gfx_clear(ED_COL_BG);

    for (vis_r = 0; vis_r < ED_ROWS; vis_r++) {
        int doc_row = ed->row_off + vis_r;
        uint16_t row_bg = (doc_row == ed->err_row) ? ED_COL_ERR_BG : ED_COL_BG;
        int py = vis_r * ED_GLYPH_H;
        char line_buf[ED_MAX_LINE_LEN];
        uint16_t fg_buf[ED_MAX_LINE_LEN];
        int line_len = 0;
        int color_len;
        int vis_c;

        if (row_bg != ED_COL_BG) {
            prg32_gfx_rect(0, py, ED_COLS * ED_GLYPH_W, ED_GLYPH_H, row_bg);
        }

        while (pos < total && ed_buf_char_at(ed, pos) != '\n') {
            if (line_len < ED_MAX_LINE_LEN) {
                line_buf[line_len] = ed_buf_char_at(ed, pos);
            }
            line_len++;
            pos++;
        }
        if (pos < total && ed_buf_char_at(ed, pos) == '\n') {
            pos++;
        }

        color_len = (line_len < ED_MAX_LINE_LEN) ? line_len : ED_MAX_LINE_LEN;
        ed_colorize_row(line_buf, color_len, fg_buf);

        /* Batch contiguous spans sharing identical (fg, bg) into one text call. */
        vis_c = 0;
        while (vis_c < ED_COLS) {
            int doc_col = ed->col_off + vis_c;
            bool is_cursor = (doc_row == ed->cur_row && doc_col == ed->cur_col);
            char ch = (doc_col < color_len) ? line_buf[doc_col] : ' ';
            uint16_t fg = is_cursor ? ED_COL_CUR_FG : ((doc_col < color_len) ? fg_buf[doc_col] : ED_COL_FG);
            uint16_t bg = is_cursor ? ED_COL_CUR_BG : row_bg;
            char span[ED_COLS + 1];
            int span_len = 0;

            while (vis_c + span_len < ED_COLS) {
                int next_col = ed->col_off + vis_c + span_len;
                bool next_cur = (doc_row == ed->cur_row && next_col == ed->cur_col);
                char next_ch = (next_col < color_len) ? line_buf[next_col] : ' ';
                uint16_t next_fg = next_cur ? ED_COL_CUR_FG : ((next_col < color_len) ? fg_buf[next_col] : ED_COL_FG);
                uint16_t next_bg = next_cur ? ED_COL_CUR_BG : row_bg;

                if (next_fg != fg || next_bg != bg) {
                    break;
                }
                span[span_len] = next_ch;
                span_len++;
            }
            span[span_len] = '\0';

            if (bg != ED_COL_BG || span_len > 0) {
                prg32_gfx_text8(vis_c * ED_GLYPH_W, py, span, fg, bg);
            }
            (void)ch;
            vis_c += span_len;
        }
    }

    memset(top_band, 0, sizeof(top_band));
    char* top_band_ptr = ed_append_string(top_band, ed->filename);
    top_band_ptr = ed_append_string(top_band_ptr, ed->dirty ? "*" : " ");
    top_band_ptr = ed_append_string(top_band_ptr, " L: ");
    top_band_ptr = ed_append_uint32(top_band_ptr, ed->cur_row + 1);
    top_band_ptr = ed_append_string(top_band_ptr, " C: ");
    top_band_ptr = ed_append_uint32(top_band_ptr, ed->cur_col + 1);

    prg32_band_set_mode(0, PRG32_BAND_MODE_CUSTOM);
    prg32_band_set_mode(1, PRG32_BAND_MODE_CUSTOM);

    prg32_band_set_colors(0, ED_COL_BAND_FG, ED_COL_BAND_BG);
    prg32_band_set_text(0, top_band);

    prg32_band_set_colors(1, ED_COL_BAND_FG, ED_COL_BAND_BG);
    prg32_band_set_text(1, "EDDIE | ^G:HELP  ^O:SAVE  ^X:EXIT");

    return SUCCESS();
}

static const char* ed_error_tag(void* ptr) {
    (void)ptr;
    return "EDITOR";
}

static void ed_finalize(void* ed) {
    console_clear();
    arena_free(ed);
}

error_t editor_new(shell_command_t** out_editor, const char* filename) {
    editor_t* editor = arena_alloc(sizeof(editor_t));
    if (editor == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }
    memset(editor, 0, sizeof(editor_t));

    prg32_debug("Editing file '%s'", filename);

    shell_command_init((shell_command_t*)editor, ed_is_done, ed_update, ed_draw, ed_finalize, ed_error_tag);

    editor->buf = NULL;
    editor->cap = BASIC_SCRIPT_SIZE;
    editor->buf = arena_alloc(editor->cap);
    if (editor->buf == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }
    memset(editor->buf, 0, editor->cap);

    editor->gap_start = 0;

    // let's read the file
    int fd = prg32_sd_open(filename, PRG32_SD_READ);
    if (fd < 0) {
        if (fd != PRG32_SD_ERR_NOT_FOUND) {
            return fs_error(fd);
        }
    } else {
        int read = prg32_sd_read(fd, editor->buf, editor->cap);
        prg32_sd_close(fd);
        if (read < 0) {
            return fs_error(read);
        } else {
            editor->gap_start = read;
        }
    }

    editor->gap_end = editor->cap;
    ed_move_gap(editor, 0);
    ed_sync_view(editor);
    editor->err_row = -1;
    editor->insert_mode = true;
    editor->exit = false;
    memset(editor->filename, 0, sizeof(editor->filename));
    memcpy(editor->filename, filename, strlen(filename));

    *out_editor = (shell_command_t*)editor;
    return SUCCESS();
}
