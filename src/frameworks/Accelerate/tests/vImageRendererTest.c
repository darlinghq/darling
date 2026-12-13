/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Lubos Dolezel
 */

#include <Accelerate/Accelerate.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static void triangle(const float *position, float *weight, unsigned long count, void *data)
{
    size_t *evaluations = data;
    *evaluations += count;
    float sum = 0;
    for (unsigned long i = 0; i < count; ++i) {
        weight[i] = fmaxf(0, 1 - fabsf(position[i]));
        sum += weight[i];
    }
    if (sum != 0) {
        for (unsigned long i = 0; i < count; ++i)
            weight[i] /= sum;
    }
}

static int testFilters(void)
{
    __typeof__(vImageGetResamplingFilterSize) *sizeForFilter = dlsym(RTLD_DEFAULT, "vImageGetResamplingFilterSize");
    __typeof__(vImageNewResamplingFilterForFunctionUsingBuffer) *createFilter =
        dlsym(RTLD_DEFAULT, "vImageNewResamplingFilterForFunctionUsingBuffer");
    __typeof__(vImageGetResamplingFilterExtent) *extent = dlsym(RTLD_DEFAULT, "vImageGetResamplingFilterExtent");
    __typeof__(vImageHorizontalShear_ARGB8888) *horizontal = dlsym(RTLD_DEFAULT, "vImageHorizontalShear_ARGB8888");
    __typeof__(vImageVerticalShear_ARGB8888) *vertical = dlsym(RTLD_DEFAULT, "vImageVerticalShear_ARGB8888");
    CHECK(sizeForFilter && createFilter && extent && horizontal && vertical);

    uint8_t input[6][28], output[3][24];
    for (unsigned y = 0; y < 6; ++y)
        for (unsigned x = 0; x < 7; ++x)
            memset(&input[y][x * 4], 20 + x * 8 + y * 24, 4);
    vImage_Buffer in = {input, 6, 7, sizeof(input[0])}, out = {output, 3, 5, sizeof(output[0])};
    const Pixel_8888 background = {5, 5, 5, 5};
    vImage_Flags fill = kvImageBackgroundColorFill | kvImageDoNotTile;
    size_t evaluations = 0;
    size_t bytes = sizeForFilter(1, triangle, 2, 0);
    CHECK(bytes > 0);
    ResamplingFilter filter = malloc(bytes);
    CHECK(filter);
    CHECK(createFilter(filter, 1, triangle, 2, &evaluations, 0) == kvImageNoError);
    CHECK(extent(filter, 0) == 2 && evaluations > 0);
    size_t initializedSamples = evaluations;

    memset(output, 0xee, sizeof(output));
    CHECK(horizontal(&in, &out, 1, 2, 0, 0, filter, background, fill) == kvImageNoError);
    for (unsigned y = 0; y < 3; ++y) {
        CHECK(memcmp(output[y], &input[y + 2][4], 20) == 0);
        CHECK(output[y][20] == 0xee && output[y][23] == 0xee);
    }

    CHECK(horizontal(&in, &out, 0, 0, 0.5f, 0.25f, filter, background, fill) == kvImageNoError);
    const uint8_t horizontalUnits[] = {5, 18, 27, 35, 43};
    for (unsigned x = 0; x < 5; ++x)
        CHECK(output[0][x * 4] == horizontalUnits[x]);

    CHECK(vertical(&in, &out, 0, 0, 0.5f, 0.25f, filter, background, fill) == kvImageNoError);
    const uint8_t verticalUnits[] = {35, 49, 63, 77, 91};
    for (unsigned x = 0; x < 5; ++x)
        CHECK(output[0][x * 4] == verticalUnits[x]);
    CHECK(horizontal(&in, &out, 0, 0, 1, 0, filter, background, kvImageNoFlags) == kvImageNoError);
    CHECK(output[0][0] == 5 && output[0][4] == 20);
    memset(output, 0xee, sizeof(output));
    CHECK(horizontal(&in, &out, 0, 0, 1, 0, filter, background,
                     fill | kvImageEdgeExtend | kvImageLeaveAlphaUnchanged) == kvImageNoError);
    CHECK(output[0][0] == 20 && output[0][4] == 20);
    CHECK(evaluations == initializedSamples);
    free(filter);

    bytes = sizeForFilter(2, triangle, 2, 0);
    CHECK(bytes > 0);
    filter = malloc(bytes);
    CHECK(filter);
    CHECK(createFilter(filter, 2, triangle, 2, &evaluations, 0) == kvImageNoError);
    CHECK(horizontal(&in, &out, 0, 0, 1, 0, filter, background, fill) == kvImageNoError);
    CHECK(output[0][0] == 9 && output[0][4] == 16 && output[0][8] == 22);
    CHECK(vertical(&in, &out, 0, 0, 1, 0, filter, background, fill) == kvImageNoError);
    CHECK(output[0][0] == 62 && output[1][0] == 74 && output[2][0] == 86);
    free(filter);

    bytes = sizeForFilter(0.5f, triangle, 2, fill);
    CHECK(bytes > 0);
    filter = malloc(bytes);
    CHECK(filter);
    CHECK(createFilter(filter, 0.5f, triangle, 2, &evaluations, fill) == kvImageNoError);
    vImage_Buffer half = {output, 3, 3, sizeof(output[0])};
    CHECK(horizontal(&in, &half, 0, 0, 0, 0, filter, background, fill) == kvImageNoError);
    CHECK(output[0][0] == 23 && output[0][4] == 40 && output[0][8] == 56);
    CHECK(vertical(&in, &half, 0, 0, 1.5f, 0, filter, background, fill) == kvImageNoError);
    CHECK(output[0][0] == 33 && output[1][0] == 80 && output[2][0] == 108);
    free(filter);

    const vImage_Flags defaultFlags[] = {fill, fill | kvImageHighQualityResampling};
    const vImagePixelCount defaultExtents[] = {3, 5};
    for (unsigned i = 0; i < 2; ++i) {
        bytes = sizeForFilter(1, NULL, 0, defaultFlags[i]);
        CHECK(bytes > 0 && bytes == sizeForFilter(1, NULL, 8, defaultFlags[i]));
        filter = malloc(bytes);
        CHECK(filter);
        CHECK(createFilter(filter, 1, NULL, 0, NULL, defaultFlags[i]) == kvImageNoError);
        CHECK(extent(filter, 0) == defaultExtents[i]);
        CHECK(horizontal(&in, &out, 1, 2, 0, 0, filter, background, defaultFlags[i]) == kvImageNoError);
        CHECK(memcmp(output[0], &input[2][4], 20) == 0);
        free(filter);
    }
    return 0;
}

static int testCompositing(void)
{
    __typeof__(vImageSelectChannels_ARGB8888) *selectChannels = dlsym(RTLD_DEFAULT, "vImageSelectChannels_ARGB8888");
    __typeof__(vImagePremultipliedAlphaBlend_BGRA8888) *blend = dlsym(RTLD_DEFAULT, "vImagePremultipliedAlphaBlend_BGRA8888");
    CHECK(selectChannels && blend);

    uint8_t top[] = {50,40,30,128,255,255,255,1,0,0,0,0};
    uint8_t bottom[] = {80,70,60,255,100,150,200,100,14,25,36,47};
    uint8_t output[16];
    memset(output, 0xee, sizeof(output));
    vImage_Buffer a = {top, 1, 3, sizeof(top)}, b = {bottom, 1, 3, sizeof(bottom)},
                  dest = {output, 1, 3, sizeof(output)};
    const uint8_t mixed[] = {50,70,60,128,255,150,200,1,0,25,36,0};
    const uint8_t composited[] = {90,75,60,255,255,255,255,101,14,25,36,47};
    CHECK(selectChannels(&a, &b, &dest, 9, kvImageNoFlags) == kvImageNoError);
    CHECK(memcmp(output, mixed, sizeof(mixed)) == 0 && output[12] == 0xee);
    CHECK(blend(&a, &b, &dest, kvImageNoFlags) == kvImageNoError);
    CHECK(memcmp(output, composited, sizeof(composited)) == 0 && output[12] == 0xee);
    CHECK(selectChannels(&a, &b, &b, 9, kvImageNoFlags) == kvImageNoError);
    CHECK(memcmp(bottom, mixed, sizeof(mixed)) == 0);
    dest.width = 4;
    CHECK(selectChannels(&a, &b, &dest, 9, kvImageNoFlags) == kvImageRoiLargerThanInputBuffer);
    CHECK(blend(&a, &b, &dest, kvImageNoFlags) == kvImageRoiLargerThanInputBuffer);
    return 0;
}

int main(void)
{
    if (testFilters() || testCompositing())
        return 1;
    puts("PASS vImage renderer operations");
    return 0;
}
