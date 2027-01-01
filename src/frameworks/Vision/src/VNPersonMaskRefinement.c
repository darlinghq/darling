/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

// Separable truncated box means, with double-precision running sums.
static void boxMean(const float *src, float *horizontal, float *dst, unsigned w, unsigned h, unsigned radius)
{
    for (unsigned y = 0; y < h; ++y) {
        const float *row = src + (size_t)y * w;
        float *out = horizontal + (size_t)y * w;
        double sum = 0;
        for (unsigned x = 0; x < radius && x < w; ++x)
            sum += row[x];
        for (unsigned x = 0; x < w; ++x) {
            unsigned lo = x > radius ? x - radius : 0;
            unsigned hi = x + radius < w ? x + radius : w - 1;
            if (x + radius < w)
                sum += row[hi];
            out[x] = (float)(sum / (hi - lo + 1));
            if (x >= radius)
                sum -= row[lo];
        }
    }
    double sums[2016] = {0};
    for (unsigned y = 0; y < radius && y < h; ++y)
        for (unsigned x = 0; x < w; ++x)
            sums[x] += horizontal[(size_t)y * w + x];
    for (unsigned y = 0; y < h; ++y) {
        unsigned lo = y > radius ? y - radius : 0;
        unsigned hi = y + radius < h ? y + radius : h - 1;
        double scale = 1.0 / (hi - lo + 1);
        for (unsigned x = 0; x < w; ++x) {
            if (y + radius < h)
                sums[x] += horizontal[(size_t)hi * w + x];
            dst[(size_t)y * w + x] = (float)(sums[x] * scale);
            if (y >= radius)
                sums[x] -= horizontal[(size_t)lo * w + x];
        }
    }
}

__attribute__((visibility("hidden")))
bool VNRefinePersonMask(float *mask, const float *guide, unsigned width, unsigned height)
{
    if (!width || !height || width > 2016 || height > 2016)
        return false;
    const size_t count = (size_t)width * height;
    float *work = malloc(7 * count * sizeof(*work));
    if (!work)
        return false;
    float *horizontal = work, *product = work + count, *meanGuide = work + 2 * count;
    float *meanMask = work + 3 * count, *variance = work + 4 * count;
    float *covariance = work + 5 * count, *meanSlope = work + 6 * count;

    // GUESS: radius and regularization for normalized luma.
    // Local linear coefficients follow He, Sun and Tang, Guided Image Filtering, equations 5–8.
    const unsigned radius = 8;
    const float epsilon = 0.0004f;
    boxMean(guide, horizontal, meanGuide, width, height, radius);
    boxMean(mask, horizontal, meanMask, width, height, radius);
    for (size_t i = 0; i < count; ++i)
        product[i] = guide[i] * guide[i];
    boxMean(product, horizontal, variance, width, height, radius);
    for (size_t i = 0; i < count; ++i)
        product[i] = guide[i] * mask[i];
    boxMean(product, horizontal, covariance, width, height, radius);

    for (size_t i = 0; i < count; ++i) {
        variance[i] -= meanGuide[i] * meanGuide[i];
        float slope = variance[i] > 1e-6f
            ? (covariance[i] - meanGuide[i] * meanMask[i]) / (variance[i] + epsilon) : 0;
        covariance[i] = slope;
        product[i] = slope * meanGuide[i];
    }
    boxMean(covariance, horizontal, meanSlope, width, height, radius);
    boxMean(product, horizontal, meanMask, width, height, radius);
    // Keep only the guide-dependent detail so locally flat areas keep their original mask.
    for (size_t i = 0; i < count; ++i)
        if (variance[i] > 1e-6f) {
            float value = mask[i] + (meanSlope[i] * guide[i] - meanMask[i]);
            mask[i] = value < 0 ? 0 : (value > 1 ? 1 : value);
        }

    free(work);
    return true;
}
