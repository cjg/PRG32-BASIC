//
// Created by Giuseppe Coviello on 12/2/26.
//

#include <prg32.h>

#include <stdio.h>
#include <time.h>

uint32_t prg32_ticks_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int32_t) ((uint64_t) ts.tv_sec * 1000ULL + (uint64_t) ts.tv_nsec / 1000000ULL);
}

uint16_t prg32_ps2kbd_read_key() {
    int c = getchar();
    if (c == EOF) {
        return 0;
    }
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