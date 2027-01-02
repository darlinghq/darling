// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's alpha blend functions. The pins come from guest probe G-XM65 (Apple's library on arm64): inputs
// are regenerated with the probe's generator and the outputs compared by its FNV hashes. In float results every NaN is
// replaced by one payload first, because C leaves the choice between two NaN operands to the compiler; a transcription
// that reproduces Apple's unreplaced hashes supplied those pins. Marker: vimage_alpha_blend_7c4e.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

static int g_failures;
static const char *g_name = "";

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s line %d: %s\n", g_name, __LINE__, #cond); g_failures++; } } while (0)

enum { UNP, PRE, CONST, N2P, PERM, MODES };
enum { T8, TF };
enum { UNIT, PREM, WILD };

typedef struct { Pixel_8 k8; Pixel_F kf; const uint8_t *map; bool opaque; } Params;
typedef vImage_Error (*Call)(const vImage_Buffer *const *b, const Params *p, vImage_Flags flags);
// sources; channels; alphaAt is the alpha element of a 4-channel pixel
typedef struct { const char *name; int op, type, sources, channels, alphaAt; Call call; } Function;

#define WRAP(name, ...) static vImage_Error call_##name(const vImage_Buffer *const *b, const Params *p, vImage_Flags f) { (void)p; return vImage##name(__VA_ARGS__); }
#define PLAIN_2(name) WRAP(name, b[0], b[1], b[2], f)
#define PLAIN_3(name) WRAP(name, b[0], b[1], b[2], b[3], f)
#define PLAIN_5(name) WRAP(name, b[0], b[1], b[2], b[3], b[4], b[5], f)

PLAIN_5(AlphaBlend_Planar8)
PLAIN_5(AlphaBlend_PlanarF)
PLAIN_2(AlphaBlend_ARGB8888)
PLAIN_2(AlphaBlend_ARGBFFFF)
PLAIN_3(PremultipliedAlphaBlend_Planar8)
PLAIN_3(PremultipliedAlphaBlend_PlanarF)
PLAIN_2(PremultipliedAlphaBlend_ARGB8888)
PLAIN_2(PremultipliedAlphaBlend_ARGBFFFF)
PLAIN_2(PremultipliedAlphaBlend_BGRAFFFF)
WRAP(PremultipliedConstAlphaBlend_Planar8, b[0], p->k8, b[1], b[2], b[3], f)
WRAP(PremultipliedConstAlphaBlend_PlanarF, b[0], p->kf, b[1], b[2], b[3], f)
WRAP(PremultipliedConstAlphaBlend_ARGB8888, b[0], p->k8, b[1], b[2], f)
WRAP(PremultipliedConstAlphaBlend_ARGBFFFF, b[0], p->kf, b[1], b[2], f)
PLAIN_3(AlphaBlend_NonpremultipliedToPremultiplied_Planar8)
PLAIN_3(AlphaBlend_NonpremultipliedToPremultiplied_PlanarF)
PLAIN_2(AlphaBlend_NonpremultipliedToPremultiplied_ARGB8888)
PLAIN_2(AlphaBlend_NonpremultipliedToPremultiplied_ARGBFFFF)
WRAP(PremultipliedAlphaBlendWithPermute_ARGB8888, b[0], b[1], b[2], p->map, p->opaque, f)
WRAP(PremultipliedAlphaBlendWithPermute_RGBA8888, b[0], b[1], b[2], p->map, p->opaque, f)
PLAIN_2(PremultipliedAlphaBlendMultiply_RGBA8888)
PLAIN_2(PremultipliedAlphaBlendScreen_RGBA8888)
PLAIN_2(PremultipliedAlphaBlendDarken_RGBA8888)
PLAIN_2(PremultipliedAlphaBlendLighten_RGBA8888)

#define FN(name, op, type, sources, channels, alphaAt) { #name, op, type, sources, channels, alphaAt, call_##name }
// the pins index this table
static const Function FUNCTIONS[] = {
    FN(AlphaBlend_Planar8, UNP, T8, 5, 1, 0),
    FN(AlphaBlend_PlanarF, UNP, TF, 5, 1, 0),
    FN(AlphaBlend_ARGB8888, UNP, T8, 2, 4, 0),
    FN(AlphaBlend_ARGBFFFF, UNP, TF, 2, 4, 0),
    FN(PremultipliedAlphaBlend_Planar8, PRE, T8, 3, 1, 0),
    FN(PremultipliedAlphaBlend_PlanarF, PRE, TF, 3, 1, 0),
    FN(PremultipliedAlphaBlend_ARGB8888, PRE, T8, 2, 4, 0),
    FN(PremultipliedAlphaBlend_ARGBFFFF, PRE, TF, 2, 4, 0),
    FN(PremultipliedAlphaBlend_BGRAFFFF, PRE, TF, 2, 4, 3),
    FN(PremultipliedConstAlphaBlend_Planar8, CONST, T8, 3, 1, 0),
    FN(PremultipliedConstAlphaBlend_PlanarF, CONST, TF, 3, 1, 0),
    FN(PremultipliedConstAlphaBlend_ARGB8888, CONST, T8, 2, 4, 0),
    FN(PremultipliedConstAlphaBlend_ARGBFFFF, CONST, TF, 2, 4, 0),
    FN(AlphaBlend_NonpremultipliedToPremultiplied_Planar8, N2P, T8, 3, 1, 0),
    FN(AlphaBlend_NonpremultipliedToPremultiplied_PlanarF, N2P, TF, 3, 1, 0),
    FN(AlphaBlend_NonpremultipliedToPremultiplied_ARGB8888, N2P, T8, 2, 4, 0),
    FN(AlphaBlend_NonpremultipliedToPremultiplied_ARGBFFFF, N2P, TF, 2, 4, 0),
    FN(PremultipliedAlphaBlendWithPermute_ARGB8888, PERM, T8, 2, 4, 0),
    FN(PremultipliedAlphaBlendWithPermute_RGBA8888, PERM, T8, 2, 4, 3),
    FN(PremultipliedAlphaBlendMultiply_RGBA8888, MODES, T8, 2, 4, 3),
    FN(PremultipliedAlphaBlendScreen_RGBA8888, MODES, T8, 2, 4, 3),
    FN(PremultipliedAlphaBlendDarken_RGBA8888, MODES, T8, 2, 4, 3),
    FN(PremultipliedAlphaBlendLighten_RGBA8888, MODES, T8, 2, 4, 3),
};

// ---- the probe's generator

static uint64_t rs;
static void seed(uint64_t s) { rs = 0x9e3779b97f4a7c15ULL ^ (s * 0x2545f4914f6cdd1dULL); }
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)(rs >> 16); }
static float u2f(uint32_t u) { float x; memcpy(&x, &u, 4); return x; }
static uint32_t f2u(float x) { uint32_t u; memcpy(&u, &x, 4); return u; }

static const uint32_t SPECIAL[] = { 0x7fc00001, 0x7fa00002, 0xffc00003, 0x7f800000, 0xff800000, 0x80000000, 0,
                                    0x3f800000, 0xbf000000, 0x40200000, 0x00000001, 0x7f7fffff };

static uint32_t value(int type, int mode) {
    uint32_t r = rnd();
    if (type == T8)
        return mode != WILD && r % 8 == 0 ? (r & 256 ? 255 : 0) : r & 255;
    if (mode == WILD)
        return r % 2 ? SPECIAL[(r >> 3) % 12] : f2u((float)((r >> 8) % 4001) / 1000 - 2);
    return r % 8 == 0 ? f2u(r & 256 ? 1 : 0) : f2u((float)(r >> 8) / 16777216.0f);
}

static size_t size_of(const Function *f) { return f->type == TF ? 4 : 1; }

static uint32_t get(const vImage_Buffer *b, const Function *f, size_t x, size_t y, int c) {
    uint32_t v = 0;
    memcpy(&v, (uint8_t *)b->data + y * b->rowBytes + (x * f->channels + c) * size_of(f), size_of(f));
    return v;
}

static void put(const vImage_Buffer *b, const Function *f, size_t x, size_t y, int c, uint32_t v) {
    memcpy((uint8_t *)b->data + y * b->rowBytes + (x * f->channels + c) * size_of(f), &v, size_of(f));
}

// Allocates the sources and the destination (b[f->sources]); rowBytes is padded and exactly allocated.
static void make(const Function *f, vImage_Buffer *b, size_t width, size_t height, size_t pad) {
    for (int i = 0; i <= f->sources; i++) {
        size_t rowBytes = (width * f->channels + pad) * size_of(f);
        b[i] = (vImage_Buffer){ calloc(height, rowBytes), height, width, rowBytes };
    }
}

static void release(const Function *f, vImage_Buffer *b) {
    for (int i = 0; i <= f->sources; i++)
        free(b[i].data);
}

// Random sources; for PREM each colour is limited by the alpha the probe pairs it with.
static void fill(const Function *f, const vImage_Buffer *b, int mode) {
    size_t width = b[0].width, height = b[0].height;
    for (int i = 0; i < f->sources; i++)
        for (size_t y = 0; y < height; y++)
            for (size_t x = 0; x < width; x++)
                for (int c = 0; c < f->channels; c++)
                    put(&b[i], f, x, y, c, value(f->type, mode));
    if (mode != PREM)
        return;
    for (int i = 0; i < f->sources; i++) {
        int plane = -1;
        if (f->channels == 1) {
            if (i == 0) plane = 1;
            if (i == 2 && f->op == UNP) plane = 3;
            if (plane < 0) continue;
        }
        for (size_t y = 0; y < height; y++)
            for (size_t x = 0; x < width; x++)
                for (int c = 0; c < f->channels; c++) {
                    if (f->channels == 4 && c == f->alphaAt) continue;
                    uint32_t a = plane >= 0 ? get(&b[plane], f, x, y, 0) : get(&b[i], f, x, y, f->alphaAt);
                    uint32_t v = get(&b[i], f, x, y, c);
                    put(&b[i], f, x, y, c, f->type == T8 ? v * a / 255 : f2u(u2f(v) * u2f(a)));
                }
    }
}

// The planar unpremultiplied blends take the composite alpha as their fifth source.
static void composite_alpha(const Function *f, const vImage_Buffer *b) {
    if (f->op != UNP || f->channels != 1)
        return;
    for (size_t y = 0; y < b[4].height; y++)
        for (size_t x = 0; x < b[4].width; x++) {
            uint32_t a = get(&b[1], f, x, y, 0), bottom = get(&b[3], f, x, y, 0);
            put(&b[4], f, x, y, 0, f->type == T8 ? a + ((255 - a) * bottom + 127) / 255
                                                  : f2u(u2f(a) + (1 - u2f(a)) * u2f(bottom)));
        }
}

static const uint32_t CONSTANT_F[] = { 0x3f400000, 0, 0x3f800000, 0x3fc00000, 0xbe800000, 0x7fc00000, 0x3f000000 };
static const Pixel_8 CONSTANT_8[] = { 200, 0, 1, 127, 128, 254, 255 };
static const uint8_t MAPS[][4] = { { 0, 1, 2, 3 }, { 3, 0, 1, 2 }, { 3, 2, 1, 0 }, { 1, 2, 3, 0 }, { 2, 2, 0, 1 } };

static int variants(const Function *f) { return f->op == CONST ? 7 : f->op == PERM ? 10 : 1; }

static Params params(const Function *f, int v) {
    Params p = { 200, 0.75f, MAPS[0], false };
    if (f->op == CONST) p.k8 = CONSTANT_8[v], p.kf = u2f(CONSTANT_F[v]);
    if (f->op == PERM) p.map = MAPS[v / 2], p.opaque = v & 1;
    return p;
}

// ---- the pins: the probe's data cases (67x16 or all 256x256 pairs) and width cases (widths 1 to 20 and 131)

typedef struct { int function, isWidth, index; uint64_t colour, alpha; } Pin;
static const Pin PINS[] = {
    { 0, 0, 0, 0xc29de015507a4c51ULL, 0 }, { 0, 0, 1, 0xa017704de8bacb19ULL, 0 },
    { 0, 0, 2, 0xe97c389652fac5eeULL, 0 }, { 0, 0, 3, 0x0328d69e14321342ULL, 0 },
    { 0, 0, 4, 0x3ae73345962275a2ULL, 0 }, { 0, 1, 0, 0x0e1537b0148fd0c5ULL, 0 },
    { 0, 1, 1, 0x38dc4d72896ecbaaULL, 0 }, { 2, 0, 0, 0x258cd1a0c4061b04ULL, 0xbed32f15b7796566ULL },
    { 2, 0, 1, 0x3c3422f38a09c15cULL, 0xd384b5013aa4e563ULL }, { 2, 0, 2, 0x860f4c501e34c394ULL, 0x99f4ebabef63355fULL },
    { 2, 0, 3, 0xec95eb1493c82429ULL, 0xb6b9fccc21e17156ULL }, { 2, 1, 0, 0x3e6ab084aa370867ULL, 0x6a17d11b796829b4ULL },
    { 2, 1, 1, 0x14eb0e3ef71db6c6ULL, 0xfab78fa9a5e17734ULL }, { 4, 0, 0, 0x22a91007846c5415ULL, 0 },
    { 4, 0, 1, 0x5611c02b313dfe38ULL, 0 }, { 4, 0, 2, 0x98041cf3da42fcd1ULL, 0 },
    { 4, 0, 3, 0x2fe103c22a699473ULL, 0 }, { 4, 1, 0, 0x8b0127273b7c62acULL, 0 },
    { 4, 1, 1, 0xd4233ff822f96a8fULL, 0 }, { 5, 0, 0, 0xa2e65f1b654653e0ULL, 0 },
    { 5, 0, 1, 0xe6da171ea1fceea6ULL, 0 }, { 5, 0, 2, 0x9b32282c4ebece26ULL, 0 },
    { 5, 1, 0, 0x87b31070bcc427cdULL, 0 }, { 5, 1, 1, 0xe169af17ad2ce306ULL, 0 },
    { 6, 0, 0, 0xe468c5b4028e4d68ULL, 0xbed32f15b7796566ULL }, { 6, 0, 1, 0xa98b1ae8e76ed932ULL, 0xd384b5013aa4e563ULL },
    { 6, 0, 2, 0x507730fa275e8fc2ULL, 0x99f4ebabef63355fULL }, { 6, 0, 3, 0xe8b4a5ad35bf2f4bULL, 0xb6b9fccc21e17156ULL },
    { 6, 1, 0, 0xee7b2e500c227eb1ULL, 0x6a17d11b796829b4ULL }, { 6, 1, 1, 0xfbfd5b486950d88eULL, 0xfab78fa9a5e17734ULL },
    { 7, 0, 0, 0xdcf4bb59c94addceULL, 0x933bb0aa6a4bfd22ULL }, { 7, 0, 1, 0xdb86c737b9a3a5f7ULL, 0x19ab319a4150aa12ULL },
    { 7, 0, 2, 0x6211f58bb3a18cfaULL, 0x999f56e8e03b69d8ULL }, { 7, 1, 0, 0xc3591d276e46992bULL, 0xcb638e29d6759e69ULL },
    { 7, 1, 1, 0x48c13c531ea0c263ULL, 0x4b5343807c957cbcULL }, { 8, 0, 0, 0xb06fe7bed8a01ef8ULL, 0x3fcc22e399fb55afULL },
    { 8, 0, 1, 0xefbdfb219e156e58ULL, 0xae36486d2f10491fULL }, { 8, 0, 2, 0xa17a5ed4244f81a9ULL, 0x02568e2de27ab956ULL },
    { 8, 1, 0, 0x9840f11f856d96f9ULL, 0x4243cb3fc8ec5ef0ULL }, { 8, 1, 1, 0x6dafbba444cfa1a2ULL, 0x904730a679cfff8aULL },
    { 9, 0, 0, 0x0703df5035f39aceULL, 0 }, { 9, 0, 1, 0x80d244b549e7fd45ULL, 0 },
    { 9, 0, 2, 0xb65bece5d7a904b5ULL, 0 }, { 9, 0, 3, 0x8fab27c74c455bbdULL, 0 },
    { 9, 0, 4, 0xddc7adafa39c9551ULL, 0 }, { 9, 0, 5, 0x6383cb46abea8922ULL, 0 },
    { 9, 0, 6, 0xb9b2f59803eb0f8eULL, 0 }, { 9, 0, 7, 0x0c8050d8457732e1ULL, 0 },
    { 9, 0, 8, 0x197ca3a0c40f28dcULL, 0 }, { 9, 0, 9, 0xdda136d1ffe6b7ebULL, 0 },
    { 9, 0, 10, 0x157eefeb7f39ec35ULL, 0 }, { 9, 0, 11, 0x77d8e4dd7f9ec90cULL, 0 },
    { 9, 0, 12, 0xe75fc4dc3b92666eULL, 0 }, { 9, 0, 13, 0x105bc37956ec4ca7ULL, 0 },
    { 9, 0, 14, 0x8d8af7baffbe49c9ULL, 0 }, { 9, 0, 15, 0x0ea17edcc186b863ULL, 0 },
    { 9, 0, 16, 0x08df3331f90c0392ULL, 0 }, { 9, 0, 17, 0x93f9340731edd2bbULL, 0 },
    { 9, 0, 18, 0x3dff15754a716ae4ULL, 0 }, { 9, 0, 19, 0x07fe84606570bc8cULL, 0 },
    { 9, 0, 20, 0x94111e348aa93177ULL, 0 }, { 9, 0, 21, 0x1c780b0024b6ea08ULL, 0 },
    { 9, 1, 0, 0xb44a5dc0264c1a8dULL, 0 }, { 9, 1, 1, 0xcae7b5361d8a7400ULL, 0 },
    { 10, 0, 0, 0x9b346c4f92825b0cULL, 0 }, { 10, 0, 1, 0xe3b7a7f05f2e333bULL, 0 },
    { 10, 0, 2, 0xe35f2e5ae86e0d88ULL, 0 }, { 10, 0, 3, 0x96634a931abd8b07ULL, 0 },
    { 10, 0, 4, 0xe329242c5fa616f2ULL, 0 }, { 10, 0, 5, 0x72427d873ea54bf1ULL, 0 },
    { 10, 0, 6, 0xd802ceb4c1b3431dULL, 0 }, { 10, 0, 7, 0x4e525dd91ca36fb8ULL, 0 },
    { 10, 0, 8, 0xfe0d03a1c7d99f3aULL, 0 }, { 10, 0, 9, 0x08e309f97fc7e8fbULL, 0 },
    { 10, 0, 10, 0xdedc7a197ef0c3b6ULL, 0 }, { 10, 0, 11, 0x378a231f6b1ce71cULL, 0 },
    { 10, 0, 12, 0x0acf26e304e1fd7aULL, 0 }, { 10, 0, 13, 0x02ab82d8ab27e73aULL, 0 },
    { 10, 0, 14, 0xae870ce4049afe99ULL, 0 }, { 10, 0, 15, 0xf27bc34d44887903ULL, 0 },
    { 10, 0, 16, 0xf27bc34d44887903ULL, 0 }, { 10, 0, 17, 0xf27bc34d44887903ULL, 0 },
    { 10, 0, 18, 0xabb6c69cf329e8c9ULL, 0 }, { 10, 0, 19, 0xc49fd0c5f2c9a2e9ULL, 0 },
    { 10, 0, 20, 0x05697d2bbb77f584ULL, 0 }, { 10, 1, 0, 0xd40bfc0fb948f862ULL, 0 },
    { 10, 1, 1, 0x58bd3bd1335732d8ULL, 0 }, { 11, 0, 0, 0xe4a186882a1f1ad0ULL, 0xdc99dcd5439c2c45ULL },
    { 11, 0, 1, 0x693aa1eaba990a76ULL, 0x7d5c3fc1a1af0095ULL }, { 11, 0, 2, 0xef00d3272d54f17fULL, 0x3fe47d445e9fe468ULL },
    { 11, 0, 3, 0xa25cf147c11de317ULL, 0x814c8860ffb14bfdULL }, { 11, 0, 4, 0xaaff6b9ce1b6e8afULL, 0x464518688cd70fddULL },
    { 11, 0, 5, 0x062f2f63925deb65ULL, 0x866b5ba05da83030ULL }, { 11, 0, 6, 0x7238df19e4dc245aULL, 0x440a5fe821b35945ULL },
    { 11, 0, 7, 0xc9f47b6bbabfd973ULL, 0x1d4dab054d0b3c5bULL }, { 11, 0, 8, 0xbdb73f61a472386bULL, 0x7cb3be7b63f482c6ULL },
    { 11, 0, 9, 0x84aeffdeea2165a7ULL, 0x6d230020f70fd825ULL }, { 11, 0, 10, 0x018ad0154ffa9761ULL, 0x7f673757652af1d3ULL },
    { 11, 0, 11, 0x11f15222cf6a1341ULL, 0x3fed39fcae290b2aULL }, { 11, 0, 12, 0xa562272966552f0bULL, 0x3299f838963c5a95ULL },
    { 11, 0, 13, 0x5bb33f86c5c11407ULL, 0x57189c525b154eacULL }, { 11, 0, 14, 0xd02114ddb1a4a7a8ULL, 0xfe16cdcf85c3ba9dULL },
    { 11, 0, 15, 0xb5bd445aeea2e1faULL, 0x633b0135b2635fc4ULL }, { 11, 0, 16, 0xd45d605f02c07705ULL, 0x037534f230058673ULL },
    { 11, 0, 17, 0x45b3d97b4d05f81aULL, 0xc2f0bb5fc1d3d9ecULL }, { 11, 0, 18, 0x3d07b319ad26c0e7ULL, 0x919dc2d0510b2bf4ULL },
    { 11, 0, 19, 0xbe87f2687b514627ULL, 0x37759f8c2e4e31dcULL }, { 11, 0, 20, 0xf48f81bcf46cc9b1ULL, 0x3f806a709e6676b4ULL },
    { 11, 0, 21, 0xaa408715eaf189afULL, 0xd7d1b52dc01fe178ULL }, { 11, 1, 0, 0x5d72cdae58f95d63ULL, 0x4c80d7d851dd57e0ULL },
    { 11, 1, 1, 0x0eec0d040a1a821cULL, 0x9357467df689e991ULL }, { 12, 0, 0, 0x373e2d6ec8372789ULL, 0xc7e1fa53e9d7c76eULL },
    { 12, 0, 1, 0xbb55a0486701f7a9ULL, 0x679a784b2f37d641ULL }, { 12, 0, 2, 0xc5003fa1ea372479ULL, 0x88de433a8a514affULL },
    { 12, 0, 3, 0x9f1e75d88d6bafe5ULL, 0x6bca51e02ad6507fULL }, { 12, 0, 4, 0xfc7d9000c77480a2ULL, 0x095dff29ebc124ebULL },
    { 12, 0, 5, 0x0b318f2e782962f6ULL, 0xd63a72db637cf0cdULL }, { 12, 0, 6, 0x6cea9495869112aeULL, 0x24def72bedab7028ULL },
    { 12, 0, 7, 0x14f7c97a482582aeULL, 0xf1d9175732722b9aULL }, { 12, 0, 8, 0x7f07ef6b2950e9a1ULL, 0x8f3e1462ce2c35c7ULL },
    { 12, 0, 9, 0xdc046eef7ed21ce4ULL, 0xa3e517a1a71199eaULL }, { 12, 0, 10, 0x71de44724e7e10daULL, 0x01930c1b6a8d0a23ULL },
    { 12, 0, 11, 0xd4f598b554377c51ULL, 0x23d6b9e1cda7fd9bULL }, { 12, 0, 12, 0xf76e4b6d3dd781b0ULL, 0x257596f4da2ac16aULL },
    { 12, 0, 13, 0x09b0dfc8995d9f45ULL, 0x8a4306bf117a6f2aULL }, { 12, 0, 14, 0xcc1b7eb56a2ec18dULL, 0x881700625ec8db04ULL },
    { 12, 0, 15, 0x93599184959ea803ULL, 0xf27bc34d44887903ULL }, { 12, 0, 16, 0x93599184959ea803ULL, 0xf27bc34d44887903ULL },
    { 12, 0, 17, 0x93599184959ea803ULL, 0xf27bc34d44887903ULL }, { 12, 0, 18, 0x2f5aaab4bb30fbc2ULL, 0x7625419f5d59e68bULL },
    { 12, 0, 19, 0xab93da24fda683baULL, 0x717d64fe524edf4fULL }, { 12, 0, 20, 0x54ebef1e27059010ULL, 0x36d19bba587e18aaULL },
    { 12, 1, 0, 0x399041df8240473bULL, 0x2a8de9be4cf45d5bULL }, { 12, 1, 1, 0x2d6de44e387c00f6ULL, 0x3358a4975a07234eULL },
    { 13, 0, 0, 0xf6f2fc52835338e0ULL, 0 }, { 13, 0, 1, 0xb7cefdf727f4e622ULL, 0 },
    { 13, 0, 2, 0xc5663f530ba709b0ULL, 0 }, { 13, 0, 3, 0x7c90e98ddad04533ULL, 0 },
    { 13, 1, 0, 0xa5a598e4bed7cc39ULL, 0 }, { 13, 1, 1, 0x4dfde8f3772a1bf0ULL, 0 },
    { 14, 0, 0, 0x363e7ba4f311e596ULL, 0 }, { 14, 0, 1, 0x60c9c58d3ecf0e9bULL, 0 },
    { 14, 0, 2, 0xfe0c4e142f38a7a8ULL, 0 }, { 14, 1, 0, 0x57a6c351e9475c93ULL, 0 },
    { 14, 1, 1, 0xd776431ca56dd833ULL, 0 }, { 15, 0, 0, 0xd3911282d5b1ea2bULL, 0xbed32f15b7796566ULL },
    { 15, 0, 1, 0xa01bb397adaeb38fULL, 0xd384b5013aa4e563ULL }, { 15, 0, 2, 0x6ebafb35ffa98cd9ULL, 0x99f4ebabef63355fULL },
    { 15, 0, 3, 0x461a1ce16c32eb4fULL, 0xb6b9fccc21e17156ULL }, { 15, 1, 0, 0x76fb9a73365c53e5ULL, 0x6a17d11b796829b4ULL },
    { 15, 1, 1, 0x432707a861197814ULL, 0xfab78fa9a5e17734ULL }, { 16, 0, 0, 0xefb35e00bd2fcc3bULL, 0x933bb0aa6a4bfd22ULL },
    { 16, 0, 1, 0x9410bb4b9ca9440eULL, 0x19ab319a4150aa12ULL }, { 16, 0, 2, 0x01d50bb13a1cde56ULL, 0x999f56e8e03b69d8ULL },
    { 16, 1, 0, 0x5291bb7aaa3cfe1eULL, 0xcb638e29d6759e69ULL }, { 16, 1, 1, 0x77594d794d694acaULL, 0x4b5343807c957cbcULL },
    { 17, 0, 0, 0xea36d0f5be6489e4ULL, 0xbed32f15b7796566ULL }, { 17, 0, 1, 0xa98b1ae8e76ed932ULL, 0xd384b5013aa4e563ULL },
    { 17, 0, 2, 0x507730fa275e8fc2ULL, 0x99f4ebabef63355fULL }, { 17, 0, 3, 0x9da502c197aa6812ULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 4, 0x14e71c87bbb9c74aULL, 0x98a83f74a2f67a03ULL }, { 17, 0, 5, 0xc94905c681072fb9ULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 6, 0xd431cbec94ee193aULL, 0x31b123bceb253384ULL }, { 17, 0, 7, 0x67e548ff95b58ebbULL, 0x2efa829454950ca9ULL },
    { 17, 0, 8, 0x24d504144b3423d0ULL, 0x5d40d12a5f7a8debULL }, { 17, 0, 9, 0x317351281894260cULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 10, 0xf4f7ee391ab8e73eULL, 0x98a83f74a2f67a03ULL }, { 17, 0, 11, 0xb9ba1422629c35d2ULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 12, 0x9ce8fc854d908755ULL, 0x023d2b35f28fc831ULL }, { 17, 0, 13, 0x4c06541f108739aaULL, 0xfcefbcb9a630069fULL },
    { 17, 0, 14, 0xb4e8143ef82205efULL, 0x34edb863b89b151eULL }, { 17, 0, 15, 0x773acf2c68b6ad57ULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 16, 0x5b609051403c2c34ULL, 0x98a83f74a2f67a03ULL }, { 17, 0, 17, 0xca2eedbffdc3e0cdULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 18, 0xb4af8673c15bf384ULL, 0x0d37caa51183f433ULL }, { 17, 0, 19, 0x48f01e308cfb88b9ULL, 0x9cb4c64c0f425693ULL },
    { 17, 0, 20, 0x129b56e2df228f56ULL, 0x312efc0c65c81b4eULL }, { 17, 0, 21, 0xbaa7097f97a7136cULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 22, 0x5bab42525ea665cdULL, 0x98a83f74a2f67a03ULL }, { 17, 0, 23, 0x9a0629b3fd0dfb89ULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 24, 0x5d31a01aacbe56faULL, 0x88e2930d76f06366ULL }, { 17, 0, 25, 0x39906e94dbd73527ULL, 0xa07302c85a0c3e71ULL },
    { 17, 0, 26, 0xcac8c63de319f1ddULL, 0x9e1b654d62af9f96ULL }, { 17, 0, 27, 0x1e2d2d8f5449612dULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 28, 0xf06e442a4d89e33bULL, 0x98a83f74a2f67a03ULL }, { 17, 0, 29, 0xa99f6db4efdf8cb1ULL, 0x98a83f74a2f67a03ULL },
    { 17, 0, 30, 0x796551b3a08185dfULL, 0x283f1f2ec3513ad5ULL }, { 17, 1, 0, 0xee7b2e500c227eb1ULL, 0x6a17d11b796829b4ULL },
    { 17, 1, 1, 0xce5f8eaa37c19e22ULL, 0xfab78fa9a5e17734ULL }, { 18, 0, 0, 0x94f9e5508df1125cULL, 0x3722856f7066a184ULL },
    { 18, 0, 1, 0x36c7328e46585d13ULL, 0xecd50e8809935da5ULL }, { 18, 0, 2, 0x1096326f04a0ddc4ULL, 0x9e222d8d5eb1b1c0ULL },
    { 18, 0, 3, 0xcfb84937b347203eULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 4, 0xc2acbec21087fc35ULL, 0x98a83f74a2f67a03ULL },
    { 18, 0, 5, 0x71b10b378c163d23ULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 6, 0xc1a7e5edeace87adULL, 0x4d2e9a39d32135f7ULL },
    { 18, 0, 7, 0x2f2d0c4175eeecc6ULL, 0xf5b32b818d91650fULL }, { 18, 0, 8, 0x1f7ce28d96171fc3ULL, 0x8338249704602bacULL },
    { 18, 0, 9, 0xb43697d7ba15748dULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 10, 0x4d760c75975282adULL, 0x98a83f74a2f67a03ULL },
    { 18, 0, 11, 0x3b55d54f84b43475ULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 12, 0xb8f227104ced25a4ULL, 0xbb72d0955217178eULL },
    { 18, 0, 13, 0x14c4fd1b82c77f01ULL, 0xd0f5386eed8abe96ULL }, { 18, 0, 14, 0xd0330476abcc9fa5ULL, 0x70191e010c135bdcULL },
    { 18, 0, 15, 0xc61246af52382b1aULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 16, 0x68cac984cb9831f1ULL, 0x98a83f74a2f67a03ULL },
    { 18, 0, 17, 0x4ef7811e6acfb735ULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 18, 0x9d53f738532b3632ULL, 0xed1d52f9652d15d8ULL },
    { 18, 0, 19, 0x437f06dfc1a04763ULL, 0xef6c0631309d24efULL }, { 18, 0, 20, 0xb843354dfc9ed2f9ULL, 0x902360271f30bd0eULL },
    { 18, 0, 21, 0xd47f054ca215cec5ULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 22, 0x3c348db88be526c2ULL, 0x98a83f74a2f67a03ULL },
    { 18, 0, 23, 0x52a657706993f813ULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 24, 0x7a72afd6a401efbbULL, 0xe239b8cef6745675ULL },
    { 18, 0, 25, 0xcd098c49caba3250ULL, 0x999f85759bf1a597ULL }, { 18, 0, 26, 0xace2461acd162d79ULL, 0xf77be17894ce96bbULL },
    { 18, 0, 27, 0x189cb63989cab5a7ULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 28, 0x3a64f2200b806bbcULL, 0x98a83f74a2f67a03ULL },
    { 18, 0, 29, 0x4a73a149eac326f1ULL, 0x98a83f74a2f67a03ULL }, { 18, 0, 30, 0xe84a8bfe56924e76ULL, 0x03fdbf8e86db1bd0ULL },
    { 18, 1, 0, 0xc6204903fcffbbaeULL, 0xe456a32d76f6d6d8ULL }, { 18, 1, 1, 0x3481cdd24cb40f81ULL, 0x07fa1d2c12a4b30fULL },
    { 19, 0, 0, 0x8c3dbe296076590bULL, 0x911a5354d4ec65b9ULL }, { 19, 0, 1, 0xc70794a97becf2f1ULL, 0xb537ac1ddaae7d0fULL },
    { 19, 0, 2, 0xb2a6d0cfc65dfb8bULL, 0x1893ee7a99071675ULL }, { 19, 0, 3, 0x9809072ecf6da0a3ULL, 0xa8936ee620c51c6dULL },
    { 19, 1, 0, 0xa4a553bc08dd1e1cULL, 0xc78271f2523e0edeULL }, { 19, 1, 1, 0x3456007e484efb21ULL, 0x4afd5589f97dacb6ULL },
    { 20, 0, 0, 0xc01adaa1bc3359b1ULL, 0x911a5354d4ec65b9ULL }, { 20, 0, 1, 0x53ac08e68653fc00ULL, 0xb537ac1ddaae7d0fULL },
    { 20, 0, 2, 0x2d35687669d58046ULL, 0x1893ee7a99071675ULL }, { 20, 0, 3, 0x4af4cb227bb55dbcULL, 0xa8936ee620c51c6dULL },
    { 20, 1, 0, 0xb13a1eaaa69c0bcaULL, 0xc78271f2523e0edeULL }, { 20, 1, 1, 0x91e60e3d71a35986ULL, 0x4afd5589f97dacb6ULL },
    { 21, 0, 0, 0x5736d03e31696ac2ULL, 0x911a5354d4ec65b9ULL }, { 21, 0, 1, 0xb12a890b73d9b01bULL, 0xb537ac1ddaae7d0fULL },
    { 21, 0, 2, 0x25e4c10972cf6d51ULL, 0x1893ee7a99071675ULL }, { 21, 0, 3, 0x0fccf38493b3eacbULL, 0xa8936ee620c51c6dULL },
    { 21, 1, 0, 0xdcc2b0222085af5bULL, 0xc78271f2523e0edeULL }, { 21, 1, 1, 0x62c8f75db21104c5ULL, 0x4afd5589f97dacb6ULL },
    { 22, 0, 0, 0xa1356fbdb53e65e0ULL, 0x911a5354d4ec65b9ULL }, { 22, 0, 1, 0xe41ef06f32182431ULL, 0xb537ac1ddaae7d0fULL },
    { 22, 0, 2, 0x261fc34795373aacULL, 0x1893ee7a99071675ULL }, { 22, 0, 3, 0x5ea6056e91a092e0ULL, 0xa8936ee620c51c6dULL },
    { 22, 1, 0, 0xde816e58f20b72b8ULL, 0xc78271f2523e0edeULL }, { 22, 1, 1, 0x1da8206816bbbb2bULL, 0x4afd5589f97dacb6ULL },
    { 1, 0, 0, 0xbc69a2ba28ded712ULL, 0 }, { 1, 0, 1, 0x4c38d8ac0b6e99fdULL, 0 },
    { 1, 0, 2, 0xb670f168603cfc3eULL, 0 }, { 1, 0, 3, 0x9848684576f2c126ULL, 0 },
    { 1, 1, 0, 0xe6db6f2f750a65f1ULL, 0 }, { 1, 1, 1, 0x1449735f3e6ee8caULL, 0 },
    { 3, 0, 0, 0x8c33cbe21ab6a250ULL, 0xfea91e758adc676dULL }, { 3, 0, 1, 0x479d0091e23c3c31ULL, 0xe90fcb647c01cca8ULL },
    { 3, 0, 2, 0x967123ccb3497fcaULL, 0xc7004cde90dbcce5ULL }, { 3, 1, 0, 0xa4dfac3f4dd391dfULL, 0x2e41113587f2f968ULL },
    { 3, 1, 1, 0xa3aa06ba46a5f224ULL, 0x987e6e29e8486228ULL },
};

static uint64_t fnv(uint64_t h, uint32_t v) {
    for (int i = 0; i < 4; i++)
        h = (h ^ ((v >> (8 * i)) & 255)) * 1099511628211ULL;
    return h;
}

// Runs one probe image and adds its destination to the colour and alpha hashes.
static void run(const Function *f, size_t width, size_t height, uint64_t s, int mode, int v, bool allPairs,
                bool ownAlpha, uint64_t *colour, uint64_t *alpha) {
    vImage_Buffer b[7];
    const vImage_Buffer *args[7];
    make(f, b, width, height, 3);
    for (int i = 0; i <= f->sources; i++)
        args[i] = &b[i];
    seed(s);
    fill(f, b, mode);
    if (allPairs)
        for (size_t y = 0; y < height; y++)
            for (size_t x = 0; x < width; x++) {
                if (f->channels == 4) {
                    put(&b[0], f, x, y, f->alphaAt, y);
                    put(&b[0], f, x, y, (f->alphaAt + 1) % 4, x);
                } else {
                    put(&b[0], f, x, y, 0, x);
                    put(&b[1], f, x, y, 0, y);
                }
            }
    if (ownAlpha)
        composite_alpha(f, b);
    Params p = params(f, v);
    CHECK(f->call(args, &p, kvImageDoNotTile) == kvImageNoError);
    for (size_t y = 0; y < height; y++)
        for (size_t x = 0; x < width; x++)
            for (int c = 0; c < f->channels; c++) {
                uint32_t got = get(&b[f->sources], f, x, y, c);
                if (f->type == TF && isnan(u2f(got)))
                    got = 0x7fc00000;
                uint64_t *h = f->channels == 4 && c == f->alphaAt ? alpha : colour;
                *h = fnv(*h, got);
            }
    release(f, b);
}

static void test_pins(void) {
    for (size_t n = 0; n < sizeof(PINS) / sizeof(*PINS); n++) {
        const Pin *pin = &PINS[n];
        const Function *f = &FUNCTIONS[pin->function];
        g_name = f->name;
        uint64_t colour = 1469598103934665603ULL, alpha = colour;
        int i = pin->index, three = variants(f) * 3;
        if (pin->isWidth) {
            for (int w = 0; w < 21; w++)
                run(f, w < 20 ? w + 1 : 131, 3, 4000 + i * 100 + w, i % 2 ? WILD : PREM, 0, false, true, &colour, &alpha);
        } else if (i < three) {
            run(f, 67, 16, 1000 + i, i % 3, i / 3, false, true, &colour, &alpha);
        } else if (i == three && f->type == T8) {
            run(f, 256, 256, 2000 + i, WILD, 0, true, true, &colour, &alpha);
        } else {
            run(f, 67, 16, 3000 + i, UNIT, 0, false, false, &colour, &alpha);
        }
        int failures = g_failures;
        CHECK(colour == pin->colour);
        CHECK(f->channels == 1 || alpha == pin->alpha);
        if (g_failures != failures)
            printf("  in %s case %d\n", pin->isWidth ? "width" : "data", i);
    }
}

// ---- AlphaBlend_PlanarF with composite alphas at the edges of Arm's reciprocal estimate, which the probe did not all
// send: a row of 4 grouped pixels and 1 tail pixel each, all with numerator 0.3125

static const uint32_t EDGES[][3] = {   // alpha, grouped pixels, tail pixel
    { 0x00000000, 0x00000000, 0x00000000 },
    { 0x80000000, 0x00000000, 0x80000000 },
    { 0x00100000, 0xff800000, 0x7f200000 },
    { 0x00200000, 0x7f800000, 0x7ea00000 },
    { 0x00400000, 0x7e200000, 0x7e200000 },
    { 0x7e800000, 0x00280000, 0x00280000 },
    { 0x7f000000, 0x00140000, 0x00140000 },
    { 0x7f7fffff, 0x000a0000, 0x000a0000 },
    { 0x7f800000, 0x00000000, 0x00000000 },
    { 0xff800000, 0x80000000, 0x80000000 },
    { 0xbf800000, 0xbea00000, 0xbea00000 },
    { 0x7fc00000, 0x7fc00000, 0x7fc00000 },
};

static void test_alpha_edges(void) {
    const Function *f = &FUNCTIONS[1];
    g_name = f->name;
    for (size_t n = 0; n < sizeof(EDGES) / sizeof(*EDGES); n++) {
        static const uint32_t IN[4] = { 0x3f000000, 0x3f000000, 0x3e800000, 0x3f000000 };
        vImage_Buffer b[7];
        const vImage_Buffer *args[7];
        make(f, b, 5, 1, 0);
        for (int i = 0; i <= f->sources; i++)
            args[i] = &b[i];
        for (int x = 0; x < 5; x++) {
            for (int i = 0; i < 4; i++)
                put(&b[i], f, x, 0, 0, IN[i]);
            put(&b[4], f, x, 0, 0, EDGES[n][0]);
        }
        Params p = params(f, 0);
        CHECK(f->call(args, &p, kvImageNoFlags) == kvImageNoError);
        for (int x = 0; x < 5; x++) {
            uint32_t got = get(&b[5], f, x, 0, 0);
            if (isnan(u2f(got)))
                got = 0x7fc00000;
            CHECK(got == EDGES[n][x < 4 ? 1 : 2]);
        }
        release(f, b);
    }
}

// ---- arguments, flags and in place use

// Calls f on a 67x5 premultiplied image with a padded destination preset to 0xAA.
static vImage_Error attempt(const Function *f, vImage_Buffer *b, const vImage_Buffer *const *args, const Params *p,
                            vImage_Flags flags, bool *wrote) {
    size_t length = b[f->sources].rowBytes * 5;
    uint8_t *out = b[f->sources].data;
    if (out)
        memset(out, 0xAA, length);
    vImage_Error error = f->call(args, p, flags);
    *wrote = false;
    for (size_t i = 0; out && i < length; i++)
        *wrote |= out[i] != 0xAA;
    return error;
}

static void test_arguments(const Function *f) {
    g_name = f->name;
    vImage_Buffer b[7];
    const vImage_Buffer *args[7];
    make(f, b, 67, 5, 3);
    for (int i = 0; i <= f->sources; i++)
        args[i] = &b[i];
    seed(1);
    fill(f, b, PREM);
    Params p = params(f, f->op == CONST ? 0 : 1);
    bool wrote;

    for (int i = 0; i <= f->sources; i++) {
        args[i] = NULL;
        CHECK(attempt(f, b, args, &p, 0, &wrote) == kvImageNullPointerArgument && !wrote);
        args[i] = &b[i];
        void *data = b[i].data;
        b[i].data = NULL;
        CHECK(attempt(f, b, args, &p, 0, &wrote) == kvImageNullPointerArgument && !wrote);
        b[i].data = data;
    }
    for (int i = 0; i < f->sources; i++) {
        b[i].width--;
        CHECK(attempt(f, b, args, &p, 0x40000000, &wrote) == kvImageRoiLargerThanInputBuffer && !wrote);
        b[i].width++, b[i].height--;
        CHECK(attempt(f, b, args, &p, 0, &wrote) == kvImageRoiLargerThanInputBuffer && !wrote);
        b[i].height++;
    }
    b[f->sources].width = 0;
    CHECK(attempt(f, b, args, &p, 0x40000000, &wrote) == kvImageNoError && !wrote);
    b[f->sources].width = 67;

    static const vImage_Flags FLAGS[] = { 0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 0x40000000 };
    for (size_t i = 0; i < sizeof(FLAGS) / sizeof(*FLAGS); i++) {
        vImage_Flags q = FLAGS[i];
        bool strict = f->op == PERM || f->op == MODES;
        bool allowed = q == 0 || q == kvImageDoNotTile || q == kvImageGetTempBufferSize
                       || (f->op == MODES && q == kvImagePrintDiagnosticsToConsole);
        vImage_Error want = strict && !allowed ? kvImageUnknownFlagsBit : kvImageNoError;
        bool writes = !strict || (allowed && q != kvImageGetTempBufferSize);
        CHECK(attempt(f, b, args, &p, q, &wrote) == want && wrote == writes);
    }
    if (f->op == PERM || f->op == MODES) {
        void *data = b[0].data;
        b[0].data = NULL;
        CHECK(attempt(f, b, args, &p, 0x40000000, &wrote) == kvImageUnknownFlagsBit);
        b[0].data = data;
    }
    if (f->op == PERM) {
        static const uint8_t BAD[4] = { 0, 1, 2, 4 };
        Params bad = p;
        bad.map = BAD;
        CHECK(attempt(f, b, args, &bad, 0, &wrote) == kvImageInvalidParameter && !wrote);
        CHECK(attempt(f, b, args, &bad, kvImageGetTempBufferSize, &wrote) == kvImageNoError && !wrote);
        CHECK(attempt(f, b, args, &bad, 0x40000000, &wrote) == kvImageUnknownFlagsBit);
        bad.map = NULL;
        CHECK(attempt(f, b, args, &bad, 0, &wrote) == kvImageNullPointerArgument && !wrote);
    }

    // the padding of the destination rows stays, and the destination may be any of the sources
    CHECK(attempt(f, b, args, &p, 0, &wrote) == kvImageNoError);
    const vImage_Buffer *out = &b[f->sources];
    size_t row = 67 * f->channels * size_of(f), length = out->rowBytes * 5;
    for (size_t y = 0; y < 5; y++)
        for (size_t x = row; x < out->rowBytes; x++)
            CHECK(((uint8_t *)out->data)[y * out->rowBytes + x] == 0xAA);
    uint8_t *reference = malloc(length), *saved = malloc(length);
    memcpy(reference, out->data, length);
    for (int i = 0; i < f->sources; i++) {
        memcpy(saved, b[i].data, length);
        args[f->sources] = &b[i];
        CHECK(f->call(args, &p, kvImageDoNotTile) == kvImageNoError);
        for (size_t y = 0; y < 5; y++)
            CHECK(!memcmp((uint8_t *)b[i].data + y * out->rowBytes, reference + y * out->rowBytes, row));
        memcpy(b[i].data, saved, length);
    }
    free(reference);
    free(saved);
    release(f, b);
}

int main(void) {
    test_pins();
    test_alpha_edges();
    for (size_t i = 0; i < sizeof(FUNCTIONS) / sizeof(*FUNCTIONS); i++)
        test_arguments(&FUNCTIONS[i]);
    printf("vimage_alpha_blend_7c4e: %d failures\n", g_failures);
    return g_failures != 0;
}
