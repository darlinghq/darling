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
