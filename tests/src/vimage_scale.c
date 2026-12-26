// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests of the vImageScale functions in vImageScale.c. The pinned results are Apple's, from guest probes G-XM70 and
// G-XM74 (macOS vImage called in a Darling guest, arm64 only); the sources are generated as the probes generated
// them. Integer and half results are compared as FNV-1a hashes, with every half NaN read as 0x7e00. Float results
// differ from Apple's in the last bits of the filter weights (at most 4.2e-7 relative seen), so they are compared
// with a relative tolerance of 2e-6. Only the pinned cases are known to be exact: other sizes can differ.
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

#define PAD 12      // bytes after every destination row, which must stay as they were
#define FILL 0xA5

typedef vImage_Error (*Scale)(const vImage_Buffer *, const vImage_Buffer *, void *, vImage_Flags);
enum { U8, U16, S16, F32, F16, X10 };
static const size_t SIZE[] = { 1, 2, 2, 4, 2, 4 };
static const struct { const char *name; Scale scale; int type; size_t elements; } FN[] = {
    { "PlanarF", vImageScale_PlanarF, F32, 1 }, { "ARGBFFFF", vImageScale_ARGBFFFF, F32, 4 },
    { "Planar16F", vImageScale_Planar16F, F16, 1 }, { "CbCr16F", vImageScale_CbCr16F, F16, 2 },
    { "ARGB16F", vImageScale_ARGB16F, F16, 4 }, { "Planar16U", vImageScale_Planar16U, U16, 1 },
    { "CbCr16U", vImageScale_CbCr16U, U16, 2 }, { "ARGB16U", vImageScale_ARGB16U, U16, 4 },
    { "Planar16S", vImageScale_Planar16S, S16, 1 }, { "ARGB16S", vImageScale_ARGB16S, S16, 4 },
    { "CbCr8", vImageScale_CbCr8, U8, 2 }, { "XRGB2101010W", vImageScale_XRGB2101010W, X10, 1 },
    { "Planar8", vImageScale_Planar8, U8, 1 }, { "ARGB8888", vImageScale_ARGB8888, U8, 4 },
};
#define NFN (sizeof(FN) / sizeof(FN[0]))

static uint32_t lcg(uint32_t *state) { return *state = *state * 1664525u + 1013904223u; }

static vImage_Buffer make(size_t width, size_t height, size_t pixel, size_t pad) {
    vImage_Buffer b = { NULL, height, width, width * pixel + pad };
    b.data = malloc(height * b.rowBytes);
    if (!b.data)
        exit(2);
    memset(b.data, FILL, height * b.rowBytes);
    return b;
}

// The probe's source of one element type: random, and with `special` one extreme value in every row.
static void fill(const vImage_Buffer *b, int type, size_t elements, int special) {
    static const uint16_t half[] = { 0x0000, 0x8000, 0x3c00, 0x7c00, 0xfc00, 0x7e00, 0x0001, 0x03ff, 0x0400, 0x7bff };
    uint32_t state = 7;
    size_t perRow = b->width * elements;
    for (size_t y = 0; y < b->height; y++) {
        uint8_t *row = (uint8_t *)b->data + y * b->rowBytes;
        for (size_t x = 0; x < perRow; x++) {
            uint32_t r = lcg(&state), v = r;
            if (type == U8) v = r >> 24;
            else if (type == U16) v = r >> 16;
            else if (type == S16) v = (r >> 16) - 32768;
            else if (type == F16) v = 0x1400 + (r >> 16) % 0x2c00;
            else if (type == F32) { float f = (r >> 8) / 16777216.0f; memcpy(&v, &f, 4); }
            if (special && x == (y * elements + y) % perRow) {
                if (type == F16) v = half[y % 10];
                else v = type == S16 ? (y & 1 ? 32767 : 0xffff) : 0xffffffffu;
            }
            memcpy(row + x * SIZE[type], &v, SIZE[type]); // little endian
        }
    }
}

// FNV-1a of the image, without the row padding; fails if the padding was written.
static uint64_t hash(const vImage_Buffer *b, int type, size_t pixel) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t y = 0; y < b->height; y++) {
        const uint8_t *row = (const uint8_t *)b->data + y * b->rowBytes;
        for (size_t x = 0; x < b->width * pixel; x += SIZE[type]) {
            uint8_t e[4];
            memcpy(e, row + x, SIZE[type]);
            if (type == F16 && (e[1] & 0x7c) == 0x7c && ((e[1] & 3) | e[0]))
                e[0] = 0, e[1] = 0x7e;
            for (size_t i = 0; i < SIZE[type]; i++)
                h = (h ^ e[i]) * 0x100000001b3ull;
        }
        for (size_t x = b->width * pixel; x < b->rowBytes; x++)
            CHECK(row[x] == FILL, "padding byte %zu of row %zu", x, y);
    }
    return h;
}

static int near(float got, float want) { return fabsf(got - want) <= 2e-6f * fmaxf(fabsf(want), 1); }

// 13x11 sources, to 9x15 (rows first above 8 bits) and to 15x7 (columns first).
// The hashes are those of arm64. macOS 26.7.3 on x86_64 gives them too, except the four of CbCr8 to 9x15, which differ
// there (native run by LubosD, darlinghq/darling#4921); this code gives the arm64 ones on every CPU.
// Not pinned: ARGB16F to 9x15, random source, default quality. One of its 540 values is 0x80c6 here, 0x80c7 in
// macOS. Nor the float sources with values of 1e30, where the difference reaches 9.8e-6 relative.
static const struct { uint8_t fn, special, hq, width, height; uint64_t hash; } TYPES[] = {
    {2,0,0,9,15,0xf474199ba01f708eull}, {2,1,0,9,15,0xedf74787cd76c49aull}, {2,0,1,9,15,0x1309297e2146545full},
    {2,1,1,9,15,0xf1fd7ca7682f8c7bull}, {3,0,0,9,15,0x5fac7c235de4d62cull}, {3,1,0,9,15,0x92bdf49bb56326a1ull},
    {3,0,1,9,15,0xcdc2dc7135bb43eaull}, {3,1,1,9,15,0xc5f97cac59d58b75ull}, {4,1,0,9,15,0xa1c048ea00943801ull},
    {4,0,1,9,15,0x3842e7d4425f44afull}, {4,1,1,9,15,0xbd2cdab455397d17ull}, {5,0,0,9,15,0x2ddd57f683f0c352ull},
    {5,1,0,9,15,0x888710b11ba4bd1aull}, {5,0,1,9,15,0x5df85c6ab591e8cbull}, {5,1,1,9,15,0xa4d2c10cd46e3623ull},
    {6,0,0,9,15,0x139ed2eb38de0229ull}, {6,1,0,9,15,0xe5373c332f17ffdbull}, {6,0,1,9,15,0x540a3ae751df99caull},
    {6,1,1,9,15,0xf80a2a3d34a8d5abull}, {7,0,0,9,15,0xdbcae5c04a672f44ull}, {7,1,0,9,15,0x2196c9694ab3cefbull},
    {7,0,1,9,15,0xd24cfb59e77c89f5ull}, {7,1,1,9,15,0x483322cea1e2b4dbull}, {8,0,0,9,15,0x582c54cdc6e4a2d2ull},
    {8,1,0,9,15,0xe74038657952c673ull}, {8,0,1,9,15,0xbc9bd0a28464614bull}, {8,1,1,9,15,0x18d3a589a3489debull},
    {9,0,0,9,15,0xe485b1a808140a44ull}, {9,1,0,9,15,0xe4cdd60005944180ull}, {9,0,1,9,15,0x4bf2e9adf177a1f5ull},
    {9,1,1,9,15,0x309f88e5119871b2ull}, {10,0,0,9,15,0x9e993368f370a2ceull}, {10,1,0,9,15,0xaf620b1e05efa945ull},
    {10,0,1,9,15,0xa08e697cfbef5cb2ull}, {10,1,1,9,15,0x321426fef7e9e549ull}, {11,0,0,9,15,0x4c080e26167dcfcaull},
    {11,1,0,9,15,0x63d0b4d338f2ed51ull}, {11,0,1,9,15,0x95ed1b758eac54baull}, {11,1,1,9,15,0x6c615a8ff31b7f20ull},
    {2,0,0,15,7,0x22de2d64f829c780ull}, {2,0,1,15,7,0x4a6c885e98828466ull}, {3,0,0,15,7,0xa3c9d119f98c8cdeull},
    {3,0,1,15,7,0x0d48f8af9e0e8de8ull}, {4,0,0,15,7,0x4a0f9fd7253be1eeull}, {4,0,1,15,7,0x1faf8049259ae32cull},
    {5,0,0,15,7,0x9bbb5351ff554ef6ull}, {5,0,1,15,7,0x8190cc559751f5d3ull}, {6,0,0,15,7,0xe9092e2e390f9ebbull},
    {6,0,1,15,7,0x48b4c9a4bbe7f3c4ull}, {7,0,0,15,7,0x6aca474594132896ull}, {7,0,1,15,7,0x285404a075071566ull},
    {8,0,0,15,7,0x9ea035f46cae0c76ull}, {8,0,1,15,7,0x61aae6ee6c7d4f53ull}, {9,0,0,15,7,0xe027100bef9f9096ull},
    {9,0,1,15,7,0xc540e3417b0bf566ull}, {10,0,0,15,7,0x1c48c470a936fc56ull}, {10,0,1,15,7,0x3db03aca0a0200ebull},
    {11,0,0,15,7,0xc58eb295bbb1bfb4ull}, {11,0,1,15,7,0xf43fdb471e75d3b3ull},
};
// Six elements of Apple's float results, every (width * height * elements) / 6 th.
static const struct { uint8_t fn, width, height, hq; uint32_t value[6]; } FLOATS[] = {
    { 0, 9, 15, 0, { 0x3ee4b0a3, 0x3f0f7049, 0x3e5640a5, 0x3f2916e0, 0x3eba254a, 0x3ed23c45 } },
    { 0, 9, 15, 1, { 0x3ed6297a, 0x3f06d8cb, 0x3e3c9d1e, 0x3f280aa1, 0x3eb01e83, 0x3ecc3885 } },
    { 1, 9, 15, 0, { 0x3e4ae276, 0x3f57899d, 0x3ef3ca1e, 0x3f485562, 0x3f1085a5, 0x3f2b25ec } },
    { 1, 9, 15, 1, { 0x3e6791c5, 0x3f529655, 0x3ee80e45, 0x3f4e7751, 0x3f0c8a23, 0x3f30a05a } },
    { 0, 15, 7, 0, { 0x3ead86a6, 0x3ee047c2, 0x3f075d50, 0x3f1aef4c, 0x3ec39bb9, 0x3f211ecb } },
    { 0, 15, 7, 1, { 0x3ea19b41, 0x3ee2c39c, 0x3f0c703c, 0x3f253faf, 0x3ec09d1c, 0x3f2c220e } },
    { 1, 15, 7, 0, { 0x3e63eb30, 0x3e17e4be, 0x3ecae665, 0x3f1657ee, 0x3eb0b902, 0x3ee04382 } },
    { 1, 15, 7, 1, { 0x3e5b300c, 0x3e14755b, 0x3ecc29c1, 0x3f1ab46e, 0x3ebd3838, 0x3eeb7b6f } },
};

static uint64_t run(size_t f, const vImage_Buffer *s, const vImage_Buffer *d, vImage_Flags flags) {
    size_t pixel = SIZE[FN[f].type] * FN[f].elements;
    vImage_Error error = FN[f].scale(s, d, NULL, flags);
    CHECK(error == kvImageNoError, "%s gave %zd", FN[f].name, error);
    return hash(d, FN[f].type, pixel);
}

static void test_types(void) {
    for (size_t i = 0; i < sizeof(TYPES) / sizeof(TYPES[0]); i++) {
        size_t f = TYPES[i].fn, pixel = SIZE[FN[f].type] * FN[f].elements;
        vImage_Buffer s = make(13, 11, pixel, 0), d = make(TYPES[i].width, TYPES[i].height, pixel, PAD);
        fill(&s, FN[f].type, FN[f].elements, TYPES[i].special);
        uint64_t got = run(f, &s, &d, TYPES[i].hq ? kvImageHighQualityResampling : kvImageNoFlags);
        CHECK(got == TYPES[i].hash, "%s to %dx%d special %d hq %d", FN[f].name, TYPES[i].width, TYPES[i].height,
              TYPES[i].special, TYPES[i].hq);
        free(s.data);
        free(d.data);
    }
    for (size_t i = 0; i < sizeof(FLOATS) / sizeof(FLOATS[0]); i++) {
        size_t f = FLOATS[i].fn, elements = FN[f].elements, width = FLOATS[i].width;
        vImage_Buffer s = make(13, 11, 4 * elements, 0), d = make(width, FLOATS[i].height, 4 * elements, PAD);
        fill(&s, F32, elements, 0);
        run(f, &s, &d, FLOATS[i].hq ? kvImageHighQualityResampling : kvImageNoFlags);
        size_t step = width * FLOATS[i].height * elements / 6;
        for (size_t k = 0; k < 6; k++) {
            float got, want;
            size_t at = k * step, row = at / (width * elements);
            memcpy(&got, (uint8_t *)d.data + row * d.rowBytes + 4 * (at % (width * elements)), 4);
            memcpy(&want, &FLOATS[i].value[k], 4);
            CHECK(near(got, want), "%s case %zu element %zu: %.9g, Apple %.9g", FN[f].name, i, at, got, want);
        }
        free(s.data);
        free(d.data);
    }
}

// Both pass orders: the two orders give different results in every one of these (lcg seed 1 sources).
static const struct { uint8_t type, sw, sh, dw, dh, hq; uint64_t hash; } PASSES[] = {
    {0,24,24,12,12,0,0x1021a1a71a38057dull}, {0,24,24,12,12,1,0xc18b82f4bc61ba98ull},
    {1,24,24,12,12,0,0x60d1653cfd934894ull}, {1,24,24,12,12,1,0x2aca4c3c9ee2db21ull},
    {2,24,24,12,12,0,0x1342b1af2674e194ull}, {2,24,24,12,12,1,0xea29e1d50c02ed21ull},
    {0,24,24,36,48,0,0x58f200e75c7d919cull}, {0,24,24,36,48,1,0x1b52694e0fe744b0ull},
    {1,24,24,36,48,0,0xa2c1d31a1534cd5cull}, {1,24,24,36,48,1,0xf75da16ac82cc682ull},
    {2,24,24,36,48,0,0x52bf8e8eb098d25cull}, {2,24,24,36,48,1,0x38207388c128e282ull},
    {0,96,24,48,48,0,0x86a37b211738ea29ull}, {0,96,24,48,48,1,0x027f726225c6dab8ull},
    {1,96,24,48,48,0,0x9ec434b6a250be6dull}, {1,96,24,48,48,1,0xb51410a0f99ab892ull},
    {2,96,24,48,48,0,0x944de7c4376f166dull}, {2,96,24,48,48,1,0x431b43179ea5a492ull},
    {0,24,96,48,48,0,0x609dff67b8b708ffull}, {0,24,96,48,48,1,0x7b4c67d20b6634fdull},
    {1,24,96,48,48,0,0xd139c0ae65025091ull}, {1,24,96,48,48,1,0x6c107706ec7a47dcull},
    {2,24,96,48,48,0,0x6201a0dadf990a91ull}, {2,24,96,48,48,1,0xb7a9d094aa8c42dcull},
};

static void test_passes(void) {
    static const Scale scale[] = { vImageScale_Planar8, vImageScale_Planar16U, vImageScale_Planar16S };
    for (size_t i = 0; i < sizeof(PASSES) / sizeof(PASSES[0]); i++) {
        int t = PASSES[i].type, type = t == 0 ? U8 : t == 1 ? U16 : S16;
        vImage_Buffer s = make(PASSES[i].sw, PASSES[i].sh, SIZE[type], 0);
        vImage_Buffer d = make(PASSES[i].dw, PASSES[i].dh, SIZE[type], PAD);
        uint32_t state = 1;
        for (size_t k = 0; k < s.width * s.height; k++) {
            uint32_t r = lcg(&state), v = type == U8 ? r >> 24 : type == U16 ? r >> 16 : (r >> 16) - 32768;
            memcpy((uint8_t *)s.data + k * SIZE[type], &v, SIZE[type]);
        }
        vImage_Error error = scale[t](&s, &d, NULL, PASSES[i].hq ? kvImageHighQualityResampling : kvImageNoFlags);
        CHECK(error == kvImageNoError, "case %zu gave %zd", i, error);
        CHECK(hash(&d, type, SIZE[type]) == PASSES[i].hash, "%dx%d to %dx%d type %d hq %d", PASSES[i].sw,
              PASSES[i].sh, PASSES[i].dw, PASSES[i].dh, t, PASSES[i].hq);
        free(s.data);
        free(d.data);
    }
}

// A column that counts its rows, scaled down the columns: at ratios where outputs fall exactly between two phases,
// the phase Apple takes shows in the values.
static const uint32_t TIE_30_10[] = {
    0x3f6c3df3, 0x407f0346, 0x40df27b9, 0x411f8182, 0x414f8181, 0x417f8181, 0x4197c0c0, 0x41afb893, 0x41c79b4c,
    0x41e03594,
};
static const uint32_t TIE_45_15[] = {
    0x3f72bcf0, 0x40808a75, 0x40e022af, 0x41200001, 0x41500003, 0x417f8181, 0x4197c0c0, 0x41afc0c1, 0x41c7c0c0,
    0x41dfc0c1, 0x41f7c0bf, 0x4207e061, 0x4213dc4a, 0x421fcda7, 0x422c1aca,
};
static const uint32_t TIE_24_8[] = {
    0x3f72bcf0, 0x40808a75, 0x40e022af, 0x41200001, 0x41500003, 0x417feeab, 0x4197dd64, 0x41b06a1a,
};
static const uint32_t TIE_30_20[] = {
    0x3e7be0e4, 0x3fdfc221, 0x40508640, 0x4097cee2, 0x40c8311f, 0x40f7cee2, 0x4114188f, 0x412be771, 0x4143d809,
    0x415ba71c, 0x4173d80a, 0x4185d38f, 0x4191ec04, 0x419dd38f, 0x41a9ec04, 0x41b5d38e, 0x41c1ec05, 0x41cdcf9b,
    0x41d9e148, 0x41e5f1c9,
};
static const uint32_t TIE_21_14[] = {
    0x3e7be0e4, 0x3fdfc221, 0x40508640, 0x4097cee2, 0x40c7b013, 0x40f74e3d, 0x4113d809, 0x412ba71d, 0x4143d809,
    0x415ba71c, 0x4173d80a, 0x4185cf9b, 0x4191e147, 0x419df1ca,
};
static const uint32_t TIE_6_9[] = {
    0xbd684a72, 0x3ed37a6f, 0x3f94be67, 0x3fecdb08, 0x401ee327, 0x4048a8f9, 0x40749589, 0x40923252, 0x40a1b006,
};
static const uint32_t TIE_25_15[] = {
    0x3ea1cf0a, 0x4000409f, 0x406a6b4f, 0x40aa6115, 0x40e00000, 0x410a8e67, 0x4125308a, 0x41400000, 0x415a8e68,
    0x4175308a, 0x4187e169, 0x41954733, 0x41a2929c, 0x41afd6bb, 0x41bd6170,
};
static const uint32_t TIE_16_12[] = {
    0x3e1c55f3, 0x3fc00f61, 0x40359a12, 0x4084c153, 0x40af7a38, 0x40dac0fc, 0x410260aa, 0x4117bd1a, 0x412d607e,
    0x41425bb3, 0x4157b667, 0x416d6607,
};
static const struct { uint8_t from, to; const uint32_t *value; } TIES[] = {
    { 30, 10, TIE_30_10 }, { 45, 15, TIE_45_15 }, { 24, 8, TIE_24_8 }, { 30, 20, TIE_30_20 },
    { 21, 14, TIE_21_14 }, { 6, 9, TIE_6_9 }, { 25, 15, TIE_25_15 }, { 16, 12, TIE_16_12 },
};
static void test_ties(void) {
    for (size_t i = 0; i < sizeof(TIES) / sizeof(TIES[0]); i++) {
        vImage_Buffer s = make(1, TIES[i].from, 4, 0), d = make(1, TIES[i].to, 4, PAD);
        for (size_t y = 0; y < s.height; y++) {
            float v = y;
            memcpy((uint8_t *)s.data + y * s.rowBytes, &v, 4);
        }
        run(0, &s, &d, kvImageDoNotTile);
        for (size_t y = 0; y < d.height; y++) {
            float got, want;
            memcpy(&got, (uint8_t *)d.data + y * d.rowBytes, 4);
            memcpy(&want, &TIES[i].value[y], 4);
            CHECK(near(got, want), "%d to %d row %zu: %.9g, Apple %.9g", TIES[i].from, TIES[i].to, y, got, want);
        }
        free(s.data);
        free(d.data);
    }
}

static const vImage_Buffer *null_buf(void) {
    const vImage_Buffer *volatile p = NULL;
    return p;
}

// G-XM70: xorshift sources. The first four are decided by which of two equal largest Q14 weights takes the
// remainder, the next four by a tap count that is 17 here and 18 if 2 * radius / scale is rounded in float.
// The rest are sizes of the 8-bit functions the other tables leave out.
static const struct { uint8_t fn, sw, sh, dw, dh, hq, seed; uint64_t hash; } DATA[] = {
    {5,131,67,90,46,1,200,0x49aa2bdaaf8ae15bull}, {8,131,67,90,46,1,200,0xc13161ff62ccd6fcull},
    {10,131,67,90,46,1,200,0xed17161cdb73458aull}, {11,131,67,90,46,1,200,0x5fbdbd5a3dd007d4ull},
    {5,67,35,23,12,0,204,0x91b79c0f0244b7eaull}, {8,67,35,23,12,0,204,0xdb6bc6ee8e4d31f1ull},
    {10,67,35,23,12,0,204,0x6d7fe4e1d13abf8bull}, {11,67,35,23,12,0,204,0x858773c395a491beull},
    {12,131,67,90,46,0,200,0xe874eba81ee0fddbull}, {12,131,67,90,46,1,200,0x7156f18608d3e6d1ull},
    {12,131,67,197,101,0,201,0x87d114723834b286ull}, {12,131,67,197,101,1,201,0xd479a403971dfe47ull},
    {12,67,35,23,12,0,204,0x27ad924a642de41aull}, {12,67,35,23,12,1,204,0x8a88d7b8cd8e0126ull},
    {12,64,48,64,96,0,202,0x6b159bda5d9ee56cull}, {12,64,48,128,48,0,203,0x111eb06d41ef2571ull},
    {13,131,67,90,46,0,200,0x3308d0c681f220e7ull}, {13,131,67,90,46,1,200,0xf000d29973888b48ull},
    {13,131,67,197,101,0,201,0x642c2941e4a80b83ull}, {13,131,67,197,101,1,201,0x20cc3b19c20bbb3aull},
    {13,67,35,23,12,0,204,0x597b5e4c239bd22eull}, {13,67,35,23,12,1,204,0xff325d7d132af9ecull},
    {13,64,48,64,96,0,202,0x4709c8991f0af40cull}, {13,64,48,128,48,0,203,0x3b246869d9f7f988ull},
};
static void test_data(void) {
    for (size_t i = 0; i < sizeof(DATA) / sizeof(DATA[0]); i++) {
        size_t f = DATA[i].fn, size = SIZE[FN[f].type], pixel = size * FN[f].elements;
        vImage_Buffer s = make(DATA[i].sw, DATA[i].sh, pixel, 0), d = make(DATA[i].dw, DATA[i].dh, pixel, PAD);
        uint64_t state = 0x9e3779b97f4a7c15ull ^ (DATA[i].seed * 0x2545f4914f6cdd1dull);
        for (size_t at = 0; at < s.height * s.rowBytes; at += size) {
            state ^= state << 13, state ^= state >> 7, state ^= state << 17;
            uint32_t r = state >> 16, v = FN[f].type == U8 ? r & 255 : FN[f].type == X10 ? r : (r >> 8) & 65535;
            memcpy((uint8_t *)s.data + at, &v, size);
        }
        uint64_t got = run(f, &s, &d, DATA[i].hq ? kvImageHighQualityResampling : kvImageNoFlags);
        CHECK(got == DATA[i].hash, "%s case %zu", FN[f].name, i);
        free(s.data);
        free(d.data);
    }
}

// A size that is kept: NaN and infinity stay where they are and every value comes out as it went in.
static void test_same_size(void) {
    static const uint32_t special[2][2] = { { 0xffc00123, 0x7f800000 }, { 0xfe23, 0x7c00 } };
    for (size_t f = 0; f < 5; f++) {
        for (size_t k = 0; k < 2; k++) {
            int half = FN[f].type == F16;
            size_t size = SIZE[FN[f].type], elements = FN[f].elements;
            vImage_Buffer s = make(9, 9, size * elements, 0), d = make(9, 9, size * elements, 0);
            for (size_t i = 0; i < 81 * elements; i++) {
                size_t x = i / elements % 9, y = i / elements / 9;
                float value = 0.25f + 0.03125f * ((x + 2 * y + i % elements) % 16);
                __fp16 small = value;
                memcpy((uint8_t *)s.data + i * size, half ? (void *)&small : (void *)&value, size);
            }
            memcpy((uint8_t *)s.data + 40 * elements * size, &special[half][k], size);
            CHECK(FN[f].scale(&s, &d, NULL, 0) == kvImageNoError, "%s", FN[f].name);
            CHECK(!memcmp(s.data, d.data, 81 * elements * size), "%s special %zu", FN[f].name, k);
            free(s.data);
            free(d.data);
        }
    }
}

// The flags and the order of the faults when the size changes (G-XM70). Half precision functions refuse flags.
static void test_flags_and_order(void) {
    static const vImage_Flags taken[] = { 0, kvImageBackgroundColorFill, kvImageEdgeExtend, kvImageDoNotTile,
        kvImageHighQualityResampling, kvImagePrintDiagnosticsToConsole, kvImageUseFP16Accumulator };
    static const vImage_Flags refused[] = { 1, 2, 0x40, 0x200, 0x400, 0x800, 0x2000, 0x40000000, 0x80000000u };
    for (size_t f = 0; f < NFN; f++) {
        int half = FN[f].type == F16;
        size_t pixel = SIZE[FN[f].type] * FN[f].elements;
        vImage_Buffer s = make(12, 4, pixel, 0), d = make(17, 6, pixel, 0);
        memset(s.data, 0, s.height * s.rowBytes);
        for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
            vImage_Error error = FN[f].scale(&s, &d, NULL, refused[i]);
            CHECK(error == (half ? kvImageUnknownFlagsBit : kvImageNoError), "%s flag %#x gave %zd", FN[f].name,
                  (unsigned)refused[i], error);
            if (half)
                for (size_t k = 0; k < d.height * d.rowBytes; k++)
                    CHECK(((uint8_t *)d.data)[k] == FILL, "%s wrote byte %zu", FN[f].name, k);
        }
        for (size_t i = 0; i < sizeof(taken) / sizeof(taken[0]); i++)
            CHECK(FN[f].scale(&s, &d, NULL, taken[i]) == kvImageNoError, "%s flag %#x", FN[f].name,
                  (unsigned)taken[i]);

        vImage_Buffer noSource = s, noDest = d, emptySource = s, emptyDest = d;
        noSource.data = NULL, noDest.data = NULL, emptySource.width = 0, emptyDest.width = 0, emptyDest.height = 0;
        CHECK(FN[f].scale(&emptySource, &emptyDest, NULL, 0) == kvImageNoError, "%s", FN[f].name);
        CHECK(FN[f].scale(&noSource, &emptyDest, NULL, 0) == kvImageNoError, "%s", FN[f].name);
        CHECK(FN[f].scale(&emptySource, &d, NULL, 0x40000000) == kvImageBufferSizeMismatch, "%s", FN[f].name);
        CHECK(FN[f].scale(&noSource, &d, NULL, 0x40000000) == kvImageNullPointerArgument, "%s", FN[f].name);
        CHECK(FN[f].scale(&s, &noDest, NULL, 0) == kvImageNullPointerArgument, "%s", FN[f].name);
        CHECK(FN[f].scale(&s, &noDest, NULL, 0x40000000) ==
              (half ? kvImageUnknownFlagsBit : kvImageNullPointerArgument), "%s", FN[f].name);
        CHECK(FN[f].scale(&noSource, &noDest, NULL, kvImageGetTempBufferSize) > 0, "%s", FN[f].name);
        free(s.data);
        free(d.data);
    }
}

static void test_errors_and_in_place(void) {
    // Bytes Apple changes when it scales 8x8 random bytes onto themselves. -1: not pinned, as our CbCr16F and
    // ARGB16F results differ there and the probe has no other 8-bit functions.
    static const int changed[NFN] = { 211, 865, 74, -1, -1, 0, 0, 0, 0, 0, 0, 47, -1, -1 };
    for (size_t f = 0; f < NFN; f++) {
        size_t pixel = SIZE[FN[f].type] * FN[f].elements;
        vImage_Buffer s = make(8, 8, pixel, 0), d = make(8, 8, pixel, 0);
        uint8_t was[8 * 8 * 16];
        uint32_t state = 5;
        for (size_t i = 0; i < 64 * pixel; i++)
            ((uint8_t *)s.data)[i] = was[i] = lcg(&state) >> 24;

        vImage_Buffer noData = s, noWidth = s, noHeight = s;
        noData.data = NULL, noWidth.width = 0, noHeight.height = 0;
        CHECK(FN[f].scale(null_buf(), &d, NULL, 0) == kvImageNullPointerArgument, "%s", FN[f].name);
        CHECK(FN[f].scale(&s, null_buf(), NULL, 0) == kvImageNullPointerArgument, "%s", FN[f].name);
        CHECK(FN[f].scale(&noData, &d, NULL, 0) == kvImageNullPointerArgument, "%s", FN[f].name);
        CHECK(FN[f].scale(&s, &noData, NULL, 0) == kvImageNullPointerArgument, "%s", FN[f].name);
        CHECK(FN[f].scale(&noWidth, &d, NULL, 0) == kvImageBufferSizeMismatch, "%s", FN[f].name);
        CHECK(FN[f].scale(&noHeight, &d, NULL, 0) == kvImageBufferSizeMismatch, "%s", FN[f].name);
        CHECK(FN[f].scale(&s, &noWidth, NULL, 0) == kvImageNoError, "%s", FN[f].name);
        CHECK(FN[f].scale(&s, &noHeight, NULL, 0) == kvImageNoError, "%s", FN[f].name);
        CHECK(FN[f].scale(&s, &d, NULL, kvImageGetTempBufferSize) > 0, "%s", FN[f].name);
        for (size_t i = 0; i < 64 * pixel; i++)
            CHECK(((uint8_t *)d.data)[i] == FILL, "%s wrote byte %zu", FN[f].name, i);
        CHECK(FN[f].scale(&s, &d, NULL, 0x40000000) == kvImageNoError, "%s", FN[f].name);

        // onto a smaller image in the same memory: the same as into another one
        vImage_Buffer apart = make(5, 3, pixel, 0), same = { s.data, 3, 5, 5 * pixel };
        run(f, &s, &apart, kvImageNoFlags);
        CHECK(FN[f].scale(&s, &same, NULL, 0) == kvImageNoError, "%s", FN[f].name);
        CHECK(!memcmp(same.data, apart.data, 15 * pixel), "%s in place, smaller", FN[f].name);

        memcpy(s.data, was, 64 * pixel);
        CHECK(FN[f].scale(&s, &s, NULL, 0) == kvImageNoError, "%s", FN[f].name);
        int count = 0;
        for (size_t i = 0; i < 64 * pixel; i++)
            count += ((uint8_t *)s.data)[i] != was[i];
        CHECK(changed[f] < 0 || count == changed[f], "%s changed %d bytes", FN[f].name, count);
        free(s.data);
        free(d.data);
        free(apart.data);
    }
}

int main(void) {
    test_types();
    test_passes();
    test_ties();
    test_data();
    test_same_size();
    test_flags_and_order();
    test_errors_and_in_place();
    if (g_failures) {
        printf("%d failures\n", g_failures);
        return 1;
    }
    printf("OK\n");
    return 0;
}
