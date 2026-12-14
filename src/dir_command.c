//
// Created by Giuseppe Coviello on 12/14/26.
//

#include "dir_command.h"

#include <prg32.h>
#include <stdbool.h>

#include "arena.h"
#include "console.h"
#include "error.h"
#include "shell_command.h"

struct dir_command {
    SHELL_COMMAND;

    bool done;
    int index;
    bool to_print;
    char filename[PRG32_SD_NAME_MAX + 1];
};

#define DIR_COMMAND(ptr) ((struct dir_command*)(ptr))

static bool dc_is_done(void* ptr) { return DIR_COMMAND(ptr)->done; }

static error_t dc_update(void* ptr) {
    if (DIR_COMMAND(ptr)->to_print) {
        // we have a filename to print, yielding to draw()
        return SUCCESS();
    }
    int r = prg32_sd_list(DIR_COMMAND(ptr)->index, DIR_COMMAND(ptr)->filename, PRG32_SD_NAME_MAX + 1);
    prg32_debug("prg32_sd_list() index: %d -> %d", DIR_COMMAND(ptr)->index, r);
    if (r > 0) {
        DIR_COMMAND(ptr)->to_print = true;
        DIR_COMMAND(ptr)->index += 1;
        return SUCCESS();
    }
    if (r == PRG32_SD_ERR_NOT_FOUND) {
        // finished listing the directory
        DIR_COMMAND(ptr)->done = true;
        return SUCCESS();
    }
    // FIXME: use more explicit error
    return ERROR_AT_LINE(0, "I/O ERROR");
}

static error_t dc_draw(void* ptr) {
    if (!DIR_COMMAND(ptr)->to_print) {
        // we do NOT have a filename to print, yielding to update()
        return SUCCESS();
    }
    console_print_string(DIR_COMMAND(ptr)->filename);
    console_print_nl();
    DIR_COMMAND(ptr)->to_print = false;
    return SUCCESS();
}

const char* dc_error_tag(void* ptr) { return ""; }

error_t dir_command_new(shell_command_t** out_command) {
    struct dir_command* cmd = arena_alloc(sizeof(struct dir_command));
    if (cmd == NULL) {
        return ERROR_AT_LINE(0, "OUT OF MEMORY");
    }

    cmd->done = false;
    cmd->index = 0;
    cmd->to_print = false;

    shell_command_init((shell_command_t*)cmd, dc_is_done, dc_update, dc_draw, arena_free, dc_error_tag);

    *out_command = (shell_command_t*)cmd;
    return SUCCESS();
}
