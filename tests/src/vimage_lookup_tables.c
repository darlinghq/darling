// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// vImage's lookup tables, flood fills and 1, 2 and 4 bit planar conversions. The QUIRK comments in the sources say
// which case pins what. The pinned hashes are those of Apple's
// library for the inputs this file rebuilds: guest probe G-XM69 (arm64), and macOS 26.7.3 x86_64 where the two differ.
// Marker: vimage_lookup_tables_5b1d.
#include <Accelerate/Accelerate.h>
#include <math.h>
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

// ---- the probe's generator, tables and hash
static uint64_t state;
static uint32_t rng(void) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state >> 16;
}
static uint8_t tmem[65536 * 8];
static float ftm[1 << 16];
static void tables(void) {
    state = 0x9e3779b97f4a7c15ULL ^ 4242 * 0x2545f4914f6cdd1dULL;
    for (size_t i = 0; i < sizeof(tmem); i++)
        tmem[i] = rng();
    for (size_t i = 0; i < 1 << 16; i++)
        ftm[i] = (float)(rng() % 30001) / 10000.0f - 1.0f;
}

static uint64_t fnv(uint64_t h, unsigned v) {
    h = (h ^ (v & 255)) * 1099511628211ULL;
    return (h ^ (v >> 8)) * 1099511628211ULL;
}
#define H0 1469598103934665603ULL

static const uint32_t specials[] = {
    0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0xbf000000, 0x7f800000, 0xff800000, 0x7fc00001, 0x7fa00002,
    0xffc00003, 0x00000001, 0x80000001, 0x007fffff, 0x00800000, 0x7f7fffff, 0xff7fffff, 0x3f7fffff, 0x3f800001, 0x40000000,
    0x437f0000, 0x43800000, 0x3e800000, 0x3e7fffff, 0x3e800001, 0x39800000, 0x397fffff, 0x3f7ff000, 0x40ffffff, 0xc1000000,
};

// ---- the probe's "data #0" case: every value of the source type, no row padding
// RAMP: Planar8, each row from 0 to 255. RANDOM: Planar8, the probe's random image.
enum { P1, P2, P8, P16, PF, RAMP, RANDOM };
typedef vImage_Error (*Fn)(const vImage_Buffer *, const vImage_Buffer *);
#define LUT(wrapper, name, type) \
    static vImage_Error wrapper(const vImage_Buffer *s, const vImage_Buffer *d) { \
        return vImageLookupTable_##name(s, d, (const type *)tmem, kvImageDoNotTile); \
    }
LUT(lut16, Planar8toPlanar16, Pixel_16U)
LUT(lut24, Planar8toPlanar24, uint32_t)
LUT(lut48, Planar8toPlanar48, uint64_t)
LUT(lutF, Planar8toPlanarF, Pixel_F)
LUT(lut64, 8to64U, uint64_t)
static vImage_Error Planar8toPlanar96(const vImage_Buffer *s, const vImage_Buffer *d) {
    return vImageLookupTable_Planar8toPlanar96(s, d, (const void *)tmem, kvImageDoNotTile);
}
static vImage_Error Planar8toPlanar128(const vImage_Buffer *s, const vImage_Buffer *d) {
    return vImageLookupTable_Planar8toPlanar128(s, d, (const void *)tmem, kvImageDoNotTile);
}
static vImage_Error PlanarFtoPlanar8(const vImage_Buffer *s, const vImage_Buffer *d) {
    return vImageLookupTable_PlanarFtoPlanar8(s, d, tmem, kvImageDoNotTile);
}
static vImage_Error Planar16(const vImage_Buffer *s, const vImage_Buffer *d) {
    return vImageLookupTable_Planar16(s, d, (const Pixel_16U *)tmem, kvImageDoNotTile);
}
static vImage_Error InterpolatedF(const vImage_Buffer *s, const vImage_Buffer *d) {
    return vImageInterpolatedLookupTable_PlanarF(s, d, ftm + 4096, 256, 1.0f, 0.0f, kvImageDoNotTile);
}
static vImage_Error unpack1(const vImage_Buffer *s, const vImage_Buffer *d) {
    return vImageConvert_Planar1toPlanar8(s, d, kvImageDoNotTile);
}
static vImage_Error unpack2(const vImage_Buffer *s, const vImage_Buffer *d) {
    return vImageConvert_Planar2toPlanar8(s, d, kvImageDoNotTile);
}
static vImage_Error pack1(const vImage_Buffer *s, const vImage_Buffer *d) {
    return vImageConvert_Planar8toPlanar1(s, d, NULL, kvImageConvert_DitherNone, kvImageDoNotTile);
}

#define DITHERED(name, bits, dither) \
    static vImage_Error name(const vImage_Buffer *s, const vImage_Buffer *d) { \
        return vImageConvert_Planar8toPlanar##bits(s, d, NULL, dither, kvImageDoNotTile); \
    }
DITHERED(diffused1, 1, kvImageConvert_DitherFloydSteinberg)
DITHERED(diffused2, 2, kvImageConvert_DitherFloydSteinberg)
DITHERED(diffused4, 4, kvImageConvert_DitherFloydSteinberg)
DITHERED(atkinson1, 1, kvImageConvert_DitherAtkinson)
DITHERED(atkinson2, 2, kvImageConvert_DitherAtkinson)

static const struct {
    const char *name;
    Fn fn;
    int type;
    vImagePixelCount w, h;
    size_t rowBytes;  // of the destination
    bool nanHash;     // hash with NaNs made equal
    uint64_t hash;
} DATA[] = {
    { "Planar8toPlanar16", lut16, P8, 64, 16, 128, false, 0x4d979c6e3047e863 },
    { "Planar8toPlanar24", lut24, P8, 64, 16, 192, false, 0xf1576379fdb5ce83 },
    { "Planar8toPlanar48", lut48, P8, 64, 16, 384, false, 0x0fe5bb8058d95403 },
    { "Planar8toPlanar96", Planar8toPlanar96, P8, 64, 16, 768, false, 0x42abb7760e1df503 },
    { "Planar8toPlanar128", Planar8toPlanar128, P8, 64, 16, 1024, false, 0x3d04d30aae4f5883 },
    { "Planar8toPlanarF", lutF, P8, 64, 16, 256, false, 0xbb26677adb160b03 },
    { "PlanarFtoPlanar8", PlanarFtoPlanar8, PF, 128, 16, 128, false, 0x14339392b5d70b5c },
    { "8to64U", lut64, P8, 64, 16, 512, false, 0x0932c335c21d2b43 },
    { "Planar16", Planar16, P16, 512, 128, 1024, false, 0xf6f56ab15aef553a },
    // NaN pixels read differently on the two architectures
#ifdef __aarch64__
    { "InterpolatedF", InterpolatedF, PF, 128, 16, 512, true, 0xf5b29329a1fddea8 },
#else
    { "InterpolatedF", InterpolatedF, PF, 128, 16, 512, true, 0x04efd684f80eded1 },
#endif
    { "Planar1toPlanar8", unpack1, P1, 512, 4, 512, false, 0xf36a398b6d2e0283 },
    { "Planar2toPlanar8", unpack2, P2, 256, 4, 256, false, 0x2015ce6f3de7e683 },
    { "Planar8toPlanar1", pack1, P8, 64, 16, 8, false, 0x65dff878493db383 },
    { "Floyd-Steinberg 1", diffused1, RAMP, 33, 8, 6, false, 0x5ffca15f6c533a75 },
    { "Floyd-Steinberg 2", diffused2, RAMP, 33, 8, 10, false, 0x9ab12fb644a44a3d },
    { "Floyd-Steinberg 4", diffused4, RAMP, 33, 8, 18, false, 0xbc2e8ab3a81e9f0e },
    { "Floyd-Steinberg 2, random", diffused2, RANDOM, 67, 40, 18, false, 0x1e5b28933e5cd4ed },
    { "Floyd-Steinberg 4, random", diffused4, RANDOM, 67, 40, 35, false, 0xa4749a0717c6ed9c },
    { "Atkinson 1", atkinson1, RAMP, 33, 8, 6, false, 0x206986e82741eff7 },
    { "Atkinson 2", atkinson2, RAMP, 33, 8, 10, false, 0x8f9738641059f9df },
};

static void testData(void) {
    for (size_t t = 0; t < sizeof(DATA) / sizeof(DATA[0]); t++) {
        const int type = DATA[t].type;
        const vImagePixelCount w = DATA[t].w, h = DATA[t].h;
        const size_t srcRow = type == P1 ? w / 8 : type == P2 ? w / 4 : type == P8 || type >= RAMP ? w : type == P16 ? 2 * w : 4 * w;
        const size_t size = DATA[t].rowBytes * h + 64;
        uint8_t *in = calloc(srcRow, h), *out[2] = { malloc(size), malloc(size) };
        state = 0x9e3779b97f4a7c15ULL ^ 950 * 0x2545f4914f6cdd1dULL;
        for (size_t i = 0; i < srcRow * h / (type == PF ? 4 : type == P16 ? 2 : 1); i++) {
            if (type == PF) {
                uint32_t bits;
                const float value = ((int)((i - 30) % 1536) - 256) / 1024.0f;
                memcpy(&bits, &value, 4);
                ((uint32_t *)in)[i] = i < 30 ? specials[i] : bits;
            } else if (type == P16) {
                ((uint16_t *)in)[i] = i;
            } else {
                in[i] = type == RAMP ? i % w * 255 / (w - 1) : type == RANDOM ? rng() : i;
            }
        }
        const vImage_Buffer src = { in, h, w, srcRow };
        for (int pass = 0; pass < 2; pass++) {
            memset(out[pass], pass ? 0x55 : 0xaa, size);
            const vImage_Buffer dest = { out[pass], h, w, DATA[t].rowBytes };
            const vImage_Error err = DATA[t].fn(&src, &dest);
            CHECK(err == kvImageNoError, "%s: %ld", DATA[t].name, (long)err);
        }
        uint64_t hash = H0;
        for (size_t i = 0; i < size; i++) {
            const bool written = !(out[0][i] == 0xaa && out[1][i] == 0x55);
            unsigned value = written ? out[0][i] : 256;
            if (DATA[t].nanHash && written) {
                uint32_t word;
                memcpy(&word, out[0] + i / 4 * 4, 4);
                if ((word & 0x7fffffff) > 0x7f800000)
                    value = (0x7fc00000u >> 8 * (i % 4)) & 255;
            }
            hash = fnv(hash, value);
        }
        CHECK(hash == DATA[t].hash, "%s: hash %016llx", DATA[t].name, (unsigned long long)hash);
        free(in);
        free(out[0]);
        free(out[1]);
    }
}

// ---- flood fill: the probe's checkerboard and spiral, 67 x 45
static vImage_Error flood(int kind, const vImage_Buffer *b, vImagePixelCount x, vImagePixelCount y, int conn, vImage_Flags f) {
    static Pixel_8888 argb = { 9, 8, 7, 6 };
    static Pixel_ARGB_16U argb16 = { 9, 8, 7, 6 };
    switch (kind) {
    case 0: return vImageFloodFill_Planar8(b, NULL, x, y, 200, conn, f);
    case 1: return vImageFloodFill_Planar16U(b, NULL, x, y, 200, conn, f);
    case 2: return vImageFloodFill_ARGB8888(b, NULL, x, y, argb, conn, f);
    default: return vImageFloodFill_ARGB16U(b, NULL, x, y, argb16, conn, f);
    }
}

static void testFlood(void) {
    static const uint64_t HASH[4][3] = {  // checker conn 4, checker conn 8, spiral conn 4 and 8
        { 0x3f48252c5c01f99f, 0x77e5daab62a93d9d, 0x9dbdabc4c508031d },
        { 0x1c0710d7d5028302, 0x019b5d3871414d40, 0x82a7cd2c4e474ce0 },
        { 0x07faffcd6431ea6a, 0x4cab12faa34d768e, 0x9221d2c7f4a57f5e },
        { 0x67ffa50932d51592, 0x0c4800718ccfbe16, 0xb1db851f41b41316 },
    };
    static const uint16_t COLOUR[4][2][4] = {
        { { 10 }, { 11 } }, { { 10 }, { 11 } }, { { 1, 2, 3, 4 }, { 1, 2, 3, 5 } }, { { 1, 2, 3, 4 }, { 1, 2, 3, 5 } },
    };
    static const size_t SIZE[4] = { 1, 2, 4, 8 };
    enum { W = 67, H = 45 };
    static uint8_t image[11 * 8 * W * H];
    for (int kind = 0; kind < 4; kind++) {
        const size_t size = SIZE[kind], rowBytes = (W + 3) * size;
        for (int c = 0; c < 4; c++) {
            const int spiral = c / 2, conn = c & 1 ? 8 : 4;
            memset(image, 0xcd, rowBytes * H + 64);
            for (int y = 0; y < H; y++) {
                for (int x = 0; x < W; x++) {
                    int ring = x < y ? x : y;
                    ring = W - 1 - x < ring ? W - 1 - x : ring;
                    ring = H - 1 - y < ring ? H - 1 - y : ring;
                    const int k = spiral ? (ring & 1) && !(x == ring && y == ring + 1) : (x + y) & 1;
                    for (size_t i = 0; i < size; i++)
                        image[y * rowBytes + x * size + i] =
                            kind == 0 || kind == 2 ? COLOUR[kind][k][i] : ((const uint8_t *)COLOUR[kind][k])[i];
                }
            }
            const vImage_Buffer b = { image, H, W, rowBytes };
            const vImage_Error err = flood(kind, &b, 0, 0, conn, kvImageNoFlags);
            uint64_t hash = H0;
            for (size_t i = 0; i < rowBytes * H + 64; i++)
                hash = fnv(hash, image[i]);
            CHECK(err == kvImageNoError && hash == HASH[kind][spiral ? 2 : c], "fill %d case %d: %ld %016llx", kind, c,
                  (long)err, (unsigned long long)hash);
        }
        const vImage_Buffer b = { image, H, W, rowBytes }, null = { NULL, H, W, rowBytes };
        CHECK(flood(kind, NULL, 0, 0, 4, 0) == kvImageNullPointerArgument, "fill %d NULL", kind);
        CHECK(flood(kind, &null, W, 0, 0, 0) == kvImageNullPointerArgument, "fill %d NULL data", kind);
        CHECK(flood(kind, &b, W, 0, 5, 0x40000000) == kvImageInvalidParameter, "fill %d connectivity", kind);
        CHECK(flood(kind, &b, W, 0, 4, 0x40000000) == kvImageUnknownFlagsBit, "fill %d flags", kind);
        CHECK(flood(kind, &b, W, 0, 4, 0) == kvImageNoError, "fill %d seed outside", kind);
    }
}

// ---- argument errors, row padding and in place use
static void testArguments(void) {
    uint8_t in[48], out[48];
    for (int i = 0; i < 48; i++)
        in[i] = 5 * i;
    const vImage_Buffer src = { in, 2, 9, 16 }, dest = { out, 2, 9, 16 }, big = { out, 2, 10, 16 }, null = { NULL, 2, 9, 16 };
    Pixel_16U table[256];
    for (int i = 0; i < 256; i++)
        table[i] = i;
    CHECK(vImageLookupTable_Planar8toPlanar16(NULL, &dest, table, 0) == kvImageNullPointerArgument, "NULL source");
    CHECK(vImageLookupTable_Planar8toPlanar16(&src, &big, table, 0) == kvImageRoiLargerThanInputBuffer, "ROI");
    CHECK(vImageLookupTable_Planar8toPlanar16(&src, &dest, table, 0x40000000) == kvImageUnknownFlagsBit, "flags");
    CHECK(vImageLookupTable_Planar8toPlanar16(&src, &dest, table, kvImageGetTempBufferSize) == 0, "temp size");
    CHECK(vImageLookupTable_Planar8toPlanar16(&null, &dest, table, 0) == kvImageNullPointerArgument, "NULL data");
    CHECK(vImageInterpolatedLookupTable_PlanarF(&src, &dest, ftm, 0, 1, 0, 0) == kvImageInvalidParameter, "no entries");
    CHECK(vImageConvert_Planar8toPlanar1(&src, &dest, NULL, 5, 0) == kvImageInvalidParameter, "dither");
    CHECK(vImageConvert_Planar1toPlanar8(&null, &dest, 0) == kvImageNullPointerArgument, "unpack NULL data");

    // 9 pixels of 4 bits: the row's tail keeps a zero nibble, the padding stays
    memset(out, 0xee, sizeof(out));
    CHECK(vImageConvert_Planar8toPlanar4(&src, &dest, NULL, kvImageConvert_DitherNone, 0) == 0, "pack 4");
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 9; x++) {
            const int got = out[y * 16 + x / 2] >> (x & 1 ? 0 : 4) & 15;
            CHECK(got == (in[y * 16 + x] * 15 + 127) / 255, "pack 4 at %d,%d: %d", x, y, got);
        }
        CHECK((out[y * 16 + 4] & 15) == 0 && out[y * 16 + 5] == 0xee, "pack 4 row end %d", y);
    }

    // in place, each pixel read before it is overwritten
    uint8_t packed[16] = { 0x1b, 0xe4 };
    const vImage_Buffer two = { packed, 1, 8, 16 };
    CHECK(vImageConvert_Planar2toPlanar8(&two, &two, 0) == 0, "unpack in place");
    static const uint8_t wanted[8] = { 0, 85, 170, 255, 255, 170, 85, 0 };
    CHECK(!memcmp(packed, wanted, 8), "unpack in place result");
}

// Apple's bytes for the probe's one row of 24 values
static void testRawRow(void) {
    static const uint8_t values[24] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x07, 0x0f, 0x10, 0x1f, 0x3f, 0x40, 0x41,
                                        0x55, 0x7f, 0x80, 0x81, 0xaa, 0xbf, 0xc0, 0xfd, 0xfe, 0xff, 0x24, 0xdb };
    static const uint8_t two[6] = { 0x00, 0x00, 0x15, 0x5a, 0xab, 0xf3 };
    static const uint8_t four[12] = { 0x00, 0x00, 0x00, 0x11, 0x24, 0x44, 0x57, 0x88, 0xab, 0xbf, 0xff, 0x2d };
    uint8_t out[12];
    const vImage_Buffer src = { (void *)values, 1, 24, 24 }, dest = { out, 1, 24, 12 };
    CHECK(vImageConvert_Planar8toPlanar2(&src, &dest, NULL, 0, 0) == 0 && !memcmp(out, two, 6), "2 bit row");
    CHECK(vImageConvert_Planar8toPlanar4(&src, &dest, NULL, 0, 0) == 0 && !memcmp(out, four, 12), "4 bit row");
}

// 1 bit Floyd-Steinberg on 13 x 3 constant images
static void testConstants(void) {
    static const uint8_t wanted[2][6] = { { 0x24, 0x48, 0x92, 0x90, 0x48, 0x40 }, { 0xdb, 0x68, 0x6d, 0xb8, 0xb6, 0xd8 } };
    for (int v = 0; v < 2; v++) {
        uint8_t in[39], out[6];
        memset(in, v ? 170 : 85, sizeof(in));
        const vImage_Buffer src = { in, 3, 13, 13 }, dest = { out, 3, 13, 2 };
        const vImage_Error err = vImageConvert_Planar8toPlanar1(&src, &dest, NULL, kvImageConvert_DitherFloydSteinberg, 0);
        CHECK(err == kvImageNoError && !memcmp(out, wanted[v], 6), "Floyd-Steinberg constant %d: %ld", v, (long)err);
    }
}

// 1 bit ordered dithers of a flat 100: a bit is set where the pixel's noise is at least 78 of 128, which by the 8x8
// Bayer matrix is rank 39 up for uniform noise and rank 51 up for Gaussian noise (our pattern, not Apple's).
static void testOrdered(void) {
    static const uint8_t wanted[2][8] = { { 0x00, 0x22, 0x00, 0xaa, 0x00, 0xa2, 0x00, 0xaa },
                                          { 0x11, 0xaa, 0x44, 0xaa, 0x11, 0xaa, 0x54, 0xaa } };
    for (int shape = 0; shape < 2; shape++) {
        uint8_t in[64], out[8];
        memset(in, 100, sizeof(in));
        const vImage_Buffer src = { in, 8, 8, 8 }, dest = { out, 8, 8, 1 };
        const int dither = kvImageConvert_DitherOrderedReproducible | (shape ? kvImageConvert_OrderedUniformBlue : 0);
        const vImage_Error err = vImageConvert_Planar8toPlanar1(&src, &dest, NULL, dither, 0);
        CHECK(err == kvImageNoError && !memcmp(out, wanted[shape], 8), "ordered shape %d: %ld", shape, (long)err);
    }
}

// In place, which the headers rule out for these, a row is read in blocks before they are written: of 8, 4 and 1
// pixels by the lookups, of 64 by the 2 bit unpacking. `wanted` does the same on a copy. x86_64 macOS differs for the
// 16 bit lookup, so that case is arm64 only.
static void testInPlace(void) {
    enum { ROW = 640, W = 33, WIDE = 130 };
    static uint8_t got[2 * ROW], wanted[2 * ROW];
    static Pixel_F floats[256];
    static Pixel_16U shorts[256];
    for (int i = 0; i < 256; i++)
        floats[i] = shorts[i] = 257 * i;
    // width 7 has a block of 4, width 33 none
    static const struct { int which; size_t width; } CASES[] = { { 0, W }, { 0, 7 }, { 1, W }, { 1, 7 }, { 2, WIDE } };
    for (size_t c = 0; c < sizeof(CASES) / sizeof(CASES[0]); c++) {
        const int which = CASES[c].which;
#ifndef __aarch64__
        if (which == 0)
            continue;
#endif
        const size_t width = CASES[c].width, size = which == 0 ? 2 : which == 1 ? 4 : 1;
        for (size_t i = 0; i < sizeof(got); i++)
            got[i] = wanted[i] = 7 * i + i / 11;
        for (int y = 0; y < 2; y++) {
            uint8_t *row = wanted + y * ROW, block[16];
            for (size_t x = 0, n; x < width; x += n) {
                n = which == 2 ? 64 : width - x >= 8 ? 8 : width - x >= 4 ? 4 : 1;
                n = n < width - x ? n : width - x;
                memcpy(block, row + (which == 2 ? x / 4 : x), which == 2 ? (n + 3) / 4 : n);
                for (size_t i = 0; i < n; i++) {
                    const uint8_t two = (block[i / 4 % 16] >> (6 - 2 * (i % 4)) & 3) * 85;
                    const void *value = which == 0 ? (const void *)&shorts[block[i % 16]]
                        : which == 1 ? (const void *)&floats[block[i % 16]] : (const void *)&two;
                    memcpy(row + (x + i) * size, value, size);
                }
            }
        }
        const vImage_Buffer b = { got, 2, width, ROW };
        const vImage_Error err = which == 0 ? vImageLookupTable_Planar8toPlanar16(&b, &b, shorts, 0)
            : which == 1 ? vImageLookupTable_Planar8toPlanarF(&b, &b, floats, 0)
            : vImageConvert_Planar2toPlanar8(&b, &b, 0);
        CHECK(err == kvImageNoError && !memcmp(got, wanted, sizeof(got)), "in place %d, width %zu: %ld", which, width, (long)err);
    }
}

static void testInterpolation(void) {
    static Pixel_F squares[1025];
    for (int i = 0; i < 1025; i++)
        squares[i] = (float)(i * i);
    // the position is fma(x, scale, bias): rounding the product on its own would give 0x474a45cb
    float in[5] = { 0.3f }, out[5];
    uint32_t bits;
    vImage_Buffer src = { in, 1, 1, sizeof(in) }, dest = { out, 1, 1, sizeof(out) };
    CHECK(vImageInterpolatedLookupTable_PlanarF(&src, &dest, squares, 1025, 1.0f, 0.1f, 0) == 0, "interpolate");
    memcpy(&bits, out, 4);
    CHECK(bits == 0x474a45c9, "fused position: %08x", bits);

    // NaN reads as the maximum on x86_64; arm64 passes it on in a group of four pixels
    static const Pixel_F table[3] = { 1, 2, 5 };
    for (int i = 0; i < 5; i++)
        in[i] = NAN;
    src.width = dest.width = 5;
    CHECK(vImageInterpolatedLookupTable_PlanarF(&src, &dest, table, 3, 1.0f, 0.0f, 0) == 0, "interpolate NaN");
#ifdef __aarch64__
    CHECK(isnan(out[0]) && isnan(out[3]) && out[4] == 5.0f, "NaN: %g %g %g", out[0], out[3], out[4]);
#else
    CHECK(out[0] == 5.0f && out[3] == 5.0f && out[4] == 5.0f, "NaN: %g %g %g", out[0], out[3], out[4]);
#endif

    uint64_t wide[10];
    const vImage_Buffer ten = { in, 1, 10, 16 }, nine = { wide, 1, 9, sizeof(wide) };
    CHECK(vImageLookupTable_8to64U(&ten, &nine, wide, 0) == kvImageRoiLargerThanInputBuffer, "8to64U sizes");
}

// Which dither values are accepted, and when an unknown one is an error
static void testDitherArguments(void) {
    uint8_t in[4] = { 190, 191, 193, 196 }, out[2] = { 0 }, negative[2] = { 0 };
    const vImage_Buffer src = { in, 1, 4, 4 }, dest = { out, 1, 4, 2 }, other = { negative, 1, 4, 2 };
    const vImage_Buffer empty = { in, 1, 0, 4 };
    CHECK(vImageConvert_Planar8toPlanar2(&src, &dest, NULL, 5, kvImageGetTempBufferSize) == kvImageInvalidParameter,
          "temp size of an unknown dither");
    CHECK(vImageConvert_Planar8toPlanar2(&empty, &empty, NULL, 5, 0) == kvImageNoError, "empty image");
    CHECK(vImageConvert_Planar8toPlanar2(&src, &dest, NULL, kvImageConvert_DitherFloydSteinberg, 0) == 0, "diffuse");
    CHECK(vImageConvert_Planar8toPlanar2(&src, &other, NULL, (int)0x80000003, 0) == 0 && !memcmp(out, negative, 2),
          "only the low bits name the method");
}

// Floyd-Steinberg at the end of a row, macOS's values: the last pixel but one passes nothing down and to the right
static void testErrorEdges(void) {
    static const struct {
        int bits;
        uint8_t value;  // every source pixel, or 0 for the four values below
        vImagePixelCount width, height;
        uint8_t wanted[12];
    } CASES[] = {
        { 2, 0, 2, 2, { 2, 2, 2, 2 } },
        { 2, 220, 4, 3, { 3, 2, 3, 2, 3, 2, 3, 3, 3, 2, 3, 2 } },
        { 4, 92, 4, 2, { 5, 6, 5, 6, 5, 6, 5, 5 } },
    };
    static const uint8_t mixed[4] = { 190, 191, 193, 196 };
    for (size_t c = 0; c < sizeof(CASES) / sizeof(CASES[0]); c++) {
        const int bits = CASES[c].bits;
        const vImagePixelCount w = CASES[c].width, h = CASES[c].height;
        uint8_t in[16], out[16] = { 0 };
        for (vImagePixelCount i = 0; i < w * h; i++)
            in[i] = CASES[c].value ? CASES[c].value : mixed[i];
        const vImage_Buffer src = { in, h, w, w }, dest = { out, h, w, 4 };
        const vImage_Error err = bits == 2
            ? vImageConvert_Planar8toPlanar2(&src, &dest, NULL, kvImageConvert_DitherFloydSteinberg, 0)
            : vImageConvert_Planar8toPlanar4(&src, &dest, NULL, kvImageConvert_DitherFloydSteinberg, 0);
        CHECK(err == kvImageNoError, "row end %zu: %ld", c, (long)err);
        for (vImagePixelCount i = 0; i < w * h; i++) {
            const int got = out[i / w * 4 + i % w * bits / 8] >> (8 - bits - i % w * bits % 8) & ((1 << bits) - 1);
            CHECK(got == CASES[c].wanted[i], "row end %zu pixel %zu: %d", c, (size_t)i, got);
        }
    }
}

// A whole component is filled, as the header says. macOS leaves the pixel below the seed's left neighbour unfilled, so
// this check fails there.
static void testComponent(void) {
    uint8_t image[2][3] = { { 0, 0, 0 }, { 0, 1, 1 } };
    const vImage_Buffer b = { image, 2, 3, 3 };
    CHECK(vImageFloodFill_Planar8(&b, NULL, 1, 0, 7, 4, 0) == 0 && image[1][0] == 7 && image[1][1] == 1,
          "component: %d %d", image[1][0], image[1][1]);
}

int main(void) {
    tables();
    testData();
    testFlood();
    testComponent();
    testArguments();
    testDitherArguments();
    testErrorEdges();
    testRawRow();
    testConstants();
    testOrdered();
    testInPlace();
    testInterpolation();
    printf("vimage_lookup_tables: %d failures\n", failures);
    return failures != 0;
}
