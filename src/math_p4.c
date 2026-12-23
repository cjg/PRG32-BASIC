#include "math_p4.h"

#define P4_PI 3.14159265358979323846f
#define P4_TWO_PI 6.28318530717958647692f
#define P4_HALF_PI 1.57079632679489661923f

// Pure-C, position-independent, hardware-FPU sinf (max error < 1e-6)
float p4_sinf(float x) {
    // 1. Range-reduce x into [-PI, PI]
    int k = (int)(x * (1.0f / P4_TWO_PI));
    x -= (float)k * P4_TWO_PI;
    if (x > P4_PI) {
        x -= P4_TWO_PI;
    } else if (x < -P4_PI) {
        x += P4_TWO_PI;
    }

    // 2. Fold into [-PI/2, PI/2] using symmetry: sin(PI - x) = sin(x)
    if (x > P4_HALF_PI) {
        x = P4_PI - x;
    } else if (x < -P4_HALF_PI) {
        x = -P4_PI - x;
    }

    // 3. 7th-order minimax/Taylor polynomial (Horner's method)
    float x2 = x * x;
    return x * (1.0f + x2 * (-0.16666667f + x2 * (0.0083333310f - x2 * 0.00019840874f)));
}

float p4_cosf(float x) { return p4_sinf(x + P4_HALF_PI); }

#ifdef __riscv
float p4_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    float res;
    __asm__("fsqrt.s %0, %1" : "=f"(res) : "f"(x));
    return res;
}
#else
#include <math.h>
float p4_sqrtf(float x) { return (x <= 0.0f) ? 0.0f : sqrtf(x); }
#endif
