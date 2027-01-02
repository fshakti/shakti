// SPDX-License-Identifier: Apache-2.0
#ifndef VEC_KERNELS_H
#define VEC_KERNELS_H

#include <stdint.h>

double shakti_sum_f64(const double *d, int64_t n);
double shakti_min_f64(const double *d, int64_t n);
double shakti_max_f64(const double *d, int64_t n);
int64_t shakti_min_i64(const int64_t *d, int64_t n);
int64_t shakti_max_i64(const int64_t *d, int64_t n);
double shakti_dot_f64(const double *a, const double *b, int64_t n);
double shakti_dot_f32(const float *a, const float *b, int64_t n);
double shakti_sumsq_f32(const float *d, int64_t n);
double shakti_dot_numeric(const int64_t *aj, const double *af, int a_fvec,
                          const int64_t *bj, const double *bf, int b_fvec,
                          int64_t n);

/* q-compatible bin: last index i with keys[i] <= q; -1 if below range.
 * keys must be ascending (unsorted input is undefined, as in q). */
int64_t shakti_bin_i64(const int64_t *keys, int64_t n, int64_t q);
void shakti_bin_i64_batch(const int64_t *keys, int64_t n,
                          const int64_t *qs, int64_t m, int64_t *out);
int64_t shakti_bin_f64(const double *keys, int64_t n, double q);
void shakti_bin_f64_batch(const double *keys, int64_t n,
                          const double *qs, int64_t m, int64_t *out);

/* Sort (eq,time) pairs ascending for grouped asof / aj. */
void shakti_asof_sort_i64(const int64_t *eq, const int64_t *tm, int64_t n,
                          int64_t *eq_out, int64_t *tm_out);

/* Grouped asof: right side sorted by (eq,time); returns absolute row index or -1.
 * query_time may be NULL to broadcast scalar_time to every query_eq. */
void shakti_asof_bin_i64(const int64_t *eq, const int64_t *tm, int64_t n,
                         const int64_t *query_eq, const int64_t *query_tm,
                         int64_t m, int64_t scalar_tm, int64_t *out);

/* Vector/matrix %. Mode: 0 scalar, 1 f64 array, 2 i64 array converted to float.
 * A zero divisor writes 0 and sets the returned flag. On x86-64 the loop is
 * cloned for hardware FMA so the exact remainder does not pay a libcall. */
int shakti_floor_mod_n(double *r, int64_t n,
                       const double *xf, const int64_t *xj, double xs, int x_mode,
                       const double *yf, const int64_t *yj, double ys, int y_mode);
void shakti_floor_mod_vs_f64(double *r, const double *x, double y, int64_t n);

#endif
