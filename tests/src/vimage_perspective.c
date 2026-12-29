// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests of vImagePerspective.c. The pinned matrices and pixels are Apple's, from guest probe G-XM77 (macOS vImage
// called in a Darling guest, arm64 only); the sources are generated as the probe generated them. Images are compared
// as hashes. Where kvImageInterpolationLinear is known to differ from macOS by a unit in a few pixels, the pin is 0 and
// the sum of all pixels is compared, within 1/8 unit per element: rounding differently everywhere would exceed that.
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

#define FILL (kvImageBackgroundColorFill | kvImageDoNotTile)
#define EXTEND (kvImageEdgeExtend | kvImageDoNotTile)
#define NEAREST kvImageInterpolationNearest
#define LINEAR kvImageInterpolationLinear

enum { PLANAR8, PLANAR16U, PLANAR16F, ARGB8888, ARGB16U, ARGB16F };
static const struct {
    int size, channels; // bytes and count of a pixel's elements
} FORMAT[] = { { 1, 1 }, { 2, 1 }, { 2, 1 }, { 1, 4 }, { 2, 4 }, { 2, 4 } };

static uint8_t BACK8[4] = { 11, 22, 33, 44 };
static uint16_t BACK16U[4] = { 1111, 2222, 3333, 4444 }, BACK16F[4] = { 0x3000, 0x3400, 0x3600, 0x3800 };

static vImage_Error warp(int f, const vImage_Buffer *s, const vImage_Buffer *d, const vImage_PerpsectiveTransform *t,
                         int method, vImage_Flags flags) {
    switch (f) {
    case PLANAR8: return vImagePerspectiveWarp_Planar8(s, d, NULL, t, method, BACK8[0], flags);
    case PLANAR16U: return vImagePerspectiveWarp_Planar16U(s, d, NULL, t, method, BACK16U[0], flags);
    case PLANAR16F: return vImagePerspectiveWarp_Planar16F(s, d, NULL, t, method, BACK16F[0], flags);
    case ARGB8888: return vImagePerspectiveWarp_ARGB8888(s, d, NULL, t, method, BACK8, flags);
    case ARGB16U: return vImagePerspectiveWarp_ARGB16U(s, d, NULL, t, method, BACK16U, flags);
    default: return vImagePerspectiveWarp_ARGB16F(s, d, NULL, t, method, BACK16F, flags);
    }
}

static vImage_Buffer make(int f, size_t width, size_t height) {
    size_t row = width * FORMAT[f].size * FORMAT[f].channels;
    vImage_Buffer b = { calloc(height, row), height, width, row };
    if (!b.data)
        exit(2);
    return b;
}

static size_t elements(const vImage_Buffer *b, int f) {
    return b->height * b->rowBytes / FORMAT[f].size;
}

static uint32_t get(const vImage_Buffer *b, int f, size_t i) {
    return FORMAT[f].size == 1 ? ((uint8_t *)b->data)[i] : ((uint16_t *)b->data)[i];
}

static void put(const vImage_Buffer *b, int f, size_t i, uint32_t value) {
    if (FORMAT[f].size == 1)
        ((uint8_t *)b->data)[i] = (uint8_t)value;
    else
        ((uint16_t *)b->data)[i] = (uint16_t)value;
}

// The probe's generator; halves are positive and finite.
static void fill_random(const vImage_Buffer *b, int f) {
    uint32_t state = 23;
    for (size_t i = 0; i < elements(b, f); i++) {
        state = state * 1664525u + 1013904223u;
        put(b, f, i, f == PLANAR16F || f == ARGB16F ? 0x1400 + (state >> 16) % 0x2c00 :
                     state >> (FORMAT[f].size == 1 ? 24 : 16));
    }
}

static void fill_ramp(const vImage_Buffer *b) { // 16 bit integers
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = 0; x < b->width; x++)
            put(b, PLANAR16U, y * b->width + x, (uint32_t)(2000 * x + 1700 * y + 500));
}

static uint64_t hash(const vImage_Buffer *b, int f) { // FNV-1a, one step per element
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < elements(b, f); i++)
        h = (h ^ get(b, f, i)) * 0x100000001b3ull;
    return h;
}

static double sum(const vImage_Buffer *b, int f) {
    double total = 0;
    for (size_t i = 0; i < elements(b, f); i++)
        total += get(b, f, i);
    return total;
}

// Corners of the source, and of the destination.
static const float CORNERS[][2][4][2] = {
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 3, 0 }, { 19, 0 }, { 19, 12 }, { 3, 12 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 0, 2 }, { 16, 2 }, { 16, 14 }, { 0, 14 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } },
      { { .3f, .6f }, { 16.3f, .6f }, { 16.3f, 12.6f }, { .3f, 12.6f } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 0, 0 }, { 32, 0 }, { 32, 12 }, { 0, 12 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 0, 0 }, { 16, 0 }, { 16, 4 }, { 0, 4 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 0, 0 }, { 16, 4 }, { 13, 16 }, { -3, 12 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 2, 1 }, { 15, 3 }, { 12, 11 }, { 4, 10 } } },
    { { { 1, 2 }, { 14, 1 }, { 15, 11 }, { 3, 10 } }, { { 0, 0 }, { 18, 0 }, { 18, 14 }, { 0, 14 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 16, 0 }, { 0, 0 }, { 0, 12 }, { 16, 12 } } },
    { { { 0, 0 }, { 16, 0 }, { 0, 12 }, { 16, 12 } }, { { 2, 1 }, { 15, 3 }, { 4, 10 }, { 12, 11 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 6, 5 }, { 7, 5 }, { 16, 12 }, { 0, 12 } } },
    { { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } }, { { 8, 4 }, { 9, 4 }, { 20, 5 }, { -4, 5 } } },
};
// What vImageGetPerspectiveWarp makes of them: the bits of a, b, c, d, tx, ty, vx, vy, v.
static const uint32_t MATRIX[][9] = {
    { 0x3f800000, 0x00000000, 0x00000000, 0x3f800000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3f800000 },
    { 0x3f800000, 0x00000000, 0xb2000000, 0x3f800000, 0x40400000, 0x00000000, 0xad579440, 0xb0000000, 0x3f800000 },
    { 0x3f800001, 0x32800000, 0x00000000, 0x3f800001, 0x00000000, 0x40000000, 0x31a00000, 0x00000000, 0x3f800000 },
    { 0x3f800000, 0x317ae148, 0x2ff8210a, 0x3f800001, 0x3e99999a, 0x3f19999a, 0x31644444, 0x30f4d193, 0x3f800000 },
    { 0x40000000, 0x00000000, 0x00000000, 0x3f800000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3f800000 },
    { 0x3f800000, 0x00000000, 0x00000000, 0x3eaaaaab, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3f800000 },
    { 0x3f800000, 0x3e800000, 0xbe800000, 0x3f800000, 0x00000000, 0x00000000, 0x31800000, 0xb1000000, 0x3f800000 },
    { 0x3f5abf0d, 0x3e0898d8, 0x3ec2dd9d, 0x3fa4752d, 0x40000000, 0x3f800000, 0x3b37675c, 0x3d5b108d, 0x3f800000 },
    { 0x3fd93e9c, 0x3df27d01, 0xbed93e9c, 0x3fc5059d, 0xbf593e9d, 0xc04c9985, 0x3c9b499d, 0xbc836478, 0x3f800000 },
    { 0xbf800000, 0x00000000, 0x00000000, 0x3f800000, 0x41800000, 0x00000000, 0x00000000, 0x00000000, 0x3f800000 },
    { 0x3f5abf0d, 0x3e0898d7, 0x3ec2dd9d, 0x3fa4752d, 0x40000000, 0x3f800000, 0x3b376752, 0x3d5b108f, 0x3f800000 },
    { 0x3d800002, 0x33a00000, 0xbf000000, 0xbeb55555, 0x40c00000, 0x40a00000, 0x31800000, 0xbda00000, 0x3f800000 },
    { 0x3d7fffe0, 0xb3638e3a, 0xbf2e38e4, 0xbea1c71c, 0x41000000, 0x40800000, 0xb2638e3a, 0xbda38e37, 0x3f800000 }
};
#define MATRICES (sizeof(MATRIX) / sizeof(MATRIX[0]))

static vImage_PerpsectiveTransform matrix(size_t i) {
    vImage_PerpsectiveTransform t;
    memcpy(&t, MATRIX[i], sizeof(t));
    return t;
}

static void test_matrix(void) {
    _Static_assert(sizeof(vImage_PerpsectiveTransform) == sizeof(MATRIX[0]), "nine floats");
    for (size_t i = 0; i < MATRICES; i++) {
        vImage_PerpsectiveTransform t = { 0 }, apple = matrix(i);
        CHECK(vImageGetPerspectiveWarp(CORNERS[i][0], CORNERS[i][1], &t, 0) == kvImageNoError, "case %zu", i);
        for (int j = 0; j < 9; j++) {
            float ours = ((float *)&t)[j], theirs = ((float *)&apple)[j];
            CHECK(fabsf(ours - theirs) <= 5e-7f * fmaxf(1, fabsf(theirs)),
                  "case %zu element %d: %.9g, not %.9g", i, j, ours, theirs);
        }
    }
    // three points on a line
    const float square[4][2] = { { 0, 0 }, { 16, 0 }, { 16, 12 }, { 0, 12 } };
    const float line[4][2] = { { 0, 0 }, { 8, 6 }, { 16, 12 }, { 0, 12 } };
    vImage_PerpsectiveTransform t = { .a = 7, .b = 7 };
    CHECK(vImageGetPerspectiveWarp(line, square, &t, 0) == kvImageInvalidParameter && t.a == 7,
          "source, a %g", t.a);
    CHECK(vImageGetPerspectiveWarp(square, line, &t, 0) == kvImageInvalidParameter && t.a == 1 && t.b == .75f,
          "destination, a %g b %g", t.a, t.b);
    const float point[4][2] = { { 5, 5 }, { 5, 5 }, { 5, 5 }, { 5, 5 } };
    CHECK(vImageGetPerspectiveWarp(point, square, &t, 0) == kvImageInvalidParameter, "one source point");
    // macOS returns no error here, and a matrix of rounding noise
    CHECK(vImageGetPerspectiveWarp(square, point, &t, 0) == kvImageInvalidParameter, "one destination point");
    CHECK(vImageGetPerspectiveWarp(NULL, square, &t, 0) == kvImageNullPointerArgument, "source NULL");
    CHECK(vImageGetPerspectiveWarp(square, NULL, &t, 0) == kvImageNullPointerArgument, "destination NULL");
    CHECK(vImageGetPerspectiveWarp(square, square, NULL, 0) == kvImageNullPointerArgument, "matrix NULL");
    CHECK(vImageGetPerspectiveWarp(square, square, &t, 0x40000000) == kvImageNoError && t.a == 1, "flags are ignored");
}

typedef struct {
    uint64_t hash;
    double sum;
} Pin;

static void compare(const vImage_Buffer *d, int f, const Pin *pin, const char *what, size_t i) {
    if (pin->hash)
        CHECK(hash(d, f) == pin->hash, "%s %zu: other pixels than macOS's", what, i);
    else
        CHECK(fabs(sum(d, f) - pin->sum) <= elements(d, f) / 8.0,
              "%s %zu: sum %.0f, not %.0f", what, i, sum(d, f), pin->sum);
}

// A ramp of 17x13 to 20x16 through every matrix: for each, nearest and linear with the background, then with edges.
static const Pin RAMP[] = {
    { 0x2a15eae515214976ull, 0 }, { 0x2a15eae515214976ull, 0 }, { 0x47041c4f5d64f6e5ull, 0 },
    { 0x47041c4f5d64f6e5ull, 0 }, { 0x364c376bbbb7a87cull, 0 }, { 0x364c376bbbb7a87cull, 0 },
    { 0x5323ffa4a30537e5ull, 0 }, { 0x5323ffa4a30537e5ull, 0 }, { 0xb1262d70df013b66ull, 0 },
    { 0xb1262d70df013b66ull, 0 }, { 0x45b6bdca4e087ae5ull, 0 }, { 0x45b6bdca4e087ae5ull, 0 },
    { 0x7b18170e1e685bd6ull, 0 }, { 0xcfdee4b809d799f6ull, 0 }, { 0xe279ee575c6d8165ull, 0 },
    { 0xdcfe18f22871f3e5ull, 0 }, { 0xcbb676a327b564c9ull, 0 }, { 0xb9afc7e5550cccf9ull, 0 },
    { 0x9a7862434e3b61c5ull, 0 }, { 0xce7b60866e7f3ac5ull, 0 }, { 0x89fbb284d7abc036ull, 0 },
    { 0x89fbb284d7abc036ull, 0 }, { 0x379f13e278c60465ull, 0 }, { 0x379f13e278c60465ull, 0 },
    { 0x5468cb8c12eefc0cull, 0 }, { 0, 6150944 }, { 0x00ef6610c68684a5ull, 0 },
    { 0xd00365b022b0f2e9ull, 0 }, { 0x397dfbfae36e3db3ull, 0 }, { 0x4df955310becccf2ull, 0 },
    { 0xa188843f01def615ull, 0 }, { 0x3378c1af1bb3976eull, 0 }, { 0x48c3752e6f53e72dull, 0 },
    { 0, 8464337 }, { 0x48c3752e6f53e72dull, 0 }, { 0, 8464337 },
    { 0x662a5121e68ad176ull, 0 }, { 0x662a5121e68ad176ull, 0 }, { 0xb31e51fc00c7e765ull, 0 },
    { 0xb31e51fc00c7e765ull, 0 }, { 0x397dfbfae36e3db3ull, 0 }, { 0x4df955310becccf2ull, 0 },
    { 0xa188843f01def615ull, 0 }, { 0x3378c1af1bb3976eull, 0 }, { 0xc72eb4522f0dde33ull, 0 },
    { 0, 2385636 }, { 0x30670ce0d2aac185ull, 0 }, { 0xcc3ee0ebc8aa9b19ull, 0 },
    { 0xfad9513ce981eaa3ull, 0 }, { 0, 2957693 }, { 0x27cb914f1bcbe975ull, 0 },
    { 0, 5950675 }
};
// Random pixels of 17x13 to 19x15 in every format through the matrices 3, 7, 8 and 11, in the same order.
static const Pin RANDOM[] = {
    { 0x9386bd71c9c1ac58ull, 0 }, { 0x1953ef7ece69814aull, 0 }, { 0xe0d329eb590e27dcull, 0 },
    { 0, 33700 }, { 0xa1ac65d3baa2281cull, 0 }, { 0x65df83f9afbbcbebull, 0 },
    { 0x383b2714ae35f87cull, 0 }, { 0xfc761ca11ebd0802ull, 0 }, { 0x12f49adb91544884ull, 0 },
    { 0xa641c0f348e34306ull, 0 }, { 0x12f49adb91544884ull, 0 }, { 0xa641c0f348e34306ull, 0 },
    { 0x679cbc9fe4496c3full, 0 }, { 0xba04cb29ba0fde2aull, 0 }, { 0x1c15100388e8d5b5ull, 0 },
    { 0xedd0071313c24831ull, 0 }, { 0x14151457a288e4cfull, 0 }, { 0, 6996265 },
    { 0xe1a8a96bb58901d4ull, 0 }, { 0, 8658372 }, { 0x1f56f31bf882c4dfull, 0 },
    { 0, 3416224 }, { 0x9913ad3dc9ff4754ull, 0 }, { 0, 7438661 },
    { 0xd5b7da811751ce8full, 0 }, { 0, 9319522 }, { 0xd5b7da811751ce8full, 0 },
    { 0, 9319522 }, { 0xb6345c994f61aa08ull, 0 }, { 0, 3299184 },
    { 0x63017f3c7273d9bcull, 0 }, { 0, 7040297 }, { 0xbe72ad9d0759448dull, 0 },
    { 0xf491ae094e8e537cull, 0 }, { 0x59f73bd622f81dd4ull, 0 }, { 0xea843c6285e212bcull, 0 },
    { 0x8b6c62974ee390caull, 0 }, { 0, 3504017 }, { 0x989413da1f512f54ull, 0 },
    { 0, 3279751 }, { 0x081191d1f12e3e8full, 0 }, { 0xc955afaee23ace23ull, 0 },
    { 0x081191d1f12e3e8full, 0 }, { 0xc955afaee23ace23ull, 0 }, { 0x9e753a1998a53e50ull, 0 },
    { 0, 3354897 }, { 0x9f688a1d8154a5bcull, 0 }, { 0xa945bf857e43e965ull, 0 },
    { 0x618312f4f9c5332eull, 0 }, { 0, 118902 }, { 0x9dbc27fa7b808325ull, 0 },
    { 0, 145234 }, { 0x03c20e6cd80db10eull, 0 }, { 0x6be77e42c95d5e37ull, 0 },
    { 0x939cc8a65dc3251dull, 0 }, { 0x05f40917332e7ae6ull, 0 }, { 0x91cd2954c6260321ull, 0 },
    { 0x3125bbed7bddeb3aull, 0 }, { 0x91cd2954c6260321ull, 0 }, { 0x3125bbed7bddeb3aull, 0 },
    { 0x61eb090f3feb8ffaull, 0 }, { 0x185d5ff2dff878deull, 0 }, { 0x95df0e9629b57126ull, 0 },
    { 0xb8478d24078b8d14ull, 0 }, { 0x88887b23c7a47697ull, 0 }, { 0, 29458545 },
    { 0xc937314727f96c06ull, 0 }, { 0, 37323204 }, { 0x658f8c0e3cf4cb03ull, 0 },
    { 0, 16031999 }, { 0x4e855ca30639b1bdull, 0 }, { 0, 38668333 },
    { 0xb2d4a751f2d32ab0ull, 0 }, { 0, 36505422 }, { 0xb2d4a751f2d32ab0ull, 0 },
    { 0, 36505422 }, { 0xd26616ab4d46d88full, 0 }, { 0, 14866824 },
    { 0x84e2875ca6ed182full, 0 }, { 0, 37056663 }, { 0x4f6c2de367b6bea7ull, 0 },
    { 0, 14463404 }, { 0x6961d752d40f8806ull, 0 }, { 0xa64b6af5428be51full, 0 },
    { 0x9857d43261050effull, 0 }, { 0, 14751836 }, { 0x46606bf0acbe35bdull, 0 },
    { 0, 13069844 }, { 0xd5c5da8c5a5962b0ull, 0 }, { 0x1f99efe4756d3bd4ull, 0 },
    { 0xd5c5da8c5a5962b0ull, 0 }, { 0x1f99efe4756d3bd4ull, 0 }, { 0x51d4b57a732f88afull, 0 },
    { 0, 14716957 }, { 0x3ffe48aee1f6142full, 0 }, { 0, 12484480 }
};

static void test_images(void) {
    for (size_t i = 0; i < sizeof(RAMP) / sizeof(RAMP[0]); i++) {
        vImage_Buffer s = make(PLANAR16U, 17, 13), d = make(PLANAR16U, 20, 16);
        vImage_PerpsectiveTransform t = matrix(i / 4);
        fill_ramp(&s);
        CHECK(warp(PLANAR16U, &s, &d, &t, i & 1 ? LINEAR : NEAREST, i & 2 ? EXTEND : FILL) == kvImageNoError,
              "ramp %zu", i);
        compare(&d, PLANAR16U, &RAMP[i], "ramp", i);
        free(s.data), free(d.data);
    }
    static const size_t WHICH[] = { 3, 7, 8, 11 };
    for (size_t i = 0; i < sizeof(RANDOM) / sizeof(RANDOM[0]); i++) {
        int f = (int)(i / 16);
        vImage_Buffer s = make(f, 17, 13), d = make(f, 19, 15);
        vImage_PerpsectiveTransform t = matrix(WHICH[i / 4 % 4]);
        fill_random(&s, f);
        CHECK(warp(f, &s, &d, &t, i & 1 ? LINEAR : NEAREST, i & 2 ? EXTEND : FILL) == kvImageNoError, "random %zu", i);
        compare(&d, f, &RANDOM[i], "random", i);
        free(s.data), free(d.data);
    }
}

static void test_errors(void) {
    const vImage_PerpsectiveTransform good = matrix(7), singular = { 0 };
    vImage_PerpsectiveTransform infinite = good, nan = good;
    infinite.tx = INFINITY, nan.a = NAN;
    for (int f = PLANAR8; f <= ARGB16F; f++) {
        const int strict = f == PLANAR8 || f == PLANAR16U;
        vImage_Buffer s = make(f, 17, 13), d = make(f, 15, 11), none = { NULL, 13, 17, s.rowBytes };
        vImage_Buffer noColumns = s, noRows = s, empty = d, flat = d;
        noColumns.width = 0, noRows.height = 0, empty.width = 0, flat.height = 0;
        fill_random(&s, f);
#define RC(expected, ...) do { \
        vImage_Error rc = warp(f, __VA_ARGS__); \
        CHECK(rc == (expected), "format %d: %zd", f, rc); \
    } while (0)
        RC(kvImageNullPointerArgument, NULL, &d, &good, LINEAR, FILL);
        RC(kvImageNullPointerArgument, &s, NULL, &good, LINEAR, FILL);
        RC(kvImageNullPointerArgument, &s, &d, NULL, LINEAR, FILL);
        RC(kvImageNullPointerArgument, &none, &d, &good, LINEAR, FILL | 0x40000000);
        RC(kvImageNullPointerArgument, &s, &none, &good, LINEAR, FILL | 0x40000000);
        RC(kvImageNullPointerArgument, &none, &empty, &good, LINEAR, FILL);
        RC(kvImageNoError, &s, &empty, &good, LINEAR, FILL | 0x40000000);
        RC(kvImageNoError, &s, &flat, &good, LINEAR, FILL);
        RC(kvImageUnknownFlagsBit, &s, &d, &good, LINEAR, FILL | 0x40000000);
        RC(kvImageUnknownFlagsBit, &s, &d, &good, LINEAR, FILL | kvImageLeaveAlphaUnchanged);
        RC(kvImageUnknownFlagsBit, &s, &d, &good, LINEAR, FILL | kvImageHighQualityResampling);
        RC(kvImageUnknownFlagsBit, &s, &d, &good, LINEAR, FILL | kvImageGetTempBufferSize | 0x40000000);
        RC(kvImageUnknownFlagsBit, &noColumns, &d, &good, LINEAR, FILL | 0x40000000);
        RC(kvImageInvalidParameter, &s, &d, &good, 2, FILL);
        RC(kvImageInvalidParameter, &s, &d, &good, -1, FILL);
        RC(kvImageInvalidParameter, &s, &d, &singular, LINEAR, FILL);
        RC(kvImageInvalidParameter, &s, &d, &infinite, LINEAR, FILL);
        RC(kvImageInvalidParameter, &noColumns, &d, &singular, LINEAR, FILL);
        RC(kvImageBufferSizeMismatch, &noColumns, &d, &good, LINEAR, EXTEND);
        RC(kvImageNoError, &s, &d, &good, LINEAR, FILL);
        const uint64_t filled = hash(&d, f);
        const vImage_Flags either[2] = { FILL | EXTEND, kvImageDoNotTile };
        for (int i = 0; i < 2; i++) { // both flags or none: refused, or the background
            memset(d.data, 0x5a, d.height * d.rowBytes);
            RC(strict ? kvImageInvalidParameter : kvImageNoError, &s, &d, &good, LINEAR, either[i]);
            CHECK(strict || hash(&d, f) == filled, "format %d: flags %x", f, (unsigned)either[i]);
        }
        memset(d.data, 0x5a, d.height * d.rowBytes);
        RC(0, &s, &d, &good, LINEAR, FILL | kvImageGetTempBufferSize);
        CHECK(((uint8_t *)d.data)[0] == 0x5a, "format %d: the query wrote", f);
        RC(kvImageNoError, &s, &d, &nan, LINEAR, FILL);
        for (int i = 0; i < 2; i++) { // no source: background everywhere
            memset(d.data, 0x5a, d.height * d.rowBytes);
            RC(kvImageNoError, i ? &noRows : &noColumns, &d, &good, i ? NEAREST : LINEAR, FILL);
            const int c = FORMAT[f].channels - 1;
            const uint32_t back = FORMAT[f].size == 1 ? BACK8[c] :
                                  f == PLANAR16U || f == ARGB16U ? BACK16U[c] : BACK16F[c];
            const uint32_t last = get(&d, f, elements(&d, f) - 1);
            CHECK(last == back, "format %d: %u, not %u", f, last, back);
        }
        free(s.data), free(d.data);
    }
}

int main(void) {
    test_matrix();
    test_images();
    test_errors();
    printf(g_failures ? "%d failures\n" : "all tests passed\n", g_failures);
    return g_failures != 0;
}
