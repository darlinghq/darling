// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests of the vImage rotations in vImageResampling.c. The pinned results are Apple's, from guest probes G-XM76 and
// G-XM78 (macOS vImage called in a Darling guest, arm64 only); the sources are generated as the probes generated
// them. Integer results are compared as hashes, float ones with a tolerance.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond, ...) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__); \
        printf("\n"); \
        g_failures++; \
    } \
} while (0)

#define EXTEND (kvImageEdgeExtend | kvImageDoNotTile)

enum { U8, U16, S16, F16, F32 };
static const size_t SIZE[] = { 1, 2, 2, 2, 4 };

static vImage_Buffer make(int type, size_t channels, size_t width, size_t height) {
    vImage_Buffer b = { calloc(width * height * channels, SIZE[type]), height, width, width * channels * SIZE[type] };
    if (!b.data)
        exit(2);
    return b;
}

static vImage_Buffer noise(int type, size_t channels, size_t width, size_t height) {
    vImage_Buffer b = make(type, channels, width, height);
    uint32_t state = 19;
    for (size_t i = 0; i < width * height * channels; i++) {
        state = state * 1664525u + 1013904223u;
        const uint16_t half = (uint16_t)(0x1400 + (state >> 16) % 0x2c00);
        if (type == U8)
            ((uint8_t *)b.data)[i] = (uint8_t)(state >> 24);
        else if (type == F32)
            ((float *)b.data)[i] = (float)(state >> 8) / 16777216.0f;
        else
            ((uint16_t *)b.data)[i] = type == F16 ? half : (uint16_t)((state >> 16) ^ (type == S16 ? 0x8000 : 0));
    }
    return b;
}

static void test_integers(void) { // eight angles, each filled and extended, with both filters
    static const float ANGLE[8] = { 0, 0.3f, 1.57079637f, -1.57079637f, 3.14159274f, 1, -2.5f, 0.785398185f };
    static const uint8_t back8[4] = { 11, 22, 33, 44 };
    static const uint16_t backU[4] = { 1111, 2222, 3333, 4444 };
    static const int16_t backS[4] = { -1111, 2222, -3333, 4444 };
    static const uint64_t EXPECTED[4] = {
    0x3ef9276e57773c71, 0xc34cd8f0e0496fb6,
    0xe2f135db259aefc8, 0x204844c032d46948 };
    for (int f = 0; f < 4; f++) { // Planar8, ARGB8888, ARGB16U, ARGB16S
        const int type = f < 2 ? U8 : f == 2 ? U16 : S16;
        const size_t channels = f ? 4 : 1;
        vImage_Buffer s = noise(type, channels, 17, 12), d = make(type, channels, 19, 15);
        uint64_t h = 0xcbf29ce484222325ull;
        for (int i = 0; i < 32; i++) {
            const vImage_Flags flags = (i & 1 ? kvImageHighQualityResampling : 0) | kvImageDoNotTile |
                                       (i & 2 ? kvImageEdgeExtend : kvImageBackgroundColorFill);
            const float angle = ANGLE[i / 4];
            vImage_Error rc = f == 0 ? vImageRotate_Planar8(&s, &d, NULL, angle, 11, flags) :
                              f == 1 ? vImageRotate_ARGB8888(&s, &d, NULL, angle, back8, flags) :
                              f == 2 ? vImageRotate_ARGB16U(&s, &d, NULL, angle, backU, flags) :
                                       vImageRotate_ARGB16S(&s, &d, NULL, angle, backS, flags);
            CHECK(rc == kvImageNoError, "format %d, case %d: %zd", f, i, rc);
            for (size_t e = 0; e < 19 * 15 * channels; e++)
                h = (h ^ (type == U8 ? ((uint8_t *)d.data)[e] : ((uint16_t *)d.data)[e])) * 0x100000001b3ull;
        }
        CHECK(h == EXPECTED[f], "format %d: %#llx", f, (unsigned long long)h);
        free(s.data), free(d.data);
    }
}

static const struct { size_t width, height, toWidth, toHeight; float angle, value[4]; } FLOATS[] = {
    { 17, 12, 19, 15, 0.300000012f, { 0.289017558f, 0.23271957f, 0.389565378f, 0.245218903f } },
    { 16, 12, 19, 15, 0.200000003f, { 0.626336873f, 0.188207f, 0.481043935f, 0.370477766f } },
    { 17, 13, 19, 15, 1.0f, { 0.45127061f, 0.389069021f, 0.38728106f, 0.523903012f } },
    { 16, 13, 19, 15, -2.5f, { 0.581619442f, 0.901496649f, 0.566118598f, 0.550608695f } },
    { 17, 12, 18, 15, 1.57079637f, { 0.666411221f, 0.244831786f, 0.41794768f, 0.736027896f } },
    { 17, 12, 19, 14, 3.14159274f, { 0.153098717f, 0.168220013f, 0.779518962f, 0.570519209f } },
    { 21, 21, 21, 21, 0.785398185f, { 0.976868153f, 0.2244533f, 0.260340959f, 0.34925124f } },
    { 24, 9, 13, 22, -1.0f, { 0.827615738f, 0.38553077f, 0.405483127f, 0.935521722f } },
    { 17, 12, 19, 15, 2.3561945f, { 0.616414666f, 0.831616223f, 0.499654889f, 0.30211699f } }
};

static void test_float(void) { // sizes of either parity; the last case needs the rest of the angle as a float
    for (size_t i = 0; i < sizeof(FLOATS) / sizeof(FLOATS[0]); i++) {
        const size_t w = FLOATS[i].toWidth, h = FLOATS[i].toHeight;
        const size_t at[4] = { h * 2 / 5 * w + 1, h / 3 * w + w / 3, h / 2 * w + w / 2, (h - 2) * w + w / 4 };
        vImage_Buffer s = noise(F32, 1, FLOATS[i].width, FLOATS[i].height), d = make(F32, 1, w, h);
        vImage_Error rc = vImageRotate_PlanarF(&s, &d, NULL, FLOATS[i].angle, 0, EXTEND);
        CHECK(rc == kvImageNoError, "case %zu: %zd", i, rc);
        for (int k = 0; k < 4; k++) {
            const float got = ((float *)d.data)[at[k]];
            CHECK(fabsf(got - FLOATS[i].value[k]) <= 2e-6f, "case %zu at %d: %.9g", i, k, (double)got);
        }
        free(s.data), free(d.data);
    }
}

static const struct { size_t channels; float angle; vImage_Flags flags; uint16_t value[4]; } HALVES[] = {
    { 1, 0.300000012f, 0x4, { 0x3000, 0x3498, 0x36ed, 0x31e1 } },
    { 1, -2.5f, 0x28, { 0x1c04, 0x379d, 0x3655, 0x2d4b } },
    { 2, 0.300000012f, 0x4, { 0x3000, 0xa4c5, 0x3405, 0x3095 } },
    { 2, -2.5f, 0x28, { 0x2dfa, 0x2880, 0x37de, 0xab4c } },
    { 4, 0.300000012f, 0x4, { 0x3000, 0xa903, 0x3104, 0x3cec } },
    { 4, -2.5f, 0x28, { 0x3a2e, 0x3499, 0x3c10, 0x2aab } }
};

static void test_half(void) {
    static const uint16_t back[4] = { 0x3000, 0x3400, 0x3600, 0x3800 };
    static const size_t AT[4] = { 0, 4 * 19 + 5, 9 * 19 + 12, 12 * 19 + 3 };
    for (size_t i = 0; i < sizeof(HALVES) / sizeof(HALVES[0]); i++) {
        const size_t n = HALVES[i].channels;
        const float angle = HALVES[i].angle;
        const vImage_Flags flags = HALVES[i].flags | kvImageDoNotTile;
        vImage_Buffer s = noise(F16, n, 17, 12), d = make(F16, n, 19, 15);
        vImage_Error rc = n == 1 ? vImageRotate_Planar16F(&s, &d, NULL, angle, back[0], flags) :
                          n == 2 ? vImageRotate_CbCr16F(&s, &d, NULL, angle, back, flags) :
                                   vImageRotate_ARGB16F(&s, &d, NULL, angle, back, flags);
        CHECK(rc == kvImageNoError, "case %zu: %zd", i, rc);
        for (int k = 0; k < 4; k++) {
            const uint16_t got = ((uint16_t *)d.data)[AT[k] * n];
            CHECK(abs(got - HALVES[i].value[k]) <= 1, "case %zu at %d: %#x", i, k, got);
        }
        free(s.data), free(d.data);
    }
}

static void test_arguments(void) {
    static const float back[4] = { 0.125f, 0.25f, 0.375f, 0.5f }, right = 1.57079637f;
    const vImage_Flags fill = kvImageBackgroundColorFill | kvImageDoNotTile;
    vImage_Buffer s = noise(F32, 4, 17, 12), d = make(F32, 4, 19, 15), e = make(F32, 4, 19, 15), empty = s;
    vImage_Error size = vImageRotate_ARGBFFFF(&s, &d, NULL, 1, back, fill | kvImageGetTempBufferSize);
    CHECK(size > 0, "size: %zd", size);
    uint8_t *temp = malloc((size_t)size + 1);
    temp[size] = 0x5a;
    CHECK(!vImageRotate_ARGBFFFF(&s, &d, NULL, 1, back, fill) && !vImageRotate_ARGBFFFF(&s, &e, temp, 1, back, fill) &&
          !memcmp(d.data, e.data, 19 * 15 * 16) && temp[size] == 0x5a, "with a temporary buffer");
    free(temp);
    // G-XM76: at 90 degrees one column of ARGBFFFF differs from PlanarF, which has a column of its own a phase lower
    CHECK(!vImageRotate_ARGBFFFF(&s, &d, NULL, right, back, EXTEND), "90 degrees");
    for (int i = 0; i < 4; i++) {
        static const float EXPECTED[4] = { 0.626845598f, 0.465129465f, 0.0263820365f, 0.967458248f };
        const float got = ((float *)d.data)[(7 * 19 + 8) * 4 + i];
        CHECK(fabsf(got - EXPECTED[i]) <= 2e-6f, "90 degrees, channel %d: %.9g", i, (double)got);
    }
    CHECK(vImageRotate_ARGBFFFF(NULL, &d, NULL, 1, back, fill) == kvImageNullPointerArgument, "no source");
    CHECK(vImageRotate_ARGBFFFF(&s, NULL, NULL, 1, back, fill) == kvImageNullPointerArgument, "no destination");
    for (int i = 0; i < 4; i++) { // an empty source is all background
        empty.width = i & 1 ? 0 : 17;
        empty.height = i & 1 ? 12 : 0;
        vImage_Error rc = vImageRotate_ARGBFFFF(&empty, &d, NULL, i & 2 ? 0 : 0.3f, back, fill);
        int wrong = 0;
        for (size_t p = 0; p < 19 * 15 * 4; p++)
            wrong += fabsf(((float *)d.data)[p] - back[p % 4]) > 1e-6f;
        CHECK(rc == kvImageNoError && !wrong, "empty %d: %zd, %d wrong", i, rc, wrong);
    }
    free(s.data), free(d.data), free(e.data);
}

int main(void) {
    test_integers();
    test_float();
    test_half();
    test_arguments();
    puts(g_failures ? "FAIL" : "PASS");
    return g_failures != 0;
}
