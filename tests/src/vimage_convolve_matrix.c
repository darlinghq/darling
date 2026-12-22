// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers

// vImage convolution and matrix multiply. The hashes and the values in float_cases are Apple's, from guest probe
// G-XM55; the images, kernels and matrices are the probe's, rebuilt here. Marker: vimage_convolve_matrix_7c41.

#include <Accelerate/Accelerate.h>
#include <math.h>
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
            ks->f[c][i] = v / 397.0f;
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

int main(void) {
    test_integer_convolutions();
    printf("vimage_convolve_matrix_7c41: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures != 0;
}
