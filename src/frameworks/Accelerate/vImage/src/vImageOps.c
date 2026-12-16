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

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define VIMAGE_OPS_VALID_FLAGS ( \
    kvImageLeaveAlphaUnchanged | \
    kvImageCopyInPlace | \
    kvImageBackgroundColorFill | \
    kvImageEdgeExtend | \
    kvImageDoNotTile | \
    kvImageHighQualityResampling | \
    kvImageTruncateKernel | \
    kvImageGetTempBufferSize | \
    kvImagePrintDiagnosticsToConsole | \
    kvImageNoAllocate | \
    kvImageHDRContent | \
    kvImageDoNotClamp \
)

typedef struct {
    vImagePixelCount i0;
    vImagePixelCount i1;
    float w;
    float one_minus_w;
} ScaleSample;

static inline void compute_scale_sample(vImagePixelCount dst_idx, double scale, vImagePixelCount src_len,
                                        ScaleSample *out) {
    double pos = ((double)dst_idx + 0.5) * scale - 0.5;
    int64_t i0 = (int64_t)floor(pos);
    int64_t i1 = i0 + 1;
    double w = pos - (double)i0;
    if (w < 0.0)
        w = 0.0;
    else if (w > 1.0)
        w = 1.0;

    int64_t max_idx = (int64_t)src_len - 1;
    if (i0 < 0)
        i0 = 0;
    else if (i0 > max_idx)
        i0 = max_idx;

    if (i1 < 0)
        i1 = 0;
    else if (i1 > max_idx)
        i1 = max_idx;

    if (i0 == i1)
        w = 0.0;

    out->i0 = (vImagePixelCount)i0;
    out->i1 = (vImagePixelCount)i1;
    out->w = (float)w;
    out->one_minus_w = 1.0f - (float)w;
}

static inline uint8_t clamp_round_u8(float val) {
    if (val <= 0.0f)
        return 0;
    if (val >= 255.0f)
        return 255;
    return (uint8_t)(val + 0.5f);
}

static bool valid_buffer_bounds(const vImage_Buffer *buf, size_t bpp) {
    if (buf->width == 0 || buf->height == 0)
        return true;
    if (buf->width > SIZE_MAX / bpp)
        return false;
    size_t min_row = buf->width * bpp;
    if (buf->rowBytes < min_row)
        return false;
    return buf->height - 1 <= (SIZE_MAX - min_row) / buf->rowBytes;
}

static bool buffers_overlap(const vImage_Buffer *a, size_t a_bpp, const vImage_Buffer *b, size_t b_bpp) {
    if (a->width == 0 || a->height == 0 || b->width == 0 || b->height == 0)
        return false;
    uintptr_t a_start = (uintptr_t)a->data;
    uintptr_t a_end = a_start + (a->height - 1) * a->rowBytes + a->width * a_bpp;
    uintptr_t b_start = (uintptr_t)b->data;
    uintptr_t b_end = b_start + (b->height - 1) * b->rowBytes + b->width * b_bpp;
    return a_start < b_end && b_start < a_end;
}

static bool stage_buffer_copy(const vImage_Buffer *src, vImagePixelCount rows, vImagePixelCount cols,
                              size_t bpp, uint8_t **alloc_out, const uint8_t **base_out,
                              size_t *stride_out) {
    if (cols > SIZE_MAX / bpp)
        return false;
    size_t row_bytes = cols * bpp;
    if (rows > SIZE_MAX / row_bytes)
        return false;
    uint8_t *copy = malloc(rows * row_bytes);
    if (!copy)
        return false;
    for (vImagePixelCount y = 0; y < rows; y++)
        memcpy(copy + y * row_bytes, (const uint8_t *)src->data + y * src->rowBytes, row_bytes);
    *alloc_out = copy;
    *base_out = copy;
    *stride_out = row_bytes;
    return true;
}

vImage_Error vImageScale_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
                                 void *tempBuffer, vImage_Flags flags) {
    (void)tempBuffer;
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (flags & ~VIMAGE_OPS_VALID_FLAGS)
        return kvImageUnknownFlagsBit;
    if (src->width == 0 || src->height == 0 || dest->width == 0 || dest->height == 0 ||
        src->width > INT_MAX || src->height > INT_MAX ||
        dest->width > INT_MAX || dest->height > INT_MAX)
        return kvImageInvalidParameter;
    if (!valid_buffer_bounds(src, 1) || !valid_buffer_bounds(dest, 1))
        return kvImageInvalidRowBytes;
    if (flags & kvImageGetTempBufferSize)
        return 0;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;

    bool is_1to1 = (src->width == dest->width && src->height == dest->height);
    bool same_inplace = (is_1to1 && src->data == dest->data && src->rowBytes == dest->rowBytes);

    const uint8_t *src_base = (const uint8_t *)src->data;
    size_t src_stride = src->rowBytes;
    uint8_t *src_copy = NULL;
    if (!same_inplace && buffers_overlap(src, 1, dest, 1)) {
        if (!stage_buffer_copy(src, src->height, src->width, 1, &src_copy, &src_base, &src_stride))
            return kvImageMemoryAllocationError;
    }

    if (is_1to1) {
        for (vImagePixelCount y = 0; y < dest->height; y++) {
            const uint8_t *s = src_base + y * src_stride;
            uint8_t *d = (uint8_t *)dest->data + y * dest->rowBytes;
            if (d != s)
                memmove(d, s, dest->width);
        }
        free(src_copy);
        return kvImageNoError;
    }

    ScaleSample stack_cols[256];
    ScaleSample *cols = NULL;
    if (dest->width <= 256)
        cols = stack_cols;
    else if (dest->width <= SIZE_MAX / sizeof(ScaleSample))
        cols = malloc(dest->width * sizeof(ScaleSample));

    double scale_x = (double)src->width / (double)dest->width;
    double scale_y = (double)src->height / (double)dest->height;
    if (cols) {
        for (vImagePixelCount x = 0; x < dest->width; x++)
            compute_scale_sample(x, scale_x, src->width, &cols[x]);
    }

    for (vImagePixelCount y = 0; y < dest->height; y++) {
        ScaleSample ys;
        compute_scale_sample(y, scale_y, src->height, &ys);
        const uint8_t *row0 = src_base + ys.i0 * src_stride;
        const uint8_t *row1 = src_base + ys.i1 * src_stride;
        uint8_t *dst_row = (uint8_t *)dest->data + y * dest->rowBytes;

        for (vImagePixelCount x = 0; x < dest->width; x++) {
            ScaleSample xs;
            if (cols)
                xs = cols[x];
            else
                compute_scale_sample(x, scale_x, src->width, &xs);

            float p00 = row0[xs.i0];
            float p10 = row0[xs.i1];
            float p01 = row1[xs.i0];
            float p11 = row1[xs.i1];

            float top = p00 * xs.one_minus_w + p10 * xs.w;
            float bot = p01 * xs.one_minus_w + p11 * xs.w;
            dst_row[x] = clamp_round_u8(top * ys.one_minus_w + bot * ys.w);
        }
    }

    if (cols && cols != stack_cols)
        free(cols);
    free(src_copy);
    return kvImageNoError;
}

vImage_Error vImageConvolve_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
                                    const float *kernel, uint32_t kernel_height, uint32_t kernel_width,
                                    Pixel_F backgroundColor, vImage_Flags flags) {
    (void)tempBuffer;
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (flags & ~VIMAGE_OPS_VALID_FLAGS)
        return kvImageUnknownFlagsBit;
    if (flags & kvImageGetTempBufferSize)
        return 0;
    if (!kernel)
        return kvImageNullPointerArgument;
    if (kernel_height == 0 || kernel_width == 0 || !(kernel_height & 1) || !(kernel_width & 1))
        return kvImageInvalidKernelSize;

    vImage_Flags edge = flags & (kvImageCopyInPlace | kvImageBackgroundColorFill |
                                 kvImageEdgeExtend | kvImageTruncateKernel);
    if (edge == 0 || (edge & (edge - 1)) != 0)
        return kvImageInvalidEdgeStyle;

    if (dest->width > src->width || dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    if (srcOffsetToROI_X > src->width || dest->width > src->width - srcOffsetToROI_X)
        return kvImageInvalidOffset_X;
    if (srcOffsetToROI_Y > src->height || dest->height > src->height - srcOffsetToROI_Y)
        return kvImageInvalidOffset_Y;
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    if (!valid_buffer_bounds(src, sizeof(float)) || !valid_buffer_bounds(dest, sizeof(float)))
        return kvImageInvalidRowBytes;
    if (src->width > (size_t)INT64_MAX / 2 || src->height > (size_t)INT64_MAX / 2)
        return kvImageInvalidParameter;

    double full_sum = 0.0;
    if (edge == kvImageTruncateKernel) {
        size_t kcount = (size_t)kernel_height * kernel_width;
        for (size_t i = 0; i < kcount; i++)
            full_sum += (double)kernel[i];
    }

    size_t width = dest->width;
    size_t height = dest->height;
    bool overlap = buffers_overlap(src, sizeof(float), dest, sizeof(float));
    float *staging = NULL;
    if (overlap) {
        if (width > SIZE_MAX / sizeof(float) / height)
            return kvImageMemoryAllocationError;
        staging = malloc(width * height * sizeof(float));
        if (!staging)
            return kvImageMemoryAllocationError;
    }

    int64_t src_w = (int64_t)src->width;
    int64_t src_h = (int64_t)src->height;
    int64_t half_h = (int64_t)(kernel_height / 2);
    int64_t half_w = (int64_t)(kernel_width / 2);
    const uint8_t *src_bytes = (const uint8_t *)src->data;
    uint8_t *dst_bytes = (uint8_t *)dest->data;

    for (size_t y = 0; y < height; y++) {
        int64_t cy = (int64_t)(srcOffsetToROI_Y + y);
        const float *center_row = (const float *)(src_bytes + (size_t)cy * src->rowBytes);
        float *out_row = staging ? (staging + y * width) : (float *)(dst_bytes + y * dest->rowBytes);

        for (size_t x = 0; x < width; x++) {
            int64_t cx = (int64_t)(srcOffsetToROI_X + x);
            bool missing = false;
            double acc = 0.0;
            double kept_weight = 0.0;

            for (uint32_t ky = 0; ky < kernel_height; ky++) {
                int64_t sy = cy + (int64_t)ky - half_h;
                bool y_out = (sy < 0 || sy >= src_h);
                int64_t ey = sy < 0 ? 0 : (sy >= src_h ? src_h - 1 : sy);
                const float *srow = (const float *)(src_bytes + (size_t)ey * src->rowBytes);

                for (uint32_t kx = 0; kx < kernel_width; kx++) {
                    int64_t sx = cx + (int64_t)kx - half_w;
                    float k = kernel[(size_t)ky * kernel_width + kx];
                    if (y_out || sx < 0 || sx >= src_w) {
                        missing = true;
                        if (edge == kvImageEdgeExtend) {
                            int64_t ex = sx < 0 ? 0 : (sx >= src_w ? src_w - 1 : sx);
                            acc += (double)k * (double)srow[ex];
                        } else if (edge == kvImageBackgroundColorFill) {
                            acc += (double)k * (double)backgroundColor;
                        }
                    } else {
                        acc += (double)k * (double)srow[sx];
                        kept_weight += (double)k;
                    }
                }
            }

            if (missing && edge == kvImageCopyInPlace) {
                out_row[x] = center_row[cx];
            } else if (missing && edge == kvImageTruncateKernel) {
                if (kept_weight == 0.0 || full_sum == 0.0)
                    out_row[x] = 0.0f;
                else
                    out_row[x] = (float)(acc * (full_sum / kept_weight));
            } else {
                out_row[x] = (float)acc;
            }
        }
    }

    if (staging) {
        for (size_t y = 0; y < height; y++)
            memcpy(dst_bytes + y * dest->rowBytes, staging + y * width, width * sizeof(float));
        free(staging);
    }
    return kvImageNoError;
}

vImage_Error vImageOverwriteChannels_ARGB8888(const vImage_Buffer *newSrc, const vImage_Buffer *origSrc,
                                             const vImage_Buffer *dest, uint8_t copyMask,
                                             vImage_Flags flags) {
    if (!newSrc || !origSrc || !dest)
        return kvImageNullPointerArgument;
    if (flags & ~VIMAGE_OPS_VALID_FLAGS)
        return kvImageUnknownFlagsBit;
    if (flags & kvImageGetTempBufferSize)
        return 0;
    if (dest->width > newSrc->width || dest->height > newSrc->height ||
        dest->width > origSrc->width || dest->height > origSrc->height)
        return kvImageRoiLargerThanInputBuffer;
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    if (!newSrc->data || !origSrc->data || !dest->data)
        return kvImageNullPointerArgument;

    if (dest->width > SIZE_MAX / 4)
        return kvImageInvalidRowBytes;
    size_t planar_row = dest->width;
    size_t argb_row = dest->width * 4;
    if (newSrc->rowBytes < planar_row || origSrc->rowBytes < argb_row || dest->rowBytes < argb_row ||
        dest->height - 1 > (SIZE_MAX - planar_row) / newSrc->rowBytes ||
        dest->height - 1 > (SIZE_MAX - argb_row) / origSrc->rowBytes ||
        dest->height - 1 > (SIZE_MAX - argb_row) / dest->rowBytes)
        return kvImageInvalidRowBytes;

    const uint8_t *new_base = (const uint8_t *)newSrc->data;
    size_t new_stride = newSrc->rowBytes;
    uint8_t *new_copy = NULL;
    if (buffers_overlap(newSrc, 1, dest, 4)) {
        if (!stage_buffer_copy(newSrc, dest->height, dest->width, 1, &new_copy, &new_base, &new_stride))
            return kvImageMemoryAllocationError;
    }

    const uint8_t *orig_base = (const uint8_t *)origSrc->data;
    size_t orig_stride = origSrc->rowBytes;
    uint8_t *orig_copy = NULL;
    bool exact_inplace = (origSrc->data == dest->data && origSrc->rowBytes == dest->rowBytes);
    if (!exact_inplace && buffers_overlap(origSrc, 4, dest, 4)) {
        if (!stage_buffer_copy(origSrc, dest->height, dest->width, 4, &orig_copy, &orig_base, &orig_stride)) {
            free(new_copy);
            return kvImageMemoryAllocationError;
        }
    }

    // Channel bit layout per Conversion.h: 0x8 = alpha (byte 0), 0x4 = red (byte 1),
    // 0x2 = green (byte 2), 0x1 = blue (byte 3).
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *new_row = new_base + y * new_stride;
        const uint8_t *orig_row = orig_base + y * orig_stride;
        uint8_t *dst_row = (uint8_t *)dest->data + y * dest->rowBytes;

        for (vImagePixelCount x = 0; x < dest->width; x++) {
            uint8_t p = new_row[x];
            const uint8_t *o = orig_row + x * 4;
            uint8_t *d = dst_row + x * 4;
            d[0] = (copyMask & 0x8) ? p : o[0];
            d[1] = (copyMask & 0x4) ? p : o[1];
            d[2] = (copyMask & 0x2) ? p : o[2];
            d[3] = (copyMask & 0x1) ? p : o[3];
        }
    }
    free(orig_copy);
    free(new_copy);
    return kvImageNoError;
}
