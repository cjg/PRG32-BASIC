//
// Created by Giuseppe Coviello on 12/18/26.
//

#include "strconv.h"

#include <stdbool.h>
#include <stdint.h>

bool int32_to_string(char* s, uint16_t size, int32_t val) {
    if (val == 0) {
        s[0] = '0';
        s[1] = 0;
        return true;
    }

    char buffer[12] = {0};
    uint16_t len = 0;
    bool negative = false;
    if (val < 0) {
        negative = true;
        val *= -1;
    }

    while (val > 0) {
        buffer[len++] = '0' + (val % 10);
        val /= 10;
    }

    if (negative) {
        if (size < len + 2) {
            return false;
        }
        *s = '-';
        s++;
    } else if (size < len + 1) {
        return false;
    }

    while (len > 0) {
        *s = buffer[len - 1];
        s++;
        *s = 0;
        len--;
    }

    return true;
}

bool uint32_to_string(char* s, uint16_t size, uint32_t val) {
    if (val == 0) {
        s[0] = '0';
        s[1] = 0;
        return true;
    }

    char buffer[10] = {0};
    uint16_t len = 0;

    while (val > 0) {
        buffer[len++] = '0' + (val % 10);
        val /= 10;
    }

    if (size < len + 1) {
        return false;
    }

    while (len > 0) {
        *s = buffer[len - 1];
        s++;
        *s = 0;
        len--;
    }

    return true;
}
