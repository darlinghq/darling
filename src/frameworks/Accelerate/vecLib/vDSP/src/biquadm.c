/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 * Clean-room bit-exact multi-channel cascaded biquad IIR filter (vDSP_biquadm)
 * matching macOS ARM64 Accelerate (0 ULP) across channel counts, section counts,
 * block sizes, strides, in-place / out-of-place, coefficient updates, target
 * interpolation, and active filter masks.
 */

#pragma STDC FP_CONTRACT OFF

#include <vDSP/vDSP.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    /* Exact double-precision coefficients (used for table synthesis, state
     * conversion on coefficient updates, and double-precision ramping). */
    double cd[5]; /* b0, b1, b2, a1, a2 */

    /* Quantized single-precision coefficients for runtime filtering. */
    float b0, b1, b2, a1, a2;

    /* Precomputed 8-tap impulse response & state-propagation tables for the
     * 3-tier lookahead single-channel kernel (computed in double, cast to f32). */
    float H[8];
    float C1[8];
    float C2[8];

    /* Dual persistent state:
     *   (z1, z2)         : TDF-II delay registers used by fast paths
     *   (x1, x2, y1, y2) : DF-I delay registers used across dynamic coeff
     *                      updates and target ramping. */
    float z1, z2;
    float x1, x2, y1, y2;

    /* Target interpolation state (SetTargetsDouble / SetTargetsSingle). */
    double target[5];
    float  interp_rate;
    float  interp_threshold;
    bool   ramping;
} vdsp_biquadm_sec_t;

struct vDSP_biquadm_SetupStruct {
    size_t         num_sections;
    size_t         num_channels;
    vdsp_biquadm_sec_t *secs;   /* [sec * num_channels + ch] */
    bool          *active; /* [sec] */
    bool           any_ramping;
    float          *frame;
};

/* Compute 8-tap impulse response H[0..7] and state-propagation C1[0..7], C2[0..7]
 * in double precision from cd[0..4], then cast to float32. */
static void vdsp_bqm_sec_build_tables(vdsp_biquadm_sec_t *sec) {
    const double b0 = sec->cd[0];
    const double b1 = sec->cd[1];
    const double b2 = sec->cd[2];
    const double a1 = sec->cd[3];
    const double a2 = sec->cd[4];

    sec->b0 = (float)b0;
    sec->b1 = (float)b1;
    sec->b2 = (float)b2;
    sec->a1 = (float)a1;
    sec->a2 = (float)a2;

    double hd[8], c1d[8], c2d[8];
    double z1d = 0.0, z2d = 0.0;
    for (int i = 0; i < 8; i++) {
        double xi = (i == 0) ? 1.0 : 0.0;
        double out = b0 * xi + z1d;
        z1d = b1 * xi - a1 * out + z2d;
        z2d = b2 * xi - a2 * out;
        hd[i] = out;
    }

    c1d[0] = 1.0;
    c1d[1] = -a1;
    c2d[0] = 0.0;
    c2d[1] = 1.0;
    for (int i = 2; i < 8; i++) {
        c1d[i] = -a1 * c1d[i - 1] - a2 * c1d[i - 2];
        c2d[i] = -a1 * c2d[i - 1] - a2 * c2d[i - 2];
    }

    for (int i = 0; i < 8; i++) {
        sec->H[i]  = (float)hd[i];
        sec->C1[i] = (float)c1d[i];
        sec->C2[i] = (float)c2d[i];
    }
}

/* Recompute TDF-II registers (z1, z2) from DF-I registers (x1, x2, y1, y2)
 * using double-precision coefficients. */
static void vdsp_bqm_sec_sync_tdf2_from_df1(vdsp_biquadm_sec_t *sec) {
    const double b1 = sec->cd[1];
    const double b2 = sec->cd[2];
    const double a1 = sec->cd[3];
    const double a2 = sec->cd[4];
    sec->z1 = (float)(b1 * (double)sec->x1 + b2 * (double)sec->x2
                      - a1 * (double)sec->y1 - a2 * (double)sec->y2);
    sec->z2 = (float)(b2 * (double)sec->x1 - a2 * (double)sec->y1);
}

static void vdsp_bqm_update_any_ramping(struct vDSP_biquadm_SetupStruct *st) {
    const size_t total = st->num_sections * st->num_channels;
    for (size_t idx = 0; idx < total; idx++) {
        if (st->secs[idx].ramping) {
            st->any_ramping = true;
            return;
        }
    }
    st->any_ramping = false;
}

vDSP_biquadm_Setup vDSP_biquadm_CreateSetup(
    const double *coeffs,
    vDSP_Length   num_sections,
    vDSP_Length   num_channels)
{
    if (!coeffs || num_sections == 0 || num_channels == 0 ||
        num_sections > SIZE_MAX / num_channels / sizeof(vdsp_biquadm_sec_t)) {
        return NULL;
    }
    struct vDSP_biquadm_SetupStruct *st =
        (struct vDSP_biquadm_SetupStruct *)calloc(1, sizeof(*st));
    if (!st) return NULL;

    const size_t total = num_sections * num_channels;
    st->secs = (vdsp_biquadm_sec_t *)calloc(total, sizeof(vdsp_biquadm_sec_t));
    st->active = calloc(num_sections, sizeof(*st->active));
    st->frame = malloc(num_channels * sizeof(*st->frame));
    if (!st->secs || !st->active || !st->frame) {
        vDSP_biquadm_DestroySetup(st);
        return NULL;
    }

    st->num_sections = num_sections;
    st->num_channels = num_channels;
    st->any_ramping = false;

    for (size_t s = 0; s < num_sections; s++) {
        st->active[s] = true;
        for (size_t c = 0; c < num_channels; c++) {
            vdsp_biquadm_sec_t *sec = &st->secs[s * num_channels + c];
            const double *p = coeffs + (s * num_channels + c) * 5;
            for (int k = 0; k < 5; k++) {
                sec->cd[k] = p[k];
                sec->target[k] = p[k];
            }
            vdsp_bqm_sec_build_tables(sec);
        }
    }
    return st;
}

void vDSP_biquadm_DestroySetup(vDSP_biquadm_Setup setup) {
    if (!setup) return;
    free(setup->secs);
    free(setup->active);
    free(setup->frame);
    free(setup);
}

void vDSP_biquadm_ResetState(vDSP_biquadm_Setup setup) {
    if (!setup) return;
    const size_t total = setup->num_sections * setup->num_channels;
    for (size_t i = 0; i < total; i++) {
        vdsp_biquadm_sec_t *sec = &setup->secs[i];
        sec->z1 = 0.0f;
        sec->z2 = 0.0f;
        sec->x1 = 0.0f;
        sec->x2 = 0.0f;
        sec->y1 = 0.0f;
        sec->y2 = 0.0f;
    }
}

void vDSP_biquadm_CopyState(
    vDSP_biquadm_Setup                     dest,
    const struct vDSP_biquadm_SetupStruct *src)
{
    if (!dest || !src) return;
    if (dest->num_sections != src->num_sections ||
        dest->num_channels != src->num_channels) {
        return;
    }
    const size_t total = dest->num_sections * dest->num_channels;
    for (size_t i = 0; i < total; i++) {
        vdsp_biquadm_sec_t *d = &dest->secs[i];
        const vdsp_biquadm_sec_t *s = &src->secs[i];
        d->z1 = s->z1;
        d->z2 = s->z2;
        d->x1 = s->x1;
        d->x2 = s->x2;
        d->y1 = s->y1;
        d->y2 = s->y2;
    }
}

void vDSP_biquadm_SetCoefficientsDouble(
    vDSP_biquadm_Setup setup,
    const double         *coeffs,
    vDSP_Length           start_sec,
    vDSP_Length           start_chn,
    vDSP_Length           nsec,
    vDSP_Length           nchn)
{
    if (!setup || !coeffs) return;
    const size_t C = setup->num_channels;
    const size_t S = setup->num_sections;
    for (size_t s = 0; s < nsec && (start_sec + s) < S; s++) {
        for (size_t c = 0; c < nchn && (start_chn + c) < C; c++) {
            vdsp_biquadm_sec_t *sec = &setup->secs[(start_sec + s) * C + (start_chn + c)];
            const double *p = coeffs + (s * nchn + c) * 5;
            for (int k = 0; k < 5; k++) {
                sec->cd[k] = p[k];
                sec->target[k] = p[k];
            }
            sec->ramping = false;
            vdsp_bqm_sec_build_tables(sec);
            vdsp_bqm_sec_sync_tdf2_from_df1(sec);
        }
    }
    vdsp_bqm_update_any_ramping(setup);
}

void vDSP_biquadm_SetCoefficientsSingle(
    vDSP_biquadm_Setup setup,
    const float          *coeffs,
    vDSP_Length           start_sec,
    vDSP_Length           start_chn,
    vDSP_Length           nsec,
    vDSP_Length           nchn)
{
    if (!setup || !coeffs) return;
    const size_t C = setup->num_channels;
    const size_t S = setup->num_sections;
    for (size_t s = 0; s < nsec && (start_sec + s) < S; s++) {
        for (size_t c = 0; c < nchn && (start_chn + c) < C; c++) {
            vdsp_biquadm_sec_t *sec = &setup->secs[(start_sec + s) * C + (start_chn + c)];
            const float *p = coeffs + (s * nchn + c) * 5;
            for (int k = 0; k < 5; k++) {
                double v = (double)p[k];
                sec->cd[k] = v;
                sec->target[k] = v;
            }
            sec->ramping = false;
            vdsp_bqm_sec_build_tables(sec);
            vdsp_bqm_sec_sync_tdf2_from_df1(sec);
        }
    }
    vdsp_bqm_update_any_ramping(setup);
}

void vDSP_biquadm_SetTargetsDouble(
    vDSP_biquadm_Setup setup,
    const double         *targets,
    float                 interp_rate,
    float                 interp_threshold,
    vDSP_Length           start_sec,
    vDSP_Length           start_chn,
    vDSP_Length           nsec,
    vDSP_Length           nchn)
{
    if (!setup || !targets) return;
    const size_t C = setup->num_channels;
    const size_t S = setup->num_sections;
    for (size_t s = 0; s < nsec && (start_sec + s) < S; s++) {
        for (size_t c = 0; c < nchn && (start_chn + c) < C; c++) {
            vdsp_biquadm_sec_t *sec = &setup->secs[(start_sec + s) * C + (start_chn + c)];
            const double *p = targets + (s * nchn + c) * 5;
            for (int k = 0; k < 5; k++) {
                sec->target[k] = p[k];
            }
            sec->interp_rate = interp_rate;
            sec->interp_threshold = interp_threshold;
            sec->ramping = true;
            setup->any_ramping = true;
        }
    }
}

void vDSP_biquadm_SetTargetsSingle(
    vDSP_biquadm_Setup setup,
    const float          *targets,
    float                 interp_rate,
    float                 interp_threshold,
    vDSP_Length           start_sec,
    vDSP_Length           start_chn,
    vDSP_Length           nsec,
    vDSP_Length           nchn)
{
    if (!setup || !targets) return;
    const size_t C = setup->num_channels;
    const size_t S = setup->num_sections;
    for (size_t s = 0; s < nsec && (start_sec + s) < S; s++) {
        for (size_t c = 0; c < nchn && (start_chn + c) < C; c++) {
            vdsp_biquadm_sec_t *sec = &setup->secs[(start_sec + s) * C + (start_chn + c)];
            const float *p = targets + (s * nchn + c) * 5;
            for (int k = 0; k < 5; k++) {
                sec->target[k] = (double)p[k];
            }
            sec->interp_rate = interp_rate;
            sec->interp_threshold = interp_threshold;
            sec->ramping = true;
            setup->any_ramping = true;
        }
    }
}

void vDSP_biquadm_SetActiveFilters(
    vDSP_biquadm_Setup setup,
    const bool           *filter_states)
{
    if (!setup || !filter_states) return;
    for (size_t s = 0; s < setup->num_sections; s++) {
        setup->active[s] = filter_states[s];
    }
}

/* 3-tier lookahead TDF-II kernel for a single unit-stride planar channel
 * (used when num_channels is odd for the trailing channel c = C - 1, with
 * IX == 1 && IY == 1 and N >= 2).
 * Safe for in-place operation (x == y). */
static void vdsp_bqm_process_single_ch_tier3(
    vdsp_biquadm_sec_t *sec,
    const float   *x,
    float         *y,
    size_t         n)
{
    const float b0 = sec->b0;
    const float b1 = sec->b1;
    const float b2 = sec->b2;
    const float a1 = sec->a1;
    const float a2 = sec->a2;
    const float *H  = sec->H;
    const float *C1 = sec->C1;
    const float *C2 = sec->C2;

    float z1 = sec->z1;
    float z2 = sec->z2;
    float x1 = sec->x1;
    float x2 = sec->x2;
    float y1 = sec->y1;
    float y2 = sec->y2;

    size_t i = 0;

    /* Tier 1: 8-sample lookahead blocks */
    while (i + 8 <= n) {
        float xb[8], yb[8];
        for (int k = 0; k < 8; k++) xb[k] = x[i + (size_t)k];

        for (int k = 0; k < 4; k++) {
            float acc = H[k] * xb[0];
            for (int j = 1; j <= k; j++) {
                acc = fmaf(H[k - j], xb[j], acc);
            }
            acc = fmaf(C1[k], z1, acc);
            acc = fmaf(C2[k], z2, acc);
            yb[k] = acc;
        }
        for (int k = 4; k < 8; k++) {
            float A = H[k] * xb[0];
            A = fmaf(H[k - 1], xb[1], A);
            A = fmaf(H[k - 2], xb[2], A);
            A = fmaf(H[k - 3], xb[3], A);
            A = fmaf(C1[k], z1, A);

            float B = H[k - 4] * xb[4];
            B = fmaf(C2[k], z2, B);
            if (k >= 5) B = fmaf(H[k - 5], xb[5], B);
            if (k >= 6) B = fmaf(H[k - 6], xb[6], B);
            if (k >= 7) B = fmaf(H[k - 7], xb[7], B);
            yb[k] = A + B;
        }

        for (int k = 0; k < 8; k++) y[i + (size_t)k] = yb[k];

        x1 = xb[7];
        x2 = xb[6];
        y1 = yb[7];
        y2 = yb[6];
        z1 = fmaf(-a1, y1, fmaf(-a2, y2, fmaf(b1, x1, b2 * x2)));
        z2 = fmaf(-a2, y1, b2 * x1);
        i += 8;
    }

    /* Tier 2: 4-sample lookahead block */
    while (i + 4 <= n) {
        float xb[4], yb[4];
        for (int k = 0; k < 4; k++) xb[k] = x[i + (size_t)k];

        for (int k = 0; k < 4; k++) {
            float acc = H[k] * xb[0];
            for (int j = 1; j <= k; j++) {
                acc = fmaf(H[k - j], xb[j], acc);
            }
            acc = fmaf(C1[k], z1, acc);
            acc = fmaf(C2[k], z2, acc);
            yb[k] = acc;
        }

        for (int k = 0; k < 4; k++) y[i + (size_t)k] = yb[k];

        x1 = xb[3];
        x2 = xb[2];
        y1 = yb[3];
        y2 = yb[2];
        z1 = fmaf(-a1, y1, fmaf(-a2, y2, fmaf(b1, x1, b2 * x2)));
        z2 = fmaf(-a2, y1, b2 * x1);
        i += 4;
    }

    /* Tier 3: 1..3-sample scalar tail (s2 = fmaf(b2, xi, -a2 * yi)) */
    for (; i < n; i++) {
        float xi = x[i];
        float yi = fmaf(b0, xi, z1);
        z1 = fmaf(-a1, yi, fmaf(b1, xi, z2));
        z2 = fmaf(b2, xi, -a2 * yi);
        x2 = x1;
        x1 = xi;
        y2 = y1;
        y1 = yi;
        y[i] = yi;
    }

    sec->z1 = z1;
    sec->z2 = z2;
    sec->x1 = x1;
    sec->x2 = x2;
    sec->y1 = y1;
    sec->y2 = y2;
}

static bool cr_is_interleaved_layout(
    size_t              C,
    const float *const *X,
    vDSP_Stride           IX,
    float *const       *Y,
    vDSP_Stride           IY)
{
    if (C < 2 || IX != (vDSP_Stride)C || IY != (vDSP_Stride)C) {
        return false;
    }
    const float *x0 = X[0];
    float *y0 = Y[0];
    for (size_t c = 1; c < C; c++) {
        if (X[c] != x0 + c || Y[c] != y0 + c) {
            return false;
        }
    }
    return true;
}

void vDSP_biquadm(
    vDSP_biquadm_Setup setup,
    const float *   *X,
    vDSP_Stride           IX,
    float *         *Y,
    vDSP_Stride           IY,
    vDSP_Length           N)
{
    if (!setup || !X || !Y || N == 0) {
        return;
    }

    const size_t S = setup->num_sections;
    const size_t C = setup->num_channels;

    /* Scratch buffer for reading a full frame across channels before writing
     * (handles arbitrary in-place and cross-channel pointer aliasing). */
    float *frame_vals = setup->frame;

    /* Check if any section is active. */
    bool any_active = false;
    for (size_t s = 0; s < S; s++) {
        if (setup->active[s]) {
            any_active = true;
            break;
        }
    }
    if (!any_active) {
        for (size_t i = 0; i < N; i++) {
            const vDSP_Stride in_off  = (vDSP_Stride)i * IX;
            const vDSP_Stride out_off = (vDSP_Stride)i * IY;
            for (size_t c = 0; c < C; c++) frame_vals[c] = X[c][in_off];
            for (size_t c = 0; c < C; c++) Y[c][out_off] = frame_vals[c];
        }
        return;
    }

    /* Phase 1: If any section/channel has an active target ramp, run sample-by-sample
     * in double-precision DF-I until all active targets converge, then commit and
     * fall through to the fast path for the remainder of the block. */
    size_t start_i = 0;
    if (setup->any_ramping) {
        while (start_i < N && setup->any_ramping) {
            const vDSP_Stride in_off  = (vDSP_Stride)start_i * IX;
            const vDSP_Stride out_off = (vDSP_Stride)start_i * IY;
            for (size_t c = 0; c < C; c++) frame_vals[c] = X[c][in_off];

            bool still_ramping = false;
            for (size_t c = 0; c < C; c++) {
                float x = frame_vals[c];
                for (size_t s = 0; s < S; s++) {
                    if (!setup->active[s]) continue;
                    vdsp_biquadm_sec_t *sec = &setup->secs[s * C + c];
                    const double dy = sec->cd[0] * (double)x
                                    + sec->cd[1] * (double)sec->x1
                                    + sec->cd[2] * (double)sec->x2
                                    - sec->cd[3] * (double)sec->y1
                                    - sec->cd[4] * (double)sec->y2;
                    const float y = (float)dy;
                    sec->x2 = sec->x1;
                    sec->x1 = x;
                    sec->y2 = sec->y1;
                    sec->y1 = y;
                    x = y;

                    if (sec->ramping) {
                        const double one_minus_r = 1.0 - (double)sec->interp_rate;
                        const double thresh = (double)sec->interp_threshold;
                        for (int k = 0; k < 5; k++) {
                            double next = sec->cd[k] + one_minus_r * (sec->target[k] - sec->cd[k]);
                            sec->cd[k] = next;
                            if (fabs(sec->target[k] - next) >= thresh) {
                                still_ramping = true;
                            }
                        }
                    }
                }
                frame_vals[c] = x;
            }

            for (size_t c = 0; c < C; c++) Y[c][out_off] = frame_vals[c];
            start_i++;

            if (!still_ramping) {
                /* Snap all ramping targets simultaneously, rebuild tables, and
                 * sync TDF-II state from DF-I before resuming the fast path. */
                for (size_t idx = 0; idx < S * C; idx++) {
                    vdsp_biquadm_sec_t *sec = &setup->secs[idx];
                    if (sec->ramping) {
                        for (int k = 0; k < 5; k++) sec->cd[k] = sec->target[k];
                        sec->ramping = false;
                    }
                    vdsp_bqm_sec_build_tables(sec);
                    vdsp_bqm_sec_sync_tdf2_from_df1(sec);
                }
                setup->any_ramping = false;
            }
        }
        if (start_i >= N) {
            return;
        }
    }

    const size_t rem_N = N - start_i;
    const vDSP_Stride base_in  = (vDSP_Stride)start_i * IX;
    const vDSP_Stride base_out = (vDSP_Stride)start_i * IY;

    const bool is_planar = (IX == 1 && IY == 1);
    const bool is_interleaved = !is_planar && cr_is_interleaved_layout(C, X, IX, Y, IY);

    /* Phase 2: Fast-path dispatch */
    if (rem_N >= 2 && (is_planar || is_interleaved)) {
        const size_t n_paired = C & ~(size_t)1;

        /* Paired/quad SIMD-across-channels path:
         *   y  = fmaf(b0, x, z1)
         *   z1 = fmaf(-a1, y, fmaf(b1, x, z2))
         *   z2 = fmaf(-a2, y, b2 * x)
         */
        if (n_paired > 0) {
            for (size_t i = 0; i < rem_N; i++) {
                const vDSP_Stride in_off  = base_in  + (vDSP_Stride)i * IX;
                const vDSP_Stride out_off = base_out + (vDSP_Stride)i * IY;
                for (size_t c = 0; c < n_paired; c++) {
                    frame_vals[c] = X[c][in_off];
                }
                for (size_t c = 0; c < n_paired; c++) {
                    float x = frame_vals[c];
                    for (size_t s = 0; s < S; s++) {
                        if (!setup->active[s]) continue;
                        vdsp_biquadm_sec_t *sec = &setup->secs[s * C + c];
                        const float y = fmaf(sec->b0, x, sec->z1);
                        sec->z1 = fmaf(-sec->a1, y, fmaf(sec->b1, x, sec->z2));
                        sec->z2 = fmaf(-sec->a2, y, sec->b2 * x);
                        sec->x2 = sec->x1;
                        sec->x1 = x;
                        sec->y2 = sec->y1;
                        sec->y1 = y;
                        x = y;
                    }
                    frame_vals[c] = x;
                }
                for (size_t c = 0; c < n_paired; c++) {
                    Y[c][out_off] = frame_vals[c];
                }
            }
        }

        /* Trailing odd channel c = C - 1 (when C is odd) */
        if (C & 1) {
            const size_t c = C - 1;
            if (is_planar) {
                /* Section-by-section 3-tier lookahead TDF-II */
                bool first_sec = true;
                for (size_t s = 0; s < S; s++) {
                    if (!setup->active[s]) continue;
                    const float *src = first_sec ? (X[c] + base_in) : (Y[c] + base_out);
                    float *dst = Y[c] + base_out;
                    vdsp_bqm_process_single_ch_tier3(&setup->secs[s * C + c], src, dst, rem_N);
                    first_sec = false;
                }
            } else {
                /* Odd interleaved trailing channel: scalar TDF-II v1 */
                for (size_t i = 0; i < rem_N; i++) {
                    float x = X[c][base_in + (vDSP_Stride)i * IX];
                    for (size_t s = 0; s < S; s++) {
                        if (!setup->active[s]) continue;
                        vdsp_biquadm_sec_t *sec = &setup->secs[s * C + c];
                        const float y = fmaf(sec->b0, x, sec->z1);
                        sec->z1 = fmaf(-sec->a1, y, fmaf(sec->b1, x, sec->z2));
                        sec->z2 = fmaf(sec->b2, x, -sec->a2 * y);
                        sec->x2 = sec->x1;
                        sec->x1 = x;
                        sec->y2 = sec->y1;
                        sec->y1 = y;
                        x = y;
                    }
                    Y[c][base_out + (vDSP_Stride)i * IY] = x;
                }
            }
        }
    } else {
        /* Scalar fallback path (rem_N == 1 OR non-unit non-interleaved stride):
         *   y  = fmaf(b0, x, z1)
         *   z1 = fmaf(-a1, y, fmaf(b1, x, z2))
         *   z2 = fmaf(b2, x, -a2 * y)
         */
        for (size_t i = 0; i < rem_N; i++) {
            const vDSP_Stride in_off  = base_in  + (vDSP_Stride)i * IX;
            const vDSP_Stride out_off = base_out + (vDSP_Stride)i * IY;
            for (size_t c = 0; c < C; c++) {
                frame_vals[c] = X[c][in_off];
            }
            for (size_t c = 0; c < C; c++) {
                float x = frame_vals[c];
                for (size_t s = 0; s < S; s++) {
                    if (!setup->active[s]) continue;
                    vdsp_biquadm_sec_t *sec = &setup->secs[s * C + c];
                    const float y = fmaf(sec->b0, x, sec->z1);
                    sec->z1 = fmaf(-sec->a1, y, fmaf(sec->b1, x, sec->z2));
                    sec->z2 = fmaf(sec->b2, x, -sec->a2 * y);
                    sec->x2 = sec->x1;
                    sec->x1 = x;
                    sec->y2 = sec->y1;
                    sec->y1 = y;
                    x = y;
                }
                frame_vals[c] = x;
            }
            for (size_t c = 0; c < C; c++) {
                Y[c][out_off] = frame_vals[c];
            }
        }
    }

}


typedef struct {
    double x1, x2, y1, y2;
} biquadmDelayD;

typedef struct {
    double coefficients[5];
    biquadmDelayD delay;
} biquadmSectionD;

struct vDSP_biquadm_SetupStructD {
    size_t sections, channels;
    biquadmSectionD *filters;
    double *frame;
};

vDSP_biquadm_SetupD vDSP_biquadm_CreateSetupD(const double *coeffs, vDSP_Length sections, vDSP_Length channels)
{
    if (!coeffs || sections == 0 || channels == 0 ||
        sections > SIZE_MAX / channels / sizeof(biquadmSectionD))
        return NULL;

    const size_t count = sections * channels;
    vDSP_biquadm_SetupD setup = calloc(1, sizeof(*setup));
    if (!setup)
        return NULL;

    setup->filters = calloc(count, sizeof(*setup->filters));
    setup->frame = malloc(channels * sizeof(*setup->frame));
    if (!setup->filters || !setup->frame) {
        vDSP_biquadm_DestroySetupD(setup);
        return NULL;
    }

    setup->sections = sections;
    setup->channels = channels;
    for (size_t i = 0; i < count; ++i)
        memcpy(setup->filters[i].coefficients, coeffs + 5 * i, sizeof(setup->filters[i].coefficients));
    return setup;
}

void vDSP_biquadm_DestroySetupD(vDSP_biquadm_SetupD setup)
{
    if (setup) {
        free(setup->filters);
        free(setup->frame);
        free(setup);
    }
}

void vDSP_biquadm_ResetStateD(vDSP_biquadm_SetupD setup)
{
    if (!setup)
        return;
    const size_t count = setup->sections * setup->channels;
    for (size_t i = 0; i < count; ++i)
        setup->filters[i].delay = (biquadmDelayD){0};
}

void vDSP_biquadm_CopyStateD(vDSP_biquadm_SetupD dest, const struct vDSP_biquadm_SetupStructD *src)
{
    if (!dest || !src || dest->sections != src->sections || dest->channels != src->channels)
        return;
    const size_t count = dest->sections * dest->channels;
    for (size_t i = 0; i < count; ++i)
        dest->filters[i].delay = src->filters[i].delay;
}

void vDSP_biquadmD(vDSP_biquadm_SetupD setup, const double * *input, vDSP_Stride inputStride, double * *output, vDSP_Stride outputStride, vDSP_Length n)
{
    if (!setup || !input || !output)
        return;

    for (vDSP_Length i = 0; i < n; ++i) {
        const vDSP_Stride read = (vDSP_Stride)i * inputStride;
        const vDSP_Stride write = (vDSP_Stride)i * outputStride;
        // Read a complete frame before emitting any channel of the result.
        for (size_t c = 0; c < setup->channels; ++c)
            setup->frame[c] = input[c][read];

        for (size_t c = 0; c < setup->channels; ++c) {
            double sample = setup->frame[c];
            for (size_t s = 0; s < setup->sections; ++s) {
                biquadmSectionD *filter = &setup->filters[s * setup->channels + c];
                const double *co = filter->coefficients;
                biquadmDelayD *delay = &filter->delay;
                const double result = co[0] * sample + co[1] * delay->x1 + co[2] * delay->x2
                    - co[3] * delay->y1 - co[4] * delay->y2;
                *delay = (biquadmDelayD){sample, delay->x1, result, delay->y1};
                sample = result;
            }
            output[c][write] = sample;
        }
    }
}
