// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers

// vImage convolution and matrix multiply. The hashes and the values in float_cases are Apple's, from guest probe
// G-XM55, and the rows in truncated_cases from guest probe G-XM74; the images, kernels and matrices are the probes',
// rebuilt here. Marker: vimage_convolve_matrix_7c41.

#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
static const char *g_name = "";
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s line %d: %s\n", g_name, __LINE__, #cond); g_failures++; } } while (0)

#define GUARD 64
typedef enum { U8, S16, F16, F32 } Type;
typedef enum { IMG_noise, IMG_wide } Image;
static const size_t SIZES[] = { 1, 2, 2, 4 };

static uint64_t g_state;
static void seed(uint64_t n) { g_state = 0x9e3779b97f4a7c15ULL ^ (n * 0x2545f4914f6cdd1dULL); }
static uint32_t rnd(void) {
    g_state ^= g_state << 13;
    g_state ^= g_state >> 7;
    g_state ^= g_state << 17;
    return (uint32_t)(g_state >> 16);
}

static uint16_t half_of(float v) {
    uint16_t sign = signbit(v) ? 0x8000 : 0;
    float magnitude = fabsf(v);
    int exponent;
    if (magnitude < 0x1p-14f)
        return sign | (uint16_t)lrintf(magnitude * 0x1p24f);
    frexpf(magnitude, &exponent);
    return sign | (uint16_t)(((exponent + 14) << 10) + (lrintf(ldexpf(magnitude, 11 - exponent)) - 1024));
}

// An image with 16 spare bytes per row and guard bytes after the last row; everything starts as 0x3c.
static vImage_Buffer image(Type t, size_t channels, size_t width, size_t height) {
    vImage_Buffer b = { NULL, height, width, width * channels * SIZES[t] + 16 };
    b.data = malloc(height * b.rowBytes + GUARD);
    memset(b.data, 0x3c, height * b.rowBytes + GUARD);
    return b;
}

static void fill(vImage_Buffer b, Image img, Type t, size_t channels, uint64_t n) {
    seed(n);
    for (size_t y = 0; y < b.height; y++) {
        uint8_t *row = (uint8_t *)b.data + y * b.rowBytes;
        for (size_t i = 0; i < b.width * channels; i++) {
            uint32_t r = rnd();
            float f = (float)((r & 0xffffff) / 16777216.0 * 3.0 - 1.0);
            int16_t s = (int16_t)((r & 0xffff) - 32768);
            if (t == U8)
                row[i] = img == IMG_wide ? (r & 1 ? 255 : 0) : (uint8_t)r;
            else if (t == S16)
                ((int16_t *)row)[i] = img == IMG_wide ? (r & 1 ? 32767 : -32768) : s < -1 ? -1 : s;
            else if (t == F16)
                ((uint16_t *)row)[i] = half_of(f);
            else
                ((float *)row)[i] = f;
        }
    }
}

// The bytes outside the pixels of dest must be untouched.
static void check_guards(vImage_Buffer b, size_t used) {
    size_t bad = 0;
    for (size_t i = 0; i < b.height * b.rowBytes + GUARD; i++) {
        if (i / b.rowBytes >= b.height || i % b.rowBytes >= used)
            bad += ((uint8_t *)b.data)[i] != 0x3c;
    }
    CHECK(bad == 0);
}

static uint64_t hash_rows(uint64_t h, vImage_Buffer b, size_t used) {
    for (size_t y = 0; y < b.height; y++) {
        for (size_t i = 0; i < used; i++)
            h = (h ^ ((uint8_t *)b.data)[y * b.rowBytes + i]) * 1099511628211ULL;
    }
    return h;
}

#define HASH_START 1469598103934665603ULL

// ---- convolution ----

#define CONV_FUNCS(X) \
    X(Convolve_Planar8, U8, 1) X(ConvolveWithBias_Planar8, U8, 1) X(ConvolveWithBias_ARGB8888, U8, 4) \
    X(ConvolveMultiKernel_ARGB8888, U8, 4) X(BoxConvolve_Planar8, U8, 1) X(TentConvolve_Planar8, U8, 1) \
    X(TentConvolve_ARGB8888, U8, 4) X(ConvolveWithBias_PlanarF, F32, 1) X(Convolve_Planar16F, F16, 1) \
    X(ConvolveWithBias_Planar16F, F16, 1) X(Convolve_ARGBFFFF, F32, 4) X(ConvolveWithBias_ARGBFFFF, F32, 4) \
    X(ConvolveMultiKernel_ARGBFFFF, F32, 4) X(ConvolveFloatKernel_ARGB8888, U8, 4)
#define AS_ENUM(name, type, channels) F_##name,
typedef enum { CONV_FUNCS(AS_ENUM) } Conv;
#define AS_INFO(name, type, channels) { #name, type, channels },
static const struct { const char *name; Type type; size_t channels; } conv_info[] = { CONV_FUNCS(AS_INFO) };

static const Pixel_8888 bg8 = { 7, 90, 180, 250 };
static const float bgf[4] = { -0.5f, 0.25f, 1.5f, 4.0f };

typedef struct {
    uint32_t height, width;
    int16_t k[4][99];
    float f[4][99];
} Kernels;

// shape -1 is 1 + (i + channel) % 7; 1 and 2 are the probe's 3x3asym and 3x5neg.
static void make_kernels(Kernels *ks, int shape, uint32_t height, uint32_t width) {
    static const int16_t signs[] = { -3, 1, 4, -1, 5, 9, -2, 6, 5, -3, 5, 8, -9, 7, 2 };
    ks->height = height;
    ks->width = width;
    for (int c = 0; c < 4; c++) {
        for (uint32_t i = 0; i < height * width; i++) {
            uint32_t n = height * width, j = c == 1 ? n - 1 - i : i;
            int16_t v = shape < 0 ? 1 + (i + c) % 7 : shape == 1 ? j + 1 : signs[j % 15];
            if (shape >= 0 && c == 2)
                v = -v;
            if (shape >= 0 && c == 3)
                v = i == 0 ? 3 : i == n - 1 ? 1 : 0;
            ks->k[c][i] = v;
            ks->f[c][i] = v / (shape == 1 ? 45.0f : 397.0f);
        }
    }
}

static vImage_Error convolve(Conv fn, const vImage_Buffer *s, const vImage_Buffer *d, void *temp, size_t x, size_t y,
        const Kernels *ks, const int32_t *div, const int32_t *bias, float fbias, vImage_Flags flags) {
    const int16_t *k = ks->k[0], *four[4] = { ks->k[0], ks->k[1], ks->k[2], ks->k[3] };
    const float *f = ks->f[0], *fourf[4] = { ks->f[0], ks->f[1], ks->f[2], ks->f[3] };
    const float biases[4] = { 0, 0.5f, -0.25f, 1.0f / 3 };
    uint32_t h = ks->height, w = ks->width;
    switch (fn) {
    case F_Convolve_Planar8:
        return vImageConvolve_Planar8(s, d, temp, x, y, k, h, w, div[0], bg8[0], flags);
    case F_ConvolveWithBias_Planar8:
        return vImageConvolveWithBias_Planar8(s, d, temp, x, y, k, h, w, div[0], bias[0], bg8[0], flags);
    case F_ConvolveWithBias_ARGB8888:
        return vImageConvolveWithBias_ARGB8888(s, d, temp, x, y, k, h, w, div[0], bias[0], bg8, flags);
    case F_ConvolveMultiKernel_ARGB8888:
        return vImageConvolveMultiKernel_ARGB8888(s, d, temp, x, y, four, h, w, div, bias, bg8, flags);
    case F_BoxConvolve_Planar8:
        return vImageBoxConvolve_Planar8(s, d, temp, x, y, h, w, bg8[0], flags);
    case F_TentConvolve_Planar8:
        return vImageTentConvolve_Planar8(s, d, temp, x, y, h, w, bg8[0], flags);
    case F_TentConvolve_ARGB8888:
        return vImageTentConvolve_ARGB8888(s, d, temp, x, y, h, w, bg8, flags);
    case F_ConvolveWithBias_PlanarF:
        return vImageConvolveWithBias_PlanarF(s, d, temp, x, y, f, h, w, fbias, bgf[0], flags);
    case F_Convolve_Planar16F:
        return vImageConvolve_Planar16F(s, d, temp, x, y, f, h, w, half_of(bgf[0]), flags);
    case F_ConvolveWithBias_Planar16F:
        return vImageConvolveWithBias_Planar16F(s, d, temp, x, y, f, h, w, fbias, half_of(bgf[0]), flags);
    case F_Convolve_ARGBFFFF:
        return vImageConvolve_ARGBFFFF(s, d, temp, x, y, f, h, w, bgf, flags);
    case F_ConvolveWithBias_ARGBFFFF:
        return vImageConvolveWithBias_ARGBFFFF(s, d, temp, x, y, f, h, w, fbias, bgf, flags);
    case F_ConvolveMultiKernel_ARGBFFFF:
        return vImageConvolveMultiKernel_ARGBFFFF(s, d, temp, x, y, fourf, h, w, biases, bgf, flags);
    case F_ConvolveFloatKernel_ARGB8888:
        return vImageConvolveFloatKernel_ARGB8888(s, d, temp, x, y, f, h, w, fbias, bg8, flags);
    }
    return 0;
}

static const struct {
    Conv fn;
    int shape;
    uint32_t kh, kw, sw, sh, dw, dh, x, y;
    vImage_Flags flags;
    int32_t div[4], bias[4];
    uint64_t hash;
} int_cases[] = {
    {F_Convolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x2, {57, 57, 57, 57}, {0, 0, 0, 0}, 0x03b2709872fc85a0ULL},
    {F_Convolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x4, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xc940caacfe28cef7ULL},
    {F_Convolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x8, {57, 57, 57, 57}, {0, 0, 0, 0}, 0x95eb5c0f20336efeULL},
    {F_Convolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x40, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xaf664a27f09ba38dULL},
    {F_Convolve_Planar8, -1, 9, 11, 6, 5, 6, 5, 0, 0, 0x4, {393, 393, 393, 393}, {0, 0, 0, 0}, 0xf03c1abe00dfb898ULL},
    {F_Convolve_Planar8, 2, 3, 5, 67, 37, 67, 37, 0, 0, 0x8, {34, 34, 34, 34}, {0, 0, 0, 0}, 0x4793d12ddb0a06bbULL},
    {F_Convolve_Planar8, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {0, 0, 0, 0}, {0, 0, 0, 0}, 0xa2e148064d86a4deULL},
    {F_Convolve_Planar8, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {45, 45, 45, 45}, {0, 0, 0, 0}, 0x9dec083a8f140549ULL},
    {F_ConvolveWithBias_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x2, {57, 57, 57, 57}, {0, 0, 0, 0},
      0x327a98b0804207efULL},
    {F_ConvolveWithBias_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x4, {57, 57, 57, 57}, {0, 0, 0, 0},
      0x75df27069c777ce6ULL},
    {F_ConvolveWithBias_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x8, {57, 57, 57, 57}, {0, 0, 0, 0},
      0x675172a963788162ULL},
    {F_ConvolveWithBias_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x40, {57, 57, 57, 57}, {0, 0, 0, 0},
      0x214e922e79c47fdaULL},
    {F_ConvolveWithBias_Planar8, -1, 9, 11, 6, 5, 6, 5, 0, 0, 0x4, {393, 393, 393, 393}, {0, 0, 0, 0},
      0xd9a6d13244905a18ULL},
    {F_ConvolveWithBias_Planar8, 2, 3, 5, 67, 37, 67, 37, 0, 0, 0x8, {34, 34, 34, 34}, {0, 0, 0, 0},
      0x358255594af06502ULL},
    {F_ConvolveWithBias_Planar8, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {0, 0, 0, 0}, {0, 0, 0, 0},
      0xa2e148064d86a4deULL},
    {F_ConvolveWithBias_Planar8, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {45, 45, 45, 45}, {0, 0, 0, 0},
      0x5794ee129dc94654ULL},
    {F_ConvolveWithBias_Planar8, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {7, 7, 7, 7}, {896, 896, 896, 896},
      0xa2e148064d86a4deULL},
    {F_ConvolveWithBias_Planar8, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {16, 16, 16, 16}, {-300, -300, -300, -300},
      0xbfb3a0da5e2d3592ULL},
    {F_ConvolveWithBias_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x2, {57, 57, 57, 57}, {0, 0, 0, 0},
      0xe24d793988d0e510ULL},
    {F_ConvolveWithBias_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x4, {57, 57, 57, 57}, {0, 0, 0, 0},
      0xccb25f29e6174e99ULL},
    {F_ConvolveWithBias_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x8, {57, 57, 57, 57}, {0, 0, 0, 0},
      0x28eed8bf37d20c7fULL},
    {F_ConvolveWithBias_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x40, {57, 57, 57, 57}, {0, 0, 0, 0},
      0x2e138c5da0d87f7dULL},
    {F_ConvolveWithBias_ARGB8888, -1, 9, 11, 6, 5, 6, 5, 0, 0, 0x4, {393, 393, 393, 393}, {0, 0, 0, 0},
      0x468ce4b0a24f805dULL},
    {F_ConvolveWithBias_ARGB8888, 2, 3, 5, 67, 37, 67, 37, 0, 0, 0x8, {34, 34, 34, 34}, {0, 0, 0, 0},
      0x895fd48e8cf6b29cULL},
    {F_ConvolveWithBias_ARGB8888, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {0, 0, 0, 0}, {0, 0, 0, 0},
      0x92cc74e55e8aa777ULL},
    {F_ConvolveWithBias_ARGB8888, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {45, 45, 45, 45}, {0, 0, 0, 0},
      0x37cade68d1bf4612ULL},
    {F_ConvolveWithBias_ARGB8888, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {7, 7, 7, 7}, {896, 896, 896, 896},
      0x92cc74e55e8aa777ULL},
    {F_ConvolveWithBias_ARGB8888, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, {16, 16, 16, 16}, {-300, -300, -300, -300},
      0x85b98f530511f61bULL},
    {F_ConvolveWithBias_ARGB8888, 1, 3, 3, 8, 6, 8, 6, 0, 0, 0x9, {45, 45, 45, 45}, {0, 0, 0, 0},
      0xd7c3e4ba3709abf9ULL},
    {F_ConvolveMultiKernel_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x2, {57, 57, 57, 57}, {0, 11520, -300, 40},
      0x986e9106bfee6f63ULL},
    {F_ConvolveMultiKernel_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x4, {57, 57, 57, 57}, {0, 11520, -300, 40},
      0x749f74715649baf9ULL},
    {F_ConvolveMultiKernel_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x8, {57, 57, 57, 57}, {0, 11520, -300, 40},
      0x9aaf4d43a5d5ffc1ULL},
    {F_ConvolveMultiKernel_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x40, {57, 57, 57, 57}, {0, 11520, -300, 40},
      0x368d717f155c7aacULL},
    {F_ConvolveMultiKernel_ARGB8888, -1, 9, 11, 6, 5, 6, 5, 0, 0, 0x4, {393, 393, 393, 393}, {0, 11520, -300, 40},
      0x2cb9421b3bd822bcULL},
    {F_ConvolveMultiKernel_ARGB8888, 2, 3, 5, 67, 37, 67, 37, 0, 0, 0x8, {34, 68, 3, -1}, {0, 8704, -300, 40},
      0x427008a4f4b1aa9fULL},
    {F_ConvolveMultiKernel_ARGB8888, 1, 3, 3, 8, 6, 8, 6, 0, 0, 0x9, {45, 90, 3, -1}, {0, 11520, -300, 40},
      0x5dfa210f0661b28eULL},
    {F_BoxConvolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x2, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xf1f9aa2774cef3bfULL},
    {F_BoxConvolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x4, {57, 57, 57, 57}, {0, 0, 0, 0}, 0x0e8c6d2ed7516c78ULL},
    {F_BoxConvolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x8, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xf2fd85ca928f7614ULL},
    {F_BoxConvolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x40, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xb8e6d93b3c672133ULL},
    {F_BoxConvolve_Planar8, -1, 9, 11, 6, 5, 6, 5, 0, 0, 0x4, {393, 393, 393, 393}, {0, 0, 0, 0},
      0xe5c4c8f242c7cec1ULL},
    {F_BoxConvolve_Planar8, 2, 5, 3, 67, 37, 67, 37, 0, 0, 0x8, {1, 1, 1, 1}, {0, 0, 0, 0}, 0x6f714dde7e2a5c78ULL},
    {F_TentConvolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x2, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xa03fc0a55c6236deULL},
    {F_TentConvolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x4, {57, 57, 57, 57}, {0, 0, 0, 0}, 0x9348347fed71690cULL},
    {F_TentConvolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x8, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xa4a4761e09d6455bULL},
    {F_TentConvolve_Planar8, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x40, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xc08496737e60c900ULL},
    {F_TentConvolve_Planar8, -1, 9, 11, 6, 5, 6, 5, 0, 0, 0x4, {393, 393, 393, 393}, {0, 0, 0, 0},
      0x005b17fc92ffeb1cULL},
    {F_TentConvolve_Planar8, 2, 5, 3, 67, 37, 67, 37, 0, 0, 0x8, {1, 1, 1, 1}, {0, 0, 0, 0}, 0x81f494ade00c3db4ULL},
    {F_TentConvolve_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x2, {57, 57, 57, 57}, {0, 0, 0, 0}, 0x11d0b8de7744c006ULL},
    {F_TentConvolve_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x4, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xc4105e0f8b31fea0ULL},
    {F_TentConvolve_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x8, {57, 57, 57, 57}, {0, 0, 0, 0}, 0x04f32eeb10199cbdULL},
    {F_TentConvolve_ARGB8888, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x40, {57, 57, 57, 57}, {0, 0, 0, 0},
      0xb2c84199d19ef627ULL},
    {F_TentConvolve_ARGB8888, -1, 9, 11, 6, 5, 6, 5, 0, 0, 0x4, {393, 393, 393, 393}, {0, 0, 0, 0},
      0xf321342e8b402f8aULL},
    {F_TentConvolve_ARGB8888, 2, 5, 3, 67, 37, 67, 37, 0, 0, 0x8, {1, 1, 1, 1}, {0, 0, 0, 0}, 0x4f24a47cac55c4e9ULL},
    {F_TentConvolve_ARGB8888, 1, 3, 3, 8, 6, 8, 6, 0, 0, 0x9, {1, 1, 1, 1}, {0, 0, 0, 0}, 0x49472562f33b54f6ULL},
    // kvImageCopyInPlace with a whole-image dest: rows 0 and 4 leave the image only vertically.
    {F_Convolve_Planar8, -1, 3, 5, 6, 5, 6, 5, 0, 0, 0x2, {57, 57, 57, 57}, {0, 0, 0, 0}, 0xfddf856ab12689c6ULL},
    {F_ConvolveWithBias_ARGB8888, -1, 3, 5, 6, 5, 6, 5, 0, 0, 0x2, {57, 57, 57, 57}, {0, 0, 0, 0},
      0x44d0a0bdc68ab329ULL},
};

static void test_integer_convolutions(void) {
    for (size_t i = 0; i < sizeof(int_cases) / sizeof(int_cases[0]); i++) {
        Conv fn = int_cases[i].fn;
        size_t channels = conv_info[fn].channels;
        Kernels ks;
        g_name = conv_info[fn].name;
        make_kernels(&ks, int_cases[i].shape, int_cases[i].kh, int_cases[i].kw);
        vImage_Buffer src = image(U8, channels, int_cases[i].sw, int_cases[i].sh);
        vImage_Buffer dest = image(U8, channels, int_cases[i].dw, int_cases[i].dh);
        fill(src, IMG_noise, U8, channels, 55);
        CHECK(convolve(fn, &src, &dest, NULL, int_cases[i].x, int_cases[i].y, &ks, int_cases[i].div,
                       int_cases[i].bias, 0, int_cases[i].flags) == kvImageNoError);
        int before = g_failures;
        CHECK(hash_rows(HASH_START, dest, dest.width * channels) == int_cases[i].hash);
        if (g_failures != before)
            printf("  integer case %zu\n", i);
        check_guards(dest, dest.width * channels);
        free(src.data);
        free(dest.data);
    }
}

// 6x5 source, 3x2 dest at offset (1, 2), 3x5 kernel; our results were Apple's exactly in these cases.
static const struct { Conv fn; vImage_Flags flags; float bias; uint32_t apple[24]; } float_cases[] = {
    {F_ConvolveWithBias_PlanarF, 0x2U, 0.0f,
     {0xbf33be40, 0x3d3218ab, 0x3d942767, 0x3b557100, 0x3d4f49f5, 0x3d92de0d}},
    {F_ConvolveWithBias_PlanarF, 0x4U, 0.0f,
     {0xbbc39eae, 0x3d3218ab, 0x3d942767, 0xbb91f3ff, 0x3d4f49f5, 0x3d92de0d}},
    {F_ConvolveWithBias_PlanarF, 0x8U, 0.0f,
     {0x3c4f5179, 0x3d3218ab, 0x3d942767, 0x3b4cd324, 0x3d4f49f5, 0x3d92de0d}},
    {F_Convolve_Planar16F, 0x2U, 0.0f,
     {0xb99e, 0x2991, 0x2ca1, 0x1aac, 0x2a7a, 0x2c97}},
    {F_Convolve_Planar16F, 0x4U, 0.0f,
     {0x9e1e, 0x2991, 0x2ca1, 0x9c91, 0x2a7a, 0x2c97}},
    {F_Convolve_Planar16F, 0x8U, 0.0f,
     {0x227a, 0x2991, 0x2ca1, 0x1a63, 0x2a7a, 0x2c97}},
    {F_ConvolveWithBias_Planar16F, 0x2U, 0.0f,
     {0xb99e, 0x2991, 0x2ca1, 0x1aac, 0x2a7a, 0x2c97}},
    {F_ConvolveWithBias_Planar16F, 0x4U, 0.0f,
     {0x9e1e, 0x2991, 0x2ca1, 0x9c91, 0x2a7a, 0x2c97}},
    {F_ConvolveWithBias_Planar16F, 0x8U, 0.0f,
     {0x227a, 0x2991, 0x2ca1, 0x1a63, 0x2a7a, 0x2c97}},
    {F_Convolve_ARGBFFFF, 0x2U, 0.0f,
     {0x3cb95840, 0xbf070ed1, 0x3f8f3646, 0x3fe47724, 0x3cc057c9, 0x3d1cce4e, 0x3df02436, 0x3de17875, 0x3cc5b8aa,
      0x3c3d6bf4, 0x3daed636, 0x3d8aff03, 0xbf1c42a9, 0x3dfc51b8, 0x3fe3cedb, 0xbf32304b, 0xbac805f2, 0x3d816035,
      0x3dbdea88, 0x3da4ed0b, 0x3cd48e9e, 0x3d8733f9, 0x3d7bfc48, 0x3a926fcb}},
    {F_Convolve_ARGBFFFF, 0x4U, 0.0f,
     {0xbc8ad2e1, 0x3d5d196f, 0x3e18505f, 0x3e11efcc, 0x3cc057c9, 0x3d1cce4e, 0x3df02436, 0x3de17875, 0x3cc5b8aa,
      0x3c3d6bf4, 0x3daed636, 0x3d8aff03, 0xbc0a708d, 0x3d50155b, 0x3ddb1e17, 0x3e4772bc, 0xbac805f2, 0x3d816035,
      0x3dbdea88, 0x3da4ed0b, 0x3cd48e9e, 0x3d8733f9, 0x3d7bfc48, 0x3a926fcb}},
    {F_Convolve_ARGBFFFF, 0x8U, 0.0f,
     {0x3c1f425b, 0x3dad82ef, 0x3df41767, 0x3d85bcc8, 0x3cc057c9, 0x3d1cce4e, 0x3df02436, 0x3de17875, 0x3cc5b8aa,
      0x3c3d6bf4, 0x3daed636, 0x3d8aff03, 0xbb02a13c, 0x3d822cd4, 0x3da9f566, 0x3dfd0bbc, 0xbac805f2, 0x3d816035,
      0x3dbdea88, 0x3da4ed0b, 0x3cd48e9e, 0x3d8733f9, 0x3d7bfc48, 0x3a926fcb}},
    {F_ConvolveWithBias_ARGBFFFF, 0x2U, 0.0f,
     {0x3cb95840, 0xbf070ed1, 0x3f8f3646, 0x3fe47724, 0x3cc057c9, 0x3d1cce4e, 0x3df02436, 0x3de17875, 0x3cc5b8aa,
      0x3c3d6bf4, 0x3daed636, 0x3d8aff03, 0xbf1c42a9, 0x3dfc51b8, 0x3fe3cedb, 0xbf32304b, 0xbac805f2, 0x3d816035,
      0x3dbdea88, 0x3da4ed0b, 0x3cd48e9e, 0x3d8733f9, 0x3d7bfc48, 0x3a926fcb}},
    {F_ConvolveWithBias_ARGBFFFF, 0x4U, 0.0f,
     {0xbc8ad2e1, 0x3d5d196f, 0x3e18505f, 0x3e11efcc, 0x3cc057c9, 0x3d1cce4e, 0x3df02436, 0x3de17875, 0x3cc5b8aa,
      0x3c3d6bf4, 0x3daed636, 0x3d8aff03, 0xbc0a708d, 0x3d50155b, 0x3ddb1e17, 0x3e4772bc, 0xbac805f2, 0x3d816035,
      0x3dbdea88, 0x3da4ed0b, 0x3cd48e9e, 0x3d8733f9, 0x3d7bfc48, 0x3a926fcb}},
    {F_ConvolveWithBias_ARGBFFFF, 0x8U, 0.0f,
     {0x3c1f425b, 0x3dad82ef, 0x3df41767, 0x3d85bcc8, 0x3cc057c9, 0x3d1cce4e, 0x3df02436, 0x3de17875, 0x3cc5b8aa,
      0x3c3d6bf4, 0x3daed636, 0x3d8aff03, 0xbb02a13c, 0x3d822cd4, 0x3da9f566, 0x3dfd0bbc, 0xbac805f2, 0x3d816035,
      0x3dbdea88, 0x3da4ed0b, 0x3cd48e9e, 0x3d8733f9, 0x3d7bfc48, 0x3a926fcb}},
    {F_ConvolveMultiKernel_ARGBFFFF, 0x2U, 0.0f,
     {0x3cb95840, 0xbf070ed1, 0x3f8f3646, 0x3fe47724, 0x3cc057c9, 0x3f0d4335, 0xbd8f7b3a, 0x3ee0926a, 0x3cc5b8aa,
      0x3f05ace4, 0xbe0db892, 0x3ebfd9f6, 0xbf1c42a9, 0x3dfc51b8, 0x3fe3cedb, 0xbf32304b, 0xbac805f2, 0x3f13c5b8,
      0xbe17c412, 0x3ed4b6ae, 0x3cd48e9e, 0x3f0e1f6b, 0xbe316a17, 0x3ecc3398}},
    {F_ConvolveMultiKernel_ARGBFFFF, 0x4U, 0.0f,
     {0xbc8ad2e1, 0x3f0974a4, 0xbd8fa6f8, 0x3f097178, 0x3cc057c9, 0x3f0d4335, 0xbd8f7b3a, 0x3ee0926a, 0x3cc5b8aa,
      0x3f05ace4, 0xbe0db892, 0x3ebfd9f6, 0xbc0a708d, 0x3f0681b1, 0xbdda3b04, 0x3f0cf9ec, 0xbac805f2, 0x3f13c5b8,
      0xbe17c412, 0x3ed4b6ae, 0x3cd48e9e, 0x3f0e1f6b, 0xbe316a17, 0x3ecc3398}},
    {F_ConvolveMultiKernel_ARGBFFFF, 0x8U, 0.0f,
     {0x3c1f425b, 0x3f1267f0, 0xbdc10530, 0x3ee69c57, 0x3cc057c9, 0x3f0d4335, 0xbd8f7b3a, 0x3ee0926a, 0x3cc5b8aa,
      0x3f05ace4, 0xbe0db892, 0x3ebfd9f6, 0xbb02a13c, 0x3f0b1529, 0xbdf71a1e, 0x3ee95570, 0xbac805f2, 0x3f13c5b8,
      0xbe17c412, 0x3ed4b6ae, 0x3cd48e9e, 0x3f0e1f6b, 0xbe316a17, 0x3ecc3398}},
    {F_ConvolveFloatKernel_ARGB8888, 0x2U, 0.0f,
     {0x96, 0x65, 0xd9, 0xc3, 0x14, 0x12, 0x15, 0x16, 0x12, 0x11, 0x15, 0x17, 0x1d, 0xbd, 0x92, 0xe7, 0x11, 0x14,
      0x16, 0x18, 0x0e, 0x14, 0x14, 0x18}},
    {F_ConvolveFloatKernel_ARGB8888, 0x4U, 0.0f,
     {0x12, 0x12, 0x16, 0x17, 0x14, 0x12, 0x15, 0x16, 0x12, 0x11, 0x15, 0x17, 0x10, 0x11, 0x15, 0x1a, 0x11, 0x14,
      0x16, 0x18, 0x0e, 0x14, 0x14, 0x18}},
    {F_ConvolveFloatKernel_ARGB8888, 0x8U, 0.0f,
     {0x18, 0x13, 0x16, 0x14, 0x14, 0x12, 0x15, 0x16, 0x12, 0x11, 0x15, 0x17, 0x15, 0x12, 0x16, 0x16, 0x11, 0x14,
      0x16, 0x18, 0x0e, 0x14, 0x14, 0x18}},
};

static void test_float_convolutions(void) {
    Kernels ks;
    make_kernels(&ks, -1, 3, 5);
    for (size_t i = 0; i < sizeof(float_cases) / sizeof(float_cases[0]); i++) {
        Conv fn = float_cases[i].fn;
        Type t = conv_info[fn].type;
        size_t channels = conv_info[fn].channels;
        g_name = conv_info[fn].name;
        vImage_Buffer src = image(t, channels, 6, 5), dest = image(t, channels, 3, 2);
        fill(src, IMG_noise, t, channels, 55);
        CHECK(convolve(fn, &src, &dest, NULL, 1, 2, &ks, NULL, NULL, float_cases[i].bias, float_cases[i].flags) ==
              kvImageNoError);
        for (size_t n = 0; n < 6 * channels; n++) {
            const uint8_t *row = (const uint8_t *)dest.data + n / (3 * channels) * dest.rowBytes;
            size_t x = n % (3 * channels);
            uint32_t want = float_cases[i].apple[n];
            if (t == F32) {
                float apple;
                memcpy(&apple, &want, sizeof(apple));
                CHECK(fabsf(((const float *)row)[x] - apple) <= 1e-6f);
            } else {
                int got = t == F16 ? ((const uint16_t *)row)[x] : row[x];
                CHECK(t == F16 ? abs(got - (int)want) <= 1 : got == (int)want);
            }
        }
        check_guards(dest, 3 * channels * SIZES[t]);
        free(src.data);
        free(dest.data);
    }
}

// Apple's hashes: a nonzero bias, and kvImageTruncateKernel with ARGBFFFF. Shape 1 is the probe's 3x3asym.
static const struct {
    Conv fn;
    int shape;
    uint32_t kh, kw, sw, sh, dw, dh, x, y;
    vImage_Flags flags;
    float bias;
    uint64_t hash;
} float_hash_cases[] = {
    {F_ConvolveWithBias_Planar16F, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, 128.0f, 0x45811787ca8b88b4ULL},
    {F_ConvolveWithBias_ARGBFFFF, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, 0.5f, 0xdecc803bb25b259fULL},
    {F_ConvolveWithBias_ARGBFFFF, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, -0.3f, 0x944100ed9120540eULL},
    {F_ConvolveFloatKernel_ARGB8888, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, 0.5f, 0x0b4586b9c23854ddULL},
    {F_ConvolveFloatKernel_ARGB8888, 1, 3, 3, 67, 37, 67, 37, 0, 0, 0x8, 128.0f, 0x6b8c3884a490055aULL},
    {F_Convolve_ARGBFFFF, -1, 3, 5, 6, 5, 3, 2, 0, 0, 0x40, 0.0f, 0xd25e716ba32d1225ULL},
    {F_Convolve_ARGBFFFF, -1, 3, 5, 6, 5, 3, 2, 1, 2, 0x40, 0.0f, 0x31695c2478b1ec68ULL},
    {F_ConvolveWithBias_ARGBFFFF, -1, 3, 5, 6, 5, 3, 2, 3, 3, 0x40, 0.0f, 0x5386cf142d415e24ULL},
};

static void test_float_hashes(void) {
    for (size_t i = 0; i < sizeof(float_hash_cases) / sizeof(float_hash_cases[0]); i++) {
        Conv fn = float_hash_cases[i].fn;
        Type t = conv_info[fn].type;
        size_t channels = conv_info[fn].channels;
        Kernels ks;
        g_name = conv_info[fn].name;
        make_kernels(&ks, float_hash_cases[i].shape, float_hash_cases[i].kh, float_hash_cases[i].kw);
        vImage_Buffer src = image(t, channels, float_hash_cases[i].sw, float_hash_cases[i].sh);
        vImage_Buffer dest = image(t, channels, float_hash_cases[i].dw, float_hash_cases[i].dh);
        fill(src, IMG_noise, t, channels, 55);
        CHECK(convolve(fn, &src, &dest, NULL, float_hash_cases[i].x, float_hash_cases[i].y, &ks, NULL, NULL,
                       float_hash_cases[i].bias, float_hash_cases[i].flags) == kvImageNoError);
        size_t used = dest.width * channels * SIZES[t];
        int before = g_failures;
        CHECK(hash_rows(HASH_START, dest, used) == float_hash_cases[i].hash);
        if (g_failures != before)
            printf("  float case %zu\n", i);
        check_guards(dest, used);
        free(src.data);
        free(dest.data);
    }
}

// Truncation and bias with a float kernel, by hand: {1, 2, 3} against {1, 1, 2}, bias 0.5.
static void test_float_truncate(void) {
    float in[3] = { 1, 2, 3 }, out[3] = { 0 };
    const float kernel[3] = { 1, 1, 2 };
    vImage_Buffer src = { in, 1, 3, sizeof(in) }, dest = { out, 1, 3, sizeof(out) };
    g_name = "float truncate";
    CHECK(vImageConvolveWithBias_PlanarF(&src, &dest, NULL, 0, 0, kernel, 1, 3, 0.5f, 0, kvImageTruncateKernel) == 0);
    CHECK(fabsf(out[0] - (5 * 4.0f / 3 + 0.5f)) < 1e-6f);
    CHECK(out[1] == 9.5f);
    CHECK(out[2] == 5 * 4.0f / 2 + 0.5f);
}

// A divisor of 0 stands for 1, also for each channel of MultiKernel.
static void test_zero_divisor(void) {
    uint8_t in[4] = { 1, 2, 3, 200 }, out[4] = { 0 };
    const int16_t two[1] = { 2 }, *kernels[4] = { two, two, two, two };
    const int32_t zero[4] = { 0 }, none[4] = { 0 };
    vImage_Buffer src = { in, 1, 1, 4 }, dest = { out, 1, 1, 4 };
    g_name = "zero divisor";
    CHECK(vImageConvolveMultiKernel_ARGB8888(&src, &dest, NULL, 0, 0, kernels, 1, 1, zero, none, bg8,
                                             kvImageEdgeExtend) == 0);
    CHECK(out[0] == 2 && out[1] == 4 && out[2] == 6 && out[3] == 255);
}

// Apple's results (G-XM74, group conv): 3 rows of 3 pixels, a 1x3 kernel, kvImageTruncateKernel. The first kernel
// adds up to 0; the second keeps a weight of 0 at both ends. A truncated pixel then has a sum of 0.
static const struct { Conv fn; int16_t kernel[3]; bool constant; int32_t bias; uint8_t apple[3][12]; }
    truncated_cases[] = {
    {F_Convolve_Planar8, {-1, 0, 1}, false, 0, {{0, 37, 0}, {0, 37, 0}, {0, 37, 0}}},
    {F_Convolve_Planar8, {1, -1, 1}, false, 0, {{0, 21, 0}, {0, 51, 0}, {0, 80, 0}}},
    {F_ConvolveWithBias_ARGB8888, {-1, 0, 1}, true, 100,
     {{50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50}, {50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50},
      {50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50}}},
    {F_ConvolveWithBias_ARGB8888, {1, -1, 1}, false, 0,
     {{0, 0, 0, 0, 21, 26, 32, 37, 0, 0, 0, 0}, {0, 0, 0, 0, 50, 56, 61, 67, 0, 0, 0, 0},
      {0, 0, 0, 0, 80, 85, 91, 96, 0, 0, 0, 0}}},
};

static void test_truncated_zero_weight(void) {
    for (size_t i = 0; i < sizeof(truncated_cases) / sizeof(truncated_cases[0]); i++) {
        Conv fn = truncated_cases[i].fn;
        size_t channels = conv_info[fn].channels;
        const int32_t div[4] = { 2, 2, 2, 2 }, b = truncated_cases[i].bias, bias[4] = { b, b, b, b };
        Kernels ks = { .height = 1, .width = 3 };
        memcpy(ks.k[0], truncated_cases[i].kernel, sizeof(truncated_cases[i].kernel));
        uint8_t in[3][12], out[3][12];
        for (size_t y = 0; y < 3; y++) {
            for (size_t x = 0; x < 3 * channels; x++)
                in[y][x] = truncated_cases[i].constant ? (x % channels ? 100 : 200)
                    : (37 * (x / channels) + 59 * y + 11 * (x % channels) + 5) % 251;
        }
        vImage_Buffer src = { in, 3, 3, sizeof(in[0]) }, dest = { out, 3, 3, sizeof(out[0]) };
        g_name = conv_info[fn].name;
        CHECK(convolve(fn, &src, &dest, NULL, 0, 0, &ks, div, bias, 0, kvImageTruncateKernel) == kvImageNoError);
        for (size_t y = 0; y < 3; y++)
            CHECK(memcmp(out[y], truncated_cases[i].apple[y], 3 * channels) == 0);
    }
}

// A negative divisor. The probe's few nonzero results are nearly all clamped to 255: this is our rule (C division,
// toward zero), worked out by hand. Also worked out by hand: a kernel that keeps a weight of 0 gives bias / divisor
// in the two functions that G-XM74 did not call (our choice), and leaves a float sum unscaled.
static void test_corners(void) {
    uint8_t in[3] = { 7, 50, 200 }, out[3] = { 0 };
    const int16_t minus[1] = { -1 }, partial[3] = { 1, 1, -1 };
    vImage_Buffer src = { in, 1, 1, 3 }, dest = { out, 1, 1, 3 };
    g_name = "corners";
    // (-7 + -2 / 2) / -2 = 4, and without the half divisor -7 / -2 = 3.
    CHECK(vImageConvolve_Planar8(&src, &dest, NULL, 0, 0, minus, 1, 1, -2, 0, kvImageEdgeExtend) == 0);
    CHECK(out[0] == 4);
    CHECK(vImageConvolveWithBias_Planar8(&src, &dest, NULL, 0, 0, minus, 1, 1, -2, 0, 0, kvImageEdgeExtend) == 0);
    CHECK(out[0] == 3);
    // -3 / 2 = -1, so (-7 - 1) / -3 = 2.
    CHECK(vImageConvolve_Planar8(&src, &dest, NULL, 0, 0, minus, 1, 1, -3, 0, kvImageEdgeExtend) == 0);
    CHECK(out[0] == 2);

    in[0] = 200;
    vImage_Buffer three = { in, 1, 3, 3 };
    CHECK(vImageConvolveWithBias_Planar8(&three, &dest, NULL, 0, 0, partial, 1, 3, 1, 5, 0,
                                         kvImageTruncateKernel) == 0);
    CHECK(out[0] == 5);

    const uint8_t quad[3][4] = { { 200, 200, 200, 200 }, { 50, 50, 50, 50 }, { 200, 200, 200, 200 } };
    const int16_t *partials[4] = { partial, partial, partial, partial };
    const int32_t ones[4] = { 1, 1, 1, 1 }, biases[4] = { 5, 6, 7, 8 };
    uint8_t pixel[4] = { 0 };
    vImage_Buffer quads = { (void *)quad, 1, 3, sizeof(quad) }, one = { pixel, 1, 1, sizeof(pixel) };
    CHECK(vImageConvolveMultiKernel_ARGB8888(&quads, &one, NULL, 0, 0, partials, 1, 3, ones, biases, bg8,
                                             kvImageTruncateKernel) == 0);
    CHECK(pixel[0] == 5 && pixel[1] == 6 && pixel[2] == 7 && pixel[3] == 8);

    float fin[3] = { 8, 2, 1 }, fout = 0;
    const float fpartial[3] = { 1, 1, -1 };
    vImage_Buffer fsrc = { fin, 1, 3, sizeof(fin) }, fdest = { &fout, 1, 1, sizeof(fout) };
    CHECK(vImageConvolveWithBias_PlanarF(&fsrc, &fdest, NULL, 0, 0, fpartial, 1, 3, 0.5f, 0, kvImageTruncateKernel) == 0);
    CHECK(fout == 6.5f);
}

static void test_convolution_errors(void) {
    Kernels ks;
    make_kernels(&ks, -1, 3, 3);
    const int32_t one[4] = { 1, 1, 1, 1 }, zero[4] = { 0 };
    const int16_t *k = ks.k[0];
    const float *f = ks.f[0];
    vImage_Buffer src = image(U8, 4, 6, 5), dest = image(U8, 4, 3, 2), wide = dest, none = dest;
    wide.width = 7;
    none.width = 0;
    fill(src, IMG_noise, U8, 4, 55);
    g_name = "errors";

#define P8(d, x, y, kernel, h, flags) \
    vImageConvolve_Planar8(&src, d, NULL, x, y, kernel, h, 3, 1, 0, flags)
    CHECK(P8(NULL, 0, 0, k, 3, kvImageEdgeExtend) == kvImageNullPointerArgument);
    CHECK(P8(&wide, 9, 0, k, 2, 0) == kvImageRoiLargerThanInputBuffer);
    CHECK(P8(&dest, 4, 0, k, 2, 0) == kvImageInvalidOffset_X);
    CHECK(P8(&dest, 0, 4, k, 2, 0) == kvImageInvalidOffset_Y);
    CHECK(P8(&dest, SIZE_MAX, 0, k, 3, kvImageEdgeExtend) == kvImageInvalidOffset_X);
    CHECK(P8(&dest, 0, 0, NULL, 2, 0) == kvImageInvalidKernelSize);
    CHECK(P8(&dest, 0, 0, k, 0, kvImageEdgeExtend) == kvImageInvalidKernelSize);
    CHECK(P8(&dest, 0, 0, NULL, 3, 0) == kvImageNullPointerArgument);
    CHECK(P8(&dest, 0, 0, k, 3, 0) == kvImageInvalidEdgeStyle);
    CHECK(P8(&dest, 0, 0, k, 3, kvImageEdgeExtend | kvImageCopyInPlace) == kvImageInvalidEdgeStyle);
    CHECK(P8(&none, 9, 9, NULL, 2, 0) == kvImageNoError);
    CHECK(vImageConvolve_Planar8(NULL, &dest, NULL, 0, 0, k, 3, 3, 1, 0, kvImageEdgeExtend) ==
          kvImageNullPointerArgument);

    // GetTempBufferSize: before anything for planes, after the edge style for ARGB8888.
    CHECK(P8(&wide, 0, 0, NULL, 2, kvImageGetTempBufferSize) == 0);
    CHECK(vImageConvolveWithBias_ARGB8888(&src, &dest, NULL, 0, 0, NULL, 3, 3, 1, 0, bg8,
                                          kvImageGetTempBufferSize | kvImageEdgeExtend) == 0);
    CHECK(vImageConvolveWithBias_ARGB8888(&src, &dest, NULL, 0, 0, k, 3, 3, 1, 0, bg8, kvImageGetTempBufferSize) ==
          kvImageInvalidEdgeStyle);
    CHECK(vImageConvolveMultiKernel_ARGB8888(&src, &dest, NULL, 0, 0, NULL, 3, 3, one, zero, bg8,
                                             kvImageEdgeExtend) == kvImageNullPointerArgument);
    CHECK(vImageBoxConvolve_Planar8(&src, &wide, NULL, 0, 0, 2, 3, 0, 0) == kvImageBufferSizeMismatch);
    CHECK(vImageTentConvolve_Planar8(&src, &dest, NULL, 4, 0, 3, 3, 0, kvImageEdgeExtend) ==
          kvImageBufferSizeMismatch);
    CHECK(vImageTentConvolve_ARGB8888(&src, &dest, NULL, 0, 0, 3, 2, bg8, kvImageEdgeExtend) ==
          kvImageInvalidKernelSize);
    CHECK(vImageConvolveFloatKernel_ARGB8888(&src, &dest, NULL, 0, 0, f, 3, 3, 0, bg8,
                                             kvImageEdgeExtend | kvImageLeaveAlphaUnchanged) ==
          kvImageUnknownFlagsBit);
    CHECK(vImageConvolveFloatKernel_ARGB8888(&src, &dest, NULL, 0, 0, f, 3, 3, 0, bg8,
                                             kvImageLeaveAlphaUnchanged) == kvImageInvalidEdgeStyle);
    CHECK(vImageConvolve_Planar16F(&src, &dest, NULL, 9, 0, f, 3, 3, 0, kvImageEdgeExtend) ==
          kvImageRoiLargerThanInputBuffer);
    CHECK(vImageConvolve_Planar16F(&src, &none, NULL, 0, 0, f, 2, 3, 0, kvImageEdgeExtend) == kvImageInvalidKernelSize);
    CHECK(vImageConvolve_Planar16F(&src, &none, NULL, 0, 0, NULL, 3, 3, 0, 0) == kvImageNoError);
    check_guards(dest, 0); // none of the calls above wrote anything
    free(src.data);
    free(dest.data);
}

static void test_in_place(void) {
    Kernels ks;
    make_kernels(&ks, -1, 3, 5);
    const int32_t div[4] = { 57 }, bias[4] = { 0 };
    vImage_Buffer src = image(U8, 4, 9, 7), dest = image(U8, 4, 9, 7);
    fill(src, IMG_noise, U8, 4, 55);
    g_name = "in place";
    CHECK(convolve(F_ConvolveWithBias_ARGB8888, &src, &dest, NULL, 0, 0, &ks, div, bias, 0, kvImageEdgeExtend) == 0);
    CHECK(convolve(F_ConvolveWithBias_ARGB8888, &src, &src, NULL, 0, 0, &ks, div, bias, 0, kvImageEdgeExtend) == 0);
    CHECK(hash_rows(HASH_START, src, 36) == hash_rows(HASH_START, dest, 36));
    free(src.data);
    free(dest.data);
}

// ---- matrix multiply ----

#define MATRIX_FUNCS(X) \
    X(MatrixMultiply_Planar16S, S16) X(MatrixMultiply_Planar8, U8) X(MatrixMultiply_PlanarF, F32) \
    X(MatrixMultiply_ARGB8888, U8) X(MatrixMultiply_ARGBFFFF, F32) X(MatrixMultiply_ARGB8888ToPlanar8, U8) \
    X(MatrixMultiply_ARGBFFFFToPlanarF, F32)
#define AS_MATRIX_ENUM(name, type) F_##name,
typedef enum { MATRIX_FUNCS(AS_MATRIX_ENUM) } Matrix;
#define AS_MATRIX_INFO(name, type) { #name, type },
static const struct { const char *name; Type type; } matrix_info[] = { MATRIX_FUNCS(AS_MATRIX_INFO) };

static const struct { Matrix fn; uint32_t ns, nd; int kind; int32_t div; int pre, post; Image img; uint64_t hash; }
matrix_cases[] = {
    {F_MatrixMultiply_Planar16S, 3, 3, 2, 16, 1, 0, IMG_noise, 0x1c9d8de6b7b3ebe0ULL},
    {F_MatrixMultiply_Planar16S, 1, 3, 2, 16, 0, 0, IMG_noise, 0x58dfd80a8fc09d8cULL},
    {F_MatrixMultiply_Planar16S, 3, 3, 4, 7, 1, 1, IMG_noise, 0x6472c673ceef140aULL},
    {F_MatrixMultiply_Planar16S, 4, 4, 5, 256, 1, 1, IMG_wide, 0x6332c3993bfcb5dbULL},
    {F_MatrixMultiply_Planar8, 3, 2, 2, 16, 0, 0, IMG_noise, 0xd569bf5f2ae48267ULL},
    {F_MatrixMultiply_Planar8, 1, 4, 2, 16, 0, 0, IMG_noise, 0x02928191393db10dULL},
    {F_MatrixMultiply_Planar8, 3, 3, 4, -4, 1, 0, IMG_noise, 0x33730309afe57fa0ULL},
    {F_MatrixMultiply_Planar8, 3, 3, 4, 0, 1, 1, IMG_noise, 0x384df9646b4bca76ULL},
    {F_MatrixMultiply_PlanarF, 1, 1, 2, 0, 0, 0, IMG_noise, 0x25d637ba235a6430ULL},
    {F_MatrixMultiply_PlanarF, 3, 3, 2, 0, 1, 0, IMG_noise, 0x6037305f27f18c1eULL},
    {F_MatrixMultiply_PlanarF, 4, 4, 2, 0, 0, 0, IMG_noise, 0x6d143dd714ab3564ULL},
    {F_MatrixMultiply_ARGB8888, 4, 4, 4, 256, 1, 1, IMG_noise, 0x7b5b04d1adc6192dULL},
    {F_MatrixMultiply_ARGB8888, 4, 4, 5, 256, 1, 1, IMG_wide, 0x2f198a061949cf9bULL},
    {F_MatrixMultiply_ARGB8888, 4, 4, 4, 7, 1, 1, IMG_noise, 0xaa96a7a02d255034ULL},
    {F_MatrixMultiply_ARGB8888, 4, 4, 2, 7, 0, 0, IMG_noise, 0x58858446c8b14d21ULL},
    // Divisors of 0, 1 and others whose results depend on how the end of a row is computed.
    {F_MatrixMultiply_Planar8, 3, 3, 2, 1, 0, 1, IMG_noise, 0xcdf0bbe8ece12c45ULL},
    {F_MatrixMultiply_Planar8, 3, 3, 2, 7, 0, 0, IMG_noise, 0x2aea9b73a61e001aULL},
    {F_MatrixMultiply_ARGB8888, 4, 4, 2, 0, 0, 0, IMG_noise, 0x9c0951012ef1109eULL},
    {F_MatrixMultiply_ARGB8888, 4, 4, 2, -1, 0, 1, IMG_noise, 0x7c2e0e4308002565ULL},
    {F_MatrixMultiply_ARGBFFFF, 4, 4, 2, 0, 1, 1, IMG_noise, 0xb2ee58b1319080c8ULL},
    {F_MatrixMultiply_ARGBFFFF, 4, 4, 2, 0, 0, 0, IMG_noise, 0x5b8563d747986ddfULL},
    {F_MatrixMultiply_ARGBFFFF, 4, 4, 2, 0, 1, 0, IMG_noise, 0x77047fe0a3068be2ULL},
    {F_MatrixMultiply_ARGBFFFF, 4, 4, 4, 0, 1, 1, IMG_noise, 0x2b987f74e8c87f64ULL},
    {F_MatrixMultiply_ARGB8888ToPlanar8, 4, 1, 4, 256, 1, 1, IMG_noise, 0x2bbd3c3c27a6502dULL},
    {F_MatrixMultiply_ARGB8888ToPlanar8, 4, 1, 4, 1, 1, 0, IMG_noise, 0x1a693bd41a9cb7e3ULL},
    {F_MatrixMultiply_ARGBFFFFToPlanarF, 4, 1, 4, 0, 1, 1, IMG_noise, 0x740da78a2ccd0f9eULL},
};

// The probe's matrices: kind 2 is "mixed", 4 is "random", 5 is "max".
static void test_matrices(void) {
    for (size_t n = 0; n < sizeof(matrix_cases) / sizeof(matrix_cases[0]); n++) {
        Matrix fn = matrix_cases[n].fn;
        Type t = matrix_info[fn].type;
        uint32_t ns = matrix_cases[n].ns, nd = matrix_cases[n].nd;
        int kind = matrix_cases[n].kind, top = fn >= F_MatrixMultiply_ARGB8888ToPlanar8;
        int argb = fn == F_MatrixMultiply_ARGB8888 || fn == F_MatrixMultiply_ARGBFFFF;
        int planar = fn < F_MatrixMultiply_ARGB8888;
        int16_t m[25] = { 0 }, pre[5];
        int32_t post[5];
        float fm[25] = { 0 }, fpre[5], fpost[5];
        g_name = matrix_info[fn].name;
        seed(900 + kind);
        for (int s = 0; s < 5; s++) {
            for (int d = 0; d < 5; d++) {
                int i = top ? s : s * (int)nd + d, dd = top ? 0 : d, v;
                if (i >= 25 || (top && d))
                    continue;
                if (kind == 2)
                    v = (s * 7 + dd * 3 + 1) % 11 * 19 - 77;
                else if (kind == 4)
                    v = (int)(rnd() % 601) - 250;
                else
                    v = 32767;
                m[i] = (int16_t)v;
                fm[i] = kind == 5 ? (i % 2 ? -1e7f : 1e7f) + 0.1f * i : m[i] / 197.0f;
            }
        }
        for (int i = 0; i < 5; i++) {
            pre[i] = kind == 5 ? 32767 : -16 * (i + 1) + (i == 2 ? 200 : 0);
            post[i] = kind == 5 ? 100000 : 1000 * (i + 1) - 2500 + 3 * i;
            fpre[i] = -0.1f * (i + 1) + (i == 2 ? 1.3f : 0);
            fpost[i] = 0.25f * i - 0.3f;
        }

        size_t sc = planar ? 1 : 4, dc = argb ? 4 : 1;
        vImage_Buffer src[5], dest[5];
        const vImage_Buffer *srcs[5], *dests[5];
        for (int i = 0; i < 5; i++) {
            src[i] = image(t, sc, 67, 37);
            dest[i] = image(t, dc, 67, 37);
            fill(src[i], matrix_cases[n].img, t, sc, 55 + 11 * i);
            srcs[i] = &src[i];
            dests[i] = &dest[i];
        }
        const int16_t *p = matrix_cases[n].pre ? pre : NULL;
        const int32_t *q = matrix_cases[n].post ? post : NULL;
        const float *fp = matrix_cases[n].pre ? fpre : NULL, *fq = matrix_cases[n].post ? fpost : NULL;
        int32_t div = matrix_cases[n].div;
        vImage_Error error = -1;
        switch (fn) {
        case F_MatrixMultiply_Planar16S:
            error = vImageMatrixMultiply_Planar16S(srcs, dests, ns, nd, m, div, p, q, 0);
            break;
        case F_MatrixMultiply_Planar8:
            error = vImageMatrixMultiply_Planar8(srcs, dests, ns, nd, m, div, p, q, 0);
            break;
        case F_MatrixMultiply_PlanarF:
            error = vImageMatrixMultiply_PlanarF(srcs, dests, ns, nd, fm, fp, fq, 0);
            break;
        case F_MatrixMultiply_ARGB8888:
            error = vImageMatrixMultiply_ARGB8888(&src[0], &dest[0], m, div, p, q, 0);
            break;
        case F_MatrixMultiply_ARGBFFFF:
            error = vImageMatrixMultiply_ARGBFFFF(&src[0], &dest[0], fm, fp, fq, 0);
            break;
        case F_MatrixMultiply_ARGB8888ToPlanar8:
            error = vImageMatrixMultiply_ARGB8888ToPlanar8(&src[0], &dest[0], m, div, p, q ? q[0] : 0, 0);
            break;
        case F_MatrixMultiply_ARGBFFFFToPlanarF:
            error = vImageMatrixMultiply_ARGBFFFFToPlanarF(&src[0], &dest[0], fm, fp, fq ? fq[0] : 0, 0);
            break;
        }
        CHECK(error == kvImageNoError);
        uint64_t h = HASH_START;
        size_t used = 67 * dc * SIZES[t];
        for (uint32_t d = 0; d < (planar ? nd : 1); d++) {
            h = hash_rows(h, dest[d], used);
            check_guards(dest[d], used);
        }
        int before = g_failures;
        CHECK(h == matrix_cases[n].hash);
        if (g_failures != before)
            printf("  matrix case %zu\n", n);
        for (int i = 0; i < 5; i++) {
            free(src[i].data);
            free(dest[i].data);
        }
    }
}

static void test_matrix_values(void) {
    g_name = "matrix values";
    // ARGBFFFF with small integers, where no order of additions can matter; in place.
    float pixel[4] = { 1, 2, 3, 4 };
    const float matrix[16] = { 1, 0, 0, 2,  0, 1, 0, 0,  0, 1, 1, 0,  0, 0, 0, 1 };
    const float pre[4] = { 1, 0, 0, 0 }, post[4] = { 0, 0, 0, 10 };
    vImage_Buffer f = { pixel, 1, 1, sizeof(pixel) };
    CHECK(vImageMatrixMultiply_ARGBFFFF(&f, &f, matrix, pre, post, 0) == 0);
    CHECK(pixel[0] == 2 && pixel[1] == 5 && pixel[2] == 3 && pixel[3] == 18);

    // One rule for every pixel where Apple's has special cases: PlanarF bias stride and Planar16S negative divisor.
    float in[3] = { 0 }, out = 0;
    vImage_Buffer fs[3] = { { &in[0], 1, 1, 4 }, { &in[1], 1, 1, 4 }, { &in[2], 1, 1, 4 } }, fd = { &out, 1, 1, 4 };
    const vImage_Buffer *fsrcs[3] = { &fs[0], &fs[1], &fs[2] }, *fdests[1] = { &fd };
    const float column[3] = { 3, 5, 7 }, fbias[3] = { 1, 10, 100 };
    CHECK(vImageMatrixMultiply_PlanarF(fsrcs, fdests, 3, 1, column, fbias, NULL, 0) == 0);
    CHECK(out == 753);
    int16_t s16 = 100, r16 = 0;
    const int16_t unit[1] = { 1 };
    vImage_Buffer ss = { &s16, 1, 1, 2 }, sd = { &r16, 1, 1, 2 };
    const vImage_Buffer *ssrcs[1] = { &ss }, *sdests[1] = { &sd };
    CHECK(vImageMatrixMultiply_Planar16S(ssrcs, sdests, 1, 1, unit, -2, NULL, NULL, 0) == 0);
    CHECK(r16 == -49);
    uint8_t b = 100, r = 0;
    vImage_Buffer bs = { &b, 1, 1, 1 }, bd = { &r, 1, 1, 1 };
    const vImage_Buffer *bsrcs[1] = { &bs }, *bdests[1] = { &bd };
    CHECK(vImageMatrixMultiply_Planar8(bsrcs, bdests, 1, 1, unit, 1, NULL, NULL, 0) == 0);
    CHECK(r == 100);
}

// The reciprocal estimate of 1 gives 99 for 100 / 1; the end of a row divides exactly. That the end starts at the last
// multiple of 16, and for each Planar8 destination at its own width, is our choice: the probe does not settle it.
static void test_matrix_row_end(void) {
    g_name = "matrix row end";
    uint8_t in[76], out[76];
    memset(in, 100, sizeof(in));
    const int16_t unit[1] = { 1 };
    const size_t widths[] = { 15, 19 };
    for (size_t n = 0; n < 2; n++) {
        size_t width = widths[n], vectorPart = width & ~(size_t)15;
        vImage_Buffer src = { in, 1, width, width }, dest = { out, 1, width, width };
        const vImage_Buffer *srcs[1] = { &src }, *dests[1] = { &dest };
        CHECK(vImageMatrixMultiply_Planar8(srcs, dests, 1, 1, unit, 1, NULL, NULL, 0) == 0);
        for (size_t x = 0; x < width; x++)
            CHECK(out[x] == (x < vectorPart ? 99 : 100));
    }

    // Two destinations of 5 and 16 pixels: the first is all row end, the second has none.
    const int16_t both[2] = { 1, 1 };
    vImage_Buffer wide = { in, 1, 16, 16 }, narrow = { out, 1, 5, 5 }, full = { out + 5, 1, 16, 16 };
    const vImage_Buffer *one_src[1] = { &wide }, *two_dests[2] = { &narrow, &full };
    CHECK(vImageMatrixMultiply_Planar8(one_src, two_dests, 1, 2, both, 1, NULL, NULL, 0) == 0);
    for (size_t x = 0; x < 21; x++)
        CHECK(out[x] == (x < 5 ? 100 : 99));

    // Three ARGB pixels: the last one is exact for a divisor of 1, and 0 for a divisor of 0 or below.
    const int16_t identity[16] = { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  0, 0, 0, 1 };
    const int16_t negated[16] = { -1, 0, 0, 0,  0, -1, 0, 0,  0, 0, -1, 0,  0, 0, 0, -1 };
    const struct { const int16_t *matrix; int32_t divisor; uint8_t first, last; } rows[] = {
        { identity, 1, 99, 100 }, { identity, 0, 99, 0 }, { negated, -1, 99, 0 },
    };
    vImage_Buffer src = { in, 1, 3, 12 }, dest = { out, 1, 3, 12 };
    for (size_t n = 0; n < sizeof(rows) / sizeof(rows[0]); n++) {
        CHECK(vImageMatrixMultiply_ARGB8888(&src, &dest, rows[n].matrix, rows[n].divisor, NULL, NULL, 0) == 0);
        for (size_t i = 0; i < 12; i++)
            CHECK(out[i] == (i < 8 ? rows[n].first : rows[n].last));
    }

    // ARGBFFFF: 1e8 - 1e8 with a bias of 1 gives 0 when the bias is added first, as in the first four of seven
    // pixels, and 1 when it is added last, as in the other three.
    const float cancel[16] = { 1e8f, 0, 0, 0,  -1e8f, 0, 0, 0 }, one[4] = { 1, 0, 0, 0 };
    float fin[28], fout[28];
    for (size_t i = 0; i < 28; i++)
        fin[i] = i % 4 < 2;
    vImage_Buffer fsrc = { fin, 1, 7, sizeof(fin) }, fdest = { fout, 1, 7, sizeof(fout) };
    CHECK(vImageMatrixMultiply_ARGBFFFF(&fsrc, &fdest, cancel, NULL, one, 0) == 0);
    for (size_t x = 0; x < 7; x++)
        CHECK(fout[4 * x] == (x < 4 ? 0 : 1));
}

// A dest smaller than its sources, and the errors.
static void test_matrix_geometry(void) {
    g_name = "matrix geometry";
    const int16_t m[16] = { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  0, 0, 0, 1 };
    const float fm[4] = { 1, 1, 1, 1 };
    vImage_Buffer src = image(U8, 4, 8, 6), dest = image(U8, 4, 5, 3), big = dest, none = dest;
    big.width = 9;
    none.width = 0;
    fill(src, IMG_noise, U8, 4, 55);
    const vImage_Buffer *srcs[2] = { &src, &src }, *dests[2] = { &dest, &none };

    CHECK(vImageMatrixMultiply_ARGB8888(&src, &big, m, 2, NULL, NULL, 0) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImageMatrixMultiply_ARGB8888(&src, NULL, m, 2, NULL, NULL, 0) == kvImageNullPointerArgument);
    CHECK(vImageMatrixMultiply_ARGB8888(&src, &dest, NULL, 2, NULL, NULL, 0) == kvImageNullPointerArgument);
    CHECK(vImageMatrixMultiply_ARGB8888(&src, &none, NULL, 2, NULL, NULL, 0) == kvImageNoError);
    CHECK(vImageMatrixMultiply_Planar8(NULL, NULL, 0, 1, m, 1, NULL, NULL, 0) == kvImageInvalidKernelSize);
    CHECK(vImageMatrixMultiply_Planar16S(srcs, dests, 2, 2, m, 1, NULL, NULL, 0) == kvImageBufferSizeMismatch);
    CHECK(vImageMatrixMultiply_PlanarF(srcs, dests, 2, 1, fm, NULL, NULL, kvImageLeaveAlphaUnchanged) ==
          kvImageUnknownFlagsBit);
    CHECK(vImageMatrixMultiply_ARGB8888ToPlanar8(&src, &dest, m, 1, NULL, 0, kvImageEdgeExtend) ==
          kvImageUnknownFlagsBit);
    CHECK(vImageMatrixMultiply_ARGB8888ToPlanar8(&src, &dest, m, 1, NULL, 0, kvImageGetTempBufferSize) == 0);
    check_guards(dest, 0);

    // A divisor of 256 and a matrix of 256s copy the top left 5x3 pixels.
    const int16_t identity[16] = { 256, 0, 0, 0,  0, 256, 0, 0,  0, 0, 256, 0,  0, 0, 0, 256 };
    CHECK(vImageMatrixMultiply_ARGB8888(&src, &dest, identity, 256, NULL, NULL, 0) == 0);
    for (size_t y = 0; y < 3; y++)
        CHECK(memcmp((uint8_t *)dest.data + y * dest.rowBytes, (uint8_t *)src.data + y * src.rowBytes, 20) == 0);
    check_guards(dest, 20);
    free(src.data);
    free(dest.data);
}

int main(void) {
    test_integer_convolutions();
    test_float_convolutions();
    test_float_hashes();
    test_float_truncate();
    test_zero_divisor();
    test_truncated_zero_weight();
    test_corners();
    test_convolution_errors();
    test_in_place();
    test_matrices();
    test_matrix_values();
    test_matrix_row_end();
    test_matrix_geometry();
    printf("vimage_convolve_matrix_7c41: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures != 0;
}
