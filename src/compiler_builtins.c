//
// Created by Giuseppe Coviello on 11/28/26.
//

#include <stdint.h>

/*
 * Arithmetic / logical shift left of a 64-bit integer by `b` bits.
 * Matches the GCC libgcc / LLVM compiler-rt `__ashldi3` ABI.
 */
long long __ashldi3(long long a, int b) {
    uint64_t u = (uint64_t)a;

    if (b <= 0) {
        return a;
    }

    if (b >= 64) {
        return 0LL;
    }

    if (b < 32) {
        uint32_t lo = (uint32_t)(u & 0xFFFFFFFFULL);
        uint32_t hi = (uint32_t)(u >> 32);

        uint32_t new_lo = lo << b;
        uint32_t new_hi = (hi << b) | (lo >> (32 - b));

        return (long long)(((uint64_t)new_hi << 32) | (uint64_t)new_lo);
    }

    /* 32 <= b < 64: low 32 bits shift completely into the high 32 bits */
    uint32_t lo = (uint32_t)(u & 0xFFFFFFFFULL);
    uint32_t new_hi = lo << (b - 32);

    return (long long)((uint64_t)new_hi << 32);
}

/*
 * Logical shift right of a 64-bit integer by `b` bits (fills vacated bits with 0).
 * Matches the GCC libgcc / LLVM compiler-rt `__lshrdi3` ABI.
 */
unsigned long long __lshrdi3(unsigned long long a, int b) {
    if (b <= 0) {
        return a;
    }

    if (b >= 64) {
        return 0ULL;
    }

    if (b < 32) {
        uint32_t lo = (uint32_t)(a & 0xFFFFFFFFULL);
        uint32_t hi = (uint32_t)(a >> 32);

        uint32_t new_hi = hi >> b;
        uint32_t new_lo = (lo >> b) | (hi << (32 - b));

        return ((unsigned long long)new_hi << 32) | (unsigned long long)new_lo;
    }

    /* 32 <= b < 64: high 32 bits shift completely into the low 32 bits */
    uint32_t hi = (uint32_t)(a >> 32);
    uint32_t new_lo = hi >> (b - 32);

    return (unsigned long long)new_lo;
}

/*
 * Unsigned 64-bit integer division: returns n / d.
 * Uses binary long division to avoid recursive calls to __udivdi3.
 * Matches the GCC libgcc / LLVM compiler-rt `__udivdi3` ABI.
 */
unsigned long long __udivdi3(unsigned long long n, unsigned long long d) {
    if (d == 0ULL) {
        /* Freestanding environments often trap, halt, or return 0; avoid division by zero. */
        return 0ULL;
    }

    if (n < d) {
        return 0ULL;
    }

    if (d == 1ULL) {
        return n;
    }

    unsigned long long quotient = 0ULL;
    unsigned long long remainder = 0ULL;

    for (int i = 63; i >= 0; --i) {
        remainder = (remainder << 1) | ((n >> i) & 1ULL);

        if (remainder >= d) {
            remainder -= d;
            quotient |= (1ULL << i);
        }
    }

    return quotient;
}
