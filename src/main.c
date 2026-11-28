#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>

#include "basic_rt.h"
#include "logging.h"


int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr,"Usage: %s script", argv[0]);
        exit(1);
    }

    FILE *f = fopen(argv[1], "r");
    if (f == NULL) {
        fprintf(stderr,"Error opening script file %s\n", argv[1]);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    size_t file_size = ftell(f);
    if (file_size > BASIC_SCRIPT_SIZE) {
        fprintf(stderr,"Script file size is too big\n");
        exit(1);
    }
    fseek(f, 0, SEEK_SET);
    fread(basic_script, 1, file_size, f);
    fclose(f);
    basic_script[file_size] = '\0';
    basic_init();

    int orig_flags = fcntl(0, F_GETFL, 0);
    if (orig_flags == -1 || fcntl(0, F_SETFL, orig_flags | O_NONBLOCK) == -1) {
        fprintf(stderr, "Error setting O_NONBLOCK for <stdin>: %s\n", strerror(errno));
        return 1;
    }

    DEBUG("Begin execution");
    for (;;) {
        basic_update();
        basic_draw();
    }
}
