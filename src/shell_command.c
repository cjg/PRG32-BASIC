//
// Created by Giuseppe Coviello on 12/14/26.
//

#include "shell_command.h"

void shell_command_init(shell_command_t* cmd, is_done_func is_done, update_func update, draw_func draw,
                        finalize_func finalize, error_tag_func error_tag) {
    cmd->is_done = is_done;
    cmd->update = update;
    cmd->draw = draw;
    cmd->finalize = finalize;
    cmd->error_tag = error_tag;
}
