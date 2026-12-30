/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "VNImageSampling.h"

#include <math.h>
#include <stdlib.h>

typedef struct {
    float r, g, b;
} RGB;

typedef struct {
    size_t low, high;
    float fraction;
} AxisSample;

enum { VNMaxSubsamples = 8, VNMaxAxisWeights = 2 * VNMaxSubsamples };

typedef struct {
    AxisSample center;
    size_t index[VNMaxAxisWeights];
    float weight[VNMaxAxisWeights];
    unsigned count;
} AxisKernel;

static RGB readRGB(const VNImageView *image, size_t x, size_t y)
{
    const uint8_t *row = image->base + y * image->stride;
    if (image->chroma) {
        const uint8_t *chroma = image->chroma + y / 2 * image->chromaStride + x / 2 * 2;
        bool full = image->format == VNImage420Full;
        float luma = (row[x] - (full ? 0 : 16)) / (full ? 255.0f : 219.0f);
        float cb = (chroma[0] - 128) / (full ? 255.0f : 224.0f);
        float cr = (chroma[1] - 128) / (full ? 255.0f : 224.0f);
        float r = luma + 2 * (1 - image->kr) * cr;
        float b = luma + 2 * (1 - image->kb) * cb;
        float g = (luma - image->kr * r - image->kb * b) / (1 - image->kr - image->kb);
        return (RGB){VNUnitProbability(r), VNUnitProbability(g), VNUnitProbability(b)};
    }
    const uint8_t *p = row + x * 4;
    // GUESS: treat missing profiles as sRGB and fully transparent pixels as black.
    float scale = p[3] ? 1.0f / p[3] : 0;
    bool bgra = image->format == VNImageBGRA;
    return (RGB){VNUnitProbability(p[bgra ? 2 : 0] * scale), VNUnitProbability(p[1] * scale),
        VNUnitProbability(p[bgra ? 0 : 2] * scale)};
}

static double clip(double value, double last)
{
    return value < 0 ? 0 : (value > last ? last : value);
}

static AxisSample axisSample(double position, size_t size)
{
    if (position <= 0)
        return (AxisSample){0, size > 1, 0};
    if (position >= (double)(size - 1))
        return (AxisSample){size - 1, size - 1, 0};
    size_t low = position;
    return (AxisSample){low, low + 1, position - low};
}

static RGB bilinear(const VNImageView *image, AxisSample x, AxisSample y)
{
    float fx = x.fraction, fy = y.fraction;
    RGB a = readRGB(image, x.low, y.low), b = readRGB(image, x.high, y.low);
    RGB c = readRGB(image, x.low, y.high), d = readRGB(image, x.high, y.high);
    return (RGB){
        VNUnitProbability((a.r + (b.r - a.r) * fx) * (1 - fy) + (c.r + (d.r - c.r) * fx) * fy),
        VNUnitProbability((a.g + (b.g - a.g) * fx) * (1 - fy) + (c.g + (d.g - c.g) * fx) * fy),
        VNUnitProbability((a.b + (b.b - a.b) * fx) * (1 - fy) + (c.b + (d.b - c.b) * fx) * fy),
    };
}

static unsigned subsamples(double ratio)
{
    return ratio <= 1 ? 1 : (unsigned)fmin(VNMaxSubsamples, ceil(ratio));
}

static void addWeight(AxisKernel *kernel, size_t index, float weight)
{
    if (!weight)
        return;
    for (unsigned i = 0; i < kernel->count; ++i)
        if (kernel->index[i] == index) {
            kernel->weight[i] += weight;
            return;
        }
    // Each of the at most eight samples contributes at most two weights.
    unsigned i = kernel->count++;
    kernel->index[i] = index;
    kernel->weight[i] = weight;
}

static void sampleAxis(AxisKernel *kernels, unsigned count, unsigned taps,
    double fitStart, double fitSize, double roiStart, double roiSize, size_t sourceSize, bool reverse)
{
    const float scale = 1.0f / taps;
    for (unsigned index = 0; index < count; ++index) {
        AxisKernel *kernel = &kernels[index];
        kernel->count = 0;
        for (unsigned tap = 0; tap < taps; ++tap) {
            double position = (index + (tap + 0.5) / taps - fitStart) / fitSize;
            double uv = roiStart + clip(position, 1) * roiSize;
            if (reverse)
                uv = 1 - uv;
            AxisSample sample = axisSample(uv * sourceSize - 0.5, sourceSize);
            if (taps == 1)
                kernel->center = sample;
            addWeight(kernel, sample.low, (1 - sample.fraction) * scale);
            addWeight(kernel, sample.high, sample.fraction * scale);
        }
    }
}

static RGB sampleArea(const VNImageView *image, const AxisKernel *x, const AxisKernel *y, bool shrinking)
{
    if (!shrinking)
        return bilinear(image, x->center, y->center);

    // Bilinear sampling is separable. Sum the weights of repeated source pixels
    // on each axis before evaluating the regular grid average.
    RGB sum = {0};
    for (unsigned j = 0; j < y->count; ++j) {
        RGB row = {0};
        for (unsigned i = 0; i < x->count; ++i) {
            RGB sample = readRGB(image, x->index[i], y->index[j]);
            float weight = x->weight[i];
            row.r += sample.r * weight;
            row.g += sample.g * weight;
            row.b += sample.b * weight;
        }
        float weight = y->weight[j];
        sum.r += row.r * weight;
        sum.g += row.g * weight;
        sum.b += row.b * weight;
    }
    return (RGB){VNUnitProbability(sum.r), VNUnitProbability(sum.g), VNUnitProbability(sum.b)};
}

VNImageGrid VNFitImageGrid(unsigned width, unsigned height, double roiWidth, double roiHeight)
{
    // GUESS: fit without stretching and extend the edge into any padding.
    double aspect = roiWidth / roiHeight;
    double fitWidth = fmin(width, fmax(1, height * aspect));
    double fitHeight = fmin(height, fmax(1, width / aspect));
    return (VNImageGrid){width, height,
        {(width - fitWidth) / 2, (height - fitHeight) / 2, fitWidth, fitHeight}};
}

bool VNSampleImageGrid(const VNImageView *image, VNImageTransform transform, VNImageRegion roi,
    VNImageGrid grid, float *result, bool luminance)
{
    if (!grid.width || !grid.height || grid.width > VNMaxMaskSide || grid.height > VNMaxMaskSide)
        return false;
    size_t uprightWidth = transform.swapped ? image->height : image->width;
    size_t uprightHeight = transform.swapped ? image->width : image->height;
    unsigned nx = subsamples(uprightWidth * roi.width / grid.fit.width);
    unsigned ny = subsamples(uprightHeight * roi.height / grid.fit.height);
    AxisKernel *columns = malloc((grid.width + grid.height) * sizeof(*columns));
    if (!columns)
        return false;
    AxisKernel *rows = columns + grid.width;
    sampleAxis(columns, grid.width, nx, grid.fit.left, grid.fit.width, roi.left, roi.width,
        uprightWidth, transform.reverseX);
    sampleAxis(rows, grid.height, ny, grid.fit.top, grid.fit.height, roi.top, roi.height,
        uprightHeight, transform.reverseY);

    const bool shrinking = nx > 1 || ny > 1;
    for (unsigned y = 0; y < grid.height; ++y)
        for (unsigned x = 0; x < grid.width; ++x) {
            const AxisKernel *horizontal = transform.swapped ? &rows[y] : &columns[x];
            const AxisKernel *vertical = transform.swapped ? &columns[x] : &rows[y];
            RGB pixel = sampleArea(image, horizontal, vertical, shrinking);
            if (luminance) {
                *result++ = pixel.r * 0.2126f + pixel.g * 0.7152f + pixel.b * 0.0722f;
            } else {
                *result++ = pixel.r;
                *result++ = pixel.g;
                *result++ = pixel.b;
            }
        }
    free(columns);
    return true;
}

void VNReprojectMask(const float *map, VNImageGrid model, float *mask, unsigned width, unsigned height)
{
    for (unsigned y = 0; y < height; ++y) {
        AxisSample sy = axisSample(model.fit.top + (y + 0.5) * model.fit.height / height - 0.5, model.height);
        const float *top = map + sy.low * model.width, *bottom = map + sy.high * model.width;
        for (unsigned x = 0; x < width; ++x) {
            AxisSample sx = axisSample(model.fit.left + (x + 0.5) * model.fit.width / width - 0.5, model.width);
            float a = top[sx.low] + (top[sx.high] - top[sx.low]) * sx.fraction;
            float b = bottom[sx.low] + (bottom[sx.high] - bottom[sx.low]) * sx.fraction;
            *mask++ = a * (1 - sy.fraction) + b * sy.fraction;
        }
    }
}
