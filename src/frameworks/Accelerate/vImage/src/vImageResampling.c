/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#include <Accelerate/vImage.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct vImageResamplingFilter {
    double scale;
    size_t extent;
    size_t taps;
    size_t phases;
    float weights[];
};

static size_t filterLayout(float scale, float width, struct vImageResamplingFilter *result)
{
    if (!isfinite(scale) || !isfinite(width) || scale <= 0 || width <= 0)
        return 0;

    double samplingScale = fmin(scale, 1);
    double extent = ceil(width / samplingScale);
    if (extent > INT_MAX / 2)
        return 0;
    size_t taps = (size_t)extent * 2 + 1;
    // At most 1/64 of a unit between phases in the callback's coordinate space.
    size_t phases = (size_t)ceil(64 * samplingScale);
    if (taps > (SIZE_MAX - sizeof(*result)) / sizeof(float) / phases)
        return 0;
    if (result) {
        result->scale = scale;
        result->extent = (size_t)extent;
        result->taps = taps;
        result->phases = phases;
    }
    return sizeof(*result) + taps * phases * sizeof(float);
}

static float defaultKernelWidth(vImage_Flags flags)
{
    return flags & kvImageHighQualityResampling ? 5 : 3;
}

static void lanczos(const float *positions, float *weights, unsigned long count, void *userData);

size_t vImageGetResamplingFilterSize(float scale, vImageResamplingKernel kernel, float kernelWidth, vImage_Flags flags)
{
    return filterLayout(scale, kernel ? kernelWidth : defaultKernelWidth(flags), NULL);
}

vImage_Error vImageNewResamplingFilterForFunctionUsingBuffer(ResamplingFilter filter, float scale,
                                                            vImageResamplingKernel kernel, float kernelWidth,
                                                            void *userData, vImage_Flags flags)
{
    if (!filter)
        return kvImageNullPointerArgument;
    if (!kernel) {
        kernel = lanczos;
        kernelWidth = defaultKernelWidth(flags);
        userData = &kernelWidth;
    }
    if (!filterLayout(scale, kernelWidth, filter))
        return kvImageInvalidParameter;

    float *positions = malloc(filter->taps * sizeof(*positions));
    if (!positions)
        return kvImageMemoryAllocationError;
    double samplingScale = fmin(scale, 1);
    for (size_t phase = 0; phase < filter->phases; ++phase) {
        double fraction = (double)phase / filter->phases;
        float *weights = filter->weights + phase * filter->taps;
        for (size_t tap = 0; tap < filter->taps; ++tap)
            positions[tap] = ((double)tap - filter->extent - fraction) * samplingScale;
        kernel(positions, weights, filter->taps, userData);

        double total = 0;
        for (size_t tap = 0; tap < filter->taps; ++tap) {
            if (fabsf(positions[tap]) > kernelWidth || !isfinite(weights[tap]))
                weights[tap] = 0;
            total += weights[tap];
        }
        if (total != 0) {
            for (size_t tap = 0; tap < filter->taps; ++tap)
                weights[tap] /= total;
        }
    }
    free(positions);
    return kvImageNoError;
}

static void lanczos(const float *positions, float *weights, unsigned long count, void *userData)
{
    const double radius = *(const float *)userData;
    const double pi = 3.14159265358979323846;
    for (unsigned long i = 0; i < count; ++i) {
        double x = fabs(positions[i]);
        if (x == 0)
            weights[i] = 1;
        else if (x >= radius || x == floor(x))
            weights[i] = 0;
        else {
            double angle = pi * x;
            double window = angle / radius;
            weights[i] = sin(angle) / angle * sin(window) / window;
        }
    }
}

ResamplingFilter vImageNewResamplingFilter(float scale, vImage_Flags flags)
{
    size_t size = vImageGetResamplingFilterSize(scale, NULL, 0, flags);
    ResamplingFilter filter = size ? malloc(size) : NULL;
    if (filter && vImageNewResamplingFilterForFunctionUsingBuffer(filter, scale, NULL, 0, NULL, flags)) {
        free(filter);
        filter = NULL;
    }
    return filter;
}

void vImageDestroyResamplingFilter(ResamplingFilter filter)
{
    free(filter);
}

vImagePixelCount vImageGetResamplingFilterExtent(ResamplingFilter filter, vImage_Flags flags)
{
    (void)flags;
    return filter ? filter->extent : 0;
}

static bool validRows(const vImage_Buffer *buffer)
{
    return buffer->width <= SIZE_MAX / 4 && buffer->rowBytes >= buffer->width * 4 &&
           buffer->height - 1 <= (SIZE_MAX - buffer->width * 4) / buffer->rowBytes;
}

static void sample(const uint8_t *line, size_t step, size_t length, double position, ResamplingFilter filter,
                   const uint8_t *background, bool extend, uint8_t *output)
{
    if (position < -(double)filter->extent - 1 || position >= (double)length + filter->extent + 1) {
        const uint8_t *pixel = background;
        if (extend)
            pixel = position < 0 ? line : line + (length - 1) * step;
        memcpy(output, pixel, 4);
        return;
    }

    double integer = floor(position);
    size_t phase = (size_t)((position - integer) * filter->phases + 0.5);
    if (phase == filter->phases) {
        phase = 0;
        integer += 1;
    }
    int64_t index = (int64_t)integer - (int64_t)filter->extent;
    const float *weights = filter->weights + phase * filter->taps;
    double channels[4] = {0};
    for (size_t tap = 0; tap < filter->taps; ++tap, ++index) {
        if (weights[tap] == 0)
            continue;
        const uint8_t *pixel = background;
        if (index >= 0 && (uint64_t)index < length)
            pixel = line + (size_t)index * step;
        else if (extend)
            pixel = index < 0 ? line : line + (length - 1) * step;
        for (unsigned c = 0; c < 4; ++c)
            channels[c] += pixel[c] * (double)weights[tap];
    }
    for (unsigned c = 0; c < 4; ++c)
        output[c] = (uint8_t)fmin(255, fmax(0, floor(channels[c] + 0.5)));
}

static vImage_Error shear(const vImage_Buffer *src, const vImage_Buffer *dest, size_t offsetX, size_t offsetY,
                          float translate, float slope, ResamplingFilter filter, const Pixel_8888 backColor,
                          vImage_Flags flags, bool vertical)
{
    static const Pixel_8888 clear = {0};
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    if (src->width == 0 || src->height == 0 || !isfinite(translate) || !isfinite(slope))
        return kvImageInvalidParameter;
    if (!validRows(src) || !validRows(dest))
        return kvImageInvalidRowBytes;
    if (src->data == dest->data)
        return kvImageOutOfPlaceOperationRequired;

    size_t lines = vertical ? dest->width : dest->height;
    size_t sourceLines = vertical ? src->width : src->height;
    size_t lineOffset = vertical ? offsetX : offsetY;
    if (lineOffset > sourceLines || lines > sourceLines - lineOffset)
        return kvImageBufferSizeMismatch;
    ResamplingFilter defaultFilter = NULL;
    if (!filter) {
        defaultFilter = vImageNewResamplingFilter(1, flags);
        if (!defaultFilter)
            return kvImageMemoryAllocationError;
        filter = defaultFilter;
    }

    size_t length = vertical ? src->height : src->width;
    size_t pixels = vertical ? dest->height : dest->width;
    size_t srcLine = vertical ? 4 : src->rowBytes;
    size_t dstLine = vertical ? 4 : dest->rowBytes;
    size_t srcStep = vertical ? src->rowBytes : 4;
    size_t dstStep = vertical ? dest->rowBytes : 4;
    // QUIRK: the shear uses a supplied background without the fill flag.
    // Extension takes priority if both flags are set, and LeaveAlphaUnchanged
    // is ignored. Black-box macOS 26.7.3, covered by vImageRendererTest.
    const uint8_t *background = backColor ? backColor : clear;
    for (size_t i = 0; i < lines; ++i) {
        const uint8_t *input = (const uint8_t *)src->data + (lineOffset + i) * srcLine;
        uint8_t *output = (uint8_t *)dest->data + i * dstLine;
        // vImage measures translations from the left on horizontal passes and
        // from the bottom on vertical passes.
        double origin;
        if (vertical)
            origin = (0.5 + translate + slope * ((double)offsetX + i + 0.5) - pixels) /
                     filter->scale + offsetY + pixels - 0.5;
        else
            origin = (0.5 + offsetX - translate +
                      slope * ((double)offsetY + i - (src->height - 1) / 2.0)) / filter->scale - 0.5;
        for (size_t j = 0; j < pixels; ++j) {
            double position = origin + j / filter->scale;
            sample(input, srcStep, length, position, filter, background, flags & kvImageEdgeExtend,
                   output + j * dstStep);
        }
    }
    vImageDestroyResamplingFilter(defaultFilter);
    return kvImageNoError;
}

vImage_Error vImageHorizontalShear_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                           vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
                                           float xTranslate, float shearSlope, ResamplingFilter filter,
                                           const Pixel_8888 backColor, vImage_Flags flags)
{
    return shear(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, xTranslate, shearSlope, filter, backColor, flags, false);
}

vImage_Error vImageVerticalShear_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                         vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
                                         float yTranslate, float shearSlope, ResamplingFilter filter,
                                         const Pixel_8888 backColor, vImage_Flags flags)
{
    return shear(src, dest, srcOffsetToROI_X, srcOffsetToROI_Y, yTranslate, shearSlope, filter, backColor, flags, true);
}
