// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests of the Richardson-Lucy deconvolutions in vImageDeconvolve.c. The pinned results are Apple's, from guest probe
// G-XM79 (macOS vImage called in a Darling guest, arm64 only); the images and kernels are those of the probe. 8-bit
// results are compared as hashes, float ones with a tolerance.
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

enum { WIDTH = 17, HEIGHT = 13, EDGE = kvImageEdgeExtend, FILL = kvImageBackgroundColorFill, COPY = kvImageCopyInPlace,
       CUT = kvImageTruncateKernel };

// no symmetry; one tap away from the centre; 3 rows of 5; negative taps
static const struct { uint32_t height, width; int16_t taps[15]; } KERNELS[5] = {
    { 3, 3, { 1, 2, 1, 2, 4, 2, 1, 2, 1 } }, { 3, 3, { 5, 1, 0, 3, 4, 1, 0, 2, 0 } },
    { 3, 3, { 0, 0, 16, 0, 0, 0, 0, 0, 0 } }, { 3, 5, { 1, 1, 2, 1, 0, 0, 2, 3, 2, 1, 1, 0, 1, 1, 0 } },
    { 3, 3, { 0, -2, 0, -2, 24, -2, 0, -2, 0 } } };

typedef struct {
    int channels, kernel, second; // second: 0 none, 1 the kernel turned by half a turn, 2 the kernel itself, 3 kernel 1
    uint32_t iterations;
    int image;                    // 0 noise, 1 noise with zeros, 4 noise with a block of zeros
    vImage_Flags edge;
    size_t width, height;         // of the region
    int32_t divisor, divisor2;
    vImagePixelCount x, y;        // of the region in the source
} Case;

static void fill(const Case *c, void *data, int bytes) {
    uint32_t state = 23;
    for (int y = 0; y < HEIGHT; y++) {
        for (int i = 0; i < WIDTH * c->channels; i++) {
            state = state * 1664525u + 1013904223u;
            const double r = (state >> 24) / 256.0;
            const int x = i / c->channels, block = abs(x - WIDTH / 2) < 4 && abs(y - HEIGHT / 2) < 4;
            const double v = c->image == 1 ? (r < 0.3 ? 0 : r) : c->image == 4 && block ? 0 : 0.25 + r * 0.75;
            const size_t at = (size_t)y * WIDTH * c->channels + i;
            if (bytes)
                ((uint8_t *)data)[at] = (uint8_t)(v * 255);
            else
                ((float *)data)[at] = (float)v;
        }
    }
}

static vImage_Error run(const Case *c, const void *in, void *out, void *temp, int bytes, vImage_Flags flags) {
    static const uint8_t back8[4] = { 90, 40, 200, 255 };
    static const float back[4] = { 0.5f, 0.25f, 0.75f, 1 };
    const int k = c->kernel - 1, n = (int)(KERNELS[k].height * KERNELS[k].width);
    const size_t pixel = c->channels * (bytes ? 1 : sizeof(float));
    int16_t taps[2][15];
    float tapsF[2][15];
    for (int i = 0; i < n; i++) {
        taps[0][i] = KERNELS[k].taps[i];
        taps[1][i] = c->second == 1 ? KERNELS[k].taps[n - 1 - i] : KERNELS[c->second == 3 ? 0 : k].taps[i];
        tapsF[0][i] = taps[0][i] / 16.0f, tapsF[1][i] = taps[1][i] / 16.0f;
    }
    const uint32_t h = KERNELS[k].height, w = KERNELS[k].width, h2 = 3, w2 = c->second == 3 ? 3 : w;
    const int16_t *two = c->second ? taps[1] : NULL;
    const float *twoF = c->second ? tapsF[1] : NULL;
    vImage_Buffer s = { (void *)in, HEIGHT, WIDTH, WIDTH * pixel }, d = { out, c->height, c->width, c->width * pixel };
    flags |= c->edge | kvImageDoNotTile;
    if (bytes)
        return c->channels == 1 ?
            vImageRichardsonLucyDeConvolve_Planar8(&s, &d, temp, c->x, c->y, taps[0], two, h, w, h2, w2,
                                                   c->divisor, c->divisor2, back8[0], c->iterations, flags) :
            vImageRichardsonLucyDeConvolve_ARGB8888(&s, &d, temp, c->x, c->y, taps[0], two, h, w, h2, w2,
                                                    c->divisor, c->divisor2, back8, c->iterations, flags);
    return c->channels == 1 ?
        vImageRichardsonLucyDeConvolve_PlanarF(&s, &d, temp, c->x, c->y, tapsF[0], twoF, h, w, h2, w2,
                                               back[0], c->iterations, flags) :
        vImageRichardsonLucyDeConvolve_ARGBFFFF(&s, &d, temp, c->x, c->y, tapsF[0], twoF, h, w, h2, w2,
                                                back, c->iterations, flags);
}

static const struct { Case c; uint64_t hash; } BYTES[] = {
    { { 1, 1, 0, 5, 0, EDGE, 17, 13, 16, 16 }, 0xf59a6bd61a15a8c4 },
    { { 1, 2, 1, 1, 0, EDGE, 17, 13, 16, 16 }, 0x02334f63dc3ba64b },
    { { 1, 3, 2, 2, 0, EDGE, 17, 13, 16, 16 }, 0x6a8b20e5fb6e6565 },
    { { 1, 4, 1, 3, 0, EDGE, 17, 13, 16, 16 }, 0xad92d3462f1000ff },
    { { 4, 1, 0, 5, 0, EDGE, 17, 13, 16, 16 }, 0x3ac7f816382d3c5a },
    { { 4, 2, 1, 1, 0, EDGE, 17, 13, 16, 16 }, 0x2ed490009d3f4f29 },
    { { 4, 3, 2, 2, 0, EDGE, 17, 13, 16, 16 }, 0x6dc01161e3f81143 },
    { { 4, 4, 1, 3, 0, EDGE, 17, 13, 16, 16 }, 0x5b13fbf07e4dc8df },
    { { 1, 1, 1, 3, 0, COPY, 17, 13, 16, 16 }, 0x1d522f0f14f0f7c4 },
    { { 1, 2, 1, 3, 0, CUT, 17, 13, 16, 16 }, 0xc0d45fa093a82da1 },
    { { 1, 4, 1, 3, 0, FILL, 17, 13, 16, 16 }, 0x2981daa8e3d206c8 },
    { { 1, 4, 0, 3, 0, EDGE, 17, 13, 16, 16 }, 0x2f8e91517d81b20f },
    { { 1, 1, 1, 2, 0, FILL, 9, 7, 16, 16 }, 0xdb0398bb54f9856f },
    { { 1, 2, 1, 2, 0, EDGE, 9, 7, 16, 16 }, 0x050684a8f2df4fe6 },
    { { 1, 4, 1, 2, 0, COPY, 9, 7, 16, 16 }, 0xc74f2b72cced7b79 },
    { { 1, 4, 0, 2, 0, CUT, 9, 7, 16, 16 }, 0x82c98a57c9947593 },
    { { 4, 1, 1, 3, 0, COPY, 17, 13, 16, 16 }, 0xbbadd63800c28aec },
    { { 4, 2, 1, 3, 0, CUT, 17, 13, 16, 16 }, 0x1e82af6abcf3fb1f },
    { { 4, 4, 1, 3, 0, FILL, 17, 13, 16, 16 }, 0x26178d63ef85257b },
    { { 4, 4, 0, 3, 0, EDGE, 17, 13, 16, 16 }, 0x9d892c593703ac1f },
    { { 4, 1, 1, 2, 0, FILL, 9, 7, 16, 16 }, 0x41e45f3cc715deed },
    { { 4, 2, 1, 2, 0, EDGE, 9, 7, 16, 16 }, 0x895a29e71324c8d7 },
    { { 4, 4, 1, 2, 0, COPY, 9, 7, 16, 16 }, 0x1277aa17379828c2 },
    { { 4, 4, 0, 2, 0, CUT, 9, 7, 16, 16 }, 0x94a68dabab4cf8a7 },
    { { 1, 3, 1, 3, 1, EDGE, 17, 13, 16, 16 }, 0x24c4b397100be935 },
    { { 1, 2, 1, 3, 4, EDGE, 17, 13, 16, 16 }, 0x9f81435b7aa80a2c },
    { { 4, 3, 1, 3, 1, EDGE, 17, 13, 16, 16 }, 0xfd9c9feea1b1c969 },
    { { 4, 2, 1, 3, 4, EDGE, 17, 13, 16, 16 }, 0x06ed16daa2ff1ae7 },
    { { 1, 2, 1, 3, 0, EDGE, 17, 13, 16, 7 }, 0xd106a55b9d2f3fa6 },
    { { 1, 2, 1, 3, 0, EDGE, 17, 13, 7, 16 }, 0x3acc460a04e05cfc },
    { { 1, 2, 1, 3, 0, EDGE, 17, 13, 16, 0 }, 0xa0e8a1dbc7e17c68 },
    { { 1, 2, 1, 3, 0, EDGE, 17, 13, 0, 16 }, 0xb774390ef58c2612 },
    { { 4, 2, 1, 3, 0, EDGE, 17, 13, 16, 7 }, 0xf07348844b83ded2 },
    { { 4, 2, 1, 3, 0, EDGE, 17, 13, 7, 16 }, 0xea6eaf23edce0238 },
    { { 4, 2, 1, 3, 0, EDGE, 17, 13, 16, 0 }, 0x23a21cb4f5e91785 },
    { { 4, 2, 1, 3, 0, EDGE, 17, 13, 0, 16 }, 0xf8ca554d444341a1 },
    { { 1, 4, 3, 3, 0, EDGE, 17, 13, 16, 16 }, 0x8a026e92b731370a },
    { { 1, 5, 1, 3, 0, EDGE, 17, 13, 16, 16 }, 0x7d6d6f7b51e73d53 },
    { { 4, 4, 3, 3, 0, EDGE, 17, 13, 16, 16 }, 0x2e20ef4d49c91611 },
    { { 4, 5, 1, 3, 0, EDGE, 17, 13, 16, 16 }, 0x7b48da0f2450a14f }
};

static void test_bytes(void) {
    for (size_t i = 0; i < sizeof(BYTES) / sizeof(BYTES[0]); i++) {
        const Case *c = &BYTES[i].c;
        uint8_t in[HEIGHT * WIDTH * 4], out[HEIGHT * WIDTH * 4];
        fill(c, in, 1);
        vImage_Error rc = run(c, in, out, NULL, 1, 0);
        uint64_t h = 0xcbf29ce484222325ull;
        for (size_t e = 0; rc == kvImageNoError && e < c->width * c->height * c->channels; e++)
            h = (h ^ out[e]) * 0x100000001b3ull;
        CHECK(rc == kvImageNoError && h == BYTES[i].hash, "case %zu: %zd, %#llx", i, rc, (unsigned long long)h);
    }
}

static const struct { Case c; float value[4]; } FLOATS[] = {
    { { 1, 1, 0, 5, 0, EDGE, 17, 13, 16, 16 },
      { 0.381032974f, 0.759339273f, 0.638958871f, 0.428908587f } },
    { { 1, 2, 1, 1, 0, EDGE, 17, 13, 16, 16 },
      { 0.412641704f, 0.590779006f, 0.640433609f, 0.427084148f } },
    { { 1, 3, 2, 2, 0, EDGE, 17, 13, 16, 16 },
      { 0.318273574f, 0.946919262f, 0.802014291f, 0.14309454f } },
    { { 1, 4, 1, 3, 0, EDGE, 17, 13, 16, 16 },
      { 0.393524587f, 0.777049184f, 0.571352422f, 0.436399043f } },
    { { 1, 1, 1, 3, 0, COPY, 17, 13, 16, 16 },
      { 0.431640625f, 0.741215825f, 0.61947459f, 0.466796875f } },
    { { 1, 2, 1, 3, 0, CUT, 17, 13, 16, 16 },
      { 0.423270077f, 0.447607994f, 0.718727827f, 0.324697077f } },
    { { 1, 4, 1, 3, 0, FILL, 17, 13, 16, 16 },
      { 0.219300941f, 0.774724901f, 0.571138084f, 0.26335752f } },
    { { 1, 4, 0, 3, 0, EDGE, 17, 13, 16, 16 },
      { 0.398770183f, 0.775379837f, 0.557545483f, 0.428214133f } },
    { { 1, 1, 1, 1, 0, CUT, 9, 7, 16, 16, 4, 3 },
      { 0.255217463f, 0.959389746f, 0.847094536f, 1.10737658f } },
    { { 1, 2, 1, 1, 0, FILL, 9, 7, 16, 16, 4, 3 },
      { 0.180836171f, 1.02542102f, 0.831759334f, 0.851664782f } },
    { { 1, 4, 1, 1, 0, EDGE, 9, 7, 16, 16, 4, 3 },
      { 0.238635004f, 0.988210618f, 0.850752771f, 1.19225907f } },
    { { 1, 4, 0, 1, 0, COPY, 9, 7, 16, 16, 4, 3 },
      { 0.167044446f, 0.967383981f, 0.862017274f, 1.66882026f } },
    { { 1, 1, 1, 2, 0, FILL, 9, 7, 16, 16 },
      { 0.275719345f, 0.437536031f, 0.735296667f, 0.342276156f } },
    { { 1, 2, 1, 2, 0, EDGE, 9, 7, 16, 16 },
      { 0.398027003f, 0.521105826f, 0.511299908f, 0.362902492f } },
    { { 1, 4, 1, 2, 0, COPY, 9, 7, 16, 16 },
      { 0.431640625f, 0.392329127f, 0.716604114f, 0.537109375f } },
    { { 1, 4, 0, 2, 0, CUT, 9, 7, 16, 16 },
      { 0.41705206f, 0.515402079f, 0.755432963f, 0.520408273f } },
    { { 1, 1, 1, 1, 0, EDGE, 9, 7, 16, 16, 8, 6 },
      { 0.51027143f, 0.600441039f, 1.0414319f, 0.4433088f } },
    { { 1, 2, 1, 1, 0, COPY, 9, 7, 16, 16, 8, 6 },
      { 0.449592173f, 0.640433609f, 1.09170556f, 0.466796875f } },
    { { 1, 4, 1, 1, 0, CUT, 9, 7, 16, 16, 8, 6 },
      { 0.480937093f, 0.586583138f, 1.04804504f, 0.470601469f } },
    { { 1, 4, 0, 1, 0, FILL, 9, 7, 16, 16, 8, 6 },
      { 0.373843104f, 0.579289913f, 1.03816879f, 0.361226648f } },
    { { 4, 1, 1, 3, 0, COPY, 17, 13, 16, 16 },
      { 0.431640625f, 0.200479016f, 0.516013145f, 0.715820312f } },
    { { 4, 2, 1, 3, 0, CUT, 17, 13, 16, 16 },
      { 0.23647356f, 0.226881996f, 0.577360451f, 0.812409401f } },
    { { 4, 4, 1, 3, 0, FILL, 17, 13, 16, 16 },
      { 0.196628705f, 0.195815682f, 0.50794512f, 0.471958846f } },
    { { 4, 4, 0, 3, 0, EDGE, 17, 13, 16, 16 },
      { 0.380971193f, 0.197440758f, 0.550862074f, 0.748626649f } },
    { { 4, 1, 1, 1, 0, CUT, 9, 7, 16, 16, 4, 3 },
      { 0.416376978f, 0.428342432f, 0.661663413f, 0.680639863f } },
    { { 4, 2, 1, 1, 0, FILL, 9, 7, 16, 16, 4, 3 },
      { 0.330022573f, 0.397909433f, 0.662218213f, 0.640456975f } },
    { { 4, 4, 1, 1, 0, EDGE, 9, 7, 16, 16, 4, 3 },
      { 0.446476638f, 0.419607669f, 0.64127779f, 0.663794875f } },
    { { 4, 4, 0, 1, 0, COPY, 9, 7, 16, 16, 4, 3 },
      { 0.402532697f, 0.428926706f, 0.65861851f, 0.576901197f } },
    { { 4, 1, 1, 2, 0, FILL, 9, 7, 16, 16 },
      { 0.248885825f, 0.631100655f, 0.220897496f, 0.241076827f } },
    { { 4, 2, 1, 2, 0, EDGE, 9, 7, 16, 16 },
      { 0.311759382f, 0.681440532f, 0.233610213f, 0.418011248f } },
    { { 4, 4, 1, 2, 0, COPY, 9, 7, 16, 16 },
      { 0.431640625f, 0.605975866f, 0.209182039f, 0.408203125f } },
    { { 4, 4, 0, 2, 0, CUT, 9, 7, 16, 16 },
      { 0.393473655f, 0.607075572f, 0.216520444f, 0.34525314f } },
    { { 4, 1, 1, 1, 0, EDGE, 9, 7, 16, 16, 8, 6 },
      { 0.340422541f, 0.560946465f, 0.866474569f, 0.727062702f } },
    { { 4, 2, 1, 1, 0, COPY, 9, 7, 16, 16, 8, 6 },
      { 0.294855028f, 0.563934445f, 0.927130699f, 0.715820312f } },
    { { 4, 4, 1, 1, 0, CUT, 9, 7, 16, 16, 8, 6 },
      { 0.364581466f, 0.555944204f, 0.863082349f, 0.718682945f } },
    { { 4, 4, 0, 1, 0, FILL, 9, 7, 16, 16, 8, 6 },
      { 0.283151805f, 0.578199089f, 0.893880486f, 0.604075253f } },
    { { 1, 3, 1, 3, 1, EDGE, 17, 13, 16, 16 },
      { 0.0f, 0.46484375f, 0.84375f, 0.0f } },
    { { 1, 2, 1, 3, 4, EDGE, 17, 13, 16, 16 },
      { 0.387246668f, 0.0f, 0.0f, 0.373272359f } },
    { { 1, 4, 3, 3, 0, EDGE, 17, 13, 16, 16 },
      { 0.393811643f, 0.770748019f, 0.54979521f, 0.431614995f } },
    { { 1, 5, 1, 3, 0, EDGE, 17, 13, 16, 16 },
      { 0.918106735f, -65.5326309f, 248.129242f, -46140.4531f } }
};

static void test_floats(void) { // four values along the diagonal of the region
    for (size_t i = 0; i < sizeof(FLOATS) / sizeof(FLOATS[0]); i++) {
        const Case *c = &FLOATS[i].c;
        float in[HEIGHT * WIDTH * 4], out[HEIGHT * WIDTH * 4];
        fill(c, in, 0);
        vImage_Error rc = run(c, in, out, NULL, 0, 0);
        CHECK(rc == kvImageNoError, "case %zu: %zd", i, rc);
        for (int k = 0; rc == kvImageNoError && k < 4; k++) {
            const float want = FLOATS[i].value[k];
            const float got = out[((c->height - 1) * k / 3 * c->width + (c->width - 1) * k / 3) * c->channels];
            CHECK(fabsf(got - want) <= 1e-5f * fmaxf(1, fabsf(want)), "case %zu, %d: %.9g", i, k, (double)got);
        }
    }
}

static void test_copy_and_errors(void) { // no iterations: a copy of the region
    Case c = { 1, 1, 0, 0, 0, EDGE, WIDTH, HEIGHT, 16, 16 };
    static const float one[1] = { 1 };
    float in[HEIGHT * WIDTH], out[5 * 7];
    fill(&c, in, 0);
    vImage_Buffer s = { in, HEIGHT, WIDTH, WIDTH * 4 }, d = { out, 5, 7, 7 * 4 };
    CHECK(!vImageRichardsonLucyDeConvolve_PlanarF(&s, &d, NULL, 4, 3, one, NULL, 1, 1, 0, 0, 0, 0, EDGE), "copy");
    int wrong = 0;
    for (int i = 0; i < 5 * 7; i++)
        wrong += out[i] != in[(3 + i / 7) * WIDTH + 4 + i % 7];
    CHECK(!wrong, "%d wrong", wrong);
#define ERROR(expected, ...) CHECK(vImageRichardsonLucyDeConvolve_PlanarF(__VA_ARGS__) == expected, "")
    ERROR(kvImageBufferSizeMismatch, &s, &d, NULL, 11, 3, one, NULL, 1, 1, 0, 0, 0, 1, EDGE);
    ERROR(kvImageBufferSizeMismatch, &s, &d, NULL, 4, 9, one, NULL, 1, 1, 0, 0, 0, 1, EDGE);
    ERROR(kvImageInvalidKernelSize, &s, &d, NULL, 4, 3, one, NULL, 2, 1, 0, 0, 0, 1, EDGE);
    ERROR(kvImageInvalidKernelSize, &s, &d, NULL, 4, 3, one, one, 1, 1, 1, 2, 0, 1, EDGE);
    ERROR(kvImageInvalidEdgeStyle, &s, &d, NULL, 4, 3, one, NULL, 1, 1, 0, 0, 0, 1, EDGE | FILL);
    ERROR(kvImageNullPointerArgument, &s, &d, NULL, 4, 3, NULL, NULL, 1, 1, 0, 0, 0, 1, EDGE);
}

static void test_temporary_buffer(void) { // also in place
    const Case c = { 4, 4, 1, 3, 0, EDGE, WIDTH, HEIGHT, 16, 16 };
    uint8_t in[HEIGHT * WIDTH * 4], out[2][HEIGHT * WIDTH * 4];
    fill(&c, in, 1);
    const vImage_Error size = run(&c, in, out[0], NULL, 1, kvImageGetTempBufferSize);
    CHECK(size > 0, "%zd", size);
    uint8_t *temp = size > 0 ? malloc((size_t)size + 1) : NULL;
    if (!temp)
        return;
    temp[size] = 0x5a;
    CHECK(!run(&c, in, out[0], NULL, 1, 0) && !run(&c, in, out[1], temp, 1, 0), "with a temporary buffer");
    CHECK(!memcmp(out[0], out[1], sizeof(in)) && temp[size] == 0x5a, "with a temporary buffer");
    free(temp);
    CHECK(!run(&c, in, in, NULL, 1, 0) && !memcmp(in, out[0], sizeof(in)), "in place");
}

int main(void) {
    test_bytes();
    test_floats();
    test_copy_and_errors();
    test_temporary_buffer();
    puts(g_failures ? "FAIL" : "PASS");
    return g_failures != 0;
}
