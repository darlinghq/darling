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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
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
//
// The conversions' differences from Apple:
// - Apple writes whole blocks past the pixels that the destination buffers describe, for some odd sizes and where a
//   further plane is too small for the image. Here nothing past them is written, except that v210 and V410 are written
//   in whole words, and that an odd width of 2vuy, yuvs, AA8's first plane or v216 gets the last Cr, which lies past
//   2 (v216: 4) bytes per pixel;
// - the info may have been generated for any ARGB and YpCbCr type, as Apple's converters do not check it either; with
//   another depth or ARGB type the pixels then differ from Apple's;
// - with a matrix that is no YpCbCr matrix, some 10-bit results differ. The probe used one such matrix.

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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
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

// ---- formats ----

typedef enum {
    YUV_2VUY, YUV_YUVS, YUV_A2VY, YUV_Y420_PLANAR, YUV_Y420_BIPLANAR, YUV_R408, YUV_V308, YUV_V408,
    YUV_V410, YUV_V210,
    YUV_Y416, YUV_V216
} Layout;

typedef enum { SRC_8888, SRC_16U, SRC_Q12 } Source;

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
// A group is the block of pixels that is read before any of it is written. In place, Apple's 444AYpCbCr16 shows 8
// pixels. Its 4:2:0 shows only that it reads more than 2 ahead; 8 is taken for it too.
#define READ_AHEAD 8
#define GROUP_MAX (2 * READ_AHEAD)          // two rows of them

static int group_width(Layout layout) {
    switch (layout) {
        case YUV_R408:
        case YUV_V308:
        case YUV_V408:
        case YUV_V410:
            return 1;
        case YUV_V210:
            return 6;
        case YUV_Y420_PLANAR:
        case YUV_Y420_BIPLANAR:
        case YUV_Y416:
            return READ_AHEAD;
        default:
            return 2;
    }
}

static inline void store16(uint8_t *p, int32_t value) {
    const uint16_t v = (uint16_t)value;
    memcpy(p, &v, sizeof(v));
}

static inline void store32(uint8_t *p, uint32_t value) {
    memcpy(p, &value, sizeof(value));
}

static inline uint8_t *row_of(const vImage_Buffer *buffer, size_t y) {
    return (uint8_t *)buffer->data + y * buffer->rowBytes;
}

// Writes the group at x, y. dst[0] gives the size of the image; no luma or alpha past it is written, and a sample of
// another plane only where that plane has room for it. Packing units are not split further: v210 writes each word that
// holds a field of a pixel of the image, and an odd width of 4:2:2 gets the last Cr, which lies past 2 (v216: 4) bytes
// per pixel.
static void store_group(Layout layout, const vImage_Buffer *const dst[], size_t x, size_t y, const Sample s[]) {
    const size_t width = dst[0]->width, height = dst[0]->height;
    const size_t left = width - x;                  // pixels of the image from x on, at least 1
    uint8_t *row = row_of(dst[0], y);
    switch (layout) {
        case YUV_2VUY:                              // Cb Y0 Cr Y1
        case YUV_A2VY:
        case YUV_YUVS: {                            // Y0 Cb Y1 Cr
            uint8_t *p = row + x * 2;
            const int luma = layout == YUV_YUVS ? 0 : 1, chroma = 1 - luma;
            p[chroma] = (uint8_t)s[0].cb;
            p[luma] = (uint8_t)s[0].y;
            p[chroma + 2] = (uint8_t)s[0].cr;
            if (left > 1)
                p[luma + 2] = (uint8_t)s[1].y;
            if (layout == YUV_A2VY && y < dst[1]->height)
                for (size_t i = 0; i < 2 && i < left && x + i < dst[1]->width; i++)
                    row_of(dst[1], y)[x + i] = (uint8_t)s[i].a;
            break;
        }
        case YUV_Y420_PLANAR:                       // 2 x 2 blocks, each with its chroma in its first sample
        case YUV_Y420_BIPLANAR: {
            // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
            // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
            // only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
            // Apple writes the lower row of a pair first, which shows when destination rows overlap.
            for (size_t j = 2; j-- > 0;)
                for (size_t i = 0; y + j < height && i < READ_AHEAD && i < left; i++)
                    row_of(dst[0], y + j)[x + i] = (uint8_t)s[i / 2 * 4 + 2 * j + i % 2].y;
            const size_t cy = y / 2;
            for (size_t i = 0; i < READ_AHEAD && i < left; i += 2) {
                const size_t cx = (x + i) / 2;
                const Sample *block = &s[2 * i];
                if (layout == YUV_Y420_PLANAR) {
                    if (cx < dst[1]->width && cy < dst[1]->height)
                        row_of(dst[1], cy)[cx] = (uint8_t)block->cb;
                    if (cx < dst[2]->width && cy < dst[2]->height)
                        row_of(dst[2], cy)[cx] = (uint8_t)block->cr;
                } else if (cx < dst[1]->width && cy < dst[1]->height) {
                    row_of(dst[1], cy)[2 * cx] = (uint8_t)block->cb;
                    row_of(dst[1], cy)[2 * cx + 1] = (uint8_t)block->cr;
                }
            }
            break;
        }
        case YUV_R408: {                            // A Y Cb Cr
            const uint8_t p[4] = { (uint8_t)s[0].a, (uint8_t)s[0].y, (uint8_t)s[0].cb, (uint8_t)s[0].cr };
            memcpy(row + x * 4, p, sizeof(p));
            break;
        }
        case YUV_V308: {                            // Cr Y Cb
            const uint8_t p[3] = { (uint8_t)s[0].cr, (uint8_t)s[0].y, (uint8_t)s[0].cb };
            memcpy(row + x * 3, p, sizeof(p));
            break;
        }
        case YUV_V408: {                            // Cb Y Cr A
            const uint8_t p[4] = { (uint8_t)s[0].cb, (uint8_t)s[0].y, (uint8_t)s[0].cr, (uint8_t)s[0].a };
            memcpy(row + x * 4, p, sizeof(p));
            break;
        }
        case YUV_V410:
            store32(row + x * 4, (uint32_t)s[0].cb << 2 | (uint32_t)s[0].y << 12 | (uint32_t)s[0].cr << 22);
            break;
        case YUV_V210: {                            // 6 pixels in 4 words, one chroma pair in s[0], s[2], s[4]
            const uint32_t words[4] = {
                (uint32_t)s[0].cb | (uint32_t)s[0].y << 10 | (uint32_t)s[0].cr << 20,
                (uint32_t)s[1].y | (uint32_t)s[2].cb << 10 | (uint32_t)s[2].y << 20,
                (uint32_t)s[2].cr | (uint32_t)s[3].y << 10 | (uint32_t)s[4].cb << 20,
                (uint32_t)s[4].y | (uint32_t)s[4].cr << 10 | (uint32_t)s[5].y << 20,
            };
            static const uint8_t first_pixel[4] = { 0, 1, 2, 4 };
            for (int w = 0; w < 4; w++)
                if (left > first_pixel[w])
                    store32(row + x / 6 * 16 + 4 * w, words[w]);
            break;
        }
        case YUV_Y416:                              // A Y Cb Cr
            for (size_t i = 0; i < READ_AHEAD && i < left; i++) {
                uint8_t *p = row + (x + i) * 8;
                store16(p, s[i].a);
                store16(p + 2, s[i].y);
                store16(p + 4, s[i].cb);
                store16(p + 6, s[i].cr);
            }
            break;
        case YUV_V216: {                            // Cb Y0 Cr Y1
            uint8_t *p = row + x * 4;
            store16(p, s[0].cb);
            store16(p + 2, s[0].y);
            store16(p + 4, s[0].cr);
            if (left > 1)
                store16(p + 6, s[1].y);
            break;
        }
    }
}

// The pixel at x, y in ARGB order. A pixel beyond the image repeats the last column or row.
static inline void fetch(Source source, const vImage_Buffer *src, const uint8_t map[4], size_t x, size_t y,
                         size_t width, size_t height, int32_t argb[4]) {
    x = x < width ? x : width - 1;
    y = y < height ? y : height - 1;
    const uint8_t *p = row_of(src, y) + x * (source == SRC_8888 ? 4 : 8);
    for (int i = 0; i < 4; i++) {
        if (source == SRC_8888) {
            argb[i] = p[map[i]];
        } else {
            uint16_t value;
            memcpy(&value, p + 2 * map[i], sizeof(value));
            argb[i] = source == SRC_Q12 ? (int16_t)value : value;
        }
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
// Errors in Apple's order, then the pixels. dst[0] is the plane whose size is converted.
static vImage_Error argb_to_ypcbcr(Layout layout, Source source, const vImage_Buffer *src,
        const vImage_Buffer *const dst[], int planes, const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4],
        vImage_Flags flags) {
    if (!src)
        return kvImageNullPointerArgument;
    for (int i = 0; i < planes; i++)
        if (!dst[i])
            return kvImageNullPointerArgument;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
    // As on Apple, neither rowBytes nor the sizes of the further planes are checked.
    if (dst[0]->width > src->width || dst[0]->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize | kvImagePrintDiagnosticsToConsole))
        return kvImageUnknownFlagsBit;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM60, G-XM66 and G-XM68). Tests of this file: tests/src/vimage_rgb_to_ycbcr.c.
    // The map is looked at first: 420Yp8_CbCr8 refuses a bad one without an info, where the others crash on Apple.
    uint8_t map[4] = { 0, 1, 2, 3 };
    if (permuteMap) {
        for (int i = 0; i < 4; i++) {
            if (permuteMap[i] >= 4)
                return kvImageInvalidParameter;
            map[i] = permuteMap[i];
        }
    }
    if (!info)
        return kvImageNullPointerArgument;
    Info in;
    memcpy(&in, info->opaque, sizeof(in));
    if (in.magic != RGB_TO_YPCBCR_MAGIC || !is_valid_info(in.range, &in.matrix, 65535))
        return kvImageInvalidParameter;
    const size_t width = dst[0]->width, height = dst[0]->height;
    if ((flags & kvImageGetTempBufferSize) || width == 0 || height == 0)
        return kvImageNoError;
    if (!src->data)
        return kvImageNullPointerArgument;
    for (int i = 0; i < planes; i++)
        if (!dst[i]->data)
            return kvImageNullPointerArgument;

    const vImage_YpCbCrPixelRange *range = &in.range;
    const bool deep = layout >= YUV_Y416, ten = layout == YUV_V410 || layout == YUV_V210, q12 = source == SRC_Q12;
    Kernel8 k8;
    int64_t k10[9];
    float k16[9];
    if (deep)
        setup16(k16, &in, source == SRC_8888 ? 255 : 65535);
    else if (ten)
        setup10(k10, &in, q12);
    else
        setup8(&k8, &in);

    const size_t bw = group_width(layout);
    const size_t bh = layout == YUV_Y420_PLANAR || layout == YUV_Y420_BIPLANAR ? 2 : 1;
    for (size_t y = 0; y < height; y += bh) {
        for (size_t x = 0; x < width; x += bw) {
            int32_t argb[GROUP_MAX][4];
            Sample s[GROUP_MAX];
            for (size_t j = 0; j < bh; j++)
                for (size_t i = 0; i < bw; i++)
                    fetch(source, src, map, x + i, y + j, width, height,
                          argb[bh == 1 ? i : i / 2 * 4 + 2 * j + i % 2]);        // 4:2:0 in 2 x 2 blocks
            if (layout == YUV_Y416) {
                for (size_t i = 0; i < bw; i++) {
                    s[i].a = source == SRC_8888 ? argb[i][0] * 257 : argb[i][0];
                    s[i].y = luma16(k16, range, argb[i][1], argb[i][2], argb[i][3]);
                    chroma16(k16, range, argb[i][1], argb[i][2], argb[i][3], &s[i]);
                }
            } else if (layout == YUV_V216) {
                if (source == SRC_8888)
                    convert_v216_from8(k16, range, argb, s);
                else
                    convert_v216_from16(k16, range, argb, s);
            } else if (layout == YUV_V210) {
                for (int i = 0; i < 6; i += 2)
                    convert10(k10, range, q12, 2, true, argb + i, s + i);
            } else if (layout == YUV_V410) {
                // Of ARGB16Q12, the pixels past the last full 8 of a row are rounded like v210.
                convert10(k10, range, q12, 1, x >= (width & ~(size_t)7), argb, s);
            } else {
                // 422YpCbYpCr8 ignores the range's clamping limits.
                const size_t count = bh == 2 ? 4 : bw;
                for (size_t i = 0; i < bw * bh; i += count)
                    convert8(&k8, range, layout != YUV_YUVS, (int)count, argb + i, s + i);
            }
            store_group(layout, dst, x, y, s);
        }
    }
    return kvImageNoError;
}

#define ONE_PLANE(name, layout, source) \
    vImage_Error vImageConvert_##name(const vImage_Buffer *src, const vImage_Buffer *dest, \
            const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) { \
        const vImage_Buffer *const planes[] = { dest }; \
        return argb_to_ypcbcr(layout, source, src, planes, 1, info, permuteMap, flags); \
    }

ONE_PLANE(ARGB8888To422CbYpCrYp8, YUV_2VUY, SRC_8888)
ONE_PLANE(ARGB8888To422YpCbYpCr8, YUV_YUVS, SRC_8888)
ONE_PLANE(ARGB8888To444AYpCbCr8, YUV_R408, SRC_8888)
ONE_PLANE(ARGB8888To444CrYpCb8, YUV_V308, SRC_8888)
ONE_PLANE(ARGB8888To444CbYpCrA8, YUV_V408, SRC_8888)
ONE_PLANE(ARGB8888To444CrYpCb10, YUV_V410, SRC_8888)
ONE_PLANE(ARGB16Q12To444CrYpCb10, YUV_V410, SRC_Q12)
ONE_PLANE(ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10, YUV_V210, SRC_8888)
ONE_PLANE(ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10, YUV_V210, SRC_Q12)
ONE_PLANE(ARGB8888To444AYpCbCr16, YUV_Y416, SRC_8888)
ONE_PLANE(ARGB16UTo444AYpCbCr16, YUV_Y416, SRC_16U)
ONE_PLANE(ARGB8888To422CbYpCrYp16, YUV_V216, SRC_8888)
ONE_PLANE(ARGB16UTo422CbYpCrYp16, YUV_V216, SRC_16U)

vImage_Error vImageConvert_ARGB8888To422CbYpCrYp8_AA8(const vImage_Buffer *src, const vImage_Buffer *dest,
        const vImage_Buffer *destA, const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) {
    const vImage_Buffer *const planes[] = { dest, destA };
    return argb_to_ypcbcr(YUV_A2VY, SRC_8888, src, planes, 2, info, permuteMap, flags);
}

vImage_Error vImageConvert_ARGB8888To420Yp8_Cb8_Cr8(const vImage_Buffer *src, const vImage_Buffer *destYp,
        const vImage_Buffer *destCb, const vImage_Buffer *destCr, const vImage_ARGBToYpCbCr *info,
        const uint8_t permuteMap[4], vImage_Flags flags) {
    const vImage_Buffer *const planes[] = { destYp, destCb, destCr };
    return argb_to_ypcbcr(YUV_Y420_PLANAR, SRC_8888, src, planes, 3, info, permuteMap, flags);
}

vImage_Error vImageConvert_ARGB8888To420Yp8_CbCr8(const vImage_Buffer *src, const vImage_Buffer *destYp,
        const vImage_Buffer *destCbCr, const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4],
        vImage_Flags flags) {
    const vImage_Buffer *const planes[] = { destYp, destCbCr };
    return argb_to_ypcbcr(YUV_Y420_BIPLANAR, SRC_8888, src, planes, 2, info, permuteMap, flags);
}
