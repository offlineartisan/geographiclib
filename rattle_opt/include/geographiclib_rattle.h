#ifndef GEOGRAPHICLIB_RATTLE_H
#define GEOGRAPHICLIB_RATTLE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Formally proved x86-64 Linux Rattle FFI kernels for GeographicLib Math::norm
 * and hypot (`libgeographiclib_rattle.so`).
 *
 * Preconditions for all batch functions:
 *   - All pointers must be non-NULL (when len > 0) and non-aliasing.
 *   - All slice length arguments in a call must be equal:
 *       x_len == y_len == out_len (or out_x_len == out_y_len).
 */

/* Scalar overflow-safe hypot batch (`@rattle_dsp_proofs//math_f64::hypot_f64_batch_scalar`). */
void geographiclib_rattle_hypot_batch_base(
    const double *x_ptr, size_t x_len,
    const double *y_ptr, size_t y_len,
    double *out_ptr, size_t out_len);

/* AVX2+FMA f64x4 overflow-safe hypot batch (`@rattle_dsp_proofs//math_f64::hypot_f64_batch_floor`). */
void geographiclib_rattle_hypot_batch_opt(
    const double *x_ptr, size_t x_len,
    const double *y_ptr, size_t y_len,
    double *out_ptr, size_t out_len);

/* Scalar overflow-safe 2-vector norm `(x/h, y/h)` via `hypot_f64_scalar`. */
void geographiclib_rattle_norm2_batch_base(
    const double *x_ptr, size_t x_len,
    const double *y_ptr, size_t y_len,
    double *out_x_ptr, size_t out_x_len,
    double *out_y_ptr, size_t out_y_len);

/* AVX2+FMA f64x4 overflow-safe 2-vector norm `(x/h, y/h)` via `hypot_core_fma_f64x4`. */
void geographiclib_rattle_norm2_batch_opt(
    const double *x_ptr, size_t x_len,
    const double *y_ptr, size_t y_len,
    double *out_x_ptr, size_t out_x_len,
    double *out_y_ptr, size_t out_y_len);

/* Scalar normal-range fast-path 2-vector norm (`[2^-480, 2^500]` -> `sqrt(x^2+y^2)`, else `hypot_f64_scalar`). */
void geographiclib_rattle_norm2_fast_batch_base(
    const double *x_ptr, size_t x_len,
    const double *y_ptr, size_t y_len,
    double *out_x_ptr, size_t out_x_len,
    double *out_y_ptr, size_t out_y_len);

/* AVX2 f64x4 normal-range fast-path 2-vector norm (0-ULP proved equivalent to `_base`). */
void geographiclib_rattle_norm2_fast_batch_opt(
    const double *x_ptr, size_t x_len,
    const double *y_ptr, size_t y_len,
    double *out_x_ptr, size_t out_x_len,
    double *out_y_ptr, size_t out_y_len);

#ifdef __cplusplus
}
#endif

#endif /* GEOGRAPHICLIB_RATTLE_H */
