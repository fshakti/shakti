// SPDX-License-Identifier: Apache-2.0
#ifndef SHAKTI_I64BIN_H
#define SHAKTI_I64BIN_H

#include <stdint.h>
#include <math.h>

static inline int i64_pair_promotes(int64_t x, int64_t y) {
    return x == INT64_MIN && y == -1;
}

/* Floor division, so (x // y) * y + (x % y) == x for both signs. */
static inline int64_t i64_floordiv(int64_t x, int64_t y) {
    if (!y || i64_pair_promotes(x, y)) return 0;
    int64_t q = x / y, r = x % y;
    if (r && ((x < 0) != (y < 0))) q--;
    return q;
}

static inline int64_t i64_mod(int64_t x, int64_t y) {
    if (!y || i64_pair_promotes(x, y)) return 0;
    int64_t r = x % y;
    if (r && ((x < 0) != (y < 0))) r += y;
    return r;
}

/* Remainder of floor division, with the sign of y when y is finite: the exact remainder, rounded
 * once. x - floor(x/y)*y rounds the product too, unless the compiler fuses it, and the quotient
 * (1e17 % 3 was 4 or 0). Below 2^53 the floor k of the rounded quotient is the exact floor or one
 * above it, and fma, which does not round the product, gives x - k*y exactly, or for k = -1 rounded
 * once. fmod is exact for any quotient but many times slower. Shared by the scalar, vector and
 * matrix % paths so they agree. */
static inline double floor_mod(double x, double y) {
    double k, r;
    if (y == 0.0) return 0.0;
    /* x % ±inf is x when x is finite and non-negative, and +inf when x is finite and negative. */
    if (isinf(y)) {
        if (!isfinite(x)) return (double)NAN;
        return x < 0.0 ? (double)INFINITY : x;
    }
    k = floor(x / y);
    r = fabs(k) < 9007199254740992.0 ? fma(-k, y, x) : fmod(x, y);
    if (r == 0.0) return 0.0;   /* not -0.0 */
    return (r < 0.0) != (y < 0.0) ? r + y : r;
}
/* The floor of the exact quotient, so that x = (x // y) * y + (x % y) up to rounding. From
 * 2^53 up, where not every int is a float, it is the rounded quotient. Below that the rounded
 * quotient has the same floor unless it is a whole number, which it may have been rounded up to:
 * 5.0 / 0.1 is 50.0, a little over the exact one. Then the remainder is over half of y, not under. */
static inline double floor_div(double x, double y) {
    double d = x / y, k = floor(d), r;
    if (d != k || fabs(k) >= 9007199254740992.0 || isinf(y)) return k;
    r = fabs(floor_mod(x, y));
    return r > fabs(y) - r ? k - 1.0 : k;
}

#endif
