// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests of the vImageAffineWarp functions in vImageScale.c. The pinned results are Apple's, from guest probes G-XM70
// and G-XM74 (macOS vImage called in a Darling guest, arm64 only); the sources are generated as the probes generated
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

static void fill_lcg(const vImage_Buffer *b, int type, size_t channels, int special) {
    uint32_t state = 7;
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
    fill_lcg(&s, FN[f].type, FN[f].channels, special);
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

int main(void) {
    test_data();
    test_types();
    if (g_failures) {
        printf("%d checks failed\n", g_failures);
        return 1;
    }
    puts("PASS vimage_affine");
    return 0;
}
