/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// The ARGB to YpCbCr conversions of the SDK's vImage Conversion.h and their info generator. Arithmetic, errors, flags
// and geometry follow guest probes G-XM60, G-XM66 and G-XM68 (Apple's library called in a Darling guest, arm64 only;
// x86_64 is assumed to match). Where Apple's library crashes on NULL, the error is kvImageNullPointerArgument.
//
// The generator's differences from Apple:
// - ARGB types that are not in vImageARGBType (-1, 3) and the YpCbCr type 15 are unsupported; Apple accepts them;
// - which pixel ranges and matrices Apple refuses is only known from samples. Here the biases and range maxima must lie
//   within the codes of the destination depth, with no negative span, and the matrix entries in -4...4. NaN entries
//   pass and count as 0 (Apple's results show that only through 444AYpCbCr8), and zero spans pass, as on Apple. That
//   negative biases are refused is an inference;
// - a refused call leaves outInfo as it was; Apple writes to it in some of them.

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

#define RGB_TO_YPCBCR_MAGIC 0x52475931u

typedef struct {
    uint32_t magic;
    vImage_YpCbCrPixelRange range;
    vImage_ARGBToYpCbCrMatrix matrix;
} Info;

_Static_assert(sizeof(Info) <= sizeof(((vImage_ARGBToYpCbCr *)0)->opaque), "Info exceeds the opaque storage");

// 0 for a type that does not exist.
static int ypcbcr_depth(vImageYpCbCrType type) {
    switch (type) {
        case kvImage422CbYpCrYp8:
        case kvImage422YpCbYpCr8:
        case kvImage422CbYpCrYp8_AA8:
        case kvImage420Yp8_Cb8_Cr8:
        case kvImage420Yp8_CbCr8:
        case kvImage444AYpCbCr8:
        case kvImage444CrYpCb8:
        case kvImage444CbYpCrA8:
            return 8;
        case kvImage444CrYpCb10:
        case kvImage422CrYpCbYpCbYpCbYpCrYpCrYp10:
            return 10;
        case kvImage422CbYpCrYp16:
        case kvImage444AYpCbCr16:
            return 16;
        default:
            return 0;
    }
}

// NaN entries become 0. False for a range or matrix that the generator refuses; top is the largest code. It also keeps
// the converters' arithmetic in bounds for an info that someone else filled in.
static bool is_valid_info(vImage_YpCbCrPixelRange r, vImage_ARGBToYpCbCrMatrix *matrix, int32_t top) {
    float m[8];
    memcpy(m, matrix, sizeof(m));
    for (int i = 0; i < 8; i++) {
        if (isnan(m[i]))
            m[i] = 0;
        if (m[i] < -4 || m[i] > 4)
            return false;
    }
    memcpy(matrix, m, sizeof(m));
    return r.Yp_bias >= 0 && r.CbCr_bias >= 0 && r.YpRangeMax <= top && r.CbCrRangeMax <= top &&
           r.YpRangeMax >= r.Yp_bias && r.CbCrRangeMax >= r.CbCr_bias;
}

vImage_Error vImageConvert_ARGBToYpCbCr_GenerateConversion(const vImage_ARGBToYpCbCrMatrix *matrix,
        const vImage_YpCbCrPixelRange *pixelRange, vImage_ARGBToYpCbCr *outInfo, vImageARGBType inARGBType,
        vImageYpCbCrType outYpCbCrType, vImage_Flags flags) {
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | kvImagePrintDiagnosticsToConsole))
        return kvImageUnknownFlagsBit;
    if (!matrix || !pixelRange || !outInfo)
        return kvImageNullPointerArgument;

    // The order is that of the YpCbCr to ARGB generator: the YpCbCr type, the range and matrix, the pair of types.
    const int depth = ypcbcr_depth(outYpCbCrType);
    if (!depth)
        return kvImageUnsupportedConversion;
    Info info = { RGB_TO_YPCBCR_MAGIC, *pixelRange, *matrix };
    if (!is_valid_info(info.range, &info.matrix, (1 << depth) - 1))
        return kvImageInvalidParameter;
    if (inARGBType != kvImageARGB8888 && !(depth == 10 && inARGBType == kvImageARGB16Q12) &&
        !(depth == 16 && inARGBType == kvImageARGB16U))
        return kvImageUnsupportedConversion;

    memset(outInfo->opaque, 0, sizeof(outInfo->opaque));
    memcpy(outInfo->opaque, &info, sizeof(info));
    return kvImageNoError;
}

// ---- arithmetic ----

// x / 2^bits, to nearest with ties upwards.
static inline int64_t shift_round(int64_t x, int bits) {
    return (x + ((int64_t)1 << (bits - 1))) >> bits;
}

// The upper limit is tested first: with reversed limits, a value above it gives it and any other the lower one. The
// probe shows this for 8 bits.
static inline int32_t clamp_range(int64_t value, int32_t low, int32_t high, int32_t top) {
    if (value > high)
        value = high;
    else if (value < low)
        value = low;
    return value < 0 ? 0 : value > top ? top : (int32_t)value;
}

static inline int64_t q15(float value) {
    return lrintf(value * 32768.0f);
}

typedef struct {
    int32_t a, y, cb, cr;
} Sample;

// 8-bit results. The direct kernel multiplies by the range scaled matrix. The difference kernel (4:4:4 only) makes a
// full range luma first and takes chroma from B - luma and R - luma, using m[0], m[1], m[2] and m[5] alone.
typedef struct {
    int64_t k[9];                       // direct: Y, Cb and Cr rows
    bool difference;
    int64_t luma[3], sy, scb, scr;
} Kernel8;

// Apple takes the difference kernel where the matrix is a luma and difference matrix whose chroma scales fit int16.
// Inferred: the tolerance (the probe puts it between 1e-4 and 1e-3), that each entry and the luma sum are compared one
// by one, and that the two probed consistent matrices go to the direct kernel because of their scale rather than
// because their B_Cb_R_Cr is not 0.5. The luma sum is compared too. No probe line needs that: it is ours, and keeps a
// matrix with consistent chroma and another sum on the direct kernel.
static bool is_difference_matrix(const float m[8]) {
    const float kr = m[0], kg = m[1], kb = m[2], scale = m[5];
    const float expected[4] = { -scale * kr / (1 - kb), -scale * kg / (1 - kb),
                                -scale * kg / (1 - kr), -scale * kb / (1 - kr) };
    const float actual[4] = { m[3], m[4], m[6], m[7] };
    for (int i = 0; i < 4; i++)
        if (!(fabsf(actual[i] - expected[i]) <= 5e-4f))
            return false;
    return fabsf(kr + kg + kb - 1) <= 5e-4f;
}

static void setup8(Kernel8 *k, const Info *info) {
    float m[8];
    memcpy(m, &info->matrix, sizeof(m));
    const float sy = (float)((double)info->range.YpRangeMax - info->range.Yp_bias) / 255.0f;
    const float sc = (float)(2 * ((double)info->range.CbCrRangeMax - info->range.CbCr_bias)) / 255.0f;
    for (int i = 0; i < 9; i++) {
        static const int entry[9] = { 0, 1, 2, 3, 4, 5, 5, 6, 7 };
        k->k[i] = q15(m[entry[i]] * (i < 3 ? sy : sc));
    }
    const float scb = m[5] / (1 - m[2]) * sc, scr = m[5] / (1 - m[0]) * sc;
    k->difference = is_difference_matrix(m) && fabsf(scb * 32768.0f) <= INT16_MAX && fabsf(scr * 32768.0f) <= INT16_MAX;
    if (!k->difference)
        return;
    for (int i = 0; i < 3; i++)
        k->luma[i] = q15(m[i]);
    // Ours: the luma scale saturates like an int16 coefficient. Beyond a full range, where that changes nothing, it
    // matters only for an info made for a deeper type, with a wide luma and a narrow chroma range.
    k->sy = q15(sy) < INT16_MAX ? q15(sy) : INT16_MAX;
    k->scb = q15(scb);
    k->scr = q15(scr);
}

// The sum of one channel over the pixels, times its coefficient: each product is rounded on its own.
static inline int64_t dot(const int64_t k[3], const int32_t rgb[3], int bits) {
    return shift_round(rgb[0] * k[0], bits) + shift_round(rgb[1] * k[1], bits) + shift_round(rgb[2] * k[2], bits);
}

// One chroma sample of the direct kernel from the sum of 2^lg pixels. Its accumulator is int16 and wraps, as Apple's.
static int32_t chroma8(const int64_t k[3], const int32_t sum[3], int lg, const vImage_YpCbCrPixelRange *r,
                       int32_t low, int32_t high) {
    const int q = 5 + lg;
    int64_t acc = dot(k, sum, 10) + ((int64_t)r->CbCr_bias << q);
    acc = ((acc + 32768) & 65535) - 32768;
    return clamp_range(shift_round(acc, q), low, high, 255);
}

// count pixels (1, 2 or 4) sharing one chroma sample.
static void convert8(const Kernel8 *k, const vImage_YpCbCrPixelRange *range, bool clamped, int count,
                     const int32_t argb[][4], Sample out[]) {
    vImage_YpCbCrPixelRange r = *range;
    if (!clamped) {
        r.YpMin = r.CbCrMin = 0;
        r.YpMax = r.CbCrMax = 255;
    }
    const bool difference = k->difference && count == 1;
    int32_t sum[3] = { 0, 0, 0 };
    for (int i = 0; i < count; i++) {
        const int32_t *rgb = argb[i] + 1;
        for (int c = 0; c < 3; c++)
            sum[c] += rgb[c];
        out[i].a = argb[i][0];
        const int64_t luma = difference ? shift_round(dot(k->luma, rgb, 10) * k->sy, 15) : dot(k->k, rgb, 10);
        out[i].y = clamp_range(shift_round(luma + (int64_t)r.Yp_bias * 32, 5), r.YpMin, r.YpMax, 255);
    }
    if (difference) {
        const int64_t luma = dot(k->luma, sum, 10), bias = (int64_t)r.CbCr_bias * 32;
        out[0].cb = clamp_range(shift_round(shift_round((sum[2] * 32 - luma) * k->scb, 15) + bias, 5),
                                r.CbCrMin, r.CbCrMax, 255);
        out[0].cr = clamp_range(shift_round(shift_round((sum[0] * 32 - luma) * k->scr, 15) + bias, 5),
                                r.CbCrMin, r.CbCrMax, 255);
    } else {
        const int lg = count == 4 ? 2 : count == 2;
        out[0].cb = chroma8(k->k + 3, sum, lg, &r, r.CbCrMin, r.CbCrMax);
        out[0].cr = chroma8(k->k + 6, sum, lg, &r, r.CbCrMin, r.CbCrMax);
    }
}

// 10-bit results: the direct matrix for every matrix, in fixed point with M the source's white.
static void setup10(int64_t k[9], const Info *info, bool q12) {
    float m[8];
    memcpy(m, &info->matrix, sizeof(m));
    const double sy = (double)info->range.YpRangeMax - info->range.Yp_bias;
    const double sc = 2 * ((double)info->range.CbCrRangeMax - info->range.CbCr_bias);
    static const int entry[9] = { 0, 1, 2, 3, 4, 5, 5, 6, 7 };
    for (int i = 0; i < 9; i++)
        k[i] = lrint((double)m[entry[i]] * (i < 3 ? sy : sc) / (q12 ? 4096 : 255) * (q12 ? 131072 : 32768));
}

// ARGB8888 sources: no clamping to the range, the low 10 bits are kept.
static int32_t from8_to10(const int64_t k[3], const int32_t rgb[3], int32_t bias, int bits) {
    return (int32_t)(shift_round(dot(k, rgb, 10) + ((int64_t)bias << bits), bits) & 1023);
}

// count is 1 (444CrYpCb10) or 2 (a v210 chroma pair). Of ARGB16Q12 sources, once rounds one accumulator and otherwise
// each product is rounded on its own.
static void convert10(const int64_t k[9], const vImage_YpCbCrPixelRange *r, bool q12, int count, bool once,
                      const int32_t argb[][4], Sample out[]) {
    const int lg = count - 1;
    int32_t sum[3] = { 0, 0, 0 };
    for (int i = 0; i < count; i++) {
        const int32_t *rgb = argb[i] + 1;
        for (int c = 0; c < 3; c++)
            sum[c] += rgb[c];
        out[i].a = 0;
        if (!q12) {
            out[i].y = from8_to10(k, rgb, r->Yp_bias, 5);
        } else {
            const int64_t y = once
                ? shift_round(rgb[0] * k[0] + rgb[1] * k[1] + rgb[2] * k[2] + (int64_t)r->Yp_bias * 131072, 17)
                : shift_round(dot(k, rgb, 15) + (int64_t)r->Yp_bias * 4, 2);
            out[i].y = clamp_range(y, r->YpMin, r->YpMax, 1023);
        }
    }
    for (int c = 0; c < 2; c++) {
        const int64_t *row = k + 3 + 3 * c;
        int32_t value;
        if (!q12) {
            value = from8_to10(row, sum, r->CbCr_bias, 5 + lg);
        } else {
            const int64_t chroma = once
                ? shift_round(sum[0] * row[0] + sum[1] * row[1] + sum[2] * row[2] +
                              (int64_t)r->CbCr_bias * ((int64_t)131072 << lg), 17 + lg)
                : shift_round(dot(row, sum, 15) + (int64_t)r->CbCr_bias * 4, 2);
            value = clamp_range(chroma, r->CbCrMin, r->CbCrMax, 1023);
        }
        *(c ? &out[0].cr : &out[0].cb) = value;
    }
}

// 16-bit results, in single precision: c are the range scaled coefficients of the Y, Cb and Cr rows.
static void setup16(float c[9], const Info *info, float white) {
    float m[8];
    memcpy(m, &info->matrix, sizeof(m));
    const float sy = (float)((double)info->range.YpRangeMax - info->range.Yp_bias) / white;
    const float sc = (float)(2 * ((double)info->range.CbCrRangeMax - info->range.CbCr_bias)) / white;
    static const int entry[9] = { 0, 1, 2, 3, 4, 5, 5, 6, 7 };
    for (int i = 0; i < 9; i++)
        c[i] = m[entry[i]] * (i < 3 ? sy : sc);
}

static int32_t finish16(float sum, int32_t bias, int32_t low, int32_t high) {
    return clamp_range(lrintf(sum + (float)bias), low, high, 65535);
}

// The order of the terms is Apple's: other orders give other roundings.
static int32_t luma16(const float c[9], const vImage_YpCbCrPixelRange *r, float red, float green, float blue) {
    const float sum = fmaf(green, c[1], fmaf(red, c[0], blue * c[2]));
    return finish16(sum, r->Yp_bias, r->YpMin, r->YpMax);
}

static void chroma16(const float c[9], const vImage_YpCbCrPixelRange *r, float red, float green, float blue,
                     Sample *out) {
    const float cb = fmaf(blue, c[5], fmaf(red, c[3], green * c[4]));
    const float cr = fmaf(red, c[6], fmaf(green, c[7], blue * c[8]));
    out->cb = finish16(cb, r->CbCr_bias, r->CbCrMin, r->CbCrMax);
    out->cr = finish16(cr, r->CbCr_bias, r->CbCrMin, r->CbCrMax);
}

// ARGB16UTo422CbYpCrYp16: chroma of the exact average of the two pixels.
static void convert_v216_from16(const float c[9], const vImage_YpCbCrPixelRange *r, const int32_t argb[][4],
                                Sample out[]) {
    for (int i = 0; i < 2; i++)
        out[i] = (Sample){ 0, luma16(c, r, argb[i][1], argb[i][2], argb[i][3]), 0, 0 };
    chroma16(c, r, (float)(argb[0][1] + argb[1][1]) * 0.5f, (float)(argb[0][2] + argb[1][2]) * 0.5f,
             (float)(argb[0][3] + argb[1][3]) * 0.5f, &out[0]);
}

// ARGB8888To422CbYpCrYp16 differs from the other 16-bit conversions: Cr takes its terms in the order G, B, R, and the
// bias is added after rounding, where rounding the sum with the bias would round twice.
static int32_t finish_v216_from8(float sum, int32_t bias, int32_t low, int32_t high) {
    return clamp_range((int64_t)lrintf(sum) + bias, low, high, 65535);
}

static void convert_v216_from8(const float c[9], const vImage_YpCbCrPixelRange *r, const int32_t argb[][4],
                               Sample out[]) {
    for (int i = 0; i < 2; i++) {
        const float y = fmaf(argb[i][2], c[1], fmaf(argb[i][1], c[0], argb[i][3] * c[2]));
        out[i] = (Sample){ 0, finish_v216_from8(y, r->Yp_bias, r->YpMin, r->YpMax), 0, 0 };
    }
    const float red = (float)(argb[0][1] + argb[1][1]) * 0.5f, green = (float)(argb[0][2] + argb[1][2]) * 0.5f,
                blue = (float)(argb[0][3] + argb[1][3]) * 0.5f;
    const float cb = fmaf(blue, c[5], fmaf(red, c[3], green * c[4]));
    const float cr = fmaf(red, c[6], fmaf(blue, c[8], green * c[7]));
    out[0].cb = finish_v216_from8(cb, r->CbCr_bias, r->CbCrMin, r->CbCrMax);
    out[0].cr = finish_v216_from8(cr, r->CbCr_bias, r->CbCrMin, r->CbCrMax);
}
