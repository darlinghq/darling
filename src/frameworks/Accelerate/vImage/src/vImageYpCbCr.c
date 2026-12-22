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
// only (guest probe G-XM60). Tests of this file: tests/src/vimage_ycbcr_to_rgb.c.
// The YpCbCr to ARGB conversions of the SDK's vImage Conversion.h. Arithmetic, errors, flags, geometry and the info
// generator follow guest probe G-XM60 (Apple's library called in a Darling guest, arm64 only; x86_64 is assumed to
// match). Not covered by these rules: vImageConvert_422YpCbYpCr8ToARGB8888, which was not probed. Where Apple's
// library crashes on NULL, the error is kvImageNullPointerArgument.
//
// The generator's differences from Apple:
// - ARGB types that are not in vImageARGBType (-1, 3) and the YpCbCr type 15 are unsupported; Apple accepts them;
// - which pixel ranges and matrices Apple refuses is only known from samples. Here the biases and range maxima must lie
//   within the codes of the source depth, with no negative span (16-bit sources: range maxima above 255), Yp, Cr_R and
//   Cb_B in 0...4 and Cr_G and Cb_G in -4...0. NaN entries pass and count as 0, and zero spans pass, as on Apple. That
//   negative biases are refused is an inference: the probe had them only together with range maxima above 255;
// - a refused call leaves outInfo as it was; Apple writes to it in some of them.

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include "vImageInternal.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define VIMAGE_YCBCR_TO_ARGB_MAGIC 0x59434231u

#define VIMAGE_YCBCR_CONVERT_VALID_FLAGS ( \
    kvImageGetTempBufferSize | \
    kvImageDoNotTile \
)

static const vImage_YpCbCrToARGBMatrix s_itu_r_601_4_matrix = {
    .Yp   = 1.0f,
    .Cr_R = 1.402f,
    .Cr_G = -0.714136286f,
    .Cb_G = -0.344136286f,
    .Cb_B = 1.772f,
};

static const vImage_YpCbCrToARGBMatrix s_itu_r_709_2_matrix = {
    .Yp   = 1.0f,
    .Cr_R = 1.5748f,
    .Cr_G = -0.468124273f,
    .Cb_G = -0.187324273f,
    .Cb_B = 1.8556f,
};

const vImage_YpCbCrToARGBMatrix *kvImage_YpCbCrToARGBMatrix_ITU_R_601_4 = &s_itu_r_601_4_matrix;
const vImage_YpCbCrToARGBMatrix *kvImage_YpCbCrToARGBMatrix_ITU_R_709_2 = &s_itu_r_709_2_matrix;

// What the opaque vImage_YpCbCrToARGB holds here: a magic number, the two types, the pixel range and the matrix scaled
// to the output's range. The converters use the biases and the five scaled floats only, so they take an info generated
// for any pair of types.
typedef struct {
    uint32_t magic;
    uint32_t in_type;
    uint32_t out_type;
    uint32_t reserved;
    int32_t yp_bias;
    int32_t cbcr_bias;
    int32_t yp_min;
    int32_t yp_max;
    int32_t cbcr_min;
    int32_t cbcr_max;
    float yp_scale;
    float cr_r;
    float cr_g;
    float cb_g;
    float cb_b;
} vImageYpCbCrToARGBInternal;

_Static_assert(sizeof(vImageYpCbCrToARGBInternal) <= sizeof(((vImage_YpCbCrToARGB *)0)->opaque),
               "vImageYpCbCrToARGBInternal exceeds opaque storage");
_Static_assert(_Alignof(vImageYpCbCrToARGBInternal) <= _Alignof(vImage_YpCbCrToARGB),
               "vImageYpCbCrToARGBInternal alignment exceeds vImage_YpCbCrToARGB");

static bool is_yuv8_type(vImageYpCbCrType t) {
    switch (t) {
        case kvImage422CbYpCrYp8:
        case kvImage422YpCbYpCr8:
        case kvImage422CbYpCrYp8_AA8:
        case kvImage420Yp8_Cb8_Cr8:
        case kvImage420Yp8_CbCr8:
        case kvImage444AYpCbCr8:
        case kvImage444CrYpCb8:
        case kvImage444CbYpCrA8:
            return true;
        default:
            return false;
    }
}

static bool is_supported_conversion(vImageYpCbCrType in_type, vImageARGBType out_type, float *out_max_val) {
    if (is_yuv8_type(in_type)) {
        if (out_type != kvImageARGB8888)
            return false;
        *out_max_val = 255.0f;
        return true;
    }

    switch (in_type) {
        case kvImage444CrYpCb10:
        case kvImage422CrYpCbYpCbYpCbYpCrYpCrYp10:
            if (out_type == kvImageARGB8888) {
                *out_max_val = 255.0f;
                return true;
            }
            if (out_type == kvImageARGB16Q12) {
                *out_max_val = 4096.0f;
                return true;
            }
            return false;

        case kvImage422CbYpCrYp16:
        case kvImage444AYpCbCr16:
            if (out_type == kvImageARGB8888) {
                *out_max_val = 255.0f;
                return true;
            }
            if (out_type == kvImageARGB16U) {
                *out_max_val = 65535.0f;
                return true;
            }
            return false;

        default:
            return false;
    }
}

// 0 for a type that does not exist.
static int ypcbcr_depth(vImageYpCbCrType t) {
    if (is_yuv8_type(t))
        return 8;
    if (t == kvImage444CrYpCb10 || t == kvImage422CrYpCbYpCbYpCbYpCrYpCrYp10)
        return 10;
    return t == kvImage422CbYpCrYp16 || t == kvImage444AYpCbCr16 ? 16 : 0;
}

static bool is_valid_range(const vImage_YpCbCrPixelRange *r, int depth) {
    const int32_t top = (1 << depth) - 1;
    if (r->Yp_bias < 0 || r->CbCr_bias < 0 || r->YpRangeMax > top || r->CbCrRangeMax > top ||
        r->YpRangeMax < r->Yp_bias || r->CbCrRangeMax < r->CbCr_bias)
        return false;
    return depth < 16 || (r->YpRangeMax > 255 && r->CbCrRangeMax > 255);
}

// NaN is within every range.
static bool is_within(float value, float low, float high) {
    return !(value < low || value > high);
}

static bool is_valid_matrix(const vImage_YpCbCrToARGBMatrix *m) {
    return is_within(m->Yp, 0, 4) && is_within(m->Cr_R, 0, 4) && is_within(m->Cb_B, 0, 4) &&
           is_within(m->Cr_G, -4, 0) && is_within(m->Cb_G, -4, 0);
}

static float nan_to_zero(float value) {
    return isnan(value) ? 0.0f : value;
}

static inline int32_t clamp_i32(int32_t val, int32_t lo, int32_t hi) {
    if (val < lo)
        return lo;
    if (val > hi)
        return hi;
    return val;
}

static inline void write_ypcbcr_pixel(uint8_t *dst, const uint8_t map[4], uint8_t alpha,
                                      int32_t yp, int32_t yp_bias, float yp_scale,
                                      float cr_term, float cg_term, float cb_term) {
    float fy = (float)((int64_t)yp - (int64_t)yp_bias) * yp_scale;
    uint8_t px[4] = {
        alpha,
        clamp_round_u8(fy + cr_term),
        clamp_round_u8(fy + cg_term),
        clamp_round_u8(fy + cb_term),
    };
    dst[0] = px[map[0]];
    dst[1] = px[map[1]];
    dst[2] = px[map[2]];
    dst[3] = px[map[3]];
}

static bool buffers_overlap_spans(const void *a_data, size_t a_row_bytes, size_t a_row_len, vImagePixelCount rows_a,
                                  const void *b_data, size_t b_row_bytes, size_t b_row_len, vImagePixelCount rows_b) {
    if (rows_a == 0 || rows_b == 0 || a_row_len == 0 || b_row_len == 0)
        return false;
    uintptr_t a_start = (uintptr_t)a_data;
    uintptr_t a_end = a_start + (rows_a - 1) * a_row_bytes + a_row_len;
    uintptr_t b_start = (uintptr_t)b_data;
    uintptr_t b_end = b_start + (rows_b - 1) * b_row_bytes + b_row_len;
    return a_start < b_end && b_start < a_end;
}

static bool stage_rows_copy(const vImage_Buffer *src, vImagePixelCount rows, size_t row_len,
                            uint8_t **alloc_out, const uint8_t **base_out, size_t *stride_out) {
    if (row_len > 0 && rows > SIZE_MAX / row_len)
        return false;
    uint8_t *copy = malloc(rows * row_len);
    if (!copy)
        return false;
    for (vImagePixelCount y = 0; y < rows; y++)
        memcpy(copy + y * row_len, (const uint8_t *)src->data + y * src->rowBytes, row_len);
    *alloc_out = copy;
    *base_out = copy;
    *stride_out = row_len;
    return true;
}

vImage_Error vImageConvert_YpCbCrToARGB_GenerateConversion(
    const vImage_YpCbCrToARGBMatrix *matrix,
    const vImage_YpCbCrPixelRange *pixelRange,
    vImage_YpCbCrToARGB *outInfo,
    vImageYpCbCrType inYpCbCrType,
    vImageARGBType outARGBType,
    vImage_Flags flags
) {
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | kvImagePrintDiagnosticsToConsole))
        return kvImageUnknownFlagsBit;
    if (!matrix || !pixelRange || !outInfo)
        return kvImageNullPointerArgument;

    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM60). Tests of this file: tests/src/vimage_ycbcr_to_rgb.c.
    // Apple's order: the source type, then the range and matrix, then the pair of types.
    const int depth = ypcbcr_depth(inYpCbCrType);
    if (!depth)
        return kvImageUnsupportedConversion;
    if (!is_valid_range(pixelRange, depth) || !is_valid_matrix(matrix))
        return kvImageInvalidParameter;

    float out_max = 0.0f;
    if (!is_supported_conversion(inYpCbCrType, outARGBType, &out_max))
        return kvImageUnsupportedConversion;

    double yp_span = (double)pixelRange->YpRangeMax - (double)pixelRange->Yp_bias;
    double cbcr_span = 2.0 * ((double)pixelRange->CbCrRangeMax - (double)pixelRange->CbCr_bias);
    float yp_scale = (float)((double)out_max / yp_span) * nan_to_zero(matrix->Yp);
    float cbcr_scale = (float)((double)out_max / cbcr_span);

    vImageYpCbCrToARGBInternal internal = {
        .magic = VIMAGE_YCBCR_TO_ARGB_MAGIC,
        .in_type = (uint32_t)inYpCbCrType,
        .out_type = (uint32_t)outARGBType,
        .reserved = 0,
        .yp_bias = pixelRange->Yp_bias,
        .cbcr_bias = pixelRange->CbCr_bias,
        .yp_min = pixelRange->YpMin,
        .yp_max = pixelRange->YpMax,
        .cbcr_min = pixelRange->CbCrMin,
        .cbcr_max = pixelRange->CbCrMax,
        .yp_scale = yp_scale,
        .cr_r = cbcr_scale * nan_to_zero(matrix->Cr_R),
        .cr_g = cbcr_scale * nan_to_zero(matrix->Cr_G),
        .cb_g = cbcr_scale * nan_to_zero(matrix->Cb_G),
        .cb_b = cbcr_scale * nan_to_zero(matrix->Cb_B),
    };

    memset(outInfo->opaque, 0, sizeof(outInfo->opaque));
    memcpy(outInfo->opaque, &internal, sizeof(internal));
    return kvImageNoError;
}

vImage_Error vImageConvert_422YpCbYpCr8ToARGB8888(
    const vImage_Buffer *src,
    const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info,
    const uint8_t permuteMap[4],
    const uint8_t alpha,
    vImage_Flags flags
) {
    if (!src || !dest || !info)
        return kvImageNullPointerArgument;
    if (flags & ~(vImage_Flags)VIMAGE_YCBCR_CONVERT_VALID_FLAGS)
        return kvImageUnknownFlagsBit;
    if (flags & kvImageGetTempBufferSize)
        return 0;

    vImageYpCbCrToARGBInternal internal;
    memcpy(&internal, info->opaque, sizeof(internal));
    if (internal.magic != VIMAGE_YCBCR_TO_ARGB_MAGIC ||
        !is_yuv8_type((vImageYpCbCrType)internal.in_type) ||
        (vImageARGBType)internal.out_type != kvImageARGB8888)
        return kvImageInvalidParameter;

    uint8_t map[4] = { 0, 1, 2, 3 };
    if (permuteMap) {
        for (int i = 0; i < 4; i++) {
            if (permuteMap[i] >= 4)
                return kvImageInvalidParameter;
            map[i] = permuteMap[i];
        }
    }

    if (src->width < dest->width || src->height < dest->height)
        return kvImageRoiLargerThanInputBuffer;
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;

    if (dest->width > SIZE_MAX / 4)
        return kvImageInvalidRowBytes;
    size_t dst_row_used = dest->width * 4;
    if (dest->rowBytes < dst_row_used ||
        dest->height - 1 > (SIZE_MAX - dst_row_used) / dest->rowBytes)
        return kvImageInvalidRowBytes;

    size_t src_blocks = (src->width / 2) + (src->width & 1);
    size_t dst_blocks = (dest->width / 2) + (dest->width & 1);
    if (src_blocks > SIZE_MAX / 4)
        return kvImageInvalidRowBytes;
    size_t min_src_row = src_blocks * 4;
    size_t src_row_used = dst_blocks * 4;
    if (src->rowBytes < min_src_row ||
        dest->height - 1 > (SIZE_MAX - src_row_used) / src->rowBytes)
        return kvImageInvalidRowBytes;

    const uint8_t *src_base = (const uint8_t *)src->data;
    size_t src_stride = src->rowBytes;
    uint8_t *src_copy = NULL;
    if (buffers_overlap_spans(src->data, src->rowBytes, src_row_used, dest->height,
                              dest->data, dest->rowBytes, dst_row_used, dest->height)) {
        if (!stage_rows_copy(src, dest->height, src_row_used, &src_copy, &src_base, &src_stride))
            return kvImageMemoryAllocationError;
    }

    const int32_t yp_bias = internal.yp_bias;
    const int32_t cbcr_bias = internal.cbcr_bias;
    const int32_t yp_min = internal.yp_min;
    const int32_t yp_max = internal.yp_max;
    const int32_t cbcr_min = internal.cbcr_min;
    const int32_t cbcr_max = internal.cbcr_max;
    const float yp_scale = internal.yp_scale;
    const float cr_r = internal.cr_r;
    const float cr_g = internal.cr_g;
    const float cb_g = internal.cb_g;
    const float cb_b = internal.cb_b;

    const vImagePixelCount pairs = dest->width / 2;
    const bool has_odd = (dest->width & 1) != 0;

    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *srow = src_base + y * src_stride;
        uint8_t *drow = (uint8_t *)dest->data + y * dest->rowBytes;

        for (vImagePixelCount p = 0; p < pairs; p++) {
            const uint8_t *blk = srow + p * 4;
            int32_t yp0 = clamp_i32(blk[0], yp_min, yp_max);
            int32_t cb0 = clamp_i32(blk[1], cbcr_min, cbcr_max);
            int32_t yp1 = clamp_i32(blk[2], yp_min, yp_max);
            int32_t cr0 = clamp_i32(blk[3], cbcr_min, cbcr_max);

            float dcb = (float)((int64_t)cb0 - (int64_t)cbcr_bias);
            float dcr = (float)((int64_t)cr0 - (int64_t)cbcr_bias);
            float cr_term = dcr * cr_r;
            float cg_term = dcb * cb_g + dcr * cr_g;
            float cb_term = dcb * cb_b;

            uint8_t *d = drow + p * 8;
            write_ypcbcr_pixel(d, map, alpha, yp0, yp_bias, yp_scale, cr_term, cg_term, cb_term);
            write_ypcbcr_pixel(d + 4, map, alpha, yp1, yp_bias, yp_scale, cr_term, cg_term, cb_term);
        }

        if (has_odd) {
            const uint8_t *blk = srow + pairs * 4;
            int32_t yp0 = clamp_i32(blk[0], yp_min, yp_max);
            int32_t cb0 = clamp_i32(blk[1], cbcr_min, cbcr_max);
            int32_t cr0 = clamp_i32(blk[3], cbcr_min, cbcr_max);

            float dcb = (float)((int64_t)cb0 - (int64_t)cbcr_bias);
            float dcr = (float)((int64_t)cr0 - (int64_t)cbcr_bias);
            write_ypcbcr_pixel(drow + pairs * 8, map, alpha, yp0, yp_bias, yp_scale,
                               dcr * cr_r, dcb * cb_g + dcr * cr_g, dcb * cb_b);
        }
    }

    free(src_copy);
    return kvImageNoError;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60). Tests of this file: tests/src/vimage_ycbcr_to_rgb.c.
// ---- the other YpCbCr to ARGB8888, ARGB16Q12 and ARGB16U conversions ----
// No channel is limited to the range's YpMin...YpMax or CbCrMin...CbCrMax, and chroma is not interpolated: Apple's
// library does neither. The info may have been generated for any source and destination type, as Apple's converters
// do not check it either; with another depth or ARGB type the pixels then differ from Apple's.
//
// Differences from Apple: in place, the sources whose pixels are not the size of the destination's give their own
// results.

typedef enum {
    YUV_2VUY, YUV_A2VY, YUV_Y420_PLANAR, YUV_Y420_BIPLANAR, YUV_R408, YUV_V308, YUV_V408, YUV_V410, YUV_V210,
    YUV_V216, YUV_Y416
} YpCbCrLayout;

typedef struct {
    int32_t y, cb, cr, a;
} YpCbCrSample;

typedef struct {
    int32_t yp_bias, cbcr_bias;
    float yp, cr_r, cr_g, cb_g, cb_b;           // scaled to the destination's range
    int32_t q_yp, q_cr_r, q_cr_g, q_cb_g, q_cb_b;
    int bits;                                   // of the fixed point coefficients
} YpCbCrKernel;

static inline int32_t load16(const uint8_t *p) {
    uint16_t value;
    memcpy(&value, p, sizeof(value));
    return value;
}

// A 10-bit field of the little endian 32-bit word at p.
static inline int32_t load10(const uint8_t *p, int shift) {
    uint32_t word;
    memcpy(&word, p, sizeof(word));
    return (word >> shift) & 1023;
}

static inline const uint8_t *row_of(const vImage_Buffer *buffer, size_t y) {
    return (const uint8_t *)buffer->data + y * buffer->rowBytes;
}

// The pixel at x, y. a is the 8-bit or 16-bit source alpha, where the format has one.
static inline __attribute__((always_inline)) YpCbCrSample fetch(YpCbCrLayout layout, const vImage_Buffer *const src[],
                                                                size_t x, size_t y) {
    YpCbCrSample s = { 0, 0, 0, 0 };
    switch (layout) {
        case YUV_2VUY:
        case YUV_A2VY: {                        // Cb Y0 Cr Y1
            const uint8_t *p = row_of(src[0], y) + x / 2 * 4;
            s = (YpCbCrSample){ p[1 + 2 * (x & 1)], p[0], p[2], 0 };
            if (layout == YUV_A2VY)
                s.a = row_of(src[1], y)[x];
            break;
        }
        case YUV_Y420_PLANAR:
            s = (YpCbCrSample){ row_of(src[0], y)[x], row_of(src[1], y / 2)[x / 2], row_of(src[2], y / 2)[x / 2], 0 };
            break;
        case YUV_Y420_BIPLANAR: {
            const uint8_t *chroma = row_of(src[1], y / 2) + x / 2 * 2;
            s = (YpCbCrSample){ row_of(src[0], y)[x], chroma[0], chroma[1], 0 };
            break;
        }
        case YUV_R408: {                        // A Y Cb Cr
            const uint8_t *p = row_of(src[0], y) + x * 4;
            s = (YpCbCrSample){ p[1], p[2], p[3], p[0] };
            break;
        }
        case YUV_V308: {                        // Cr Y Cb
            const uint8_t *p = row_of(src[0], y) + x * 3;
            s = (YpCbCrSample){ p[1], p[2], p[0], 0 };
            break;
        }
        case YUV_V408: {                        // Cb Y Cr A
            const uint8_t *p = row_of(src[0], y) + x * 4;
            s = (YpCbCrSample){ p[1], p[0], p[2], p[3] };
            break;
        }
        case YUV_V410: {
            const uint8_t *p = row_of(src[0], y) + x * 4;
            s = (YpCbCrSample){ load10(p, 12), load10(p, 2), load10(p, 22), 0 };
            break;
        }
        case YUV_V210: {                        // 6 pixels in 4 words
            static const uint8_t luma[6][2] = { { 0, 10 }, { 4, 0 }, { 4, 20 }, { 8, 10 }, { 12, 0 }, { 12, 20 } };
            static const uint8_t cb[3][2] = { { 0, 0 }, { 4, 10 }, { 8, 20 } };
            static const uint8_t cr[3][2] = { { 0, 20 }, { 8, 0 }, { 12, 10 } };
            const uint8_t *p = row_of(src[0], y) + x / 6 * 16;
            const size_t i = x % 6, c = i / 2;
            s = (YpCbCrSample){ load10(p + luma[i][0], luma[i][1]), load10(p + cb[c][0], cb[c][1]),
                                load10(p + cr[c][0], cr[c][1]), 0 };
            break;
        }
        case YUV_V216: {                        // Cb Y0 Cr Y1
            const uint8_t *p = row_of(src[0], y) + x / 2 * 8;
            s = (YpCbCrSample){ load16(p + 2 + 4 * (x & 1)), load16(p), load16(p + 4), 0 };
            break;
        }
        case YUV_Y416: {                        // A Y Cb Cr
            const uint8_t *p = row_of(src[0], y) + x * 8;
            s = (YpCbCrSample){ load16(p + 2), load16(p + 4), load16(p + 6), load16(p) };
            break;
        }
    }
    return s;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60). Tests of this file: tests/src/vimage_ycbcr_to_rgb.c.
// An int16 fixed point coefficient. NaN and negative infinity give 0, as in Apple's library. With an 8-bit or 10-bit
// video range to ARGB8888, matrix entries above about 3.4 (Yp) or 3.5 (chroma) saturate: an inference, not probed.
static int32_t fixed_point(float value, int bits) {
    const float scaled = ldexpf(value, bits);
    if (isnan(scaled) || scaled == -INFINITY)
        return 0;
    return (int32_t)lrintf(fminf(fmaxf(scaled, INT16_MIN), INT16_MAX));
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60). Tests of this file: tests/src/vimage_ycbcr_to_rgb.c.
// The most fraction bits that keep every finite coefficient within int16. An inference: the probe shows this rule only
// where it gives 21 or 22 bits.
static int fraction_bits(const YpCbCrKernel *k) {
    const float values[] = { k->yp, k->cr_r, k->cr_g, k->cb_g, k->cb_b };
    int bits = 30;
    for (int i = 0; i < 5; i++)
        while (bits > 1 && isfinite(values[i]) && fabsf(rintf(ldexpf(values[i], bits))) > INT16_MAX)
            bits--;
    return bits;
}

// x / 2^bits, to nearest with ties upwards.
static inline int64_t shift_round(int64_t x, int bits) {
    return (x + ((int64_t)1 << (bits - 1))) >> bits;
}

static inline int32_t clamp_u8(int64_t value) {
    return value < 0 ? 0 : value > 255 ? 255 : (int32_t)value;
}

// Nearest, ties to even; NaN is 0.
static inline int32_t round_within(float value, float low, float high) {
    return isnan(value) ? 0 : (int32_t)lrintf(fminf(fmaxf(value, low), high));
}

// R, G and B. 8-bit and 10-bit sources to ARGB8888 round each product on its own, 16-bit sources round once. The
// float results fuse the last multiplication of each sum for 4:4:4 sources (fused) and round every operation for
// 4:2:2 ones.
static inline __attribute__((always_inline)) void to_rgb(int depth, vImageARGBType out, bool fused,
                                                         const YpCbCrKernel *k, YpCbCrSample s, int32_t rgb[3]) {
#pragma STDC FP_CONTRACT OFF
    const int32_t y = s.y - k->yp_bias, u = s.cb - k->cbcr_bias, v = s.cr - k->cbcr_bias;
    if (out == kvImageARGB8888 && depth < 16) {
        const int shift = depth == 8 ? 8 : 10;
        const int64_t luma = shift_round((int64_t)y * k->q_yp, shift);
        rgb[0] = clamp_u8(shift_round(luma + shift_round((int64_t)v * k->q_cr_r, shift), 5));
        rgb[1] = clamp_u8(shift_round(luma + shift_round((int64_t)u * k->q_cb_g, shift) +
                                      shift_round((int64_t)v * k->q_cr_g, shift), 5));
        rgb[2] = clamp_u8(shift_round(luma + shift_round((int64_t)u * k->q_cb_b, shift), 5));
    } else if (out == kvImageARGB8888) {
        const int64_t luma = (int64_t)y * k->q_yp;
        rgb[0] = clamp_u8(shift_round(luma + (int64_t)v * k->q_cr_r, k->bits));
        rgb[1] = clamp_u8(shift_round(luma + (int64_t)u * k->q_cb_g + (int64_t)v * k->q_cr_g, k->bits));
        rgb[2] = clamp_u8(shift_round(luma + (int64_t)u * k->q_cb_b, k->bits));
    } else {
        const float luma = (float)y * k->yp, fu = (float)u, fv = (float)v;
        float r, g, b;
        if (fused) {
            r = fmaf(fv, k->cr_r, luma);
            b = fmaf(fu, k->cb_b, luma);
            g = out == kvImageARGB16U ? fmaf(fv, k->cr_g, fmaf(fu, k->cb_g, luma))
                                      : luma + fmaf(fv, k->cr_g, fu * k->cb_g);
        } else {
            r = fv * k->cr_r + luma;
            b = fu * k->cb_b + luma;
            g = (fu * k->cb_g + fv * k->cr_g) + luma;
        }
        // ARGB16Q12 keeps what is outside 0...4096.
        const float low = out == kvImageARGB16U ? 0 : INT16_MIN, high = out == kvImageARGB16U ? UINT16_MAX : INT16_MAX;
        rgb[0] = round_within(r, low, high);
        rgb[1] = round_within(g, low, high);
        rgb[2] = round_within(b, low, high);
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60). Tests of this file: tests/src/vimage_ycbcr_to_rgb.c.
// Errors in Apple's order, then the pixels. alpha_src is the source holding an alpha plane, or 0. alpha is used where
// the format has none.
static inline __attribute__((always_inline)) vImage_Error ypcbcr_to_argb(
        YpCbCrLayout layout, vImageARGBType out, const vImage_Buffer *const src[], int sources, int alpha_src,
        const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], int32_t alpha,
        vImage_Flags flags) {
    for (int i = 0; i < sources; i++)
        if (!src[i])
            return kvImageNullPointerArgument;
    if (!dest)
        return kvImageNullPointerArgument;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM60). Tests of this file: tests/src/vimage_ycbcr_to_rgb.c.
    // As on Apple, inferred from the probe's sizes: neither the sizes of the chroma planes nor rowBytes are checked.
    if (dest->width > src[0]->width || dest->height > src[0]->height ||
        dest->width > src[alpha_src]->width || dest->height > src[alpha_src]->height)
        return kvImageRoiLargerThanInputBuffer;
    // The 422CbYpCrYp converters without an alpha plane look at the info before the flags.
    const bool info_first = layout == YUV_2VUY || layout == YUV_V216;
    const bool bad_flags = flags & ~(vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize |
                                                   kvImagePrintDiagnosticsToConsole);
    if (bad_flags && !info_first)
        return kvImageUnknownFlagsBit;
    if (!info)
        return kvImageNullPointerArgument;

    vImageYpCbCrToARGBInternal internal;
    memcpy(&internal, info->opaque, sizeof(internal));
    if (internal.magic != VIMAGE_YCBCR_TO_ARGB_MAGIC)
        return kvImageInvalidParameter;
    if (bad_flags)
        return kvImageUnknownFlagsBit;
    uint8_t map[4] = { 0, 1, 2, 3 };
    if (permuteMap) {
        for (int i = 0; i < 4; i++) {
            if (permuteMap[i] >= 4)
                return kvImageInvalidParameter;
            map[i] = permuteMap[i];
        }
    }
    if ((flags & kvImageGetTempBufferSize) || dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    for (int i = 0; i < sources; i++)
        if (!src[i]->data)
            return kvImageNullPointerArgument;
    if (!dest->data)
        return kvImageNullPointerArgument;

    const int depth = layout >= YUV_V216 ? 16 : layout >= YUV_V410 ? 10 : 8;
    const bool fused = layout != YUV_V210 && layout != YUV_V216;
    // The pixels that share a block of the source are read before any of them is written.
    const size_t group = layout == YUV_V210 ? 6 :
                         layout <= YUV_Y420_BIPLANAR || layout == YUV_V216 ? 2 : 1;

    YpCbCrKernel k = {
        .yp_bias = internal.yp_bias, .cbcr_bias = internal.cbcr_bias, .yp = internal.yp_scale,
        .cr_r = internal.cr_r, .cr_g = internal.cr_g, .cb_g = internal.cb_g, .cb_b = internal.cb_b,
    };
    k.bits = depth == 8 ? 13 : depth == 10 ? 15 : fraction_bits(&k);
    k.q_yp = fixed_point(k.yp, k.bits);
    k.q_cr_r = fixed_point(k.cr_r, k.bits);
    k.q_cr_g = fixed_point(k.cr_g, k.bits);
    k.q_cb_g = fixed_point(k.cb_g, k.bits);
    k.q_cb_b = fixed_point(k.cb_b, k.bits);

    const size_t channel = out == kvImageARGB8888 ? 1 : 2;
    const bool subsampled_rows = layout == YUV_Y420_PLANAR || layout == YUV_Y420_BIPLANAR;
    for (size_t i = 0; i < dest->height; i++) {
        // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
        // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
        // only (guest probe G-XM60). Tests of this file: tests/src/vimage_ycbcr_to_rgb.c.
        // Of each pair of 4:2:0 rows Apple writes the lower one first, which shows when destination rows overlap.
        const size_t y = subsampled_rows && (i ^ 1) < dest->height ? i ^ 1 : i;
        uint8_t *row = (uint8_t *)dest->data + y * dest->rowBytes;
        for (size_t x = 0; x < dest->width; x += group) {
            const size_t count = dest->width - x < group ? dest->width - x : group;
            YpCbCrSample samples[6];
            for (size_t j = 0; j < count; j++)
                samples[j] = fetch(layout, src, x + j, y);
            for (size_t j = 0; j < count; j++) {
                int32_t argb[4] = { alpha, 0, 0, 0 };
                if (layout == YUV_A2VY || layout == YUV_R408 || layout == YUV_V408)
                    argb[0] = samples[j].a;
                else if (layout == YUV_Y416)
                    argb[0] = out == kvImageARGB8888 ? (samples[j].a * 255 + 32768) >> 16 : samples[j].a;
                to_rgb(depth, out, fused, &k, samples[j], argb + 1);
                uint8_t *pixel = row + (x + j) * 4 * channel;
                for (int c = 0; c < 4; c++) {
                    if (channel == 1) {
                        pixel[c] = (uint8_t)argb[map[c]];
                    } else {
                        const uint16_t value = (uint16_t)argb[map[c]];
                        memcpy(pixel + 2 * c, &value, sizeof(value));
                    }
                }
            }
        }
    }
    return kvImageNoError;
}

vImage_Error vImageConvert_422CbYpCrYp8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_2VUY, kvImageARGB8888, sources, 1, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_422CbYpCrYp8_AA8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *srcA,
    const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src, srcA };
    return ypcbcr_to_argb(YUV_A2VY, kvImageARGB8888, sources, 2, 1, dest, info, permuteMap, 0, flags);
}

vImage_Error vImageConvert_444AYpCbCr8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_R408, kvImageARGB8888, sources, 1, 0, dest, info, permuteMap, 0, flags);
}

vImage_Error vImageConvert_444CbYpCrA8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_V408, kvImageARGB8888, sources, 1, 0, dest, info, permuteMap, 0, flags);
}

vImage_Error vImageConvert_444CrYpCb8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_V308, kvImageARGB8888, sources, 1, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_420Yp8_Cb8_Cr8ToARGB8888(const vImage_Buffer *srcYp, const vImage_Buffer *srcCb,
    const vImage_Buffer *srcCr, const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4],
    const uint8_t alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { srcYp, srcCb, srcCr };
    return ypcbcr_to_argb(YUV_Y420_PLANAR, kvImageARGB8888, sources, 3, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_420Yp8_CbCr8ToARGB8888(const vImage_Buffer *srcYp, const vImage_Buffer *srcCbCr,
    const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha,
    vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { srcYp, srcCbCr };
    return ypcbcr_to_argb(YUV_Y420_BIPLANAR, kvImageARGB8888, sources, 2, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_444CrYpCb10ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_V410, kvImageARGB8888, sources, 1, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_V210, kvImageARGB8888, sources, 1, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_422CbYpCrYp16ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_V216, kvImageARGB8888, sources, 1, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_444AYpCbCr16ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_Y416, kvImageARGB8888, sources, 1, 0, dest, info, permuteMap, 0, flags);
}

vImage_Error vImageConvert_444CrYpCb10ToARGB16Q12(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const Pixel_16Q12 alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_V410, kvImageARGB16Q12, sources, 1, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB16Q12(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const Pixel_16Q12 alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_V210, kvImageARGB16Q12, sources, 1, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_422CbYpCrYp16ToARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint16_t alpha, vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_V216, kvImageARGB16U, sources, 1, 0, dest, info, permuteMap, alpha, flags);
}

vImage_Error vImageConvert_444AYpCbCr16ToARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) {
    const vImage_Buffer *const sources[] = { src };
    return ypcbcr_to_argb(YUV_Y416, kvImageARGB16U, sources, 1, 0, dest, info, permuteMap, 0, flags);
}
