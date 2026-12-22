// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// The histogram functions of vImage. The pinned hashes are those of guest probe G-XM65: what Apple's library (arm64)
// gives for the inputs this file rebuilds.
// Marker: vimage_histogram_7c3e.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

static int failures;
#define CHECK(cond, ...)                        \
    do {                                        \
        if (!(cond)) {                          \
            failures++;                         \
            printf("FAIL line %d: ", __LINE__); \
            printf(__VA_ARGS__);                \
            printf("\n");                       \
        }                                       \
    } while (0)

#define SENTINEL 0xa5
#define TAIL 64

enum { CALC, EQ, SPEC, STRETCH, ENDS };
enum { P8, PF, A8, AF };
static const char *const OPS[] = { "Calculation", "Equalization", "Specification", "ContrastStretch", "EndsIn" };
static const char *const TYPES[] = { "Planar8", "PlanarF", "ARGB8888", "ARGBFFFF" };
#define NFN 20
#define OP(fn) ((fn) / 4)
#define TYPE(fn) ((fn) % 4)
#define ISF(fn) (TYPE(fn) & 1)
#define CHANNELS(fn) (TYPE(fn) >= A8 ? 4 : 1)
#define ESZ(fn) (ISF(fn) ? 4 : 1)

typedef struct {
    vImage_Buffer *src, *dest;
    void *temp;
    vImagePixelCount *counts[4], **countsArray;
    const vImagePixelCount *desired[4], **desiredArray;
    const unsigned *low, *high;
    unsigned n;
    float lo, hi;
    vImage_Flags flags;
} Args;

static vImage_Error call(int fn, const Args *a) {
    const vImage_Buffer *s = a->src, *d = a->dest;
    void *t = a->temp;
    const unsigned n = a->n;
    const float lo = a->lo, hi = a->hi;
    const vImage_Flags f = a->flags;
    switch (fn) {
    case 0: return vImageHistogramCalculation_Planar8(s, a->counts[0], f);
    case 1: return vImageHistogramCalculation_PlanarF(s, a->counts[0], n, lo, hi, f);
    case 2: return vImageHistogramCalculation_ARGB8888(s, a->countsArray, f);
    case 3: return vImageHistogramCalculation_ARGBFFFF(s, a->countsArray, n, lo, hi, f);
    case 4: return vImageEqualization_Planar8(s, d, f);
    case 5: return vImageEqualization_PlanarF(s, d, t, n, lo, hi, f);
    case 6: return vImageEqualization_ARGB8888(s, d, f);
    case 7: return vImageEqualization_ARGBFFFF(s, d, t, n, lo, hi, f);
    case 8: return vImageHistogramSpecification_Planar8(s, d, a->desired[0], f);
    case 9: return vImageHistogramSpecification_PlanarF(s, d, t, a->desired[0], n, lo, hi, f);
    case 10: return vImageHistogramSpecification_ARGB8888(s, d, a->desiredArray, f);
    case 11: return vImageHistogramSpecification_ARGBFFFF(s, d, t, a->desiredArray, n, lo, hi, f);
    case 12: return vImageContrastStretch_Planar8(s, d, f);
    case 13: return vImageContrastStretch_PlanarF(s, d, t, n, lo, hi, f);
    case 14: return vImageContrastStretch_ARGB8888(s, d, f);
    case 15: return vImageContrastStretch_ARGBFFFF(s, d, t, n, lo, hi, f);
    case 16: return vImageEndsInContrastStretch_Planar8(s, d, a->low[0], a->high[0], f);
    case 17: return vImageEndsInContrastStretch_PlanarF(s, d, t, a->low[0], a->high[0], n, lo, hi, f);
    case 18: return vImageEndsInContrastStretch_ARGB8888(s, d, a->low, a->high, f);
    default: return vImageEndsInContrastStretch_ARGBFFFF(s, d, t, a->low, a->high, n, lo, hi, f);
    }
}

// ---- the probe's inputs

static uint64_t rnd_state;
static void rnd_seed(uint64_t seed) { rnd_state = 0x9e3779b97f4a7c15ULL ^ (seed * 0x2545f4914f6cdd1dULL); }
static uint32_t rnd(void) {
    uint64_t x = rnd_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rnd_state = x;
    return (uint32_t)(x >> 16);
}

static uint32_t bits_of(float f) {
    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    return u;
}
static float float_of(uint32_t u) {
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

// One element, as its bits; wild floats include NaNs, infinities, denormals and values outside 0 to 1.
static uint32_t random_value(bool isf, bool wild) {
    static const uint32_t special[] = { 0x7fc00001, 0x7fa00002, 0xffc00003, 0x7f800000, 0xff800000, 0x80000000,
                                        0,          0x3f800000, 0xbf000000, 0x40200000, 1,          0x7f7fffff };
    const uint32_t v = rnd();
    if (!isf) {
        if (!wild && v % 8 == 0)
            return (v & 256) ? 255 : 0;
        return v & 255;
    }
    if (wild)
        return v % 2 ? special[(v >> 3) % 12] : bits_of((float)((v >> 8) % 4001) / 1000.0f - 2.0f);
    if (v % 8 == 0)
        return bits_of((v & 256) ? 1.0f : 0.0f);
    return bits_of((float)(v >> 8) / 16777216.0f);
}

typedef struct {
    vImage_Buffer b;
    int fn;
} Image;

// Rows of w pixels followed by `pad` bytes, then TAIL guard bytes, all of it sentinel.
static Image image(int fn, size_t w, size_t h, size_t pad) {
    Image m = { { NULL, h, w, w * CHANNELS(fn) * ESZ(fn) + pad }, fn };
    m.b.data = malloc(m.b.rowBytes * h + TAIL);
    if (!m.b.data)
        exit(2);
    memset(m.b.data, SENTINEL, m.b.rowBytes * h + TAIL);
    return m;
}

static uint32_t get(const Image *m, size_t x, size_t y, int c) {
    const uint8_t *p = (const uint8_t *)m->b.data + y * m->b.rowBytes + (x * CHANNELS(m->fn) + c) * ESZ(m->fn);
    uint32_t v = *p;
    if (ISF(m->fn))
        memcpy(&v, p, 4);
    return v;
}

static void put(const Image *m, size_t x, size_t y, int c, uint32_t v) {
    uint8_t *p = (uint8_t *)m->b.data + y * m->b.rowBytes + (x * CHANNELS(m->fn) + c) * ESZ(m->fn);
    if (ISF(m->fn))
        memcpy(p, &v, 4);
    else
        *p = (uint8_t)v;
}

static void fill(const Image *m, uint64_t seed, bool wild) {
    rnd_seed(seed);
    for (size_t y = 0; y < m->b.height; y++)
        for (size_t x = 0; x < m->b.width; x++)
            for (int c = 0; c < CHANNELS(m->fn); c++)
                put(m, x, y, c, random_value(ISF(m->fn), wild));
}

// The designed images: each pixel holds one of a short list of levels.
static size_t design_levels(int design, int *levels) {
    static const int lists[9][7][2] = { [1] = { { 10, 1 }, { 20, 2 }, { 30, 3 }, { 200, 10 } },
                                        [2] = { { 77, 12 } },
                                        [3] = { { 100, 5 }, { 101, 5 } },
                                        [4] = { { 0, 50 }, { 255, 50 } },
                                        [5] = { { 5, 900 }, { 6, 50 }, { 7, 49 }, { 250, 1 } },
                                        [6] = { { 3, 1 }, { 40, 1 }, { 41, 1 }, { 90, 1 }, { 128, 1 }, { 129, 1 },
                                                { 254, 1 } } };
    size_t n = 0;
    if (design == 0 || design == 7) {
        for (n = 0; n < (design ? 256 : 100); n++)
            levels[n] = (int)n;
    } else if (design < 7) {
        for (int i = 0; i < 7; i++)
            for (int k = 0; k < lists[design][i][1]; k++)
                levels[n++] = lists[design][i][0];
    } else {
        rnd_seed(8100);
        for (n = 0; n < 1000; n++)
            levels[n] = design == 9 ? (int)(n % 9) : (int)(rnd() % 256);
    }
    return n;
}

static Image design_image(int fn, int design, float lo, float hi) {
    static const float edges[9] = { -0.5f, 0.0f, 0.25f, 1.0f, 1.5f, NAN, -0.0f, 0.5f, 1.0f };
    int levels[1000];
    const size_t n = design_levels(design, levels);
    const size_t w = n <= 100 ? n : n == 256 ? 64 : 100;
    Image m = image(fn, w, (n + w - 1) / w, 0);
    for (size_t y = 0; y < m.b.height; y++)
        for (size_t x = 0; x < w; x++)
            for (int c = 0; c < CHANNELS(fn); c++) {
                const int level = levels[(y * w + x + 7 * c) % n];
                uint32_t v = (uint32_t)level;
                if (ISF(fn) && design == 9)
                    v = isnan(edges[level]) ? 0x7fc00000 : bits_of(lo + edges[level] * (hi - lo));
                else if (ISF(fn))
                    v = bits_of(lo + (float)level / 255.0f * (hi - lo));
                put(&m, x, y, c, v);
            }
    return m;
}

// ---- the probe's hashes

#define FNV_START 1469598103934665603ULL
static uint64_t fnv(uint64_t h, uint32_t v) {
    for (int i = 0; i < 4; i++)
        h = (h ^ ((v >> (8 * i)) & 255)) * 1099511628211ULL;
    return h;
}

// Every byte of the destination's area, one outside the region written as 256; those must still hold the sentinel.
static uint64_t area_hash(const Image *d, bool written) {
    const size_t used = d->b.width * CHANNELS(d->fn) * ESZ(d->fn);
    uint64_t h = FNV_START;
    int spoiled = 0;
    for (size_t i = 0; i < d->b.rowBytes * d->b.height + TAIL; i++) {
        const uint8_t byte = ((const uint8_t *)d->b.data)[i];
        const bool inside = i < d->b.rowBytes * d->b.height && i % d->b.rowBytes < used;
        spoiled += !(inside && written) && byte != SENTINEL;
        h = fnv(h, inside && written ? byte : 256);
    }
    CHECK(!spoiled, "%d bytes written outside the destination region", spoiled);
    return h;
}

// The values of the colour channels, or of the alpha channel (the first of four).
static uint64_t values_hash(const Image *d, bool alpha) {
    uint64_t h = FNV_START;
    for (int c = 0; c < CHANNELS(d->fn); c++)
        if (alpha == (CHANNELS(d->fn) == 4 && c == 0))
            for (size_t y = 0; y < d->b.height; y++)
                for (size_t x = 0; x < d->b.width; x++)
                    h = fnv(h, get(d, x, y, c));
    return h;
}

// ---- the pinned cases

enum { GEOM, DATA, MAP };
typedef struct {
    int fn, kind, index, w, h, design, desired, percent, n;
    uint32_t lo, hi;
    uint64_t colour, alpha;
} Pin;

static const Pin pins[] = {
    {  0, DATA,  1,    1, 1, 0, 0, 0,  256, 0x00000000, 0x3f800000, 0x5a40d204ddf883f2ULL, 0x0000000000000000ULL },
    {  0, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xdd37cd60c158d982ULL, 0x0000000000000000ULL },
    {  0, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xe8de750cabeec600ULL, 0x0000000000000000ULL },
    {  0, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xdce007c163b99482ULL, 0x0000000000000000ULL },
    {  1, DATA,  1,  131, 33, 0, 0, 0,    1, 0xbf800000, 0x40400000, 0xdca6717d0bc95410ULL, 0x0000000000000000ULL },
    {  1, DATA,  5,  131, 33, 0, 0, 0,    2, 0x3dcccccd, 0x3f333333, 0xc8db829392124ed5ULL, 0x0000000000000000ULL },
    {  1, DATA,  8,  131, 33, 0, 0, 0,  256, 0x3dcccccd, 0x3f333333, 0xae28733f4ae8652fULL, 0x0000000000000000ULL },
    {  1, DATA, 12,  131, 33, 1, 0, 0,    4, 0x00000000, 0x3f800000, 0x032fed24cd9b0eefULL, 0x0000000000000000ULL },
    {  1, DATA, 13,  131, 33, 1, 0, 0,  256, 0x00000000, 0x3f800000, 0x029d11eef876e92fULL, 0x0000000000000000ULL },
    {  1, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x120d2f7c76daa400ULL, 0x0000000000000000ULL },
    {  1, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x1f04645474446000ULL, 0x0000000000000000ULL },
    {  1, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x4f97a177733b2482ULL, 0x0000000000000000ULL },
    {  2, DATA,  1,    1, 1, 0, 0, 0,  256, 0x00000000, 0x3f800000, 0xab5878fda0114613ULL, 0x0000000000000000ULL },
    {  2, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xb9e4f7b6e6ecd60dULL, 0x0000000000000000ULL },
    {  2, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x6edef4c011686803ULL, 0x0000000000000000ULL },
    {  2, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xbf3abd7a75a0ae03ULL, 0x0000000000000000ULL },
    {  3, DATA,  1,  131, 33, 0, 0, 0,    1, 0xbf800000, 0x40400000, 0xb7ca17530bce0ee3ULL, 0x0000000000000000ULL },
    {  3, DATA,  5,  131, 33, 0, 0, 0,    2, 0x3dcccccd, 0x3f333333, 0xb3c4de43b892077aULL, 0x0000000000000000ULL },
    {  3, DATA,  8,  131, 33, 0, 0, 0,  256, 0x3dcccccd, 0x3f333333, 0xb78c8d7754098c6fULL, 0x0000000000000000ULL },
    {  3, DATA, 12,  131, 33, 1, 0, 0,    4, 0x00000000, 0x3f800000, 0xc362495dd3df9f8fULL, 0x0000000000000000ULL },
    {  3, DATA, 13,  131, 33, 1, 0, 0,  256, 0x00000000, 0x3f800000, 0xb5b4eeee3bdbce72ULL, 0x0000000000000000ULL },
    {  3, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xff19614435c0d30bULL, 0x0000000000000000ULL },
    {  3, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xe8dcad113beb148dULL, 0x0000000000000000ULL },
    {  3, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xc4fa7d7b8bb8a003ULL, 0x0000000000000000ULL },
    {  4, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x69dd50daf8ab1891ULL, 0x0000000000000000ULL },
    {  4, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x8304e003d5504cdcULL, 0x0000000000000000ULL },
    {  4, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x0db9efb288a5c845ULL, 0x0000000000000000ULL },
    {  4, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x6e31294d16a4c73dULL, 0x0000000000000000ULL },
    {  4, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x2103cb6e959e050cULL, 0x0000000000000000ULL },
    {  5, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xb09febad3a3c33cdULL, 0x0000000000000000ULL },
    {  5, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x05a0bcecd3daefecULL, 0x0000000000000000ULL },
    {  5, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x777e10af43fb13d6ULL, 0x0000000000000000ULL },
    {  5, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x569222a047aec51aULL, 0x0000000000000000ULL },
    {  5, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x3076b27e479c90a4ULL, 0x0000000000000000ULL },
    {  6, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xa8f867cebb04e383ULL, 0x5ad1f979f7f3fab4ULL },
    {  6, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x4dddfa32ce8ee99aULL, 0x14df9c0605468023ULL },
    {  6, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xb2fd53ba5dd454c2ULL, 0x0000000000000000ULL },
    {  6, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x90f34afc652ae23cULL, 0x0000000000000000ULL },
    {  6, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xc275b33b4f17222bULL, 0x0000000000000000ULL },
    {  7, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x1a19fe846e57f83eULL, 0xe52b4a4a387ea2b5ULL },
    {  7, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xfaed3637ed127389ULL, 0x3a5e6090363ffd0fULL },
    {  7, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xf5a41cbc684cad96ULL, 0x0000000000000000ULL },
    {  7, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x3c123876c0770c0fULL, 0x0000000000000000ULL },
    {  7, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xe880ab429d74e1c3ULL, 0x0000000000000000ULL },
    {  7, MAP, 13,    0, 0, 9, 0, 0,  256, 0xbf800000, 0x40400000, 0x54cd1dcaffecf5a4ULL, 0x6c665899d49bc7d8ULL },
    {  8, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x916eacc8555b76f8ULL, 0x0000000000000000ULL },
    {  8, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xebbc7514c95ed0c7ULL, 0x0000000000000000ULL },
    {  8, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xf675d2413da26384ULL, 0x0000000000000000ULL },
    {  8, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xed32ff246e65ea7bULL, 0x0000000000000000ULL },
    {  8, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x4df907f6b4856ba8ULL, 0x0000000000000000ULL },
    {  9, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x7896bfdd93975c88ULL, 0x0000000000000000ULL },
    {  9, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x7189cd216fd7ff4aULL, 0x0000000000000000ULL },
    {  9, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x6db39723e881d136ULL, 0x0000000000000000ULL },
    {  9, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x3ced17002934fc05ULL, 0x0000000000000000ULL },
    {  9, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x41a70861d7c8518bULL, 0x0000000000000000ULL },
    { 10, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x954ef322e8d24d8aULL, 0xad78b368f0c73996ULL },
    { 10, DATA,  1,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x3f0e9395589389f9ULL, 0x41312fc66b80bb55ULL },
    { 10, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xc7c0482331de8810ULL, 0x3e83d556a8848cf7ULL },
    { 10, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x0e7854b6dd540cddULL, 0x0000000000000000ULL },
    { 10, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x948956e51f38ae9eULL, 0x0000000000000000ULL },
    { 10, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xd405a6e1c56b79faULL, 0x0000000000000000ULL },
    { 11, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x86e6b02f0b3cccb0ULL, 0x7da995cf26169d5cULL },
    { 11, DATA,  1,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xc0769887c9b2d811ULL, 0x227580c838ec1526ULL },
    { 11, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x32076ffb80d57fdeULL, 0xb9670c6b3f5f4cacULL },
    { 11, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xa68e1b5fdfca6c28ULL, 0x0000000000000000ULL },
    { 11, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xab9e09a022ec7a2dULL, 0x0000000000000000ULL },
    { 11, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xe9c5b736bf191c83ULL, 0x0000000000000000ULL },
    { 12, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xfbea1478d844c260ULL, 0x0000000000000000ULL },
    { 12, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xa0ecf2f56e327379ULL, 0x0000000000000000ULL },
    { 12, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x3e9e2dac0114ce8bULL, 0x0000000000000000ULL },
    { 12, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x8cd4e79f5661f186ULL, 0x0000000000000000ULL },
    { 12, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x12f135bcc2ab23d8ULL, 0x0000000000000000ULL },
    { 13, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x00673e5190cd23ccULL, 0x0000000000000000ULL },
    { 13, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x9ccfcb82306faee3ULL, 0x0000000000000000ULL },
    { 13, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x5f83a3e4239694f3ULL, 0x0000000000000000ULL },
    { 13, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x50361d2d72c71996ULL, 0x0000000000000000ULL },
    { 13, MAP,  2,    0, 0, 2, 0, 0,  256, 0x00000000, 0x3f800000, 0x8c4f71b464693d03ULL, 0x0000000000000000ULL },
    { 14, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xcd820f558437a17aULL, 0x4ac8a7754fa2af96ULL },
    { 14, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x77aeb8f4fccfe62cULL, 0x350ce78f697f0270ULL },
    { 14, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xf129d966f75a40baULL, 0x0000000000000000ULL },
    { 14, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x02a1799c598a70e6ULL, 0x0000000000000000ULL },
    { 14, GEOM,  4,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x832cb29853cd1be3ULL, 0x0000000000000000ULL },
    { 14, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x0eb0ce041c6f8d6cULL, 0x0000000000000000ULL },
    { 15, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x830e1c59d0b0587aULL, 0x074240a361b5a51fULL },
    { 15, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x9bc7225a1fcd7123ULL, 0x0000000000000000ULL },
    { 15, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xdccef164481ec134ULL, 0x0000000000000000ULL },
    { 15, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x67e0f8489d0e73a5ULL, 0x0000000000000000ULL },
    { 15, MAP,  2,    0, 0, 2, 0, 0,  256, 0x00000000, 0x3f800000, 0xe975d0a0d89bd803ULL, 0x8c4f71b464693d03ULL },
    { 16, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xaafe80c0e47cc5c7ULL, 0x0000000000000000ULL },
    { 16, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x82c401ad3ee34e8fULL, 0x0000000000000000ULL },
    { 16, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x0a0c907943d4cbb4ULL, 0x0000000000000000ULL },
    { 16, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x8cd4e79f5661f186ULL, 0x0000000000000000ULL },
    { 16, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x12f135bcc2ab23d8ULL, 0x0000000000000000ULL },
    { 17, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x4b7e2c1a9b8fe0edULL, 0x0000000000000000ULL },
    { 17, DATA,  1,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x9fca281ea0cbdaceULL, 0x0000000000000000ULL },
    { 17, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x233685184074a013ULL, 0x0000000000000000ULL },
    { 17, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xfa90b9ecfb744b92ULL, 0x0000000000000000ULL },
    { 17, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xc239bdc95df1852fULL, 0x0000000000000000ULL },
    { 17, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x37238e75b12367caULL, 0x0000000000000000ULL },
    { 17, MAP, 33,    0, 0, 0, 0, 2, 1024, 0x00000000, 0x3f800000, 0x29a6e109887a0411ULL, 0x0000000000000000ULL },
    { 18, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xfe90cf337f505dbbULL, 0xc875e8d9eeb9e483ULL },
    { 18, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x9d3cc156a4dd5563ULL, 0x684a9789c3b7f93fULL },
    { 18, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x339f2eb270a16cc5ULL, 0x0000000000000000ULL },
    { 18, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x02a1799c598a70e6ULL, 0x0000000000000000ULL },
    { 18, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x4d430a836a48115cULL, 0x0000000000000000ULL },
    { 19, DATA,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x5c02624dc5690bf4ULL, 0x3c3344d43c73e330ULL },
    { 19, DATA,  1,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x76acdcd0064a77d8ULL, 0x430edf29ae3f5fb3ULL },
    { 19, DATA,  2,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x646fb3f1bfd7fb64ULL, 0xcaeab83b466679f9ULL },
    { 19, GEOM,  0,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0x7124f419274dc31dULL, 0x0000000000000000ULL },
    { 19, GEOM,  3,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xfa773c7d2f0ad625ULL, 0x0000000000000000ULL },
    { 19, GEOM,  9,    0, 0, 0, 0, 0,    0, 0x00000000, 0x3f800000, 0xc056df10300cd945ULL, 0x0000000000000000ULL },
};

static const unsigned PERCENT[12][2] = { { 0, 0 },   { 1, 1 },   { 10, 10 }, { 0, 50 },  { 50, 0 },  { 25, 75 },
                                         { 50, 50 }, { 60, 60 }, { 99, 0 },  { 100, 0 }, { 101, 0 }, { 33, 33 } };

static vImagePixelCount desired_counts[4][1024], counts[4][1100];

// 0 flat, 1 a spike in the middle, 2 the two ends, 3 the image's own, 4 a ramp, 5 empty
static void set_desired(int kind, unsigned n, const Image *src, float lo, float hi) {
    memset(desired_counts, 0, sizeof(desired_counts));
    for (int c = 0; c < 4; c++)
        for (unsigned b = 0; b < n; b++)
            desired_counts[c][b] = kind == 0   ? 1
                                   : kind == 1 ? (b == n / 2 ? 100 : 0)
                                   : kind == 2 ? (b == 0 || b == n - 1)
                                   : kind == 4 ? b
                                               : 0;
    if (kind != 3)
        return;
    const float scale = (float)n / (hi - lo);
    for (size_t y = 0; y < src->b.height; y++)
        for (size_t x = 0; x < src->b.width; x++)
            for (int c = 0; c < CHANNELS(src->fn); c++) {
                size_t bin = get(src, x, y, c);
                if (ISF(src->fn)) {
                    const float t = (float_of((uint32_t)bin) - lo) * scale;
                    bin = !(t > 0) ? 0 : t >= (float)(n - 1) ? n - 1 : (size_t)t;
                }
                desired_counts[c][bin]++;
            }
}

static unsigned low_percent[4] = { 10, 10, 10, 10 }, high_percent[4] = { 10, 10, 10, 10 };

static Args arguments(vImage_Buffer *src, vImage_Buffer *dest) {
    static vImagePixelCount *countsArray[4];
    static const vImagePixelCount *desiredArray[4];
    Args a = { .src = src, .dest = dest, .n = 256, .lo = 0, .hi = 1, .flags = kvImageDoNotTile,
               .low = low_percent, .high = high_percent };
    for (int c = 0; c < 4; c++) {
        a.counts[c] = countsArray[c] = counts[c];
        a.desired[c] = desiredArray[c] = desired_counts[c];
    }
    a.countsArray = countsArray;
    a.desiredArray = desiredArray;
    return a;
}

static uint64_t counts_area_hash(int channels, unsigned n) {
    uint64_t h = FNV_START;
    for (int c = 0; c < 4; c++)
        for (unsigned i = 0; i < 1100 * 8; i++) {
            const uint64_t v = c < channels && i / 8 < n ? counts[c][i / 8] : 0;
            h = fnv(h, c < channels && i / 8 < n ? (uint32_t)(v >> (8 * (i % 8))) & 255 : 256);
        }
    return h;
}

static void check_pin(const Pin *p) {
    const int fn = p->fn, channels = CHANNELS(fn);
    const float lo = float_of(p->lo), hi = float_of(p->hi);
    static const int geom[10][5] = { { 13, 5, 13, 5, 0 }, { 13, 5, 13, 5, 48 }, { 13, 5, 13, 5, 3 },
                                     { 9, 3, 21, 7, 0 },  { 13, 5, 12, 5, 0 },  { 13, 5, 13, 4, 0 },
                                     { 0, 0, 13, 5, 0 },  { 13, 0, 13, 5, 0 },  { 1, 1, 1, 1, 0 },
                                     { 1, 9, 1, 9, 0 } };
    Image src, dest;
    vImage_Error want = kvImageNoError;
    int desired = p->desired;
    unsigned n = 256;
    if (p->kind == GEOM) {
        const int *g = geom[p->index];
        src = image(fn, g[2], g[3], 0);
        dest = image(fn, g[0], g[1], g[4] == 3 ? 3 * ESZ(fn) : g[4]);
        fill(&src, 9000 + g[0] + 131 * g[1], false);
        if (OP(fn) != CALC && (g[0] > g[2] || g[1] > g[3]))
            want = kvImageRoiLargerThanInputBuffer;
        desired = 0;
    } else if (p->kind == DATA) {
        const bool calc = OP(fn) == CALC;
        src = image(fn, calc ? p->w : 131, calc ? p->h : 17, 0);
        dest = image(fn, src.b.width, src.b.height, 0);
        fill(&src, (calc ? 8000 : 8200) + p->index, calc ? p->design : p->index == 2);
        desired = 4;
        if (calc)
            n = p->n;
    } else {
        src = design_image(fn, p->design, lo, hi);
        dest = image(fn, src.b.width, src.b.height, 0);
        n = p->n;
    }
    set_desired(desired, n, &src, lo, hi);
    Args a = arguments(&src.b, &dest.b);
    a.n = n;
    a.lo = lo;
    a.hi = hi;
    unsigned low[4] = { 10, 10, 10, 10 }, high[4] = { 10, 10, 10, 10 };
    if (p->kind == MAP && OP(fn) == ENDS)
        for (int c = 0; c < 4; c++) {
            low[c] = PERCENT[(p->percent + c) % 12][0];
            high[c] = PERCENT[(p->percent + c) % 12][1];
        }
    a.low = low;
    a.high = high;

    const vImage_Error rc = call(fn, &a);
    CHECK(rc == want, "%s_%s: %zd", OPS[OP(fn)], TYPES[TYPE(fn)], rc);
    uint64_t colour, alpha = 0;
    if (OP(fn) == CALC) {
        const unsigned bins = ISF(fn) ? n : 256;
        if (p->kind == DATA) {
            colour = FNV_START;
            for (int c = 0; c < channels; c++)
                for (unsigned b = 0; b < bins; b++)
                    colour = fnv(colour, (uint32_t)counts[c][b]);
        } else {
            colour = counts_area_hash(channels, bins);
        }
    } else if (p->kind == GEOM) {
        colour = area_hash(&dest, rc == kvImageNoError);
    } else {
        area_hash(&dest, true);
        colour = values_hash(&dest, false);
        if (channels == 4)
            alpha = values_hash(&dest, true);
    }
    CHECK(colour == p->colour && alpha == p->alpha, "%s_%s kind %d case %d: %016llx %016llx", OPS[OP(fn)],
          TYPES[TYPE(fn)], p->kind, p->index, (unsigned long long)colour, (unsigned long long)alpha);
    free(src.b.data);
    free(dest.b.data);
}

// ---- flags, errors, temp buffers and in place

static bool same_bytes(const Image *a, const Image *b) {
    return !memcmp(a->b.data, b->b.data, a->b.rowBytes * a->b.height + TAIL);
}

static int percent_channel;
static uint64_t output;    // a hash of everything the last run() could have written

// A 16 by 4 image and arguments every function accepts; *wrote tells whether the call changed any output.
static vImage_Error run(int fn, void (*change)(Args *, int), int detail, bool *wrote) {
    Image src = image(fn, 16, 4, 0), dest = image(fn, 16, 4, 0);
    fill(&src, 8300, false);
    set_desired(0, 256, &src, 0, 1);
    memset(counts, SENTINEL, sizeof(counts));
    // copies, which the change may spoil
    vImage_Buffer in = src.b, out = dest.b;
    Args a = arguments(&in, &out);
    percent_channel = CHANNELS(fn) - 1;
    change(&a, detail);
    const vImage_Error rc = call(fn, &a);
    *wrote = false;
    for (size_t i = 0; i < dest.b.rowBytes * 4 + TAIL; i++)
        *wrote |= ((const uint8_t *)dest.b.data)[i] != SENTINEL;
    for (size_t i = 0; i < sizeof(counts); i++)
        *wrote |= ((const uint8_t *)counts)[i] != SENTINEL;
    output = 1469598103934665603ULL;
    for (size_t i = 0; i < dest.b.rowBytes * 4 + TAIL; i++)
        output = (output ^ ((const uint8_t *)dest.b.data)[i]) * 1099511628211ULL;
    for (size_t i = 0; i < sizeof(counts); i++)
        output = (output ^ ((const uint8_t *)counts)[i]) * 1099511628211ULL;
    free(src.b.data);
    free(dest.b.data);
    return rc;
}

static void expect(int fn, const char *what, void (*change)(Args *, int), int detail, vImage_Error error, bool writes) {
    bool wrote;
    const vImage_Error rc = run(fn, change, detail, &wrote);
    CHECK(rc == error && wrote == writes, "%s_%s %s %d: %zd (want %zd), wrote %d", OPS[OP(fn)], TYPES[TYPE(fn)], what,
          detail, rc, error, wrote);
}

static void set_flags(Args *a, int flags) { a->flags = (vImage_Flags)flags; }

// An accepted flag that changes nothing: the output is the one without it.
static void expect_unchanged(int fn, int flags) {
    bool wrote;
    run(fn, set_flags, 0, &wrote);
    const uint64_t without = output;
    expect(fn, "flag", set_flags, flags, kvImageNoError, true);
    CHECK(output == without, "%s_%s flag %d changes the output", OPS[OP(fn)], TYPES[TYPE(fn)], flags);
}
static void null_source(Args *a, int unused) { (void)unused; a->src = NULL; }
static void null_dest(Args *a, int unused) { (void)unused; a->dest = NULL; }
static void null_data(Args *a, int which) { (which ? a->dest : a->src)->data = NULL; }
static void null_counts(Args *a, int c) { a->counts[c] = a->countsArray[c] = NULL; }
static void null_counts_array(Args *a, int unused) { (void)unused; a->countsArray = NULL; }
static void null_desired(Args *a, int c) { a->desired[c] = a->desiredArray[c] = NULL; }
static void null_desired_array(Args *a, int unused) { (void)unused; a->desiredArray = NULL; }
static void null_low(Args *a, int unused) { (void)unused; a->low = NULL; }
static void null_high(Args *a, int unused) { (void)unused; a->high = NULL; }
static void small_source(Args *a, int flags) {
    a->src->width--;
    a->flags |= (vImage_Flags)flags;
}
static void empty(Args *a, int flags) {
    a->dest->width = 0;
    a->flags |= (vImage_Flags)flags;
    a->n = 0;
}
static void no_entries(Args *a, int flags) {
    a->n = 0;
    a->flags |= (vImage_Flags)flags;
}
static void reversed_range(Args *a, int unused) {
    (void)unused;
    a->lo = 1;
    a->hi = 0;
}
static void equal_range(Args *a, int unused) { (void)unused; a->lo = a->hi = 0.5f; }
static void percents(Args *a, int pair) {
    static unsigned low[4], high[4];
    static const unsigned pairs[4][2] = { { 25, 75 }, { 101, 0 }, { 99, 0 }, { 0, 99 } };
    for (int c = 0; c < 4; c++)
        low[c] = high[c] = 0;
    // the last channel only, for the functions that take one pair per channel
    low[percent_channel] = pairs[pair][0];
    high[percent_channel] = pairs[pair][1];
    a->low = low;
    a->high = high;
}

static void check_errors(int fn) {
    const int op = OP(fn), type = TYPE(fn);
    const bool isf = ISF(fn), calc = op == CALC, ends = op == ENDS, spec = op == SPEC;

    expect(fn, "no source", null_source, 0, kvImageNullPointerArgument, false);
    expect(fn, "no source data", null_data, 0, kvImageNullPointerArgument, false);
    if (!calc) {
        expect(fn, "no destination", null_dest, 0, kvImageNullPointerArgument, false);
        expect(fn, "no destination data", null_data, 1, kvImageNullPointerArgument, false);
        expect(fn, "small source", small_source, 0, kvImageRoiLargerThanInputBuffer, false);
        expect(fn, "small source, unknown flag", small_source, 0x40000000, kvImageRoiLargerThanInputBuffer, false);
        // HistogramSpecification_ARGBFFFF looks at its histogram arguments before anything else
        expect(fn, "empty destination", empty, 0, kvImageNoError, false);
        expect(fn, "empty destination, unknown flag", empty, 0x40000000, kvImageNoError, false);
    }
    if (calc) {
        expect(fn, "no histogram", null_counts, 0, kvImageNullPointerArgument, false);
        if (type >= A8) {
            expect(fn, "no third histogram", null_counts, 2, kvImageNullPointerArgument, false);
            expect(fn, "no histogram array", null_counts_array, 0, kvImageNullPointerArgument, false);
        }
    }
    if (spec) {
        expect(fn, "no desired histogram", null_desired, 0, kvImageNullPointerArgument, false);
        if (type >= A8)
            expect(fn, "no desired array", null_desired_array, 0, kvImageNullPointerArgument, false);
    }
    if (ends && type >= A8) {
        expect(fn, "no percent_low", null_low, 0, kvImageNullPointerArgument, false);
        expect(fn, "no percent_high", null_high, 0, kvImageNullPointerArgument, false);
    }
    if (ends) {
        expect(fn, "percentages", percents, 0, kvImageInvalidParameter, false);
        expect(fn, "percentages", percents, 1, kvImageInvalidParameter, false);
        expect(fn, "percentages", percents, 2, kvImageNoError, true);
        expect(fn, "percentages", percents, 3, kvImageNoError, true);
    }
    if (isf) {
        const vImage_Error invalid = fn == 11 ? kvImageNoError : kvImageInvalidParameter;
        expect(fn, "no entries", no_entries, 0, invalid, false);
        expect(fn, "no entries, unknown flag", no_entries, 0x40000000, invalid, false);
        expect(fn, "reversed range", reversed_range, 0, invalid, false);
        expect(fn, "equal range", equal_range, 0, kvImageNoError, true);
    }

    // unknown flags, and kvImageLeaveAlphaUnchanged where there is no alpha channel
    static const int unknown[] = { 2, 4, 8, 32, 64, 256, 512, 1024, 2048, 4096, 0x40000000, 1 };
    for (unsigned i = 0; i < sizeof(unknown) / sizeof(unknown[0]); i++) {
        if (unknown[i] == 1 && type >= A8)
            continue;
        if (calc || isf)
            expect_unchanged(fn, unknown[i]);
        else
            expect(fn, "flag", set_flags, unknown[i], op == EQ ? kvImageNoError : kvImageUnknownFlagsBit, false);
    }
    expect_unchanged(fn, kvImageDoNotTile);
    // ContrastStretch maps this input's alpha channel onto itself, so leaving it alone shows no difference
    if (type >= A8 && op == STRETCH)
        expect_unchanged(fn, kvImageLeaveAlphaUnchanged);

    // kvImageGetTempBufferSize: bytes per bin and channel
    static const int per_bin[] = { 8, 12, 20, 0, 12 };
    const vImage_Error size = isf ? (vImage_Error)per_bin[op] * 256 * CHANNELS(fn) : 0;
    expect(fn, "temp size", set_flags, kvImageGetTempBufferSize, size, false);
    expect(fn, "temp size", set_flags, kvImageGetTempBufferSize | kvImageDoNotTile, size, false);
}

// The caller's temp buffer, aligned or not, and no temp buffer give the same output, and nothing is written past it.
static void check_temp(int fn) {
    static const int per_bin[] = { 0, 12, 20, 0, 12 };
    const size_t size = (size_t)per_bin[OP(fn)] * 256 * CHANNELS(fn);
    Image src = image(fn, 16, 4, 0), own = image(fn, 16, 4, 0);
    fill(&src, 8300, false);
    set_desired(0, 256, &src, 0, 1);
    Args a = arguments(&src.b, &own.b);
    CHECK(call(fn, &a) == kvImageNoError, "%s without temp", OPS[OP(fn)]);
    for (size_t shift = 0; shift < 2; shift++) {
        Image dest = image(fn, 16, 4, 0);
        uint8_t *temp = malloc(shift + size + TAIL);
        if (!temp)
            exit(2);
        memset(temp, SENTINEL, shift + size + TAIL);
        a.dest = &dest.b;
        a.temp = temp + shift;
        CHECK(call(fn, &a) == kvImageNoError, "%s with temp", OPS[OP(fn)]);
        CHECK(same_bytes(&own, &dest), "%s_%s: temp changes the output", OPS[OP(fn)], TYPES[TYPE(fn)]);
        for (size_t i = 0; i < TAIL; i++)
            CHECK(temp[shift + size + i] == SENTINEL, "%s: temp overrun at %zu", OPS[OP(fn)], i);
        free(temp);
        free(dest.b.data);
    }
    free(src.b.data);
    free(own.b.data);
}

// In place (odd width, so row tails too) gives what out of place gives; with kvImageLeaveAlphaUnchanged the alpha
// channel is the source's and the others are unchanged by the flag.
static void check_in_place(int fn) {
    Image src = image(fn, 67, 33, 0), out = image(fn, 67, 33, 0), both = image(fn, 67, 33, 0);
    fill(&src, 77, false);
    fill(&both, 77, false);
    set_desired(4, 256, &src, 0, 1);
    Args a = arguments(&src.b, &out.b);
    CHECK(call(fn, &a) == kvImageNoError, "%s out of place", OPS[OP(fn)]);
    a.src = a.dest = &both.b;
    CHECK(call(fn, &a) == kvImageNoError, "%s in place", OPS[OP(fn)]);
    CHECK(same_bytes(&out, &both), "%s_%s: in place differs", OPS[OP(fn)], TYPES[TYPE(fn)]);
    if (CHANNELS(fn) == 4) {
        Image kept = image(fn, 67, 33, 0);
        a.src = &src.b;
        a.dest = &kept.b;
        a.flags = kvImageLeaveAlphaUnchanged;
        CHECK(call(fn, &a) == kvImageNoError, "%s leaving alpha", OPS[OP(fn)]);
        if (fn == 15) {
            // ContrastStretch_ARGBFFFF ignores the flag
            CHECK(same_bytes(&kept, &out), "%s_%s: leaving alpha changes the output", OPS[OP(fn)], TYPES[TYPE(fn)]);
        } else {
            CHECK(values_hash(&kept, true) == values_hash(&src, true), "%s_%s: alpha changed", OPS[OP(fn)],
                  TYPES[TYPE(fn)]);
            CHECK(values_hash(&kept, false) == values_hash(&out, false), "%s_%s: colour changed", OPS[OP(fn)],
                  TYPES[TYPE(fn)]);
        }
        free(kept.b.data);
    }
    free(src.b.data);
    free(out.b.data);
    free(both.b.data);
}

static void check_calculation_alpha(int fn) {
    Image src = image(fn, 16, 4, 0);
    fill(&src, 8300, false);
    memset(counts, SENTINEL, sizeof(counts));
    Args a = arguments(&src.b, NULL);
    a.flags = kvImageLeaveAlphaUnchanged;
    CHECK(call(fn, &a) == kvImageNoError, "calculation leaving alpha");
    CHECK(((const uint8_t *)counts[0])[0] == SENTINEL && counts[1][0] < 100, "alpha histogram written");
    free(src.b.data);
}

// Sevens: one pixel at each of the levels 3, 40, 41, 90, 128, 129 and 254. The 8-bit outputs are Apple's. Apple's float
// ones were probed with range 0 to 1; those expected here for -1 to 3 follow from the output not depending on the
// range.
static void check_ends_in_levels(void) {
    static const uint8_t level[7] = { 3, 40, 41, 90, 128, 129, 254 };
    static const struct {
        unsigned low, high;
        uint8_t want[7];
    } cases[] = { { 0, 0, { 3, 40, 41, 90, 128, 129, 254 } },
                  { 1, 1, { 0, 37, 38, 88, 126, 128, 255 } },
                  { 0, 50, { 8, 113, 116, 255, 255, 255, 255 } },
                  { 50, 0, { 0, 0, 0, 0, 58, 60, 253 } } };
    for (unsigned k = 0; k < sizeof(cases) / sizeof(cases[0]); k++) {
        uint8_t in[7], out[7];
        memcpy(in, level, sizeof(in));
        const vImage_Buffer s = { in, 1, 7, 7 }, d = { out, 1, 7, 7 };
        CHECK(vImageEndsInContrastStretch_Planar8(&s, &d, cases[k].low, cases[k].high, 0) == kvImageNoError, "ends");
        CHECK(!memcmp(out, cases[k].want, 7), "ends %u,%u: %d %d %d %d %d %d %d", cases[k].low, cases[k].high, out[0],
              out[1], out[2], out[3], out[4], out[5], out[6]);
    }
    float in[7], out[7];
    for (int i = 0; i < 7; i++)
        in[i] = -1.0f + (float)level[i] / 255.0f * 4.0f;
    const vImage_Buffer s = { in, 1, 7, sizeof(in) }, d = { out, 1, 7, sizeof(out) };
    CHECK(vImageEndsInContrastStretch_PlanarF(&s, &d, NULL, 50, 0, 256, -1, 3, 0) == kvImageNoError, "float ends");
    static const uint32_t want[7] = { 0, 0, 0, 0, 0x3e6bd48f, 0x3e72094f, 0x3f7e72c9 };
    for (int i = 0; i < 7; i++)
        CHECK(bits_of(out[i]) == want[i], "float ends %d: %08x", i, bits_of(out[i]));
}

int main(void) {
    for (unsigned i = 0; i < sizeof(pins) / sizeof(pins[0]); i++)
        check_pin(&pins[i]);
    for (int fn = 0; fn < NFN; fn++) {
        check_errors(fn);
        if (OP(fn) == CALC) {
            if (CHANNELS(fn) == 4)
                check_calculation_alpha(fn);
        } else {
            if (ISF(fn) && OP(fn) != STRETCH)
                check_temp(fn);
            check_in_place(fn);
        }
    }
    check_ends_in_levels();
    if (failures)
        printf("%d checks failed\n", failures);
    else
        printf("vImage histograms: passed\n");
    return failures != 0;
}
