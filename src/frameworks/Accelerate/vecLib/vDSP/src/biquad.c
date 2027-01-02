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

#pragma STDC FP_CONTRACT OFF

#include <vDSP/vDSP.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

/* =========================================================================
 * 2. Bit-exact vDSP_biquad (CreateSetup / DestroySetup / biquad)
 * =========================================================================
 *
 * Discovered structure via black-box probing:
 *   - Delay buffer has 2*M + 2 floats:
 *       Delay[0] = x[-2], Delay[1] = x[-1]
 *       Delay[2*m + 2] = y_m[-2], Delay[2*m + 3] = y_m[-1]
 *   - Setup precomputes per-section float32 coefficients + 4-wide impulse
 *     response factors H1..H3 and state-transition tables C1[0..3], C2[0..3]
 *     in double precision, then rounds each to float32.
 *   - Dispatch:
 *       If IX != 1 || IY != 1 || N < 4 || ((uintptr_t)Y & 3) != 0: scalar FMA path.
 *       Else: align Y to 16 bytes with pro = (4 - (((uintptr_t)Y >> 2) & 3)) & 3
 *             scalar FMA samples, then process 4-sample blocks (pure non-FMA
 *             mul/add, section-by-section per block), then 0..3 scalar FMA tail.
 */

typedef struct {
    float b0, b1, b2;
    float na1, na2;
    float H1, H2, H3;
    float C1[4];
    float C2[4];
} vdsp_biquad_sec_t;

struct vDSP_biquad_SetupStruct {
    size_t          M;
    vdsp_biquad_sec_t sec[];
};

static void vdsp_biquad_set_sections(vdsp_biquad_sec_t *secs, const double *coeffs, size_t M)
{
    for (size_t m = 0; m < M; m++) {
        const double *c = coeffs + m * 5;
        double a1 = c[3];
        double a2 = c[4];
        double hd[5];
        hd[0] = 1.0;
        hd[1] = -a1;
        hd[2] = -a1 * hd[1] - a2 * hd[0];
        hd[3] = -a1 * hd[2] - a2 * hd[1];
        hd[4] = -a1 * hd[3] - a2 * hd[2];

        vdsp_biquad_sec_t *sec = &secs[m];
        sec->b0  = (float)c[0];
        sec->b1  = (float)c[1];
        sec->b2  = (float)c[2];
        sec->na1 = (float)(-a1);
        sec->na2 = (float)(-a2);
        sec->H1  = (float)hd[1];
        sec->H2  = (float)hd[2];
        sec->H3  = (float)hd[3];
        for (int k = 0; k < 4; k++) {
            sec->C1[k] = (float)hd[k + 1];
            sec->C2[k] = (float)(-a2 * hd[k]);
        }
    }
}

vDSP_biquad_Setup vDSP_biquad_CreateSetup(
    const double *coeffs,
    vDSP_Length   M)
{
    if (!coeffs || M == 0) return NULL;
    size_t sz = sizeof(struct vDSP_biquad_SetupStruct) + M * sizeof(vdsp_biquad_sec_t);
    struct vDSP_biquad_SetupStruct *s = (struct vDSP_biquad_SetupStruct *)malloc(sz);
    if (!s) return NULL;
    s->M = M;
    vdsp_biquad_set_sections(s->sec, coeffs, M);
    return s;
}

/* The coefficients are the only thing in a setup; the filter's state is in the caller's Delay buffer, which keeps
 * its meaning under new coefficients, so a filter in use goes on from its past samples. As everywhere in vDSP, a
 * call must not run while another thread is filtering with the same setup.
 * GUESS: a range that does not lie inside the setup changes nothing. */
void vDSP_biquad_SetCoefficientsDouble(
    vDSP_biquad_Setup setup,
    const double     *coeffs,
    vDSP_Length       start_sec,
    vDSP_Length       nsec)
{
    if (!setup || !coeffs || start_sec > setup->M || nsec > setup->M - start_sec) return;
    vdsp_biquad_set_sections(setup->sec + start_sec, coeffs, nsec);
}

void vDSP_biquad_DestroySetup(vDSP_biquad_Setup setup) {
    free(setup);
}

static inline void vdsp_biquad_scalar_step(
    const struct vDSP_biquad_SetupStruct *s,
    float                                   *Delay,
    float                                    x,
    float                                   *y_out)
{
    size_t M = s->M;
    float xm2 = Delay[0];
    float xm1 = Delay[1];
    Delay[0] = xm1;
    Delay[1] = x;

    float v = x;
    float prev_m2 = xm2;
    float prev_m1 = xm1;

    for (size_t m = 0; m < M; m++) {
        const vdsp_biquad_sec_t *sec = &s->sec[m];
        float ym2 = Delay[2 * m + 2];
        float ym1 = Delay[2 * m + 3];
        float y = fmaf(sec->na2, ym2,
                  fmaf(sec->na1, ym1,
                  fmaf(sec->b2,  prev_m2,
                  fmaf(sec->b0,  v, sec->b1 * prev_m1))));
        Delay[2 * m + 2] = ym1;
        Delay[2 * m + 3] = y;
        prev_m2 = ym2;
        prev_m1 = ym1;
        v = y;
    }
    *y_out = v;
}

void vDSP_biquad(
    const struct vDSP_biquad_SetupStruct * setup,
    float               *Delay,
    const float         *X,
    vDSP_Stride          IX,
    float               *Y,
    vDSP_Stride          IY,
    vDSP_Length          N)
{
    if (!setup || !Delay || !X || !Y || N == 0 || setup->M == 0) return;

    if (IX != 1 || IY != 1 || N < 4 || (((uintptr_t)Y & 3u) != 0u)) {
        for (size_t i = 0; i < N; i++) {
            float y;
            vdsp_biquad_scalar_step(setup, Delay, X[(long)i * IX], &y);
            Y[(long)i * IY] = y;
        }
        return;
    }

    /* Prologue: align Y to 16-byte boundary using scalar FMA steps */
    size_t pro = (4u - (size_t)(((uintptr_t)Y >> 2) & 3u)) & 3u;
    size_t pos = 0;
    for (; pos < pro; pos++) {
        vdsp_biquad_scalar_step(setup, Delay, X[pos], &Y[pos]);
    }

    /* Main 4-sample vector blocks (pure non-FMA mul + add, cascaded section-by-section) */
    size_t M = setup->M;
    while (pos + 4 <= N) {
        float v0 = X[pos + 0];
        float v1 = X[pos + 1];
        float v2 = X[pos + 2];
        float v3 = X[pos + 3];

        float prev_m2 = Delay[0];
        float prev_m1 = Delay[1];
        Delay[0] = v2;
        Delay[1] = v3;

        for (size_t m = 0; m < M; m++) {
            const vdsp_biquad_sec_t *sec = &setup->sec[m];
            float b0 = sec->b0, b1 = sec->b1, b2 = sec->b2;
            float H1 = sec->H1, H2 = sec->H2, H3 = sec->H3;
            float ym2 = Delay[2 * m + 2];
            float ym1 = Delay[2 * m + 3];

            float w0 = (b1 * prev_m1 + b2 * prev_m2) + b0 * v0;
            float w1 = (b1 * v0      + b2 * prev_m1) + b0 * v1;
            float w2 = (b1 * v1      + b2 * v0)      + b0 * v2;
            float w3 = (b1 * v2      + b2 * v1)      + b0 * v3;

            float y0 = (w0 + sec->C2[0] * ym2) + (sec->C1[0] * ym1);
            float y1 = (w1 + sec->C1[1] * ym1) + (H1 * w0 + sec->C2[1] * ym2);
            float y2 = ((w2 + H2 * w0) + sec->C2[2] * ym2) + (H1 * w1 + sec->C1[2] * ym1);
            float y3 = ((w3 + H2 * w1) + sec->C1[3] * ym1) + ((H1 * w2 + H3 * w0) + sec->C2[3] * ym2);

            Delay[2 * m + 2] = y2;
            Delay[2 * m + 3] = y3;

            prev_m2 = ym2;
            prev_m1 = ym1;
            v0 = y0;
            v1 = y1;
            v2 = y2;
            v3 = y3;
        }

        Y[pos + 0] = v0;
        Y[pos + 1] = v1;
        Y[pos + 2] = v2;
        Y[pos + 3] = v3;
        pos += 4;
    }

    /* Epilogue: remaining 0..3 samples via scalar FMA steps */
    for (; pos < N; pos++) {
        vdsp_biquad_scalar_step(setup, Delay, X[pos], &Y[pos]);
    }
}

/* ========================================================================= */
/* 2. vDSP_biquadD                                                        */
/*                                                                           */
/* Discovered black-box structure:                                           */
/*   - Section-by-section DF-I cascade using Delay[2*m..2*m+1] = (x2, x1)    */
/*     for section m and Delay[2*M..2*M+1] = (y2, y1) of the final section.  */
/*   - Global stride dispatch: fast path enabled iff IX == 1 && IY == 1.     */
/*   - Setup precomputes 4-sample lookahead pole-response constants from     */
/*     (a1, a2) using pow(a1, 3.0) and pow(a1, 4.0):                         */
/*       c1[0] = -a1                                                         */
/*       c1[1] = a1*a1 - a2                                                  */
/*       c1[2] = fma(2*a1, a2, -pow(a1, 3.0))                                */
/*       c1[3] = fma(-3*a1*a1, a2, pow(a1, 4.0) + a2*a2)                     */
/*       c2[0] = -a2                                                         */
/*       c2[1] = a1*a2                                                       */
/*       c2[2] = fma(-a1*a1, a2, a2*a2)                                      */
/*       c2[3] = fma(pow(a1, 3.0), a2, -2*a1*a2*a2)                          */
/*   - Scalar DF-I step (used for N < 4, non-unit strides, alignment         */
/*     prologue, and N % 4 tail):                                            */
/*       y = fma(-a2, y2, fma(-a1, y1, fma(b2, x2, fma(b0, x0, b1*x1))))     */
/*   - Fast path (IX == 1 && IY == 1 && N >= 4):                             */
/*     * 16-byte alignment prologue on Y: if ((uintptr_t)Y & 15) != 0, run   */
/*       1 scalar DF-I sample first.                                         */
/*     * 4-sample lookahead block loop (while i + 4 <= N):                   */
/*       - Non-FMA FIR: ff[k] = (b1*x[k-1] + b2*x[k-2]) + b0*x[k]            */
/*       - Even/odd FMA state-propagation + feedforward lookahead:           */
/*         Y[0] = fma(c2[0], y2, ff0)                 + fma(c1[0], y1, 0.0)  */
/*         Y[1] = fma(c2[1], y2, c1[0]*ff0)           + fma(c1[1], y1, ff1)  */
/*         Y[2] = (fma(c2[2], y2, c1[1]*ff0) + ff2)   + (fma(c1[2], y1,      */
/*                                                           c1[0]*ff1)+0.0) */
/*         Y[3] = (fma(c2[3], y2, c1[2]*ff0) + c1[0]*ff2)                    */
/*              + (fma(c1[3], y1, c1[1]*ff1) + ff3)                          */
/*     * Scalar DF-I tail for remaining 0..3 samples.                        */
/* ========================================================================= */

typedef struct {
    double b0, b1, b2, a1, a2;
    double c1[4];
    double c2[4];
} vdsp_biquad_sec_d_t;

struct vDSP_biquad_SetupStructD {
    size_t         num_sections;
    vdsp_biquad_sec_d_t *secs;
};

vDSP_biquad_SetupD vDSP_biquad_CreateSetupD(
    const double *Coefficients,
    vDSP_Length   M)
{
    if (M > 0 && !Coefficients) {
        return NULL;
    }
    struct vDSP_biquad_SetupStructD *st =
        (struct vDSP_biquad_SetupStructD *)calloc(1, sizeof(*st));
    if (!st) {
        return NULL;
    }
    st->num_sections = M;
    if (M == 0) {
        st->secs = NULL;
        return st;
    }
    st->secs = (vdsp_biquad_sec_d_t *)calloc(M, sizeof(vdsp_biquad_sec_d_t));
    if (!st->secs) {
        free(st);
        return NULL;
    }
    for (size_t m = 0; m < M; m++) {
        const double *p = Coefficients + m * 5;
        vdsp_biquad_sec_d_t *s = &st->secs[m];
        const double a1 = p[3];
        const double a2 = p[4];
        const double a1_2 = a1 * a1;
        const double a2_2 = a2 * a2;
        const double p3 = pow(a1, 3.0);
        const double p4 = pow(a1, 4.0);

        s->b0 = p[0];
        s->b1 = p[1];
        s->b2 = p[2];
        s->a1 = a1;
        s->a2 = a2;

        s->c1[0] = -a1;
        s->c1[1] = a1_2 - a2;
        s->c1[2] = fma(2.0 * a1, a2, -p3);
        s->c1[3] = fma(-3.0 * a1_2, a2, p4 + a2_2);

        s->c2[0] = -a2;
        s->c2[1] = a1 * a2;
        s->c2[2] = fma(-a1_2, a2, a2_2);
        s->c2[3] = fma(p3, a2, -2.0 * a1 * a2_2);
    }
    return st;
}

void vDSP_biquad_DestroySetupD(vDSP_biquad_SetupD Setup) {
    if (!Setup) {
        return;
    }
    free(Setup->secs);
    free(Setup);
}

static inline double vdsp_biquadD_scalar_step(
    const vdsp_biquad_sec_d_t *s,
    double x0, double x1, double x2,
    double y1, double y2)
{
    double y = s->b1 * x1;
    y = fma(s->b0, x0, y);
    y = fma(s->b2, x2, y);
    y = fma(-s->a1, y1, y);
    y = fma(-s->a2, y2, y);
    return y;
}

static void vdsp_biquadD_section(
    const vdsp_biquad_sec_d_t *s,
    double *dx2, double *dx1, double *dy2, double *dy1,
    const double *X, vDSP_Stride IX,
    double *Y, vDSP_Stride IY,
    size_t N, int allow_vec)
{
    double x2 = *dx2;
    double x1 = *dx1;
    double y2 = *dy2;
    double y1 = *dy1;
    size_t i = 0;

    if (allow_vec && N >= 4) {
        if ((((uintptr_t)Y) & 15u) != 0) {
            const double x0 = X[0];
            const double y0 = vdsp_biquadD_scalar_step(s, x0, x1, x2, y1, y2);
            Y[0] = y0;
            x2 = x1;
            x1 = x0;
            y2 = y1;
            y1 = y0;
            i = 1;
        }

        const double b0 = s->b0;
        const double b1 = s->b1;
        const double b2 = s->b2;
        const double *c1 = s->c1;
        const double *c2 = s->c2;

        while (i + 4 <= N) {
            const double xb0 = X[i + 0];
            const double xb1 = X[i + 1];
            const double xb2 = X[i + 2];
            const double xb3 = X[i + 3];

            const double ff0 = (b1 * x1  + b2 * x2)  + b0 * xb0;
            const double ff1 = (b1 * xb0 + b2 * x1)  + b0 * xb1;
            const double ff2 = (b1 * xb1 + b2 * xb0) + b0 * xb2;
            const double ff3 = (b1 * xb2 + b2 * xb1) + b0 * xb3;

            const double o0 = fma(c1[0], y1, 0.0);
            const double e0 = fma(c2[0], y2, ff0);
            const double o1 = fma(c1[1], y1, ff1);
            const double e1 = fma(c2[1], y2, c1[0] * ff0);
            const double o2 = fma(c1[2], y1, c1[0] * ff1) + 0.0;
            const double e2 = fma(c2[2], y2, c1[1] * ff0) + ff2;
            const double o3 = fma(c1[3], y1, c1[1] * ff1) + ff3;
            const double e3 = fma(c2[3], y2, c1[2] * ff0) + c1[0] * ff2;

            const double yb0 = e0 + o0;
            const double yb1 = e1 + o1;
            const double yb2 = e2 + o2;
            const double yb3 = e3 + o3;

            Y[i + 0] = yb0;
            Y[i + 1] = yb1;
            Y[i + 2] = yb2;
            Y[i + 3] = yb3;

            x2 = xb2;
            x1 = xb3;
            y2 = yb2;
            y1 = yb3;
            i += 4;
        }
    }

    for (; i < N; i++) {
        const double x0 = X[(long)i * IX];
        const double y0 = vdsp_biquadD_scalar_step(s, x0, x1, x2, y1, y2);
        Y[(long)i * IY] = y0;
        x2 = x1;
        x1 = x0;
        y2 = y1;
        y1 = y0;
    }

    *dx2 = x2;
    *dx1 = x1;
    *dy2 = y2;
    *dy1 = y1;
}

void vDSP_biquadD(
    const struct vDSP_biquad_SetupStructD * Setup,
    double               *Delay,
    const double         *X,
    vDSP_Stride           IX,
    double               *Y,
    vDSP_Stride           IY,
    vDSP_Length           N)
{
    if (!Setup || !Delay || !X || !Y || N == 0 || Setup->num_sections == 0) {
        return;
    }

    const size_t M = Setup->num_sections;
    const int allow_vec = (IX == 1 && IY == 1);

    double prev_y2 = Delay[0];
    double prev_y1 = Delay[1];

    for (size_t m = 0; m < M; m++) {
        double x2 = prev_y2;
        double x1 = prev_y1;
        double y2 = Delay[2 * m + 2];
        double y1 = Delay[2 * m + 3];
        prev_y2 = y2;
        prev_y1 = y1;

        const double *src = (m == 0) ? X : Y;
        const ptrdiff_t src_stride = (m == 0) ? IX : IY;

        vdsp_biquadD_section(&Setup->secs[m], &x2, &x1, &y2, &y1,
                           src, src_stride, Y, IY, N, allow_vec);

        Delay[2 * m + 0] = x2;
        Delay[2 * m + 1] = x1;
        if (m + 1 == M) {
            Delay[2 * m + 2] = y2;
            Delay[2 * m + 3] = y1;
        }
    }
}
