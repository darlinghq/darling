// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// The multidimensional lookup tables of vImage. The pinned hashes are those of guest probe G-XM69: what Apple's library
// (arm64) gives for the inputs this file rebuilds, with methods 0 to 2 and the matching usage hint. Expecting the same
// hashes for method 3 and for the other hint is our choice: there the probe shows only rc and that something was written.
// Marker: vimage_multidim_tables_b41d.
#include <Accelerate/Accelerate.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

typedef struct {
    uint32_t sources, destinations;
    uint8_t entries[4];
    bool zeroOne;                        // a table of 0 and 65535 only
    uint64_t floatPin, fixedPin;
} Case;

static const Case CASES[] = {
    { 1, 1, { 2 }, false, 0xe6886527c1b4a44b, 0xb81a4ac3bfca21d2 },
    { 1, 3, { 17 }, false, 0xdeedeaf4575e20e8, 0x68cd194b7b3b0939 },
    { 2, 2, { 3, 5 }, false, 0x38037a8f1e589579, 0xbf912923a6991d48 },
    { 3, 3, { 9, 9, 9 }, false, 0xb3eae035e5599257, 0xde6beca309b254b5 },
    { 3, 4, { 5, 3, 2 }, false, 0x1a743bcb479d3fb6, 0x3f8893212efc736a },
    { 4, 3, { 3, 3, 3, 3 }, false, 0xa0f800fea93c4dad, 0x5b598e097287343c },
    { 1, 1, { 4 }, false, 0xa2c1a678706bcca6, 0x8ba55f1ddce74f8f },
    { 3, 1, { 4, 6, 7 }, false, 0xb026614f6042afa2, 0x74288b79be1a308a },
    { 3, 3, { 2, 2, 2 }, false, 0xeb1219ccfa80e209, 0x1e1bd4d59b598768 },
    { 1, 1, { 2 }, true, 0x310b4a5a713f8cba, 0x918a47e5caafcba1 },
    { 3, 3, { 9, 9, 9 }, true, 0x5686f3b311fbde6d, 0x448c67192a0a3488 },
};
#define NCASES ((int)(sizeof(CASES) / sizeof(CASES[0])))

// the probe's generator
static uint64_t state;
static void seed(uint64_t s) { state = 0x9e3779b97f4a7c15ULL ^ (s * 0x2545f4914f6cdd1dULL); }
static uint32_t rnd(void) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return (uint32_t)(state >> 16);
}

#define N 256
#define PAD 8
static uint16_t data[1 << 13];
static float floatIn[4][N], floatOut[4][N + PAD];
static int16_t fixedIn[4][N], fixedOut[4][N + PAD];

static void fillInputs(void) {
    static const float S[] = { 0, 1, 0.5f, 0.25f, 0.75f, -0.5f, 1.5f, __builtin_nanf(""), __builtin_inff(), -__builtin_inff(),
                               0.125f, 0.999f, 1.0f / 3, 0.1f, 0.9f, -0.0f };
    static const int16_t Q[] = { 0, 4096, 2048, 1024, 3072, -2048, 6144, 32767, -32768, 1, 512, 4095, 1365, 410, 3686, -1 };
    seed(1100);
    for (int c = 0; c < 4; c++)
        for (int x = 0; x < N; x++) {
            if (x < 16) {
                const int k = (x + c * (x > 4 ? 3 : 0)) % 16;
                floatIn[c][x] = S[k];
                fixedIn[c][x] = Q[k];
            } else {
                floatIn[c][x] = (float)(rnd() % 1000001) / 1000000.0f;
                fixedIn[c][x] = (int16_t)(rnd() % 4097);
            }
        }
}

static vImage_MultidimensionalTable makeTable(const Case *k, vImageMDTableUsageHint hint) {
    size_t words = k->destinations;
    for (uint32_t i = 0; i < k->sources; i++)
        words *= k->entries[i];
    seed(1000 + words);
    for (size_t i = 0; i < words; i++) {
        data[i] = (uint16_t)rnd();
        if (k->zeroOne)
            data[i] = (i < 2 ? i : data[i] & 1) ? 65535 : 0;
    }
    vImage_Error err = 12345;
    vImage_MultidimensionalTable t = vImageMultidimensionalTable_Create(data, k->sources, k->destinations, k->entries, hint,
                                                                        kvImageNoFlags, &err);
    CHECK(t && err == kvImageNoError, "create: %zd", err);
    if (!t)
        exit(1);
    memset(data, 0, sizeof(data));        // the table holds its own copy
    return t;
}

static vImage_Error lookup(bool fixed, const vImage_Buffer *in, const vImage_Buffer *out, vImage_MultidimensionalTable t,
                           int method, vImage_Flags flags) {
    const vImage_InterpolationMethod m = (vImage_InterpolationMethod)method;
    return fixed ? vImageMultiDimensionalInterpolatedLookupTable_Planar16Q12(in, out, NULL, t, m, flags)
                 : vImageMultiDimensionalInterpolatedLookupTable_PlanarF(in, out, NULL, t, m, flags);
}

static void rows(bool fixed, vImage_Buffer *in, vImage_Buffer *out, size_t width) {
    const size_t size = fixed ? 2 : 4;
    for (int c = 0; c < 4; c++) {
        in[c] = (vImage_Buffer){ fixed ? (void *)fixedIn[c] : (void *)floatIn[c], 1, width, N * size };
        out[c] = (vImage_Buffer){ fixed ? (void *)fixedOut[c] : (void *)floatOut[c], 1, width, N * size };
    }
    memset(floatOut, 0xaa, sizeof(floatOut));
    memset(fixedOut, 0xaa, sizeof(fixedOut));
}

static uint32_t element(const void *p, size_t i, bool fixed) {
    if (fixed)
        return ((const uint16_t *)p)[i];
    uint32_t u = ((const uint32_t *)p)[i];
    return (u & 0x7fffffff) > 0x7f800000 ? 0x7fc00000 : u;
}

// FNV-1a over the two halves of every output element, NaN canonicalised
static uint64_t hashOutput(bool fixed, uint32_t channels) {
    uint64_t h = 1469598103934665603ULL;
    for (uint32_t c = 0; c < channels; c++)
        for (int x = 0; x < N; x++) {
            const uint32_t v = element(fixed ? (void *)fixedOut[c] : (void *)floatOut[c], x, fixed);
            for (int b = 0; b < 4; b++)
                h = (h ^ (v >> (8 * b) & 255)) * 1099511628211ULL;
        }
    return h;
}

static void pins(void) {
    for (int i = 0; i < NCASES; i++)
        for (int fixed = 0; fixed < 2; fixed++) {
            const Case *k = &CASES[i];
            vImage_MultidimensionalTable t = makeTable(k, fixed ? kvImageMDTableHint_16Q12 : kvImageMDTableHint_Float);
            // method 3: our choice, not observed values
            for (int method = 0; method <= 3; method++) {
                vImage_Buffer in[4], out[4];
                rows(fixed, in, out, N);
                const vImage_Error rc = lookup(fixed, in, out, t, method, kvImageDoNotTile);
                const uint64_t h = hashOutput(fixed, k->destinations);
                CHECK(rc == 0 && h == (fixed ? k->fixedPin : k->floatPin), "case %d fixed %d method %d: rc %zd hash %016llx",
                      i, fixed, method, rc, (unsigned long long)h);
                for (int c = 0; c < 4; c++)
                    for (int x = N; x < N + PAD; x++)
                        CHECK(element(fixed ? (void *)fixedOut[c] : (void *)floatOut[c], x, fixed)
                                  == (fixed ? 0xaaaau : 0xaaaaaaaau), "case %d: wrote past the row", i);
            }
            vImageMultidimensionalTable_Release(t);
        }
}

// widths 1..33 in three padded rows: each element as in the one-row call, the padding untouched
static void tails(void) {
    static uint8_t src[4][3 * 37 * 4], dst[4][3 * 37 * 4];
    for (int i = 1; i <= 3; i += 2)
        for (int fixed = 0; fixed < 2; fixed++) {
            const Case *k = &CASES[i];
            const size_t size = fixed ? 2 : 4;
            vImage_MultidimensionalTable t = makeTable(k, fixed ? kvImageMDTableHint_16Q12 : kvImageMDTableHint_Float);
            vImage_Buffer in[4], out[4];
            rows(fixed, in, out, N);
            CHECK(lookup(fixed, in, out, t, 1, kvImageNoFlags) == 0, "reference");
            for (size_t w = 1; w <= 33; w++) {
                const size_t rowBytes = (w + 4) * size;
                memset(dst, 0xaa, sizeof(dst));
                for (int c = 0; c < 4; c++) {
                    for (size_t y = 0; y < 3; y++)
                        memcpy(src[c] + y * rowBytes, (const uint8_t *)(fixed ? (void *)fixedIn[c] : (void *)floatIn[c])
                                                          + y * 33 * size, w * size);
                    in[c] = (vImage_Buffer){ src[c], 3, w, rowBytes };
                    out[c] = (vImage_Buffer){ dst[c], 3, w, rowBytes };
                }
                CHECK(lookup(fixed, in, out, t, 1, kvImageDoNotTile) == 0, "width %zu", w);
                size_t wrong = 0;
                for (uint32_t c = 0; c < k->destinations; c++) {
                    for (size_t o = 0; o < sizeof(dst[c]); o++)
                        if (!(o < 3 * rowBytes && o % rowBytes < w * size))
                            wrong += dst[c][o] != 0xaa;
                    for (size_t y = 0; y < 3; y++)
                        for (size_t x = 0; x < w; x++)
                            wrong += element(dst[c] + y * rowBytes, x, fixed)
                                     != element(fixed ? (void *)fixedOut[c] : (void *)floatOut[c], y * 33 + x, fixed);
                }
                CHECK(wrong == 0, "case %d fixed %d width %zu: %zu wrong", i, fixed, w, wrong);
            }
            vImageMultidimensionalTable_Release(t);
        }
}

// the other hint than the call's, and in place use
static void hintAndInPlace(void) {
    const Case *k = &CASES[3];
    for (int fixed = 0; fixed < 2; fixed++) {
        vImage_MultidimensionalTable t = makeTable(k, fixed ? kvImageMDTableHint_Float : kvImageMDTableHint_16Q12);
        vImage_Buffer in[4], out[4];
        rows(fixed, in, out, N);
        CHECK(lookup(fixed, in, out, t, 1, kvImageNoFlags) == 0, "wrong hint");
        // our choice, not observed values
        CHECK(hashOutput(fixed, 3) == (fixed ? k->fixedPin : k->floatPin), "wrong hint result");
        CHECK(lookup(fixed, in, in, t, 1, kvImageNoFlags) == 0, "in place");
        for (int c = 0; c < 3; c++)
            for (int x = 0; x < N; x++)
                CHECK(element(in[c].data, x, fixed) == element(out[c].data, x, fixed), "in place %d,%d", c, x);
        vImageMultidimensionalTable_Release(t);
        fillInputs();
    }
}

static void creation(void) {
    static const struct {
        uint32_t sources, destinations;
        uint8_t entry;
        int hint;
        vImage_Flags flags;
        vImage_Error want;
    } C[] = {
        { 3, 3, 3, 3, 0, kvImageNoError },
        { 3, 3, 3, 3, kvImageDoNotTile, kvImageNoError },
        { 5, 3, 3, 3, 0, kvImageNoError },
        { 3, 9, 3, 3, 0, kvImageNoError },
        { 3, 3, 3, 0, 0, kvImageInvalidParameter },
        { 3, 3, 3, 4, 0, kvImageInvalidParameter },
        { 3, 3, 3, 7, 0, kvImageInvalidParameter },
        { 0, 3, 3, 3, 0, kvImageInvalidParameter },
        { 3, 0, 3, 3, 0, kvImageInvalidParameter },
        { 3, 3, 0, 3, 0, kvImageInvalidParameter },
        { 3, 3, 1, 3, 0, kvImageInvalidParameter },
        { 3, 3, 3, 3, 0x40000000, kvImageUnknownFlagsBit },
        { 3, 3, 3, 3, kvImageGetTempBufferSize, kvImageUnknownFlagsBit },
        // more table than any address space holds
        { 80, 3, 255, 3, 0, kvImageMemoryAllocationError },
    };
    static uint8_t entries[80];
    for (size_t i = 0; i < sizeof(C) / sizeof(C[0]); i++) {
        memset(entries, 3, sizeof(entries));
        for (uint32_t d = 0; d < C[i].sources; d++)
            if (d == 1 || C[i].entry == 255)
                entries[d] = C[i].entry;
        vImage_Error err = 12345;
        vImage_MultidimensionalTable t = vImageMultidimensionalTable_Create(data, C[i].sources, C[i].destinations, entries,
            (vImageMDTableUsageHint)C[i].hint, C[i].flags, &err);
        CHECK(err == C[i].want && !t == (C[i].want != kvImageNoError), "create %zu: %zd", i, err);
        if (t) {
            CHECK(vImageMultidimensionalTable_Retain(t) == 0, "retain");
            CHECK(vImageMultidimensionalTable_Release(t) == 0, "release");
            CHECK(vImageMultidimensionalTable_Release(t) == 0, "last release");
        }
    }
    vImage_Error err = 0;
    CHECK(!vImageMultidimensionalTable_Create(NULL, 3, 3, entries, kvImageMDTableHint_Float, 0, &err)
              && err == kvImageNullPointerArgument, "null data: %zd", err);
    CHECK(!vImageMultidimensionalTable_Create(data, 3, 3, NULL, kvImageMDTableHint_Float, 0, &err)
              && err == kvImageNullPointerArgument, "null entries: %zd", err);
    CHECK(!vImageMultidimensionalTable_Create(data, 3, 3, entries, (vImageMDTableUsageHint)0, 0, NULL), "bad, no err");
    vImage_MultidimensionalTable t = vImageMultidimensionalTable_Create(data, 1, 1, entries, kvImageMDTableHint_Float, 0, NULL);
    CHECK(t, "no err pointer");
    vImageMultidimensionalTable_Release(t);
    CHECK(vImageMultidimensionalTable_Retain(NULL) == 0 && vImageMultidimensionalTable_Release(NULL) == 0, "null table");
}

static void callErrors(void) {
    vImage_MultidimensionalTable t = makeTable(&CASES[3], kvImageMDTableHint_Float);
    vImage_Buffer in[4], out[4];
    rows(false, in, out, 64);
    const vImage_Flags bad = 0x40000000;
#define EXPECT(want, ...)                                               \
    do {                                                                \
        const vImage_Error rc = lookup(false, __VA_ARGS__);             \
        CHECK(rc == (want), "got %zd, wanted %zd", rc, (vImage_Error)(want)); \
    } while (0)
    EXPECT(kvImageInvalidParameter, in, out, t, -1, 0);
    EXPECT(kvImageInvalidParameter, in, out, t, 4, 0);        // our choice, not observed
    EXPECT(kvImageUnknownFlagsBit, in, out, t, 1, bad);
    EXPECT(kvImageNullPointerArgument, in, out, NULL, 1, bad);
    EXPECT(kvImageNullPointerArgument, NULL, out, t, 1, 0);
    EXPECT(kvImageNullPointerArgument, in, NULL, t, 1, 0);
    EXPECT(0, in, out, t, 1, kvImageGetTempBufferSize);
    for (int c = 0; c < 3; c++)
        in[c].width = 63;
    EXPECT(kvImageRoiLargerThanInputBuffer, in, out, t, 3, 0);
    in[0].width = in[1].width = in[2].width = 64;
    in[1].height = 0;
    EXPECT(kvImageRoiLargerThanInputBuffer, in, out, t, 1, 0);
    in[1].height = 1;
    CHECK(element(floatOut[0], 0, false) == 0xaaaaaaaau, "a refused call wrote");
    out[1].width = 63;
    EXPECT(0, in, out, t, 1, 0);
    // What is written here is our choice, not observed.
    CHECK(element(floatOut[0], 63, false) != 0xaaaaaaaau && element(floatOut[1], 63, false) == 0xaaaaaaaau,
          "narrower destination");
    rows(false, in, out, 0);
    EXPECT(0, in, out, t, 1, 0);
    CHECK(element(floatOut[0], 0, false) == 0xaaaaaaaau, "empty region");
    vImageMultidimensionalTable_Release(t);
}

int main(void) {
    fillInputs();
    pins();
    tails();
    hintAndInPlace();
    creation();
    callErrors();
    printf("%s vimage_multidim_tables_b41d (%d failures)\n", failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
