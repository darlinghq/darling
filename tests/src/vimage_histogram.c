// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// The histogram functions of vImage. Flags, errors and the order of the checks are those guest
// probe G-XM65 saw in Apple's library (arm64).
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

int main(void) {
    for (int fn = 0; fn < NFN; fn++) {
        check_errors(fn);
    }
    if (failures)
        printf("%d checks failed\n", failures);
    else
        printf("vImage histograms: passed\n");
    return failures != 0;
}
