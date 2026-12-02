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
