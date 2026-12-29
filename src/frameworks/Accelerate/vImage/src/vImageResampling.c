/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#include <Accelerate/vImage.h>
#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "vImageFilter.h"

// A fused multiply-add would change the positions.
#pragma STDC FP_CONTRACT OFF

// One filter serves every pixel type, so it holds the weights twice: as floats, [phases][count], then in Q14,
// [phases][taps]. The caller may own the memory, so the object holds no pointer.
struct vImageResamplingFilter {
    double inverse; // source pixels per output pixel
    Kernel kernel;  // the fixed point layout, without its weights
    Weight weights[];
};

static float default_radius(vImage_Flags flags) {
    return flags & kvImageHighQualityResampling ? 5 : 3;
}

// The size of the filter object, or 0 if there can be none.
static size_t filter_layout(float scale, float radius, Kernel *kernel) {
    if (!isfinite(scale) || !isfinite(radius) || scale <= 0 || radius <= 0)
        return 0;
    if (!layout_kernel(kernel, scale, radius, true))
        return 0;
    kernel->weights = NULL;
    const size_t row = kernel->count + kernel->taps, header = sizeof(struct vImageResamplingFilter);
    if (row > (SIZE_MAX - header) / sizeof(Weight) / kernel->phases)
        return 0;
    return header + row * kernel->phases * sizeof(Weight);
}

size_t vImageGetResamplingFilterSize(float scale, vImageResamplingKernel kernel, float kernelWidth,
                                     vImage_Flags flags) {
    Kernel layout;
    return filter_layout(scale, kernel ? kernelWidth : default_radius(flags), &layout);
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM70 and G-XM74).
// The caller's function is called once per phase, in order, and its weights are used as they are: they are not
// normalised. In fixed point, though, the weights of a phase are made to add up to 1.
vImage_Error vImageNewResamplingFilterForFunctionUsingBuffer(ResamplingFilter buffer, float scale,
                                                            vImageResamplingKernel function, float kernelWidth,
                                                            void *userData, vImage_Flags flags) {
    struct vImageResamplingFilter *filter = buffer;
    if (!filter)
        return kvImageNullPointerArgument;
    const float radius = function ? kernelWidth : default_radius(flags);
    Kernel kernel;
    if (!filter_layout(scale, radius, &kernel))
        return kvImageInvalidParameter;
    float *x = malloc(2 * kernel.count * sizeof(*x));
    if (!x)
        return kvImageMemoryAllocationError;

    float *row = x + kernel.count;
    filter->inverse = 1.0 / (double)scale;
    filter->kernel = kernel;
    Weight *fixed = filter->weights + kernel.phases * kernel.count;
    for (unsigned phase = 0; phase < kernel.phases; ++phase) {
        kernel_positions(&kernel, scale, phase, x);
        if (function)
            function(x, row, kernel.count, userData);
        else
            default_weights(x, row, kernel.count, radius);
        memcpy(filter->weights + phase * kernel.count, row, kernel.count * sizeof(*row));
        quantise(row, kernel.count, fixed + phase * kernel.taps, kernel.taps);
    }
    free(x);
    return kvImageNoError;
}

ResamplingFilter vImageNewResamplingFilter(float scale, vImage_Flags flags) {
    size_t size = vImageGetResamplingFilterSize(scale, NULL, 0, flags);
    ResamplingFilter filter = size ? malloc(size) : NULL;
    if (filter && vImageNewResamplingFilterForFunctionUsingBuffer(filter, scale, NULL, 0, NULL, flags)) {
        free(filter);
        filter = NULL;
    }
    return filter;
}

void vImageDestroyResamplingFilter(ResamplingFilter filter) {
    free(filter);
}

vImagePixelCount vImageGetResamplingFilterExtent(ResamplingFilter filter, vImage_Flags flags) {
    (void)flags;
    return filter ? ((const struct vImageResamplingFilter *)filter)->kernel.count / 2 : 0;
}

// count positions from `origin`, a place in the source in pixels. Before and after the source every position reads
// the same pixels, so far from it they are all set to one place; that also keeps them within 64 bits.
static void line_positions(const Kernel *kernel, double origin, double inverse, int64_t half, size_t length,
                           size_t count, int64_t *position) {
    const double one = 4294967296.0, limit = (double)MAX_SIDE;
    const int64_t end = (int64_t)(length + kernel->taps);
    if (origin < -limit) {
        const size_t far = (size_t)fmin((double)count, ceil((-limit - origin) / inverse));
        for (size_t j = 0; j < far; ++j)
            *position++ = -end * kernel->phases;
        count -= far;
        origin += (double)far * inverse;
    }
    // Where a phase is cut off, a start that lies on one must not fall below it (seen in the rotations by 180 degrees).
    const double start = floor(fmin(fmax(origin - kernel->offset, -limit), limit) * one + (half ? 0 : 0.5));
    const double step = floor(inverse * one);
    size_t inside = 0;
    if (start < (double)end * one)
        inside = step < 1 ? count : (size_t)fmin((double)count, floor(((double)end * one - start) / step) + 1);
    step_positions(kernel, (int64_t)start, inverse, half, 0, inside, position);
    for (size_t j = inside; j < count; ++j)
        position[j] = end * kernel->phases;
}

// Shears lines of `length` pixels into dest. See shear() for the rules.
static vImage_Error shear_lines(Lines from, size_t length, size_t firstPixel, const vImage_Buffer *dest,
                                double translate, double slope, const struct vImageResamplingFilter *filter,
                                const void *background, vImage_Flags flags, PixelFormat format, bool vertical) {
    static const uint8_t clear[16];
    const size_t lines = vertical ? dest->width : dest->height, count = vertical ? dest->height : dest->width;
    int64_t *position = count > SIZE_MAX / sizeof(*position) ? NULL : malloc(count * sizeof(*position));
    if (!position)
        return kvImageMemoryAllocationError;
    Kernel kernel = filter->kernel;
    kernel.weights = filter->weights;
    if (format.type >= SAMPLE_16F)
        kernel.taps = kernel.count;
    else
        kernel.weights += kernel.phases * kernel.count;
    Lines to = image_lines(dest->data, dest->rowBytes, format.bytes, vertical);
    const uint8_t *outside = flags & kvImageEdgeExtend && length ? NULL : background ? background : clear;
    const bool rounded = !vertical || (slope != 0 && format.type == SAMPLE_8 && format.channels == 4);
    const int64_t half = rounded ? INT64_C(1) << 31 : 0;
    for (size_t i = 0; i < lines; ++i, from.data += from.stride, to.data += to.stride) {
        const double move = translate + slope * ((double)(vertical ? i : lines - 1 - i) + 0.5);
        const double origin = vertical ?
            (0.5 - (double)count + move) * filter->inverse + (double)firstPixel + (double)count - 0.5 :
            (0.5 - move) * filter->inverse + (double)firstPixel - 0.5;
        line_positions(&kernel, origin, filter->inverse, half, length, count, position);
        resample(&kernel, format, from, length, to, position, count, 1, outside);
    }
    free(position);
    return kvImageNoError;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM73 and G-XM76), and on macOS 26.7.3 (vImageRendererTest).
// The translation counts from the left across and from the bottom down; the slope is applied at the centre of a line,
// counted from the bottom or the left of the destination. A background is used without the fill flag, edge extension
// goes before it. Positions are rounded to a phase of the filter across and for vertical ARGB8888 with a slope, and
// cut off for the other vertical shears. An offset past the source, or a source that is empty along the shear, gives
// the background; too few source lines are an error. A translation or slope that is not finite is not refused
// (row bytes too small for the width are refused here, see below). The half formats refuse kvImageLeaveAlphaUnchanged and unknown flags, and do nothing for
// kvImageGetTempBufferSize; the others ignore all three.
static vImage_Error shear(const vImage_Buffer *src, const vImage_Buffer *dest, size_t offsetX, size_t offsetY,
                          double translate, double slope, ResamplingFilter filter, const void *background,
                          vImage_Flags flags, PixelFormat format, bool vertical) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    if ((!src->data && src->width && src->height) || !dest->data)
        return kvImageNullPointerArgument;
    if (!filter)
        return kvImageInvalidParameter;
    if (format.type == SAMPLE_16F) {
        if (flags & ~(vImage_Flags)HALF_FLAGS)
            return kvImageUnknownFlagsBit;
        if (flags & kvImageGetTempBufferSize)
            return kvImageNoError;
    }
    if (src->width > MAX_SIDE || src->height > MAX_SIDE || dest->width > MAX_SIDE || dest->height > MAX_SIDE)
        return kvImageInvalidParameter;
    // Rows that don't hold their pixels would be read and written past the buffers, so unlike macOS they are
    // refused.
    if (dest->rowBytes < dest->width * format.bytes || (src->width && src->rowBytes < src->width * format.bytes))
        return kvImageInvalidRowBytes;
    if (src->data == dest->data)
        return kvImageOutOfPlaceOperationRequired;
    const size_t lines = vertical ? dest->width : dest->height, sourceLines = vertical ? src->width : src->height;
    const size_t firstLine = vertical ? offsetX : offsetY;
    if (firstLine > sourceLines || lines > sourceLines - firstLine)
        return kvImageBufferSizeMismatch;

    Lines from = image_lines(src->data, src->rowBytes, format.bytes, vertical);
    from.data += (ptrdiff_t)firstLine * from.stride;
    return shear_lines(from, vertical ? src->height : src->width, vertical ? offsetY : offsetX, dest, translate,
                       slope, filter, background, flags, format, vertical);
}

// Back is the type of the background parameter, `pixel` its address.
#define SHEAR(direction, suffix, Real, name, Back, pixel, vertical, ...) \
    vImage_Error vImage##direction##Shear##suffix##_##name(const vImage_Buffer *src, const vImage_Buffer *dest, \
        vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, Real translate, Real shearSlope, \
        ResamplingFilter filter, Back backColor, vImage_Flags flags) { \
        return shear(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, translate, shearSlope, filter, pixel, flags, \
                     (PixelFormat){ __VA_ARGS__ }, vertical); \
    }
#define SHEARS(suffix, Real, name, Back, pixel, ...) \
    SHEAR(Horizontal, suffix, Real, name, Back, pixel, false, __VA_ARGS__) \
    SHEAR(Vertical, suffix, Real, name, Back, pixel, true, __VA_ARGS__)

SHEARS(, float, PlanarF, Pixel_F, &backColor, SAMPLE_F, 1, 4)
SHEARS(, float, ARGBFFFF, const Pixel_FFFF, backColor, SAMPLE_F, 4, 16)
SHEARS(, float, Planar8, Pixel_8, &backColor, SAMPLE_8, 1, 1)
SHEARS(, float, ARGB8888, const Pixel_8888, backColor, SAMPLE_8, 4, 4)
SHEARS(, float, Planar16F, Pixel_16F, &backColor, SAMPLE_16F, 1, 2)
SHEARS(, float, CbCr16F, const Pixel_16F16F, backColor, SAMPLE_16F, 2, 4)
SHEARS(, float, ARGB16F, const Pixel_ARGB_16F, backColor, SAMPLE_16F, 4, 8)
SHEARS(, float, CbCr16U, const Pixel_16U16U, backColor, SAMPLE_16U, 2, 4)
SHEARS(, float, ARGB16U, const Pixel_ARGB_16U, backColor, SAMPLE_16U, 4, 8)
SHEARS(, float, CbCr16S, const Pixel_16S16S, backColor, SAMPLE_16S, 2, 4)
SHEARS(, float, ARGB16S, const Pixel_ARGB_16S, backColor, SAMPLE_16S, 4, 8)
SHEARS(, float, Planar16U, Pixel_16U, &backColor, SAMPLE_16U, 1, 2)
SHEARS(, float, Planar16S, Pixel_16S, &backColor, SAMPLE_16S, 1, 2)
SHEARS(, float, CbCr8, const Pixel_88, backColor, SAMPLE_8, 2, 2)
SHEARS(, float, XRGB2101010W, Pixel_32U, &backColor, SAMPLE_10, 3, 4)

SHEARS(D, double, PlanarF, Pixel_F, &backColor, SAMPLE_F, 1, 4)
SHEARS(D, double, ARGBFFFF, const Pixel_FFFF, backColor, SAMPLE_F, 4, 16)
SHEARS(D, double, Planar8, Pixel_8, &backColor, SAMPLE_8, 1, 1)
SHEARS(D, double, ARGB8888, const Pixel_8888, backColor, SAMPLE_8, 4, 4)
SHEARS(D, double, Planar16F, Pixel_16F, &backColor, SAMPLE_16F, 1, 2)
SHEARS(D, double, CbCr16F, const Pixel_16F16F, backColor, SAMPLE_16F, 2, 4)
SHEARS(D, double, ARGB16F, const Pixel_ARGB_16F, backColor, SAMPLE_16F, 4, 8)
SHEARS(D, double, CbCr16U, const Pixel_16U16U, backColor, SAMPLE_16U, 2, 4)
SHEARS(D, double, ARGB16U, const Pixel_ARGB_16U, backColor, SAMPLE_16U, 4, 8)
SHEARS(D, double, CbCr16S, const Pixel_16S16S, backColor, SAMPLE_16S, 2, 4)
SHEARS(D, double, ARGB16S, const Pixel_ARGB_16S, backColor, SAMPLE_16S, 4, 8)

// Rows of the image turned by quarter turns, seen in the source.
static Lines turned_rows(const vImage_Buffer *src, size_t bytes, int quarters) {
    const ptrdiff_t row = (ptrdiff_t)src->rowBytes, pixel = (ptrdiff_t)bytes;
    uint8_t *data = src->data;
    if (quarters == 1 || quarters == 2)
        data += (ptrdiff_t)(src->width - 1) * pixel;
    if (quarters == 2 || quarters == 3)
        data += (ptrdiff_t)(src->height - 1) * row;
    switch (quarters) {
    case 0: return (Lines){ data, pixel, row };
    case 1: return (Lines){ data, row, -pixel };
    case 2: return (Lines){ data, -pixel, -row };
    default: return (Lines){ data, -row, pixel };
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probes G-XM76 and G-XM78).
// A rotation is the nearest number of quarter turns, then three shears by the rest of the angle: across, down, across.
// The image between the passes is one column wider than the sheared source, rounded down, so the result lies up to
// half a pixel off the centre, except for an angle of 0. The rest of the angle, and for ARGBFFFF the translation
// down, are floats. The formats other than the half ones ignore unknown flags.
// Our choice: angles that are not finite and sides above MAX_SIDE are refused, and the half formats, whose arguments
// were not observed, refuse unknown flags as their shears do.
static vImage_Error rotate(const vImage_Buffer *src, const vImage_Buffer *dest, void *temp, float angle,
                           const void *background, vImage_Flags flags, PixelFormat format) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    if (format.type == SAMPLE_16F && (flags & ~(vImage_Flags)(HALF_FLAGS | kvImageLeaveAlphaUnchanged)))
        return kvImageUnknownFlagsBit;
    if (src->width > MAX_SIDE || src->height > MAX_SIDE || dest->width > MAX_SIDE || dest->height > MAX_SIDE)
        return kvImageInvalidParameter;
    if (!isfinite(angle))
        return kvImageInvalidParameter;

    const double turns = floor((double)angle / M_PI_2 + 0.5), rest = (double)(float)((double)angle - turns * M_PI_2);
    const int quarters = (int)(turns - 4 * floor(turns / 4));
    const double across = -tan(rest / 2), down = sin(rest);
    const size_t width = quarters & 1 ? src->height : src->width, height = quarters & 1 ? src->width : src->height;
    const double sheared = (double)width + (double)height * fabs(across);
    if (!(sheared < (double)MAX_SIDE)) // the rest of a huge angle is no angle any more
        return kvImageInvalidParameter;
    const size_t columns = fabsf(angle) < FLT_MIN && width ? width : (size_t)sheared + 1;
    const size_t rows = height + dest->height;
    if (columns > PTRDIFF_MAX / format.bytes / rows)
        return kvImageMemoryAllocationError;
    const size_t rowBytes = columns * format.bytes;
    if (flags & kvImageGetTempBufferSize)
        return (vImage_Error)(rows * rowBytes);
    if ((!src->data && width && height) || !dest->data)
        return kvImageNullPointerArgument;

    double translate = ((double)height - (double)dest->height - down * sheared) / 2;
    if (format.type == SAMPLE_F && format.channels == 4)
        translate = (double)(float)translate;
    ResamplingFilter filter = vImageNewResamplingFilter(1, flags & kvImageHighQualityResampling);
    uint8_t *memory = temp ? temp : malloc(rows * rowBytes);
    vImage_Error error = kvImageMemoryAllocationError;
    if (filter && memory) {
        const vImage_Buffer first = { memory, height, columns, rowBytes };
        const vImage_Buffer second = { memory + height * rowBytes, dest->height, columns, rowBytes };
        error = shear_lines(turned_rows(src, format.bytes, quarters), width, 0, &first,
                            across < 0 ? (double)height * -across : 0, across, filter, background, flags, format,
                            false);
        if (error == kvImageNoError)
            error = shear_lines(image_lines(first.data, rowBytes, format.bytes, true), height, 0, &second, translate,
                                down, filter, background, flags, format, true);
        if (error == kvImageNoError)
            error = shear_lines(image_lines(second.data, rowBytes, format.bytes, false), columns, 0, dest,
                                ((double)dest->width - (double)columns - across * (double)dest->height) / 2, across,
                                filter, background, flags, format, false);
    }
    vImageDestroyResamplingFilter(filter);
    if (!temp)
        free(memory);
    return error;
}

#define ROTATE(name, Back, pixel, ...) \
    vImage_Error vImageRotate_##name(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, \
        float angleInRadians, Back backColor, vImage_Flags flags) { \
        return rotate(src, dest, tempBuffer, angleInRadians, pixel, flags, (PixelFormat){ __VA_ARGS__ }); \
    }

ROTATE(PlanarF, Pixel_F, &backColor, SAMPLE_F, 1, 4)
ROTATE(ARGBFFFF, const Pixel_FFFF, backColor, SAMPLE_F, 4, 16)
ROTATE(Planar8, Pixel_8, &backColor, SAMPLE_8, 1, 1)
ROTATE(ARGB8888, const Pixel_8888, backColor, SAMPLE_8, 4, 4)
ROTATE(Planar16F, Pixel_16F, &backColor, SAMPLE_16F, 1, 2)
ROTATE(CbCr16F, const Pixel_16F16F, backColor, SAMPLE_16F, 2, 4)
ROTATE(ARGB16F, const Pixel_ARGB_16F, backColor, SAMPLE_16F, 4, 8)
ROTATE(ARGB16U, const Pixel_ARGB_16U, backColor, SAMPLE_16U, 4, 8)
ROTATE(ARGB16S, const Pixel_ARGB_16S, backColor, SAMPLE_16S, 4, 8)
