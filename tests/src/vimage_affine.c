// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests of the vImageAffineWarp functions in vImageScale.c. The pinned results are Apple's, from guest probes G-XM70
// and G-XM74 to G-XM76 (macOS vImage in a Darling guest, arm64 only); the sources are generated as the probes generated
// them. Integer and half results are compared as FNV-1a hashes. Float results differ from Apple's in the last bits of
// the filter weights, so samples are compared with a relative tolerance of 2e-6. Only the pinned cases are known to be
// exact. Not from a probe: the checks named "our choice".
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

enum { FLOAT_MATRIX, DOUBLE_MATRIX, CG_MATRIX };
enum { U8, U16, S16, F32, F16 };
static const size_t SIZE[] = { 1, 2, 2, 4, 2 };

typedef vImage_Error (*Warp)(int family, const vImage_Buffer *s, const vImage_Buffer *d, void *tmp, const double *m,
                             const void *back, vImage_Flags flags);

#define VIA(Family, Transform, name, value) { \
    Transform t; \
    if (m) \
        t = (Transform){ m[0], m[1], m[2], m[3], m[4], m[5] }; \
    return vImageAffineWarp##Family##_##name(s, d, tmp, m ? &t : NULL, value, flags); \
}
#define WITH_CG(name, value) VIA(CG, vImage_CGAffineTransform, name, value)
#define NO_CG(name, value)
#define CALL(name, value, CG) \
    static vImage_Error call_##name(int family, const vImage_Buffer *s, const vImage_Buffer *d, void *tmp, \
                                    const double *m, const void *back, vImage_Flags flags) { \
        if (family == FLOAT_MATRIX) \
            VIA(, vImage_AffineTransform, name, value) \
        if (family == DOUBLE_MATRIX) \
            VIA(D, vImage_AffineTransform_Double, name, value) \
        CG(name, value) \
        return 1; \
    }

CALL(PlanarF, *(const Pixel_F *)back, WITH_CG)
CALL(ARGBFFFF, back, WITH_CG)
CALL(Planar8, *(const Pixel_8 *)back, WITH_CG)
CALL(ARGB8888, back, WITH_CG)
CALL(ARGB16U, back, WITH_CG)
CALL(ARGB16S, back, WITH_CG)
CALL(Planar16F, *(const Pixel_16F *)back, NO_CG)
CALL(CbCr16F, back, NO_CG)
CALL(ARGB16F, back, NO_CG)

enum { PLANARF, FFFF, PLANAR8, ARGB8888, ARGB16U, ARGB16S, PLANAR16F, CBCR16F, ARGB16F, NFN };
static const struct { const char *name; Warp warp; int type; size_t channels; } FN[NFN] = {
    { "PlanarF", call_PlanarF, F32, 1 }, { "ARGBFFFF", call_ARGBFFFF, F32, 4 }, { "Planar8", call_Planar8, U8, 1 },
    { "ARGB8888", call_ARGB8888, U8, 4 }, { "ARGB16U", call_ARGB16U, U16, 4 }, { "ARGB16S", call_ARGB16S, S16, 4 },
    { "Planar16F", call_Planar16F, F16, 1 }, { "CbCr16F", call_CbCr16F, F16, 2 }, { "ARGB16F", call_ARGB16F, F16, 4 },
};
static const char *const FAMILY[] = { "", "D", "CG" };

static size_t pixel_bytes(int f) { return SIZE[FN[f].type] * FN[f].channels; }

static vImage_Buffer make(size_t width, size_t height, size_t pixel, size_t pad) {
    vImage_Buffer b = { NULL, height, width, width * pixel + pad };
    b.data = malloc(height * b.rowBytes + 1);
    if (!b.data)
        exit(2);
    memset(b.data, FILL, height * b.rowBytes);
    return b;
}

static void put(const vImage_Buffer *b, int type, size_t element, size_t y, double value) {
    uint8_t *p = (uint8_t *)b->data + y * b->rowBytes + element * SIZE[type];
    float f = (float)value;
    int32_t i = type == F32 ? 0 : (int32_t)value;
    memcpy(p, type == F32 ? (const void *)&f : (const void *)&i, SIZE[type]); // little endian
}

static uint32_t element(const vImage_Buffer *b, int type, size_t index, size_t y) {
    uint32_t v = 0;
    memcpy(&v, (const uint8_t *)b->data + y * b->rowBytes + index * SIZE[type], SIZE[type]);
    return v;
}

static int padding_kept(const vImage_Buffer *b, size_t pixel) {
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = b->width * pixel; x < b->rowBytes; x++)
            if (((const uint8_t *)b->data)[y * b->rowBytes + x] != FILL)
                return 0;
    return 1;
}

// The probes' hash: FNV-1a over every element as 4 bytes (from their own offset basis).
static uint64_t hash(const vImage_Buffer *b, int f) {
    uint64_t h = 1469598103934665603ull;
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = 0; x < b->width * FN[f].channels; x++) {
            uint32_t v = element(b, FN[f].type, x, y);
            for (int i = 0; i < 4; i++)
                h = (h ^ ((v >> (8 * i)) & 255)) * 0x100000001b3ull;
        }
    CHECK(padding_kept(b, pixel_bytes(f)), "%s: row padding written", FN[f].name);
    return h;
}

static int close_to(uint32_t bits, float expected) {
    float got;
    memcpy(&got, &bits, 4);
    return fabsf(got - expected) <= 2e-6f * fmaxf(1, fabsf(expected));
}

// ---- G-XM70 adata: 67x45 to 71x39, five matrices x (background, edge) x (default, high quality)

// Fills the integer source of one probe seed.
static void fill_shift(const vImage_Buffer *b, int type, size_t channels, uint64_t seed) {
    uint64_t state = 0x9e3779b97f4a7c15ull ^ (seed * 0x2545f4914f6cdd1dull);
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = 0; x < b->width * channels; x++) {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            uint32_t r = (uint32_t)(state >> 16);
            put(b, type, x, y, type == U8 ? r & 255 : (r >> 8) & 65535);
        }
}

static const double ADATA_MATRIX[5][6] = {
    { 0.86602540378443865, 0.5, -0.5, 0.86602540378443865, 20, -5 }, { 0.5, 0.33, -0.33, 0.5, 25.3, 4.7 },
    { 1, 0.11, 0.23, 1, -3.4, 2.1 }, { 1.44, 0, 0, 1.51, 0, 0 }, { 1, 0, 0, 1, 0.3, 0.7 },
};
static const uint8_t BACK8[] = { 191, 64, 128, 255 };
static const uint16_t BACK16U[] = { 49151, 16384, 32768, 65535 };
static const int16_t BACK16S[] = { 24575, -8192, 16384, 32767 };
static const uint64_t ADATA[4][20] = {
    { // Planar8
        0xca6f85caac35b4dbull, 0xa256fb1b5e32b53eull, 0x7eafafe9fad947b4ull, 0x5552ba18f5ce5121ull,
        0xe1f7f9d2131f69dbull, 0xad45e956ffe877caull, 0xcab90b282bf32848ull, 0x4e0acf8750827e7eull,
        0x6f0ff4d027c293bdull, 0xd842adce179f7ef6ull, 0x3ffb044a0f0017adull, 0xbbb4ab9ec3718439ull,
        0x9530ef50b1884c33ull, 0x920caba9cb0b22cdull, 0xc66a0202d799f08cull, 0xb13e01421f816d88ull,
        0x01fcf4828ea80fadull, 0x0f7cde24e0837fcaull, 0x10f7b68dd86f0171ull, 0x5223b4ef953893d9ull,
    },
    { // ARGB8888
        0x2f0b5100b67faf96ull, 0xf118772e13466918ull, 0xb1d38b829fb69106ull, 0x815da29635853a23ull,
        0x713590d59bb63da9ull, 0xbada72aa425ea254ull, 0xb57f1c6613ada6edull, 0x5af86c6d6787bea1ull,
        0x497e2fcc3bf45b40ull, 0xbbd1c88cd820c89aull, 0x8392336955af45e8ull, 0x53bb8a6dc3e5d0c4ull,
        0xc2d91a2cfd43b6e4ull, 0x9cd8670ee72c3fe0ull, 0x4c15a8b97b1958eeull, 0xa13647d071b4b91bull,
        0x6ab92a810f6d33c5ull, 0xcc36b4ccb90032ccull, 0x87ec9694093d5780ull, 0x14c55c8da6fd28c0ull,
    },
    { // ARGB16U
        0x339f43cd2df67428ull, 0x33d5de3d08b0804bull, 0x9927633e3091f1b6ull, 0x5c41142161553cc8ull,
        0x2e519350f616eb15ull, 0x0e2c46b4ad9ca69eull, 0xa61f04740705d635ull, 0x927104b3b3212985ull,
        0xd800c2fb6bd4d851ull, 0x45b1ebea9646216bull, 0xa347c46572a5eaa4ull, 0x31bb6e60db05d50aull,
        0xfd759de0ee81c263ull, 0x468ea6d2d43ee77eull, 0x42ff19da55e4e125ull, 0x907b7ccf7f34a025ull,
        0x89cee0ef80550957ull, 0xb4fa3220702640b7ull, 0x8625bef8abe6bb55ull, 0x02d875b70d8dfec0ull,
    },
    { // ARGB16S
        0x76153c05a5daa723ull, 0x05eac9dc4b8e703eull, 0x2e46a390c37f710eull, 0xae4112a3317f758eull,
        0x97da7ad54a1b6864ull, 0xb633973d515c2da5ull, 0xe6915f2732869526ull, 0x38e99dd841ad6f09ull,
        0x4694f3c8f97a1bdbull, 0x4cebcc968cbf3c4dull, 0xe4077f497b467882ull, 0x928c04f44ff90ee0ull,
        0x2cebf058e2951dd5ull, 0xa66bfb3d77196989ull, 0x5f394095ef14c545ull, 0xf1d7261b3e62a856ull,
        0xacd6268c191c3321ull, 0x63ee1271cf11aff9ull, 0x0311e5d6b8975e03ull, 0x7d44574bc6f06406ull,
    },
};

static void test_data(void) {
    static const int F[] = { PLANAR8, ARGB8888, ARGB16U, ARGB16S };
    static const void *const BACK[] = { BACK8, BACK8, BACK16U, BACK16S };
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < 20; i++) {
            const int f = F[k];
            vImage_Buffer s = make(67, 45, pixel_bytes(f), 0), d = make(71, 39, pixel_bytes(f), PAD);
            fill_shift(&s, FN[f].type, FN[f].channels, 800 + i / 4);
            vImage_Flags flags = kvImageDoNotTile | (i / 2 % 2 ? kvImageHighQualityResampling : 0) |
                                 (i % 2 ? kvImageEdgeExtend : kvImageBackgroundColorFill);
            vImage_Error error = FN[f].warp(FLOAT_MATRIX, &s, &d, NULL, ADATA_MATRIX[i / 4], BACK[k], flags);
            uint64_t h = hash(&d, f);
            CHECK(error == 0 && h == ADATA[k][i], "%s #%d: %ld %016llx", FN[f].name, i, (long)error,
                  (unsigned long long)h);
            free(s.data);
            free(d.data);
        }
}

// ---- G-XM74 types: every entry, 13x11 to 14x12

static void fill_lcg(const vImage_Buffer *b, int type, size_t channels, int special, uint32_t state) {
    size_t perRow = b->width * channels;
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = 0; x < perRow; x++) {
            uint32_t r = state = state * 1664525u + 1013904223u;
            double v = type == U8 ? r >> 24 : type == U16 ? r >> 16 : type == S16 ? (int)(r >> 16) - 32768 :
                       type == F16 ? 0x1400 + (r >> 16) % 0x2c00 : (r >> 8) / 16777216.0;
            if (special && x == (y * channels + y) % perRow)
                v = type == U8 ? 255 : type == U16 ? 65535 : y & 1 ? 32767 : -1; // -1 is what the probe's source held
            put(b, type, x, y, v);
        }
}

static const double TYPES_MATRIX[6] = { 0.9, 0.35, -0.3, 1.15, 1.25, -0.75 };
static const float BACKF[] = { 0.125f, 0.25f, 0.375f, 0.5f };
static const uint8_t TBACK8[] = { 11, 22, 33, 44 };
static const uint16_t TBACK16U[] = { 1111, 2222, 3333, 4444 };
static const int16_t TBACK16S[] = { -1111, 2222, -3333, 4444 };
static const uint16_t TBACKH[] = { 0x3000, 0x3400, 0x3600, 0x3800 };
static const void *const TBACK[NFN] = { BACKF, BACKF, TBACK8, TBACK8, TBACK16U, TBACK16S, TBACKH, TBACKH, TBACKH };

static void types_case(int f, int family, int hq, int special, vImage_Buffer *d) {
    vImage_Buffer s = make(13, 11, pixel_bytes(f), 0);
    *d = make(14, 12, pixel_bytes(f), PAD);
    fill_lcg(&s, FN[f].type, FN[f].channels, special, 7);
    vImage_Error error = FN[f].warp(family, &s, d, NULL, TYPES_MATRIX, TBACK[f],
                                    kvImageDoNotTile | kvImageBackgroundColorFill |
                                    (hq ? kvImageHighQualityResampling : 0));
    CHECK(error == 0, "%s%s: %ld", FAMILY[family], FN[f].name, (long)error);
    free(s.data);
}

static const struct { int f, family, hq, special; uint64_t hash; } HASHES[] = {
    { PLANAR8, FLOAT_MATRIX, 0, 0, 0x171ba148cd4a902aull }, { PLANAR8, FLOAT_MATRIX, 0, 1, 0x1493e96f3711123cull },
    { PLANAR8, FLOAT_MATRIX, 1, 0, 0x590be4bf66398246ull }, { PLANAR8, FLOAT_MATRIX, 1, 1, 0xf1e1d8e921951c75ull },
    { ARGB8888, FLOAT_MATRIX, 0, 0, 0x13820b71d64e27b9ull }, { ARGB8888, FLOAT_MATRIX, 0, 1, 0xfec16e7fb2718497ull },
    { ARGB8888, FLOAT_MATRIX, 1, 0, 0xf67ecb7d3b2a684bull }, { ARGB8888, FLOAT_MATRIX, 1, 1, 0xefa988bd53748144ull },
    { ARGB16U, FLOAT_MATRIX, 0, 0, 0xd012c898e5b9009eull }, { ARGB16U, FLOAT_MATRIX, 0, 1, 0x9649bb7099f2b808ull },
    { ARGB16U, FLOAT_MATRIX, 1, 0, 0xfd8daa2da7d6c271ull }, { ARGB16U, FLOAT_MATRIX, 1, 1, 0x954ca99b3358fb8dull },
    { ARGB16S, FLOAT_MATRIX, 0, 0, 0xbd7e30e818bc94b4ull }, { ARGB16S, FLOAT_MATRIX, 0, 1, 0xc69c136abed6d526ull },
    { ARGB16S, FLOAT_MATRIX, 1, 0, 0xbfa8342e8bb9d063ull }, { ARGB16S, FLOAT_MATRIX, 1, 1, 0x7dfbde9c084d395full },
    { PLANAR16F, FLOAT_MATRIX, 0, 0, 0x98ddbff1639645ffull },
    { PLANAR16F, FLOAT_MATRIX, 1, 0, 0x4c7d40764b79d8a5ull }, { CBCR16F, FLOAT_MATRIX, 0, 0, 0xc56e80dd513281c0ull },
    { CBCR16F, FLOAT_MATRIX, 1, 0, 0x068f3a4932b1e3e6ull }, { ARGB16F, FLOAT_MATRIX, 0, 0, 0x9d7f205df93a4c9dull },
    { ARGB16F, FLOAT_MATRIX, 1, 0, 0x5edc3115d6246be0ull }, { PLANAR8, DOUBLE_MATRIX, 0, 0, 0x171ba148cd4a902aull },
    { PLANAR8, DOUBLE_MATRIX, 0, 1, 0x1493e96f3711123cull }, { PLANAR8, DOUBLE_MATRIX, 1, 0, 0x590be4bf66398246ull },
    { PLANAR8, DOUBLE_MATRIX, 1, 1, 0xf1e1d8e921951c75ull },
    { ARGB8888, DOUBLE_MATRIX, 0, 0, 0x13820b71d64e27b9ull },
    { ARGB8888, DOUBLE_MATRIX, 0, 1, 0xfec16e7fb2718497ull },
    { ARGB8888, DOUBLE_MATRIX, 1, 0, 0xf67ecb7d3b2a684bull },
    { ARGB8888, DOUBLE_MATRIX, 1, 1, 0xefa988bd53748144ull },
    { ARGB16U, DOUBLE_MATRIX, 0, 0, 0xd012c898e5b9009eull }, { ARGB16U, DOUBLE_MATRIX, 0, 1, 0x9649bb7099f2b808ull },
    { ARGB16U, DOUBLE_MATRIX, 1, 0, 0xfd8daa2da7d6c271ull }, { ARGB16U, DOUBLE_MATRIX, 1, 1, 0x954ca99b3358fb8dull },
    { ARGB16S, DOUBLE_MATRIX, 0, 0, 0xbd7e30e818bc94b4ull }, { ARGB16S, DOUBLE_MATRIX, 0, 1, 0xc69c136abed6d526ull },
    { ARGB16S, DOUBLE_MATRIX, 1, 0, 0xbfa8342e8bb9d063ull }, { ARGB16S, DOUBLE_MATRIX, 1, 1, 0x7dfbde9c084d395full },
    { PLANAR16F, DOUBLE_MATRIX, 0, 0, 0x98ddbff1639645ffull },
    { PLANAR16F, DOUBLE_MATRIX, 1, 0, 0x4c7d40764b79d8a5ull },
    { CBCR16F, DOUBLE_MATRIX, 0, 0, 0xc56e80dd513281c0ull }, { CBCR16F, DOUBLE_MATRIX, 1, 0, 0x068f3a4932b1e3e6ull },
    { ARGB16F, DOUBLE_MATRIX, 0, 0, 0x9d7f205df93a4c9dull }, { ARGB16F, DOUBLE_MATRIX, 1, 0, 0x5edc3115d6246be0ull },
    { PLANAR8, CG_MATRIX, 0, 0, 0x171ba148cd4a902aull }, { PLANAR8, CG_MATRIX, 0, 1, 0x1493e96f3711123cull },
    { PLANAR8, CG_MATRIX, 1, 0, 0x590be4bf66398246ull }, { PLANAR8, CG_MATRIX, 1, 1, 0xf1e1d8e921951c75ull },
    { ARGB8888, CG_MATRIX, 0, 0, 0x13820b71d64e27b9ull }, { ARGB8888, CG_MATRIX, 0, 1, 0xfec16e7fb2718497ull },
    { ARGB8888, CG_MATRIX, 1, 0, 0xf67ecb7d3b2a684bull }, { ARGB8888, CG_MATRIX, 1, 1, 0xefa988bd53748144ull },
    { ARGB16U, CG_MATRIX, 0, 0, 0xd012c898e5b9009eull }, { ARGB16U, CG_MATRIX, 0, 1, 0x9649bb7099f2b808ull },
    { ARGB16U, CG_MATRIX, 1, 0, 0xfd8daa2da7d6c271ull }, { ARGB16U, CG_MATRIX, 1, 1, 0x954ca99b3358fb8dull },
    { ARGB16S, CG_MATRIX, 0, 0, 0xbd7e30e818bc94b4ull }, { ARGB16S, CG_MATRIX, 0, 1, 0xc69c136abed6d526ull },
    { ARGB16S, CG_MATRIX, 1, 0, 0xbfa8342e8bb9d063ull }, { ARGB16S, CG_MATRIX, 1, 1, 0x7dfbde9c084d395full },
};
static const struct { int f, family, hq; float v[8]; } FLOATS[] = {
    { PLANARF, FLOAT_MATRIX, 0, {
        0.701598704f, 0.589954615f, 0.548975587f, 0.335792184f, 0.635624349f, 0.212821111f, 0.130503774f,
        0.110259712f, } },
    { PLANARF, FLOAT_MATRIX, 1, {
        0.732581317f, 0.628752947f, 0.561052859f, 0.297653973f, 0.665417373f, 0.198073864f, 0.179806948f,
        0.105045624f, } },
    { FFFF, FLOAT_MATRIX, 0, {
        0.872971535f, 0.500785828f, 0.155516222f, 0.399551779f, 0.172253236f, 0.516773224f, 0.771087945f,
        0.932752013f, } },
    { FFFF, FLOAT_MATRIX, 1, {
        0.865385771f, 0.546873808f, 0.103724599f, 0.382552862f, 0.172769845f, 0.470143259f, 0.726303875f,
        0.982323587f, } },
    { PLANARF, DOUBLE_MATRIX, 0, {
        0.701598704f, 0.589954615f, 0.548975587f, 0.335792184f, 0.635624349f, 0.212821111f, 0.130503774f,
        0.110259712f, } },
    { PLANARF, DOUBLE_MATRIX, 1, {
        0.732581317f, 0.628752947f, 0.561052859f, 0.297653973f, 0.665417373f, 0.198073864f, 0.179806948f,
        0.105045624f, } },
    { FFFF, DOUBLE_MATRIX, 0, {
        0.872971535f, 0.500785828f, 0.155516222f, 0.399551779f, 0.172253236f, 0.516773224f, 0.771087945f,
        0.932752013f, } },
    { FFFF, DOUBLE_MATRIX, 1, {
        0.865385771f, 0.546873808f, 0.103724599f, 0.382552862f, 0.172769845f, 0.470143259f, 0.726303875f,
        0.982323587f, } },
    { PLANARF, CG_MATRIX, 0, {
        0.701598704f, 0.589954615f, 0.548975587f, 0.335792184f, 0.635624349f, 0.212821111f, 0.130503774f,
        0.110259712f, } },
    { PLANARF, CG_MATRIX, 1, {
        0.732581317f, 0.628752947f, 0.561052859f, 0.297653973f, 0.665417373f, 0.198073864f, 0.179806948f,
        0.105045624f, } },
    { FFFF, CG_MATRIX, 0, {
        0.872971535f, 0.500785828f, 0.155516222f, 0.399551779f, 0.172253236f, 0.516773224f, 0.771087945f,
        0.932752013f, } },
    { FFFF, CG_MATRIX, 1, {
        0.865385771f, 0.546873808f, 0.103724599f, 0.382552862f, 0.172769845f, 0.470143259f, 0.726303875f,
        0.982323587f, } },
};

static void test_types(void) {
    for (size_t i = 0; i < sizeof(HASHES) / sizeof(HASHES[0]); i++) {
        vImage_Buffer d;
        types_case(HASHES[i].f, HASHES[i].family, HASHES[i].hq, HASHES[i].special, &d);
        uint64_t h = hash(&d, HASHES[i].f);
        CHECK(h == HASHES[i].hash, "%s%s hq %d special %d: %016llx", FAMILY[HASHES[i].family], FN[HASHES[i].f].name,
              HASHES[i].hq, HASHES[i].special, (unsigned long long)h);
        free(d.data);
    }
    for (size_t i = 0; i < sizeof(FLOATS) / sizeof(FLOATS[0]); i++) {
        vImage_Buffer d;
        const int f = FLOATS[i].f;
        types_case(f, FLOATS[i].family, FLOATS[i].hq, 0, &d);
        for (int k = 0; k < 8; k++) { // 8 elements spread over the image
            size_t n = (size_t)(k * 97 + 5) % (168 * FN[f].channels), row = 14 * FN[f].channels;
            uint32_t bits = element(&d, F32, n % row, n / row);
            CHECK(close_to(bits, FLOATS[i].v[k]), "%s%s hq %d element %zu: %08x", FAMILY[FLOATS[i].family], FN[f].name,
                  FLOATS[i].hq, n, bits);
        }
        free(d.data);
    }
}

// ---- G-XM74 edge (PlanarF): 16x13 to 24x21, matrices about the centres, all edge modes

static const struct { double m[6]; int mode, hq; float v[24]; } EDGE[] = {
    { // a=3 tr=0
        { 1, 0, 0.5, 1, 0.75, 4 }, 1, 0, {
        0.237230599f, 0.740568876f, 0.672969162f, 0.617244184f, 0.411524236f, 0.00714139733f, 0.873658478f,
        0.167195499f, 0.917956829f, 0.875406206f, 0.793396413f, 0.0071414113f, 0.0339234285f, 0.183332831f,
        0.921703577f, 0.112068929f, 0.642659605f, 0.237230599f, 0.691729248f, 0.0749023482f, 0.429045528f,
        0.687822461f, 0.00714142155f, 0.778915942f, } },
    { // a=3 tr=1
        { 1, 0, 0.5, 1, -10.75, -6.25 }, 1, 1, {
        0.0650334805f, 0.913036406f, 0.919115186f, 0.402055204f, 0.959357083f, 0.421923429f, 0.747620642f,
        0.552766442f, 0.913036406f, 0.908325434f, 0.346154541f, 0.857347965f, 0.913036585f, 0.573450506f,
        0.817719996f, 0.891073525f, 0.993673801f, 0.471902549f, 0.913036406f, 0.911323547f, 0.770759344f,
        0.220024794f, 0.421923429f, 0.774028063f, } },
    { // a=4 tr=0
        { 1, 0.5, 0, 1, 4, 0 }, 0, 0, {
        7.0f, 7.0f, 0.19083637f, 0.53245163f, 7.0f, 7.0f, 7.0f, 7.0f, 0.375397474f, 0.721265316f, 0.530622423f, 7.0f,
        2.07269287f, -0.229491383f, 7.0f, 2.23615384f, 5.60028458f, 7.0f, 7.0f, 0.0723501518f, 0.326340944f, 7.0f,
        7.0f, 7.0f, } },
    { // a=4 tr=1
        { 1, 0.5, 0, 1, -7.5, -10.25 }, 1, 0, {
        0.423291206f, 0.900223136f, 0.940087199f, 0.727665305f, 0.474400908f, 0.137688994f, 0.907624006f,
        0.468234003f, 0.797037423f, 0.447117627f, 0.502263606f, 0.0071414113f, 0.913036406f, 0.938887358f,
        0.442539841f, 0.375397503f, 0.336470395f, 0.730387509f, 0.940087199f, 0.962061048f, 0.647953987f,
        0.380078226f, -0.0580789857f, 0.913036466f, } },
    { // a=5 tr=0
        { 0.86602538824081421, 0.5, -0.5, 0.86602538824081421, 8.3217964172363281, 0.87083488702774048 }, 0, 1, {
        6.99828863f, 6.96483898f, 0.212276429f, 0.635894299f, 7.08403111f, 7.02122402f, 6.98014784f, 7.02013111f,
        0.880460799f, 0.677655935f, 7.10688448f, 7.00085592f, -0.873432159f, 0.085696809f, 7.84830046f,
        -0.434408993f, -0.0211923383f, 6.98706961f, 7.08762932f, 0.252525806f, 0.304193914f, 6.95007658f,
        7.16617966f, 6.6919632f, } },
    { // a=5 tr=2
        { 0.86602538824081421, 0.5, -0.5, 0.86602538824081421, 20.821796417236328, 12.620835304260254 }, 1, 1, {
        0.238255948f, 0.812312305f, 0.0270342771f, 0.0304601919f, 0.519485414f, 0.539857805f, 0.165295109f,
        0.161545932f, 0.536713123f, 0.563347518f, 0.573018491f, 0.546986163f, 0.163113147f, 0.180380046f,
        0.192540705f, 0.542209804f, 0.542146504f, 0.239483088f, 0.484622687f, 0.0537130088f, 0.0484566391f,
        0.0435061119f, 0.539855301f, 0.243565604f, } },
    { // a=5 tr=0
        { 0.86602538824081421, 0.5, -0.5, 0.86602538824081421, 8.3217964172363281, 0.87083488702774048 }, 2, 0, {
        6.99999952f, 6.99992132f, 0.223379165f, 0.542396247f, 6.99281979f, 6.9098525f, 6.88852596f, 6.8981185f,
        0.768829048f, 0.639281988f, 7.06442261f, 7.0f, -0.694722831f, 0.15408197f, 7.70990133f, -0.293731093f,
        0.0808280259f, 7.0f, 6.99735498f, 0.25666818f, 0.475702196f, 7.0f, 7.01590395f, 6.95290852f, } },
    { // a=6 tr=0
        { 0, 1, -1, 0, 18.5, 2.5 }, 1, 0, {
        0.913036406f, 0.477398276f, 0.469494075f, 0.536800027f, 0.517251015f, 0.562352657f, 0.607647836f,
        0.610251963f, 0.716965079f, 0.67567724f, 0.788323998f, 0.535468459f, 0.187109038f, 0.417804956f,
        0.094295159f, 0.637223184f, 0.763345718f, 0.902629733f, 0.477398247f, 0.684740543f, 0.345862687f,
        0.910437763f, 0.645038188f, 0.697371662f, } },
    { // a=7 tr=1
        { 1.5, 0, 0, 0.5, -11.5, -3 }, 0, 0, {
        7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f, 7.50318718f, 7.0f, 7.0f, 7.0f, 7.0f, 7.0f,
        3.63591695f, 7.0f, 7.0f, 7.0f, 7.0f, 6.87165737f, 7.0f, 7.0f, } },
    { // a=1 tr=2
        { 0.5, 0, 0, 0.5, 20.5, 19 }, 1, 0, {
        0.185142055f, 0.526679516f, 0.539851367f, 0.539851367f, 0.641448319f, 0.539851367f, 0.622795701f,
        0.539851367f, 0.545753896f, 0.539851367f, 0.539851367f, 0.525532484f, 0.529238522f, 0.539851367f,
        0.539851367f, 0.539190233f, 0.539851367f, 0.185142055f, 0.43991828f, 0.539851367f, 0.539851367f,
        0.539851367f, 0.539851367f, 0.622795701f, } },
    { // a=2 tr=0
        { 2, 0, 0, 2, -4, -2.5 }, 1, 1, {
        0.410183728f, 0.431650072f, 0.845941007f, 0.317967921f, 0.231196925f, 0.700602889f, 0.508392394f,
        0.680408299f, 0.209851861f, 0.352028847f, 0.431760043f, 0.870205462f, 0.662584007f, 0.672971904f,
        0.0848380178f, 0.278823882f, 0.626778185f, 0.591386676f, 0.437162995f, 0.741838813f, 0.594590247f,
        0.718442857f, 0.719587564f, 0.217906907f, } },
    { // a=0 tr=1
        { 1, 0, 0, 1, -7.5, -6.25 }, 1, 0, {
        0.423291206f, 0.913036406f, 0.913036406f, 0.719402134f, 0.962061048f, 0.447117627f, 0.907624006f,
        0.468234003f, 0.913036406f, 0.913036406f, 0.715750694f, 0.867654145f, 0.913036406f, 0.938887358f,
        0.442539841f, 0.900223136f, 0.948505819f, 0.730387509f, 0.913036406f, 0.913036406f, 0.792144239f,
        0.380078226f, 0.447117627f, 0.913036466f, } },
};

static void test_edge(void) {
    vImage_Buffer s = make(16, 13, 4, 0);
    uint32_t state = 3;
    for (size_t y = 0; y < 13; y++)
        for (size_t x = 0; x < 16; x++) {
            state = state * 1664525u + 1013904223u;
            put(&s, F32, x, y, (state >> 8) / 16777216.0);
        }
    const float back = 7;
    for (size_t i = 0; i < sizeof(EDGE) / sizeof(EDGE[0]); i++) {
        static const vImage_Flags MODE[] = { kvImageBackgroundColorFill, kvImageEdgeExtend, kvImageNoFlags };
        vImage_Buffer d = make(24, 21, 4, PAD);
        vImage_Error error = call_PlanarF(FLOAT_MATRIX, &s, &d, NULL, EDGE[i].m, &back,
                                          kvImageDoNotTile | MODE[EDGE[i].mode] |
                                          (EDGE[i].hq ? kvImageHighQualityResampling : 0));
        CHECK(error == 0 && padding_kept(&d, 4), "edge %zu: %ld", i, (long)error);
        for (int k = 0; k < 24; k++) {
            size_t n = (size_t)(k * 89 + 3) % 504;
            uint32_t bits = element(&d, F32, n % 24, n / 24);
            CHECK(close_to(bits, EDGE[i].v[k]), "edge %zu element %zu: %08x", i, n, bits);
        }
        free(d.data);
    }
    free(s.data);
}

// ---- G-XM74 dsweep: a one column ramp scaled vertically at 3:1 and 3:2, where positions fall between two phases

static const struct { int family; unsigned sn, dn; double ty; int row[8]; float v[8]; } TIES[] = {
    { DOUBLE_MATRIX, 303, 101, 0, { 36, 37, 38, 39, 40, 41, 0, 100 },
      { 108.969124f, 111.969116f, 114.969116f, 117.969116f, 120.969116f, 123.969116f, 0.948195398f, 301.026154f } },
    { FLOAT_MATRIX, 303, 101, 0, { 36, 37, 38, 39, 40, 41, 0, 100 },
      { 109.0f, 112.000015f, 115.0f, 118.000008f, 121.0f, 124.000008f, 0.948195398f, 301.051819f } },
    { DOUBLE_MATRIX, 303, 101, 0.3, { 34, 35, 36, 37, 38, 39, 0, 100 },
      { 103.837921f, 106.827637f, 109.801376f, 112.805748f, 115.804794f, 118.804794f, 1.68525124f, 301.569855f } },
    { FLOAT_MATRIX, 303, 101, 0.3, { 34, 35, 36, 37, 38, 39, 0, 100 },
      { 103.835693f, 106.835686f, 109.835678f, 112.835693f, 115.835678f, 118.835678f, 1.68525124f, 301.588043f } },
    { DOUBLE_MATRIX, 153, 102, 0, { 73, 74, 75, 76, 77, 78, 0, 101 },
      { 109.728294f, 111.24025f, 112.728294f, 114.24025f, 115.728294f, 117.240242f, 0.245975077f, 151.743042f } },
    { FLOAT_MATRIX, 153, 102, 0, { 73, 74, 75, 76, 77, 78, 0, 101 },
      { 109.744003f, 111.255989f, 112.744003f, 114.256004f, 115.743996f, 117.255997f, 0.245975077f, 151.754028f } },
    { DOUBLE_MATRIX, 153, 102, 0.3, { 71, 72, 73, 74, 75, 76, 0, 101 },
      { 107.165382f, 108.667336f, 110.146782f, 111.656181f, 113.148529f, 114.655701f, 0.578507483f, 151.949448f } },
    { FLOAT_MATRIX, 153, 102, 0.3, { 71, 72, 73, 74, 75, 76, 0, 101 },
      { 107.164246f, 108.67144f, 110.164253f, 111.671425f, 113.164261f, 114.671432f, 0.578507483f, 151.956863f } },
};

static void test_ties(void) {
    for (size_t i = 0; i < sizeof(TIES) / sizeof(TIES[0]); i++) {
        vImage_Buffer s = make(1, TIES[i].sn, 4, 0), d = make(1, TIES[i].dn, 4, PAD);
        for (size_t y = 0; y < s.height; y++)
            put(&s, F32, 0, y, y);
        const double m[6] = { 1, 0, 0, (double)TIES[i].dn / (double)TIES[i].sn, 0, TIES[i].ty };
        const float back = 0;
        vImage_Error error = call_PlanarF(TIES[i].family, &s, &d, NULL, m, &back,
                                          kvImageEdgeExtend | kvImageDoNotTile);
        CHECK(error == 0, "ties %zu: %ld", i, (long)error);
        for (int k = 0; k < 8; k++) {
            uint32_t bits = element(&d, F32, 0, TIES[i].row[k]);
            float got;
            memcpy(&got, &bits, 4);
            // the probe's tolerance for a ramp of this length: one phase is 0.0156
            CHECK(fabsf(got - TIES[i].v[k]) <= 3e-6f * TIES[i].sn + 1e-5f, "ties %zu row %d: %g", i, TIES[i].row[k], got);
        }
        free(s.data);
        free(d.data);
    }
}

// ---- G-XM70 acoord: rotations and flips of a 6x5 coordinate image into 8x7

static const struct { int k; double m[6]; vImage_Flags flags; uint64_t hash; } FLIPS[] = {
    { 0, { 0, 1, -1, 0, 5, 0 }, 4, 0xd18a0dc29510749full },
    { 0, { 0, 1, -1, 0, 5, 0 }, 8, 0xaac8ba95b38426c3ull },
    { 0, { -1, 0, 0, -1, 6, 5 }, 4, 0x2da8e3b0f134e78full },
    { 0, { -1, 0, 0, -1, 6, 5 }, 8, 0x7f57988bfea1273full },
    { 0, { -1, 0, 0, 1, 6, 0 }, 4, 0x697d29df2f76b98full },
    { 0, { -1, 0, 0, 1, 6, 0 }, 8, 0x237601648dc5a03full },
    { 0, { 1, 0, 0.25, 1, 0, 0 }, 4, 0x0b1ba0f20c7ce50dull },
    { 0, { 1, 0, 0.25, 1, 0, 0 }, 8, 0x76b7fb4f32a6968dull },
    { 1, { 0, 1, -1, 0, 5, 0 }, 4, 0x2c8ceceb301c22abull },
    { 1, { 0, 1, -1, 0, 5, 0 }, 8, 0x5180bfcfbc95256bull },
    { 1, { -1, 0, 0, -1, 6, 5 }, 4, 0x06b498cd529f2eabull },
    { 1, { -1, 0, 0, -1, 6, 5 }, 8, 0xe35d8d3ed2cc9753ull },
    { 1, { -1, 0, 0, 1, 6, 0 }, 4, 0x5caab8695b42cecbull },
    { 1, { -1, 0, 0, 1, 6, 0 }, 8, 0xf8277627ff1d8bd3ull },
    { 1, { 1, 0, 0.25, 1, 0, 0 }, 4, 0x7051b8fef5f64927ull },
    { 1, { 1, 0, 0.25, 1, 0, 0 }, 8, 0xc1d42d82f9545f3eull },
};

static void test_flips(void) {
    static const int F[] = { PLANAR8, ARGB16U };
    static const void *const BACK[] = { BACK8, BACK16U };
    for (size_t i = 0; i < sizeof(FLIPS) / sizeof(FLIPS[0]); i++) {
        const int f = F[FLIPS[i].k];
        vImage_Buffer s = make(6, 5, pixel_bytes(f), 0), d = make(8, 7, pixel_bytes(f), PAD);
        for (size_t y = 0; y < 5; y++)
            for (size_t x = 0; x < 6; x++)
                for (size_t c = 0; c < FN[f].channels; c++)
                    put(&s, FN[f].type, x * FN[f].channels + c, y, (f == PLANAR8 ? 4 : 500) * (1 + x + 8 * y + c));
        vImage_Error error = FN[f].warp(FLOAT_MATRIX, &s, &d, NULL, FLIPS[i].m, BACK[FLIPS[i].k],
                                        kvImageDoNotTile | FLIPS[i].flags);
        uint64_t h = hash(&d, f);
        CHECK(error == 0 && h == FLIPS[i].hash, "flip %zu: %ld %016llx", i, (long)error, (unsigned long long)h);
        free(s.data);
        free(d.data);
    }
}

// ---- G-XM74 warp: a 16x13 ramp or impulse turned about the centres by 45 degrees, where |a| = |b|, and by 80, where
// the axes are exchanged, so that the lines are filtered from their right ends

static void fill_probe(const vImage_Buffer *b, int type, int ramp) {
    for (size_t y = 0; y < 13; y++)
        for (size_t x = 0; x < 16; x++)
            put(b, type, x, y, ramp ? x + 16 * y : x == 11 && y == 4 ? (type == U8 ? 255 : 1) : 0);
}

static void test_warp(void) {
    static const double tie[6] = { 0.707106769, 0.707106769, -0.707106769, 0.707106769, 11.2393398, 0.946951687 };
    static const double mirrored[6] = { 0.173648179, 0.98480773, -0.98480773, 0.173648179, 17.0120659, 1.49282479 };
    static const uint64_t TIE[2] = { 0x234feff933fe8b0cull, 0xe506525e1e41853cull }; // impulse, ramp
    static const size_t AT[8] = { 9, 33, 68, 150, 174, 267, 291, 315 };
    static const float MIRRORED[8] = { -2.32245541f, 3.89426947f, -0.302806169f, 8.92441082f, 10.2211151f,
        0.121866934f, -0.00664936425f, -0.0555010997f };
    const uint8_t back8 = 0;
    const float back = 0;
    for (int ramp = 0; ramp < 2; ramp++) {
        vImage_Buffer s = make(16, 13, 1, 0), d = make(24, 21, 1, PAD);
        fill_probe(&s, U8, ramp);
        vImage_Error error = call_Planar8(FLOAT_MATRIX, &s, &d, NULL, tie, &back8,
                                          kvImageBackgroundColorFill | kvImageDoNotTile);
        uint64_t h = hash(&d, PLANAR8);
        CHECK(error == 0 && h == TIE[ramp], "tie %d: %ld %016llx", ramp, (long)error, (unsigned long long)h);
        free(s.data);
        free(d.data);
    }
    vImage_Buffer s = make(16, 13, 4, 0), d = make(24, 21, 4, PAD);
    fill_probe(&s, F32, 1);
    vImage_Error error = call_PlanarF(FLOAT_MATRIX, &s, &d, NULL, mirrored, &back,
                                      kvImageBackgroundColorFill | kvImageDoNotTile);
    CHECK(error == 0 && padding_kept(&d, 4), "mirrored: %ld", (long)error);
    for (int k = 0; k < 8; k++) {
        uint32_t bits = element(&d, F32, AT[k] % 24, AT[k] / 24);
        CHECK(close_to(bits, MIRRORED[k]), "mirrored element %zu: %08x", AT[k], bits);
    }
    free(s.data);
    free(d.data);
}

// ---- G-XM76 rotaff, G-XM75 flips and G-XM74 warp (the ramp): matrices whose filter has a tap more on one side, so
// that its phase 0 shows from which end the lines are filtered

static const struct {
    size_t srcWidth, srcHeight, width, height;
    uint32_t seed;
    double m[6];
    vImage_Flags flags;
    uint64_t hash;
} DIRECTIONS[] = {
    { 17, 12, 19, 15, 19, { -0.801143587, -0.598472118, 0.598472118, -0.801143587, 12.7188883, 17.3938751 },
      0x4, 0x3c8ea2b5c8f03593ull },
    { 17, 12, 19, 15, 19, { -0.801143587, 0.598472118, -0.598472118, -0.801143587, 19.9005527, 7.21984863 },
      0x4, 0xf2be0255d0297719ull },
    { 17, 12, 19, 15, 19, { -0.801143587, -0.598472118, 0.598472118, -0.801143587, 12.7188883, 17.3938751 },
      0x24, 0x8c71ca7ae9a9fff1ull },
    { 17, 12, 19, 15, 19, { -0.801143587, -0.598472118, 0.598472118, -0.801143587, 12.7188883, 17.3938751 },
      0x28, 0xf0f3e347432a4cdaull },
    { 67, 45, 71, 39, 11, { 0.8, -0.3, 0.3, -2, 2.25, 75.25 },
      0x4, 0x499cb82e0650c88full },
    { 67, 45, 71, 39, 11, { 0.8, -0.3, 0.3, -2, 2.25, 75.25 },
      0x8, 0x3cafe695b91a43bcull },
};
static const struct { double m[6]; vImage_Flags flags; int ramp; size_t at[8]; float v[8]; } FLOAT_DIRECTIONS[] = {
    { { 0.540302277, -0.841470957, 0.841470957, 0.540302277, -0.141395509, 11.4106894 }, 0x4, 0,
      { 44, 53, 63, 118, 137, 201, 211, 275 },
      { 0.452604979f, 0.139366493f, 0.275228918f, 0.705480039f,
        0.421201229f, 0.38864845f, 0.132150128f, 0.528399289f } },
    { { -0.801143587, -0.598472118, 0.598472118, -0.801143587, 12.7188883, 17.3938751 }, 0x4, 0,
      { 117, 136, 159, 178, 201, 220, 254, 273 },
      { 0.780304611f, 0.418643355f, 0.564383686f, 0.728083849f,
        0.372432083f, 0.380449891f, 0.747427702f, 0.791853607f } },
    { { -0.801143587, 0.598472118, -0.598472118, -0.801143587, 19.9005527, 7.21984863 }, 0x28, 0,
      { 74, 108, 142, 169, 176, 203, 237, 271 },
      { 0.713007033f, 0.00514459517f, 0.482411712f, 0.541991651f,
        0.292592168f, 0.301834941f, 0.0696380511f, -0.0260550156f } },
    { { 0.75, 0, 0, -1.25, 6, 18.625 }, 0x24, 1,
      { 73, 94, 97, 118, 121, 142, 145, 166 },
      { 0.102105819f, 0.0f, 0.0795583054f, 0.0f,
        0.0764480084f, 0.0f, 0.0725087523f, 0.0f } },
};

static void test_direction(void) {
    for (size_t i = 0; i < sizeof(DIRECTIONS) / sizeof(DIRECTIONS[0]); i++) {
        vImage_Buffer s = make(DIRECTIONS[i].srcWidth, DIRECTIONS[i].srcHeight, 1, 0);
        vImage_Buffer d = make(DIRECTIONS[i].width, DIRECTIONS[i].height, 1, PAD);
        fill_lcg(&s, U8, 1, 0, DIRECTIONS[i].seed);
        vImage_Error error = call_Planar8(FLOAT_MATRIX, &s, &d, NULL, DIRECTIONS[i].m, TBACK8,
                                          kvImageDoNotTile | DIRECTIONS[i].flags);
        uint64_t h = hash(&d, PLANAR8);
        CHECK(error == 0 && h == DIRECTIONS[i].hash, "direction %zu: %ld %016llx", i, (long)error,
              (unsigned long long)h);
        free(s.data);
        free(d.data);
    }
    for (size_t i = 0; i < sizeof(FLOAT_DIRECTIONS) / sizeof(FLOAT_DIRECTIONS[0]); i++) {
        const int ramp = FLOAT_DIRECTIONS[i].ramp;
        const size_t width = ramp ? 24 : 19;
        const float back = ramp ? 0 : BACKF[0];
        vImage_Buffer s = ramp ? make(16, 13, 4, 0) : make(17, 12, 4, 0), d = make(width, ramp ? 21 : 15, 4, PAD);
        if (ramp)
            fill_probe(&s, F32, 1);
        else
            fill_lcg(&s, F32, 1, 0, 19);
        vImage_Error error = call_PlanarF(FLOAT_MATRIX, &s, &d, NULL, FLOAT_DIRECTIONS[i].m, &back,
                                          kvImageDoNotTile | FLOAT_DIRECTIONS[i].flags);
        CHECK(error == 0 && padding_kept(&d, 4), "float direction %zu: %ld", i, (long)error);
        for (int k = 0; k < 8; k++) {
            const size_t at = FLOAT_DIRECTIONS[i].at[k];
            uint32_t bits = element(&d, F32, at % width, at / width);
            CHECK(close_to(bits, FLOAT_DIRECTIONS[i].v[k]), "float direction %zu, element %zu: %08x", i, at, bits);
        }
        free(s.data);
        free(d.data);
    }
}

// ---- G-XM70 anan: a NaN in the middle of a 9x9 image. The identity copies the image, NaN and all; half a pixel
// across spreads the NaN along its row only; a scale of .5 spreads it over columns 0 to 4 of rows 1 to 8.

static void test_nan(void) {
    static const int F[] = { PLANARF, PLANAR16F };
    static const double m[3][6] = { { 1, 0, 0, 1, 0, 0 }, { 1, 0, 0, 1, 0.5, 0 }, { 0.5, 0, 0, 0.5, 0, 0 } };
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 3; i++) {
            const int f = F[k], type = FN[f].type;
            const uint32_t nan = type == F16 ? 0x7e00 : 0x7fc00000, exponent = type == F16 ? 0x7c00 : 0x7f800000;
            vImage_Buffer s = make(9, 9, pixel_bytes(f), 0), d = make(9, 9, pixel_bytes(f), PAD);
            for (size_t y = 0; y < 9; y++)
                for (size_t x = 0; x < 9; x++) {
                    const float value = (1 + x + 8 * y) / 64.0f;
                    uint32_t bits;
                    memcpy(&bits, &value, 4);
                    if (type == F16)
                        bits = (bits - (112u << 23)) >> 13; // exact for these values
                    if (x == 4 && y == 4)
                        bits = nan;
                    memcpy((uint8_t *)s.data + y * s.rowBytes + x * SIZE[type], &bits, SIZE[type]);
                }
            vImage_Error error = FN[f].warp(FLOAT_MATRIX, &s, &d, NULL, m[i], TBACK[f],
                                            kvImageBackgroundColorFill | kvImageDoNotTile);
            CHECK(error == 0 && padding_kept(&d, pixel_bytes(f)), "%s nan %d: %ld", FN[f].name, i, (long)error);
            for (size_t n = 0; n < 81; n++) {
                const uint32_t bits = element(&d, type, n % 9, n / 9);
                const int spread = i == 2 ? n >= 9 && n % 9 <= 4 : i ? n >= 38 && n <= 43 : n == 40;
                CHECK(((bits & exponent) == exponent) == spread && (i || bits == element(&s, type, n % 9, n / 9)),
                      "%s nan %d element %zu: %08x", FN[f].name, i, n, bits);
            }
            free(s.data);
            free(d.data);
        }
}

// ---- errors, singular and non-finite matrices, flags, in place use

static int untouched(const vImage_Buffer *b) {
    for (size_t i = 0; i < b->height * b->rowBytes; i++)
        if (((const uint8_t *)b->data)[i] != FILL)
            return 0;
    return 1;
}

// Whether every pixel is the background; float values may differ in the last bits, as filtered ones do.
static int filled(const vImage_Buffer *b, int f) {
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = 0; x < b->width * FN[f].channels; x++) {
            const size_t c = x % FN[f].channels;
            const uint32_t got = element(b, FN[f].type, x, y);
            if (FN[f].type == F32 ? !close_to(got, ((const float *)TBACK[f])[c]) :
                memcmp(&got, (const uint8_t *)TBACK[f] + c * SIZE[FN[f].type], SIZE[FN[f].type]))
                return 0;
        }
    return padding_kept(b, pixel_bytes(f));
}

// One call with an 8x8 source and destination; the destination is checked against `want`: 0 untouched, 1 filled with
// the background, 2 anything but its padding.
static void expect(int line, int f, int family, const double *m, size_t srcWidth, vImage_Flags flags,
                   vImage_Error error, int want) {
    vImage_Buffer s = make(8, 8, pixel_bytes(f), 0), d = make(8, 8, pixel_bytes(f), PAD);
    fill_lcg(&s, FN[f].type, FN[f].channels, 0, 7);
    s.width = srcWidth;
    vImage_Error got = FN[f].warp(family, &s, &d, NULL, m, TBACK[f], flags);
    int ok = want == 0 ? untouched(&d) : want == 1 ? filled(&d, f) :
             padding_kept(&d, pixel_bytes(f));
    CHECK(got == error && ok, "from line %d, %s%s: %ld, destination %s", line, FAMILY[family], FN[f].name, (long)got,
          ok ? "as expected" : "wrong");
    free(s.data);
    free(d.data);
}

static void test_errors(void) {
    static const double id[6] = { 1, 0, 0, 1, 0.5, 0.5 }, zero[6] = { 0 };
    static const double nan_a[6] = { NAN, 0, 0, 1, 0, 0 }, inf_tx[6] = { 1, 0, 0, 1, INFINITY, 0 };
    static const double huge_tx[6] = { 1, 0, 0, 1, 1e9, 0 }, inf_a[6] = { INFINITY, 0, 0, 1, 0, 0 };
    static const double huge_d[6] = { 1, 0, 0, 1e30, 0, 0 }, tiny_a[6] = { 1e-30, 0, 0, 1, 0, 0 };
    static const double rank_one[6] = { 0.1, 0.3, 0.3, 0.9, 0, 0 };
    const vImage_Flags fill = kvImageBackgroundColorFill, edge = kvImageEdgeExtend;
    for (int f = 0; f < NFN; f++)
        for (int family = 0; family < (FN[f].type == F16 ? 2 : 3); family++) {
            const vImage_Error refused = FN[f].type == F16 ? kvImageUnknownFlagsBit : 0;
            expect(__LINE__, f, family, id, 8, edge, 0, 2);
            expect(__LINE__, f, family, id, 0, edge, kvImageBufferSizeMismatch, 0);
            expect(__LINE__, f, family, id, 0, fill, 0, 1);
            expect(__LINE__, f, family, zero, 8, fill, 0, 1);
            expect(__LINE__, f, family, zero, 8, edge, kvImageInvalidParameter, 0);
            // our choice: within float rounding of singular
            expect(__LINE__, f, family, rank_one, 8, fill, 0, 1);
            expect(__LINE__, f, family, rank_one, 8, edge, kvImageInvalidParameter, 0);
            expect(__LINE__, f, family, nan_a, 8, fill, kvImageInvalidParameter, 0);
            expect(__LINE__, f, family, nan_a, 8, edge, kvImageInvalidParameter, 0);
            expect(__LINE__, f, family, inf_tx, 8, fill, 0, 1);
            expect(__LINE__, f, family, huge_tx, 8, fill, 0, 1);
            expect(__LINE__, f, family, id, 8, edge | kvImageTruncateKernel, refused, refused ? 0 : 2);
            expect(__LINE__, f, family, id, 8, edge | kvImageLeaveAlphaUnchanged, refused, refused ? 0 : 2);
            expect(__LINE__, f, family, id, 8, edge | 0x40000000, refused, refused ? 0 : 2);
            expect(__LINE__, f, family, id, 0, edge | 0x40000000, refused ? refused : kvImageBufferSizeMismatch, 0);

            vImage_Buffer s = make(8, 8, pixel_bytes(f), 0), d = make(8, 8, pixel_bytes(f), 0), none = d, empty = d;
            const void *back = TBACK[f];
            none.data = NULL;
            empty.width = 0;
            const Warp warp = FN[f].warp;
            vImage_Error size = warp(family, &s, &d, NULL, id, back, edge | kvImageGetTempBufferSize);
            CHECK(size > 0 && untouched(&d), "%s%s temp size %ld", FAMILY[family], FN[f].name, (long)size);
            CHECK(warp(family, &s, &empty, NULL, id, back, edge | 0x40000000) == 0 && untouched(&d), "empty");
            CHECK(warp(family, &none, &d, NULL, id, back, edge | 0x40000000) == kvImageNullPointerArgument, "no src");
            CHECK(warp(family, &s, &none, NULL, id, back, edge | 0x40000000) == kvImageNullPointerArgument, "no dst");
            // Our choice where macOS crashes: NULL buffers and a NULL float matrix. A NULL D or CG matrix gives this
            // error in macOS too (G-XM74 errs).
            CHECK(warp(family, NULL, &d, NULL, id, back, edge) == kvImageNullPointerArgument, "NULL source");
            CHECK(warp(family, &s, NULL, NULL, id, back, edge) == kvImageNullPointerArgument, "NULL destination");
            CHECK(warp(family, &s, &d, NULL, NULL, back, edge) == kvImageNullPointerArgument && untouched(&d),
                  "NULL matrix");
            free(s.data);
            free(d.data);
        }
    // our choice
    expect(__LINE__, PLANAR8, DOUBLE_MATRIX, inf_a, 8, edge, kvImageInvalidParameter, 0);
    expect(__LINE__, PLANAR8, DOUBLE_MATRIX, huge_d, 8, edge, kvImageInvalidParameter, 0);
    expect(__LINE__, PLANAR8, DOUBLE_MATRIX, tiny_a, 8, edge, kvImageMemoryAllocationError, 0);
}

// The source and the destination may be one buffer.
static void test_in_place(void) {
    for (int f = 0; f < NFN; f++)
        for (int i = 0; i < 5; i++) {
            vImage_Buffer s = make(31, 17, pixel_bytes(f), PAD), d = make(31, 17, pixel_bytes(f), PAD);
            fill_lcg(&s, FN[f].type, FN[f].channels, 0, 7);
            const void *back = TBACK[f];
            const vImage_Flags flags = kvImageEdgeExtend | kvImageDoNotTile;
            vImage_Error apart = FN[f].warp(FLOAT_MATRIX, &s, &d, NULL, ADATA_MATRIX[i], back, flags);
            vImage_Error same = FN[f].warp(FLOAT_MATRIX, &s, &s, NULL, ADATA_MATRIX[i], back, flags);
            CHECK(apart == 0 && same == 0 && !memcmp(s.data, d.data, 17 * d.rowBytes), "%s #%d in place", FN[f].name, i);
            free(s.data);
            free(d.data);
        }
}

int main(void) {
    test_data();
    test_types();
    test_edge();
    test_ties();
    test_flips();
    test_warp();
    test_direction();
    test_nan();
    test_errors();
    test_in_place();
    if (g_failures) {
        printf("%d checks failed\n", g_failures);
        return 1;
    }
    puts("PASS vimage_affine");
    return 0;
}
