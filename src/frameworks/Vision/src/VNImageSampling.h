/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef VN_IMAGE_SAMPLING_H
#define VN_IMAGE_SAMPLING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { VNMaxMaskSide = 2016 };

typedef enum {
    VNImageRGBA, VNImageBGRA, VNImage420Video, VNImage420Full,
} VNImagePixelFormat;

typedef struct {
    const uint8_t *base, *chroma;
    size_t width, height, stride, chromaStride;
    VNImagePixelFormat format;
    float kr, kb;
} VNImageView;

typedef struct {
    bool swapped, reverseX, reverseY;
} VNImageTransform;

typedef struct {
    double left, top, width, height;
} VNImageRegion;

typedef struct {
    unsigned width, height;
    VNImageRegion fit;
} VNImageGrid;

__attribute__((visibility("hidden"))) VNImageGrid VNFitImageGrid(unsigned width, unsigned height,
    double roiWidth, double roiHeight);

/* The source rows and storage are validated by the caller. The region is in
 * upright, normalized, top-left-origin coordinates. */
__attribute__((visibility("hidden"))) bool VNSampleImageGrid(const VNImageView *image,
    VNImageTransform transform, VNImageRegion roi, VNImageGrid grid, float *result, bool luminance);

__attribute__((visibility("hidden"))) void VNReprojectMask(const float *map, VNImageGrid model,
    float *mask, unsigned width, unsigned height);

static inline float VNUnitProbability(float value)
{
    return value < 0 ? 0 : (value > 1 ? 1 : value);
}

static inline float VNFastMaskProbability(float value)
{
    return value < 0.5f ? VNUnitProbability((value - 0.48f) * 50) * (8.0f / 255)
        : (247.0f + 8.0f * VNUnitProbability((value - 0.5f) * 50)) / 255;
}

#ifdef __cplusplus
}
#endif
#endif
