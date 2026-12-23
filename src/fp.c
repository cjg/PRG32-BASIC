//
// Created by Giuseppe Coviello on 11/27/26.
//

#include "fp.h"

#include <prg32.h>

float parse_float(const char* str) {
    const char* p = str;

    // skip leading whitespace
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
        p++;
    }

    // sign
    bool neg = false;
    if (*p == '-') {
        neg = true;
        p++;
    } else if (*p == '+') {
        p++;
    }

    // integer part
    float val = 0.0f;
    bool has_digits = false;
    while (*p >= '0' && *p <= '9') {
        val = val * 10.0f + (float)(*p - '0');
        p++;
        has_digits = true;
    }

    // fractional part
    if (*p == '.') {
        p++;
        float scale = 0.1f;
        while (*p >= '0' && *p <= '9') {
            val += (float)(*p - '0') * scale;
            scale *= 0.1f;
            p++;
            has_digits = true;
        }
    }

    // If no digits were seen (e.g., "." or "abc"), rewind to start
    if (!has_digits) {
        return 0.0f;
    }

    // 5. Optional exponent (e.g., 1.5e-3 or 2E4)
    if (*p == 'e' || *p == 'E') {
        const char* exp_start = p;
        p++;
        bool exp_neg = false;
        if (*p == '-') {
            exp_neg = true;
            p++;
        } else if (*p == '+') {
            p++;
        }

        int exp_val = 0;
        bool has_exp_digits = false;
        while (*p >= '0' && *p <= '9') {
            exp_val = exp_val * 10 + (*p - '0');
            p++;
            has_exp_digits = true;
        }

        if (has_exp_digits) {
            float pow10 = 1.0f;
            float base = exp_neg ? 0.1f : 10.0f;
            // Fast binary exponentiation
            while (exp_val > 0) {
                if (exp_val & 1) pow10 *= base;
                base *= base;
                exp_val >>= 1;
            }
            val *= pow10;
        } else {
            p = exp_start;
        }
    }

    return neg ? -val : val;
}

uint32_t fmt_float(char* buf, uint32_t max_len, float val, int decimals) {
    if (max_len == 0) return 0;
    uint32_t pos = 0;

    if (val < 0.0f) {
        if (pos + 1 < max_len) buf[pos++] = '-';
        val = -val;
    }

    // Scale and round
    float scale = 1.0f;
    for (int i = 0; i < decimals; i++) scale *= 10.0f;
    uint32_t scaled = (uint32_t)(val * scale + 0.5f);
    uint32_t whole = scaled / (uint32_t)scale;
    uint32_t frac = scaled % (uint32_t)scale;

    // Write whole part (reverse into temp buffer)
    char tmp[16];
    int t = 0;
    do {
        tmp[t++] = (char)('0' + (whole % 10));
        whole /= 10;
    } while (whole > 0 && t < 16);

    while (t > 0 && pos + 1 < max_len) {
        buf[pos++] = tmp[--t];
    }

    if (decimals > 0 && pos + 1 < max_len) {
        buf[pos++] = '.';
        for (int i = decimals - 1; i >= 0; i--) {
            uint32_t div = 1;
            for (int j = 0; j < i; j++) div *= 10;
            if (pos + 1 < max_len) {
                buf[pos++] = (char)('0' + ((frac / div) % 10));
            }
        }
    }

    buf[pos] = '\0';
    return pos;
}
