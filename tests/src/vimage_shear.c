// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests of the vImage shears in vImageResampling.c. The pinned results are Apple's, from guest probes G-XM73 and
// G-XM76 (macOS vImage called in a Darling guest, arm64 only); the sources are generated as the probes generated
// them. Results that do not depend on the last bits of the filter weights are compared as hashes, the others with a
// relative tolerance of 2e-6. A pin of 0 is a known difference: a few weights of the high quality filter at scale
// 2/3 are one unit of 1/16384 off.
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

enum { U8, U16, S16, F32 };
static const size_t SIZE[] = { 1, 2, 2, 4 };

static vImage_Buffer make(int type, size_t width, size_t height) {
    vImage_Buffer b = { calloc(width * height, SIZE[type]), height, width, width * SIZE[type] };
    if (!b.data)
        exit(2);
    return b;
}

static void put(const vImage_Buffer *b, int type, size_t x, size_t y, double value) {
    float f = (float)value;
    int32_t i = type == F32 ? 0 : (int32_t)value;
    memcpy((uint8_t *)b->data + y * b->rowBytes + x * SIZE[type], type == F32 ? (const void *)&f : (const void *)&i,
           SIZE[type]); // little endian
}

// FNV-1a, one step per element.
static uint64_t hash(uint64_t h, const vImage_Buffer *b, int type) {
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = 0; x < b->width; x++) {
            uint32_t v = 0;
            memcpy(&v, (const uint8_t *)b->data + y * b->rowBytes + x * SIZE[type], SIZE[type]);
            h = (h ^ v) * 0x100000001b3ull;
        }
    return h;
}
#define HASH_START 0xcbf29ce484222325ull

static vImage_Error shear(int type, int vertical, const vImage_Buffer *s, const vImage_Buffer *d, size_t offset,
                          float translate, float slope, ResamplingFilter f, vImage_Flags flags) {
    size_t x = vertical ? 0 : offset, y = vertical ? offset : 0;
#define SHEAR(name, back) \
    return vertical ? vImageVerticalShear_##name(s, d, x, y, translate, slope, f, back, flags) \
                    : vImageHorizontalShear_##name(s, d, x, y, translate, slope, f, back, flags)
    switch (type) {
    case U8: SHEAR(Planar8, 0);
    case U16: SHEAR(Planar16U, 0);
    case S16: SHEAR(Planar16S, 0);
    default: SHEAR(PlanarF, 0.0f);
    }
}

// ---- positions: a ramp through a filter whose weights tell its phases apart

static const int SIDES[9][2] = { { 36, 12 }, { 30, 20 }, { 28, 20 }, { 20, 30 }, { 31, 47 }, { 47, 31 }, { 29, 41 },
                                 { 13, 97 }, { 97, 13 } };

static void phases(const float *x, float *weights, unsigned long count, void *data) {
    (void)x;
    float part = (float)++*(int *)data / 4096.0f;
    for (unsigned long i = 0; i < count; i++)
        weights[i] = 0;
    weights[count / 2 - 1] = 1.0f - part;
    weights[count / 2] = part;
}

static vImage_Buffer ramp(int vertical, size_t length) {
    vImage_Buffer b = make(F32, vertical ? 1 : length, vertical ? length : 1);
    for (size_t i = 0; i < length; i++)
        put(&b, F32, vertical ? 0 : i, vertical ? i : 0, (double)i);
    return b;
}

static uint64_t shear_ramp(uint64_t h, int vertical, int from, size_t length, size_t offset, float translate,
                           ResamplingFilter filter) {
    vImage_Buffer s = ramp(vertical, (size_t)from), d = make(F32, vertical ? 1 : length, vertical ? length : 1);
    vImage_Error rc = shear(F32, vertical, &s, &d, offset, translate, 0, filter, EXTEND);
    CHECK(rc == kvImageNoError, "%d to %zu, offset %zu: %zd", from, length, offset, rc);
    h = hash(h, &d, F32);
    free(s.data);
    free(d.data);
    return h;
}

// [sides][vertical]: offsets with a full and a shorter destination, then translations
static const uint64_t POSITIONS[9 * 2] = {
    0x311ef23eff45b8a5, 0x9abeb3e011edf8e5, 0x00defa67bf1493dd, 0x472c8613badc04dd,
    0xf22a89caf0b65295, 0x70e1c1517cf8a415, 0x23f0dd91f036839d, 0xb0d694b1b8cc3c1d,
    0xb496919bc3df3ced, 0x66774735168c926d, 0x80f015ad7ac9b815, 0xc308db3758375095,
    0xe5fa746ac91b0e0d, 0x1b064dc386a2880d, 0x8cc6cb96d4d0918d, 0xc8e235eacc44888d,
    0x0862c703c28010d5, 0x046951e9eed766f5
};

static void test_positions(void) {
    static const int OFFSET[8] = { 1, 2, 3, 4, 5, 7, 8, 12 };
    static const float TRANSLATE[4] = { 0.25f, 1.0f / 3.0f, -7.5f, 100.0f };
    for (int i = 0; i < 9 * 2; i++) {
        int from = SIDES[i / 2][0], to = SIDES[i / 2][1], vertical = i % 2, calls = 0;
        float scale = (float)to / (float)from;
        ResamplingFilter filter = malloc(vImageGetResamplingFilterSize(scale, phases, 3, kvImageNoFlags));
        vImage_Error rc = vImageNewResamplingFilterForFunctionUsingBuffer(filter, scale, phases, 3, &calls,
                                                                          kvImageNoFlags);
        CHECK(rc == kvImageNoError, "filter %d: %zd", i, rc);
        uint64_t h = HASH_START;
        for (int o = 0; o < 8; o++) {
            int left = from - OFFSET[o] < 1 ? 1 : from - OFFSET[o];
            h = shear_ramp(h, vertical, from, (size_t)to, (size_t)OFFSET[o], 0, filter);
            h = shear_ramp(h, vertical, from, (size_t)(left < to ? left : to), (size_t)OFFSET[o], 0, filter);
        }
        for (int t = 0; t < 4; t++)
            h = shear_ramp(h, vertical, from, (size_t)to, 0, TRANSLATE[t], filter);
        CHECK(h == POSITIONS[i], "%d to %d, vertical %d: %#llx", from, to, vertical, (unsigned long long)h);
        free(filter);
    }
}

// ---- integer weights: impulses, pairs and constants; a slope of 1/128 moves each of the 128 lines by a phase

#define LINES 128

static const double IMPULSE[3][4] = { { 255, 128, 101, 1 }, { 65535, 32768, 12345, 1 }, { 32767, -32768, 12345, -1 } };
static const double PAIR[3][3][2] = { { { 255, 255 }, { 101, 53 }, { 1, 1 } },
                                      { { 65535, 65535 }, { 12345, 54321 }, { 1, 1 } },
                                      { { 32767, 32767 }, { 12345, -23456 }, { 1, 1 } } };
static const double CONSTANT[3][4] = { { 1, 127, 254, 255 }, { 1, 32767, 65534, 65535 }, { 1, -1, -32768, 32767 } };

// [type][vertical][scale][high quality]
static const uint64_t WEIGHTS[3 * 2 * 6] = {
    0x1ceeeb5f48700d11, 0xfe6c4f2e2b34ba65, 0xfc1bdc1eb6ab56d7, 0x0b186ce9f65740a7,
    0xc5c0010830458b78, 0x7255c66fd19c8a4d, 0x567c930c23d02725, 0x7bc49b046c51df25,
    0x567c930c23d02725, 0x7bc49b046c51df25, 0x567c930c23d02725, 0x7bc49b046c51df25,
    0x42d213b7260919fd, 0x956de1974d1770cd, 0xe67701224828e9a9, 0xee383520f1e026b3,
    0x122720d65f6a080c, 0, 0x4aa4c22985cce525, 0x6a44dc4630004125,
    0x4aa4c22985cce525, 0x6a44dc4630004125, 0x4aa4c22985cce525, 0x6a44dc4630004125,
    0xd07716dc54b44f5b, 0x6feea66252ad7f8f, 0xea1af560a93397c9, 0x4fecd223954617bd,
    0x11d9c7b2021c186b, 0, 0x4427431b573ae525, 0x66b9abcc32d14125,
    0x4427431b573ae525, 0x66b9abcc32d14125, 0x4427431b573ae525, 0x66b9abcc32d14125
};

static void test_weights(void) {
    static const float SCALE[3] = { 1.0f, 0.5f, 20.0f / 30.0f };
    for (int i = 0; i < 3 * 2 * 6; i++) {
        int type = i / 12, vertical = i / 6 % 2, hq = i % 2;
        float scale = SCALE[i % 6 / 2];
        int taps = (int)floorf((hq ? 10.0f : 6.0f) / scale + 0.5f), to = (int)(taps * scale) + 8;
        int from = (int)(to / scale) + taps + 8;
        double middle = vertical ? from - 0.5 - (to / 2 - 0.5) / scale : (to / 2 + 0.5) / scale - 0.5;
        int at = (int)floor(middle + 0.5);
        ResamplingFilter filter = vImageNewResamplingFilter(scale, hq ? kvImageHighQualityResampling : kvImageNoFlags);
        vImage_Buffer s = make(type, (size_t)(vertical ? LINES : from), (size_t)(vertical ? from : LINES));
        vImage_Buffer d = make(type, (size_t)(vertical ? LINES : to), (size_t)(vertical ? to : LINES));
        uint64_t h = HASH_START;
        for (int k = 0; k < 12; k++) {
            const double brightest = type == U8 ? 255 : type == U16 ? 65535 : 32767, darkest = type == S16 ? -32768 : 0;
            double base = k == 4 ? brightest : k < 8 ? 0 : CONSTANT[type][k - 8];
            double first = k < 4 ? IMPULSE[type][k] : k == 4 ? darkest : k < 8 ? PAIR[type][k - 5][0] : base;
            double second = k > 4 && k < 8 ? PAIR[type][k - 5][1] : base;
            for (int n = 0; n < from; n++)
                for (int l = 0; l < LINES; l++)
                    put(&s, type, (size_t)(vertical ? l : n), (size_t)(vertical ? n : l),
                        n == at ? first : n == at + 1 ? second : base);
            vImage_Error rc = shear(type, vertical, &s, &d, 0, 1.0f / (4 * LINES), 1.0f / LINES, filter, EXTEND);
            CHECK(rc == kvImageNoError, "weights %d, content %d: %zd", i, k, rc);
            h = hash(h, &d, type);
        }
        CHECK(!WEIGHTS[i] || h == WEIGHTS[i], "type %d, vertical %d, scale %g, high quality %d: %#llx", type, vertical,
              (double)scale, hq, (unsigned long long)h);
        free(s.data);
        free(d.data);
        vImageDestroyResamplingFilter(filter);
    }
}

// ---- filters of our own

static void tent(const float *x, float *weights, unsigned long count, void *data) {
    (void)data;
    for (unsigned long i = 0; i < count; i++)
        weights[i] = fabsf(x[i]) < 1 ? 1 - fabsf(x[i]) : 0;
}

static void given(const float *x, float *weights, unsigned long count, void *data) {
    (void)x;
    memcpy(weights, data, count * sizeof(*weights));
}

// One line through a filter: from s, which has n pixels, to d, which has m.
static void own_filter(int type, const vImage_Buffer *s, const vImage_Buffer *d, float scale, float translate,
                       vImageResamplingKernel kernel, float width, void *data) {
    ResamplingFilter f = malloc(vImageGetResamplingFilterSize(scale, kernel, width, kvImageNoFlags));
    vImage_Error rc = vImageNewResamplingFilterForFunctionUsingBuffer(f, scale, kernel, width, data, kvImageNoFlags);
    CHECK(rc == kvImageNoError, "filter: %zd", rc);
    rc = shear(type, 0, s, d, 0, translate, 0, f, EXTEND);
    CHECK(rc == kvImageNoError, "shear: %zd", rc);
    free(f);
}

static void test_own_filters(void) {
    vImage_Buffer s = make(F32, 17, 1), d = make(F32, 4096, 1), t = make(S16, 17, 1), e = make(S16, 17, 1);
    const float *out = d.data;
    for (size_t x = 0; x < 17; x++)
        put(&s, F32, x, 0, 1);
    // G-XM76: weights are not made to add up to 1 (here 2), but beyond the filter's reach the edge comes unchanged.
    for (int width = 1; width <= 2; width++) {
        own_filter(F32, &s, &d, 0.5f, 0.3f, tent, (float)width, NULL);
        for (int x = 0; x < 19; x++)
            CHECK(fabsf(out[x] - (x < 9 + width ? 2 : 1)) < 1e-6f, "width %d at %d: %g", width, x, (double)out[x]);
    }
    // G-XM74: weights of 64 and 1 in Q14, where 64 does not fit
    float weights[6] = { 0, 0, 64, 1, 0, 0 };
    put(&t, S16, 8, 0, 16384);
    own_filter(S16, &t, &e, 1, 0, given, 3, weights);
    for (int x = 0; x < 17; x++) {
        int got = ((const int16_t *)e.data)[x];
        CHECK(got == (x == 8 ? -32768 : x == 7 ? 16384 : 0), "weight at %d: %d", x, got);
    }
    // Not observed on macOS: a filter of one pixel copies, and a far source keeps its place.
    float one = 1;
    for (size_t x = 0; x < 17; x++)
        put(&s, F32, x, 0, (double)x + 1);
    own_filter(F32, &s, &d, 1, 0, given, 0.5f, &one);
    CHECK(!memcmp(out, s.data, 17 * sizeof(float)), "one pixel: %g %g", (double)out[0], (double)out[1]);
    float half[2] = { 0.5f, 0.5f };
    own_filter(F32, &s, &d, 0x1p-20f, 2000, given, 0x1p-20f, half);
    CHECK(out[1026] == 1 && out[1999] == 1 && out[2001] == 17, "far: %g %g %g", (double)out[1026], (double)out[1999],
          (double)out[2001]);
    free(s.data), free(d.data), free(t.data), free(e.data);
}

// ---- float: the default filters over a ramp, at the first two, the middle and the last pixel

static const struct { int sides, vertical, hq; float value[4]; } RAMPS[] = {
    { 0, 0, 0, { 0.948195457f, 4.01690149f, 19.0000019f, 34.0518074f } },
    { 0, 0, 1, { 0.94421804f, 4.03387499f, 19.0f, 34.0557899f } },
    { 0, 1, 0, { 0.0f, 0.0f, 0.0334782638f, 10.000001f } },
    { 0, 1, 1, { 0.0f, 0.0f, 0.0472297333f, 10.0070095f } },
    { 3, 0, 0, { -0.0567116216f, 0.413043469f, 9.84693146f, 19.0567093f } },
    { 3, 0, 1, { -0.0603802502f, 0.410396129f, 9.83905029f, 19.0603771f } },
    { 3, 1, 0, { 9.84693241f, 10.4826145f, 19.0370922f, 19.0f } },
    { 3, 1, 1, { 9.83904934f, 10.4833612f, 19.0383453f, 19.0f } },
    { 4, 0, 0, { -0.0567116216f, 0.394922107f, 14.999999f, 30.0567074f } },
    { 4, 0, 1, { -0.0603802502f, 0.392918557f, 15.0f, 30.060379f } },
    { 4, 1, 0, { 15.8469315f, 16.4826164f, 30.0032578f, 30.0f } },
    { 4, 1, 1, { 15.8390503f, 16.4833603f, 30.0034199f, 30.0f } },
    { 8, 0, 0, { 3.05768847f, 10.7455387f, 48.0f, 92.9423294f } },
    { 8, 0, 1, { 3.04907608f, 10.7870083f, 47.9999962f, 92.9509354f } },
    { 8, 1, 0, { 0.0f, 0.0f, 0.0f, 8.71917915f } },
    { 8, 1, 1, { 0.0f, 0.0f, 5.8587284e-06f, 8.75133133f } }
};

static void test_float(void) {
    for (size_t i = 0; i < sizeof(RAMPS) / sizeof(RAMPS[0]); i++) {
        int from = SIDES[RAMPS[i].sides][0], to = SIDES[RAMPS[i].sides][1], vertical = RAMPS[i].vertical;
        ResamplingFilter filter = vImageNewResamplingFilter((float)to / (float)from, RAMPS[i].hq ?
                                                            kvImageHighQualityResampling : kvImageNoFlags);
        vImage_Buffer s = ramp(vertical, (size_t)from), d = ramp(vertical, (size_t)to);
        vImage_Error rc = shear(F32, vertical, &s, &d, 0, 0, 0, filter, EXTEND);
        CHECK(rc == kvImageNoError, "ramp %zu: %zd", i, rc);
        const int at[4] = { 0, 1, to / 2, to - 1 };
        for (int k = 0; k < 4; k++) {
            float got = ((const float *)d.data)[at[k]], expected = RAMPS[i].value[k];
            CHECK(fabsf(got - expected) <= 2e-6f * fmaxf(1, fabsf(expected)), "ramp %zu at %d: %.9g, not %.9g", i,
                  at[k], (double)got, (double)expected);
        }
        free(s.data);
        free(d.data);
        vImageDestroyResamplingFilter(filter);
    }
}

// ---- colour images of random pixels: slopes, translations and offsets, with a background and with edges

static Pixel_8888 BACK = { 11, 22, 33, 44 };

static vImage_Error shear_argb(int vertical, const vImage_Buffer *s, const vImage_Buffer *d, size_t x, size_t y,
                               float translate, float slope, ResamplingFilter f, vImage_Flags flags) {
    return vertical ? vImageVerticalShear_ARGB8888(s, d, x, y, translate, slope, f, BACK, flags)
                    : vImageHorizontalShear_ARGB8888(s, d, x, y, translate, slope, f, BACK, flags);
}

static const struct { int x, y; float scale, slope, translate; vImage_Flags flags; } COLOUR[] = {
    { 0, 0, 1, 0.25f, 0.3f, kvImageBackgroundColorFill }, { 0, 0, 1, 0.25f, 0.3f, kvImageEdgeExtend },
    { 0, 0, 0.7f, -0.4f, 1.6f, kvImageBackgroundColorFill | kvImageHighQualityResampling },
    { 0, 0, 1.4f, 0, -2.25f, kvImageEdgeExtend },
    { 1, 0, 1, 0.3f, 0.3f, kvImageBackgroundColorFill }, { 0, 1, 1, 0.3f, 0.3f, kvImageBackgroundColorFill },
    { 3, 2, 1, 0.3f, 0.3f, kvImageBackgroundColorFill }, { 5, 0, 1, 0.3f, 0.3f, kvImageBackgroundColorFill },
    { 0, 4, 1, 0.3f, 0.3f, kvImageBackgroundColorFill }, { 6, 5, 1, 0.3f, 0.3f, kvImageBackgroundColorFill },
};
#define COLOURS (sizeof(COLOUR) / sizeof(COLOUR[0]))
// [vertical][case]
static const uint64_t PIXELS[2 * COLOURS] = {
    0x1ac5099c047d2613, 0xa721f9a2298effb9, 0xff0981920ac4c21a, 0xe87841b2f0b44eb2,
    0x743a48d80954123d, 0x978ee3a7344b7846, 0x522d563f42b98a89, 0x8436ac349ab13976,
    0xba33700d1c81905b, 0x8473759f81fe87aa, 0xb8623ff37c4a560d, 0xee2c1370f65ddaab,
    0x019a01478416b2f1, 0xdda732e3ad4d2592, 0xb859bcadefd00852, 0x6f92bff1057a7df9,
    0xd898ae943c7cfc72, 0xfae6b5f49067ca37, 0x1a77a3cd85e96b57, 0xb1f793000ca98180
};

static void test_colour(void) {
    vImage_Buffer s = make(F32, 17, 13);
    uint32_t state = 19;
    for (size_t i = 0; i < 17 * 13 * 4; i++) {
        state = state * 1664525u + 1013904223u;
        ((uint8_t *)s.data)[i] = (uint8_t)(state >> 24);
    }
    for (size_t i = 0; i < 2 * COLOURS; i++) {
        const size_t c = i % COLOURS, vertical = i / COLOURS, small = c >= 4;
        vImage_Buffer d = make(F32, small ? 9 : vertical ? 15 : 19, small ? 7 : vertical ? 16 : 11), bytes = d;
        ResamplingFilter f = vImageNewResamplingFilter(COLOUR[c].scale, COLOUR[c].flags & kvImageHighQualityResampling);
        vImage_Error rc = shear_argb((int)vertical, &s, &d, (size_t)COLOUR[c].x, (size_t)COLOUR[c].y,
                                     COLOUR[c].translate, COLOUR[c].slope, f, COLOUR[c].flags | kvImageDoNotTile);
        bytes.width *= 4;
        uint64_t h = hash(HASH_START, &bytes, U8);
        CHECK(rc == kvImageNoError && h == PIXELS[i], "case %zu, vertical %zu: %zd, %#llx", c, vertical, rc,
              (unsigned long long)h);
        vImageDestroyResamplingFilter(f);
        free(d.data);
    }
    free(s.data);
}

// ---- the double forms, and arguments

static void test_double(void) {
    vImage_Buffer s = make(F32, 17, 13), a = make(F32, 9, 7), b = make(F32, 9, 7);
    for (size_t i = 0; i < 17 * 13; i++)
        ((float *)s.data)[i] = (float)(i * i % 101);
    ResamplingFilter f = vImageNewResamplingFilter(1, kvImageNoFlags);
    for (int vertical = 0; vertical < 2; vertical++) {
        vImage_Error rc = shear(F32, vertical, &s, &a, 3, 0.25f, 0.25f, f, EXTEND);
        vImage_Error rd = vertical ? vImageVerticalShearD_PlanarF(&s, &b, 0, 3, 0.25, 0.25, f, 0, EXTEND)
                                   : vImageHorizontalShearD_PlanarF(&s, &b, 3, 0, 0.25, 0.25, f, 0, EXTEND);
        CHECK(!rc && !rd && !memcmp(a.data, b.data, 9 * 7 * 4), "vertical %d: %zd %zd", vertical, rc, rd);
    }
    vImageDestroyResamplingFilter(f);
    free(s.data), free(a.data), free(b.data);
}

static void test_unused_bits(void) { // of XRGB2101010W: they come out clear, also where only the edge pixel is read
    vImage_Buffer s = make(F32, 17, 13), d = make(F32, 15, 13);
    memset(s.data, 0xff, s.height * s.rowBytes);
    ResamplingFilter f = vImageNewResamplingFilter(1, kvImageNoFlags);
    vImage_Error rc = vImageHorizontalShear_XRGB2101010W(&s, &d, 0, 0, 0.3f, 2, f, 0, EXTEND);
    int wrong = 0;
    for (size_t i = 0; i < 15 * 13; i++)
        wrong += ((uint32_t *)d.data)[i] != 0x3fffffff;
    CHECK(rc == kvImageNoError && !wrong, "%zd, %d wrong pixels", rc, wrong);
    vImageDestroyResamplingFilter(f);
    free(s.data);
    free(d.data);
}

static vImage_Error shear_half(int vertical, const vImage_Buffer *s, const vImage_Buffer *d, size_t x, size_t y,
                               float translate, float slope, ResamplingFilter f, vImage_Flags flags) {
    return vertical ? vImageVerticalShear_Planar16F(s, d, x, y, translate, slope, f, 0x3000, flags)
                    : vImageHorizontalShear_Planar16F(s, d, x, y, translate, slope, f, 0x3000, flags);
}

static void test_arguments(void) {
    const vImage_Flags fill = kvImageBackgroundColorFill | kvImageDoNotTile;
    ResamplingFilter f = vImageNewResamplingFilter(1, kvImageNoFlags);
    for (int i = 0; i < 4; i++) {
        const int v = i & 1, half = i >> 1;
        vImage_Error (*call)(int, const vImage_Buffer *, const vImage_Buffer *, size_t, size_t, float, float,
                             ResamplingFilter, vImage_Flags) = half ? shear_half : shear_argb;
        vImage_Buffer s = make(F32, 17, 13), d = make(F32, 15, 11); // 4 bytes a pixel hold either format
        vImage_Buffer narrow = d, flat = d, noColumns = s, noRows = s;
        narrow.width = flat.height = noColumns.width = noRows.height = 0;
#define RC(expected, ...) do { \
        vImage_Error rc = call(v, __VA_ARGS__); \
        CHECK(rc == (expected), "vertical %d, half %d: %zd", v, half, rc); \
    } while (0)
        RC(kvImageNullPointerArgument, NULL, &d, 0, 0, 0, 0, f, fill);
        RC(kvImageNullPointerArgument, &s, NULL, 0, 0, 0, 0, f, fill);
        RC(kvImageInvalidParameter, &s, &d, 0, 0, 0, 0, NULL, fill);
        RC(kvImageNoError, &s, &narrow, 0, 0, 0, 0, f, fill);
        RC(kvImageNoError, &s, &flat, 0, 0, 0, 0, f, fill);
        // a source empty along the shear is all background; across it, lines are missing
        RC(v ? kvImageBufferSizeMismatch : kvImageNoError, &noColumns, &d, 0, 0, 0.3f, 0.25f, f, fill);
        RC(v ? kvImageNoError : kvImageBufferSizeMismatch, &noRows, &d, 0, 0, 0.3f, 0.25f, f, fill);
        RC(kvImageBufferSizeMismatch, &s, &d, v ? 3 : 0, v ? 0 : 3, 0.3f, 0.25f, f, fill);
        RC(kvImageNoError, &s, &d, v ? 0 : 17, v ? 13 : 0, 0.3f, 0.25f, f, fill);
        RC(kvImageNoError, &s, &d, 0, 0, NAN, 0.25f, f, fill);
        RC(kvImageNoError, &s, &d, 0, 0, 0.3f, INFINITY, f, fill);
        const vImage_Error unknown = half ? kvImageUnknownFlagsBit : kvImageNoError;
        RC(unknown, &s, &d, 0, 0, 0.3f, 0.25f, f, fill | 0x40000000);
        RC(unknown, &s, &d, 0, 0, 0.3f, 0.25f, f, fill | kvImageLeaveAlphaUnchanged);
        memset(d.data, 0x5a, d.height * d.rowBytes);
        RC(kvImageNoError, &s, &d, 0, 0, 0.3f, 0.25f, f, fill | kvImageGetTempBufferSize);
        CHECK((((uint8_t *)d.data)[0] == 0x5a) == half, "vertical %d, half %d: the size query", v, half);
        free(s.data);
        free(d.data);
    }
    vImageDestroyResamplingFilter(f);
}

int main(void) {
    test_positions();
    test_colour();
    test_double();
    test_unused_bits();
    test_arguments();
    test_weights();
    test_float();
    test_own_filters();
    puts(g_failures ? "FAIL" : "PASS");
    return g_failures != 0;
}
