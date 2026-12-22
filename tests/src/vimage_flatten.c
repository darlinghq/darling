// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's flatten functions and vImageClip_PlanarF. The expected values come from guest probe G-XM65
// (Apple's library on arm64): inputs are regenerated with the probe's generators and the outputs compared by its FNV
// hashes. Which payload comes back when two operands are NaN is the compiler's choice, so in the float flatten cases
// (and Clip data #9 and #11) every NaN result is replaced by 0x7fc00000 before hashing. Those pins come from a Python
// model that reproduces Apple's unreplaced hashes; all others are Apple's.
// Marker: vimage_flatten_5b1d.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
// the generators round as the probe's did
#pragma STDC FP_CONTRACT OFF

static int g_failures;
static const char *g_name = "";

#define CHECK(cond) do { if (!(cond)) { \
        if (g_failures++ < 100) printf("FAIL %s line %d: %s\n", g_name, __LINE__, #cond); } } while (0)

enum { T8, T16, TQ, TF };
enum { UNIT, PREM, WILD };
static const size_t ELEMENT[] = { 1, 2, 2, 4 };

typedef vImage_Error (*call_t)(const vImage_Buffer *, const vImage_Buffer *, const void *, bool, vImage_Flags);

#define F(n) #n, call_##n
#define WRAP(n) static vImage_Error call_##n(const vImage_Buffer *s, const vImage_Buffer *d, const void *bg, bool pm, \
                                             vImage_Flags flags) { return vImageFlatten_##n(s, d, bg, pm, flags); }
WRAP(ARGB8888) WRAP(RGBA8888) WRAP(ARGB16U) WRAP(RGBA16U) WRAP(ARGB16Q12) WRAP(RGBA16Q12) WRAP(ARGBFFFF)
WRAP(RGBAFFFF) WRAP(ARGB8888ToRGB888) WRAP(RGBA8888ToRGB888) WRAP(BGRA8888ToRGB888) WRAP(ARGBFFFFToRGBFFF)
WRAP(RGBAFFFFToRGBFFF) WRAP(BGRAFFFFToRGBFFF)

// The probe's data cases: variant (premultiplied = variant & 1, background = variant / 2) and input mode.
static const int DATA[6] = { 0, 4, 8, 9, 11, 17 };

typedef struct {
    const char *name;
    call_t call;
    int type, channels, alphaAt;
    uint64_t data[6], dataAlpha[6], width[4], widthAlpha[4];
    // The probe's case of a 9x3 destination in a 21x7 source, and all pairs of first colour and alpha (8-bit only).
    uint64_t smaller, pairs;
} Function;

static const Function FUNCTIONS[] = {
    { F(ARGB8888), T8, 4, 0,
      { 0x9a6c3362f5d6fae2ULL, 0xbbc6c1ab4bec52a4ULL, 0x50bfde574249ca3cULL, 0xcbf3d5ad37f4d280ULL, 0xbe4ab280dabab7f8ULL, 0xd63f9af468d62e3dULL },
      { 0x98a83f74a2f67a03ULL, 0x98a83f74a2f67a03ULL, 0x581d1c53ef9d71aeULL, 0x421ba43910701ac6ULL, 0x12874a7923a7fe3dULL, 0x9ce3193481ed1f70ULL },
      { 0x454df78c3a496cb5ULL, 0x92aec638359afe76ULL, 0x1b307bc9f15fdeabULL, 0xc124b0f30db78d1dULL }, { 0xb79a493772b9f82cULL, 0xb79a493772b9f82cULL, 0x3078217d4cab568eULL, 0xb2311e28afba3a28ULL },
      0x0a3d8e7c5ad9b4b0ULL, 0xe174d6938bb07705ULL },
    { F(RGBA8888), T8, 4, 3,
      { 0x8595af63f4b16ff6ULL, 0x23c08e3fd415cd9bULL, 0xac870b614c8e90e8ULL, 0xcf7284c8bc6253fcULL, 0x224f643360464715ULL, 0x9e3d7bfc24db647cULL },
      { 0xfce7f616f7b79aeaULL, 0x749d8f13431085caULL, 0x96b671219385dfc3ULL, 0x47d524335d7d92c7ULL, 0xb1b6be5597cffaf6ULL, 0x98a83f74a2f67a03ULL },
      { 0xd34cfe5d92de3e95ULL, 0x1981072f8d99077fULL, 0xe809203a7b29832aULL, 0x22971e89447b9282ULL }, { 0xf185ca3b0ceb5913ULL, 0x078f6809cbb7afefULL, 0x3305e66f3148c0d9ULL, 0x1bd38ab686b78e4dULL },
      0x7464727fcd002667ULL, 0x024fb87c83adb28aULL },
    { F(ARGB16U), T16, 4, 0,
      { 0x90fe01eb8fb03ac4ULL, 0x5423853f48e4cb2cULL, 0x4293bf51c235686dULL, 0x80ce9aa765c5f743ULL, 0x832cd46c28c808ccULL, 0xd1b0af040ad6faaeULL },
      { 0x62bcf386515cb0a3ULL, 0x62bcf386515cb0a3ULL, 0x60624b3f6bacf678ULL, 0x5694aeabd75d60d2ULL, 0x646c7e52268e1bd5ULL, 0x83c78fcb91e155f4ULL },
      { 0x8ce8f6430b3ddc11ULL, 0x808cbe7a04168873ULL, 0x06cef58f868526e1ULL, 0xc48d7270a5b874edULL }, { 0x8cca5bf2b9d6e84dULL, 0x8cca5bf2b9d6e84dULL, 0x73c8fdcb9b049c71ULL, 0x70c10f722a246912ULL },
      0x713c0e901fc14175ULL, 0 },
    { F(RGBA16U), T16, 4, 3,
      { 0x8b9e7a8908a482a1ULL, 0x97940a6d64dad3e6ULL, 0x6d3194cb25e967abULL, 0xd5bfe7a2c8a6aa91ULL, 0x02df80b28468ade8ULL, 0xd6f4212a64cadc25ULL },
      { 0xe54f7467717c481dULL, 0x75d9ea400aba04ceULL, 0x2ee3d7584e734c0eULL, 0x01c52cef79738ed1ULL, 0x01b3445001fee116ULL, 0x62bcf386515cb0a3ULL },
      { 0x609fd9478128c045ULL, 0x8fc1f5791b38f931ULL, 0x9a4f81c7f0af9c05ULL, 0x35d353b6d7b223f0ULL }, { 0x336f7d36bcd6fe40ULL, 0xf2d42da8ab40ecdaULL, 0xe004df04152c8b01ULL, 0xc17200443c7befb6ULL },
      0xe6f2079cfc16cae7ULL, 0 },
    { F(ARGB16Q12), TQ, 4, 0,
      { 0x977650d66f60adeaULL, 0xd15365309d315619ULL, 0xf43ef98a6021d06aULL, 0x2c0a19be73c5cb84ULL, 0x2951fc3acb302f05ULL, 0xeb0e0f14af47e680ULL },
      { 0xfde50a9531651383ULL, 0xfde50a9531651383ULL, 0x255c134f4963f86eULL, 0x19f6265540d27996ULL, 0x702b0fcaa11f2c43ULL, 0x0cf9fde15735d463ULL },
      { 0x2699098fa974d03fULL, 0x759f103aadf19b8eULL, 0x958d88f54194bd6aULL, 0x0d0942bb20c5df49ULL }, { 0x29e71c5a882a7083ULL, 0x29e71c5a882a7083ULL, 0x77e02cbcd11587cdULL, 0xd1b25ece318e78beULL },
      0x7c664be40cc3bb48ULL, 0 },
    { F(RGBA16Q12), TQ, 4, 3,
      { 0xc82281f4fc4fcf0eULL, 0x43d6ca8daf830bbaULL, 0x3c0cd772ad1f29efULL, 0x9f363595d866aa45ULL, 0x8299891ec418be70ULL, 0x2b209530bc5906faULL },
      { 0x816f04b371f8e3deULL, 0xaa3966ec4e164003ULL, 0xf41bbaa3b06e44f7ULL, 0xb7fe38d254938c3cULL, 0x3d39a8731a3c6c8eULL, 0x4660dab876a43e84ULL },
      { 0x0f4218b64d7a5a59ULL, 0x6214176514c1c5aaULL, 0x44ac2e62f97873c5ULL, 0x0791c54a81f0c242ULL }, { 0x5786dff338dd34c7ULL, 0x365d11208d27231cULL, 0x10a706768740f6c1ULL, 0xc502626d9f34a7fcULL },
      0x8ccb20a949d3af7dULL, 0 },
    { F(ARGBFFFF), TF, 4, 0,
      { 0xa58c8d5f29814c51ULL, 0x3b86703b26591f5eULL, 0x38715349da01ca90ULL, 0xf7c239b3cb88063dULL, 0xa52df3e6c657add8ULL, 0x20315f2de065fe9fULL },
      { 0xd79bfcbdb5aba703ULL, 0xd79bfcbdb5aba703ULL, 0xcf6ab95f7d4ab9aaULL, 0x438851f552c1b6faULL, 0x5ca02ada840d4e8aULL, 0xf27bc34d44887903ULL },
      { 0x6eb14eadb7eeec73ULL, 0xb3657ef9fa90e9a4ULL, 0xf05b3a2c54030cddULL, 0xa50be355c9bca4e2ULL }, { 0x3716cdab35a187eaULL, 0x3df2d18fbc7b4af7ULL, 0x227e244f94665c27ULL, 0xc68ccd7ac2955277ULL },
      0xe27ec27cb6b0edd1ULL, 0 },
    { F(RGBAFFFF), TF, 4, 3,
      { 0x58be9cd6db47142bULL, 0x207627eb987de7dbULL, 0xb9760619c05809ecULL, 0xd88d569b374cde7bULL, 0xe9fdafd711e7f164ULL, 0xe405a1b314bbee9cULL },
      { 0xb82ae7e0b93ec850ULL, 0x27406ffc2e5c0108ULL, 0x1bc22de0d2a50abeULL, 0x2de18fb0caac42a8ULL, 0x0848b15ab8278bc4ULL, 0x396e7584a1817da3ULL },
      { 0x5b7ddc3d21a9e241ULL, 0xb4b737403fc115dbULL, 0x8bd970d0ad9c4e8eULL, 0x1d588c87a2b220c5ULL }, { 0x908689452fc52f02ULL, 0x122011b181412ec4ULL, 0xc4ea5852093d73c5ULL, 0x61821f35df269c46ULL },
      0x8bbf29aa229a99adULL, 0 },
    { F(ARGB8888ToRGB888), T8, 3, 0,
      { 0x9a6c3362f5d6fae2ULL, 0xbbc6c1ab4bec52a4ULL, 0x50bfde574249ca3cULL, 0xc7524a52be12c9afULL, 0x50de7ccd07e1ddc9ULL, 0xd63f9af468d62e3dULL },
      { 0 },
      { 0x454df78c3a496cb5ULL, 0x38a4180f09a570e2ULL, 0x1b307bc9f15fdeabULL, 0x6e845205d6b85784ULL }, { 0 },
      0x53945418e14fd4bfULL, 0x9f4a4dbdb06dbf0aULL },
    { F(RGBA8888ToRGB888), T8, 3, 3,
      { 0x8595af63f4b16ff6ULL, 0x23c08e3fd415cd9bULL, 0xac870b614c8e90e8ULL, 0x9a99d46f69722803ULL, 0x969358725b48a142ULL, 0x4e1815fb8496e277ULL },
      { 0 },
      { 0xd34cfe5d92de3e95ULL, 0xdbfae6e9500f99caULL, 0xe809203a7b29832aULL, 0xe171815059aca8e5ULL }, { 0 },
      0xa18d074f994872e8ULL, 0x32603222541dd2e5ULL },
    { F(BGRA8888ToRGB888), T8, 3, 3,
      { 0x53e99eba00ab6376ULL, 0xbd3470a7555d337bULL, 0x7ea1b180dea23468ULL, 0x487b39d4fca5e083ULL, 0x0a18f036e3339482ULL, 0xe0a80b3890ea1d57ULL },
      { 0 },
      { 0xe236749f52832db5ULL, 0xc0b3540f7dda2beaULL, 0x60cbc30f0fd43e4aULL, 0x509ec633e946a725ULL }, { 0 },
      0xd74b1db94d0d0068ULL, 0x1f1b75c8a9546025ULL },
    { F(ARGBFFFFToRGBFFF), TF, 3, 0,
      { 0xbf32033b4a0aa1c2ULL, 0xc2e89e6b4edc9b30ULL, 0x8b0c52186cf627d6ULL, 0x5901b1e899eb2406ULL, 0x7c99551bf58eed59ULL, 0x1f5b0b3e9dba69baULL },
      { 0 },
      { 0x86e9d89a9e9eb4b3ULL, 0xdb412fa06a0355d4ULL, 0xc0a1a8935b0ce7eaULL, 0x64482dc37dba3c9fULL }, { 0 },
      0x55cc6b9e2500fa16ULL, 0 },
    { F(RGBAFFFFToRGBFFF), TF, 3, 3,
      { 0xabedbf817d4b04dcULL, 0x254535904492a5f1ULL, 0x3c6a0fdf7d184999ULL, 0x120fe0ef6a00895dULL, 0x27e334348ea4d1c9ULL, 0x637b091322dba5fbULL },
      { 0 },
      { 0x7cc07f4ba9da14b9ULL, 0x51c4616dd8f09c5fULL, 0x866a743b7b54fe6dULL, 0x0505c046b6de2a81ULL }, { 0 },
      0x763222e3c269bf52ULL, 0 },
    { F(BGRAFFFFToRGBFFF), TF, 3, 3,
      { 0x1f8813a83a0256b8ULL, 0xcf0b615a6fe0a231ULL, 0x571b732ddc94fdc1ULL, 0x6650a504e6d5deedULL, 0x438a831864038dd5ULL, 0x5ce81a65823e609bULL },
      { 0 },
      { 0x3caffd3f72bb39a1ULL, 0xed2ce8143bdcdd77ULL, 0xab4772988f3c0945ULL, 0xa49e73e40d7d2cb1ULL }, { 0 },
      0xc91a06bf954fa512ULL, 0 },
};

static uint64_t g_state;

static void seed(uint64_t s) {
    g_state = 0x9e3779b97f4a7c15ULL ^ (s * 0x2545f4914f6cdd1dULL);
}

static uint32_t random32(void) {
    g_state ^= g_state << 13;
    g_state ^= g_state >> 7;
    g_state ^= g_state << 17;
    return (uint32_t)(g_state >> 16);
}

static float float_of(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static uint32_t bits_of(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static uint64_t fnv(uint64_t h, uint32_t value) {
    for (int i = 0; i < 4; i++)
        h = (h ^ ((value >> (8 * i)) & 255)) * 1099511628211ULL;
    return h;
}
#define FNV_START 1469598103934665603ULL

static const uint32_t SPECIAL[] = { 0x7fc00001, 0x7fa00002, 0xffc00003, 0x7f800000, 0xff800000, 0x80000000, 0,
                                    0x3f800000, 0xbf000000, 0x40200000, 0x00000001, 0x7f7fffff };

static uint32_t element(int type, int mode) {
    uint32_t r = random32();
    bool edge = mode != WILD && r % 8 == 0;
    if (type == T8)
        return edge ? (r & 256 ? 255 : 0) : r & 255;
    if (type == T16)
        return edge ? (r & 256 ? 65535 : 0) : (r >> 8) & 65535;
    if (type == TQ)
        return mode == WILD ? (r >> 8) & 65535 : edge ? (r & 256 ? 4096 : 0) : (r >> 9) % 4097;
    if (mode == WILD)
        return r % 2 ? SPECIAL[(r >> 3) % 12] : bits_of((float)((r >> 8) % 4001) / 1000 - 2);
    return r % 8 == 0 ? bits_of(r & 256 ? 1 : 0) : bits_of((float)(r >> 8) / 16777216.0f);
}

#define SLOT (256 * 256 * 4)
static uint8_t g_src[SLOT * 4] __attribute__((aligned(64))), g_dst[SLOT * 4] __attribute__((aligned(64)));

// The one NaN the float pins are made with.
static uint32_t one_nan(uint32_t v) {
    return (v & 0x7fffffff) > 0x7f800000 ? 0x7fc00000 : v;
}

static uint32_t load(const uint8_t *p, size_t size) {
    uint32_t v = 0;
    memcpy(&v, p, size);
    return v;
}

// The probe's source image; with PREM the colours of a pixel are limited by its alpha.
static void fill(const Function *f, size_t pixels, size_t channels, int mode) {
    size_t size = ELEMENT[f->type];
    for (size_t i = 0; i < pixels * channels; i++) {
        uint32_t v = element(f->type, mode);
        memcpy(g_src + i * size, &v, size);
    }
    if (mode != PREM || channels != 4)
        return;
    for (size_t x = 0; x < pixels; x++)
        for (int c = 0; c < 4; c++) {
            if (c == f->alphaAt)
                continue;
            uint32_t a = load(g_src + (x * 4 + f->alphaAt) * size, size), v = load(g_src + (x * 4 + c) * size, size);
            if (f->type == T8)
                v = v * a / 255;
            else if (f->type == T16)
                v = (uint32_t)((uint64_t)v * a / 65535);
            else if (f->type == TQ)
                v = v * a / 4096;
            else
                v = bits_of(float_of(v) * float_of(a));
            memcpy(g_src + (x * 4 + c) * size, &v, size);
        }
}

// The probe's three background colours, as elements of the function's type.
static void background(int type, int set, uint8_t *out) {
    static const uint32_t BASE[3][4] = { { 255, 0, 128, 77 }, { 128, 200, 13, 250 }, { 0, 255, 255, 255 } };
    for (int c = 0; c < 4; c++) {
        uint32_t x = BASE[set][c], v = x;
        if (type == T16)
            v = x * 257;
        else if (type == TQ)
            v = set == 2 ? (c ? 0x7000 : 0x9000) : x * 4096 / 255;
        else if (type == TF)
            v = set == 2 ? SPECIAL[c * 2 + 1] : bits_of(x / 255.0f);
        memcpy(out + c * ELEMENT[type], &v, ELEMENT[type]);
    }
}

// Runs one tight w x h image and adds the destination to the two hashes.
static void run(const Function *f, size_t w, size_t h, int variant, uint64_t *colour, uint64_t *alpha) {
    size_t size = ELEMENT[f->type], rowBytes = w * f->channels * size;
    uint8_t bg[16] __attribute__((aligned(16)));
    background(f->type, variant / 2, bg);
    vImage_Buffer src = { g_src, h, w, w * 4 * size }, dst = { g_dst, h, w, rowBytes };
    memset(g_dst, 0xaa, h * rowBytes + 64);
    CHECK(f->call(&src, &dst, bg, variant & 1, kvImageDoNotTile) == kvImageNoError);
    for (size_t i = 0; i < w * h * f->channels; i++) {
        uint32_t v = load(g_dst + i * size, size);
        if (f->type == TF)
            v = one_nan(v);
        if (f->channels == 4 && (int)(i % 4) == f->alphaAt)
            *alpha = fnv(*alpha, v);
        else
            *colour = fnv(*colour, v);
    }
    for (size_t i = h * rowBytes; i < h * rowBytes + 64; i++)
        CHECK(g_dst[i] == 0xaa);
}

static void test_data(const Function *f) {
    for (int k = 0; k < 6; k++) {
        int i = DATA[k], mode = i % 3;
        seed(1000 + i);
        fill(f, 67 * 16, 4, mode);
        uint64_t colour = FNV_START, alpha = FNV_START;
        run(f, 67, 16, i / 3, &colour, &alpha);
        CHECK(colour == f->data[k]);
        CHECK(f->channels == 3 || alpha == f->dataAlpha[k]);
    }
    if (f->type != T8)
        return;
    seed(2019);
    fill(f, 256 * 256, 4, WILD);
    for (size_t y = 0; y < 256; y++)
        for (size_t x = 0; x < 256; x++) {
            g_src[(y * 256 + x) * 4 + f->alphaAt] = (uint8_t)y;
            g_src[(y * 256 + x) * 4 + (f->alphaAt + 1) % 4] = (uint8_t)x;
        }
    uint64_t colour = FNV_START, alpha = FNV_START;
    run(f, 256, 256, 1, &colour, &alpha);
    CHECK(colour == f->pairs);
}

// Widths 1...20 and 131, three rows: the row tails and the narrow float path.
static void test_widths(const Function *f) {
    for (int i = 0; i < 4; i++) {
        uint64_t colour = FNV_START, alpha = FNV_START;
        for (int k = 0; k < 21; k++) {
            size_t w = k < 20 ? (size_t)k + 1 : 131;
            seed(4000 + i * 100 + k);
            fill(f, w * 3, 4, i % 2 ? WILD : PREM);
            run(f, w, 3, i, &colour, &alpha);
        }
        CHECK(colour == f->width[i]);
        CHECK(f->channels == 3 || alpha == f->widthAlpha[i]);
    }
}

// A destination smaller than its source, over the whole buffer: what is not written hashes as 256.
static void test_smaller(const Function *f) {
    size_t size = ELEMENT[f->type], row = 9 * f->channels * size, length = 3 * row + 64;
    uint8_t bg[16] __attribute__((aligned(16)));
    background(f->type, 0, bg);
    seed(9000 + 9 + 131 * 3);
    fill(f, 21 * 7, 4, UNIT);
    vImage_Buffer src = { g_src, 7, 21, 21 * 4 * size }, dst = { g_dst, 3, 9, row };
    memset(g_dst, 0xaa, length);
    CHECK(f->call(&src, &dst, bg, false, kvImageDoNotTile) == kvImageNoError);
    uint64_t h = FNV_START;
    for (size_t i = 0; i < length; i++) {
        CHECK(i < 3 * row || g_dst[i] == 0xaa);
        h = fnv(h, i < 3 * row ? g_dst[i] : 256);
    }
    CHECK(h == f->smaller);
}

// The same pixels in place (the source's row bytes, also for three channels) and out of place.
static void test_in_place(const Function *f) {
    static uint8_t separate[67 * 3 * 16];
    size_t size = ELEMENT[f->type], srcRow = 67 * 4 * size, row = 67 * f->channels * size;
    uint8_t bg[16] __attribute__((aligned(16)));
    background(f->type, 1, bg);
    seed(77);
    fill(f, 67 * 3, 4, UNIT);
    vImage_Buffer src = { g_src, 3, 67, srcRow }, out = { separate, 3, 67, row }, same = { g_src, 3, 67, srcRow };
    CHECK(f->call(&src, &out, bg, false, kvImageNoFlags) == kvImageNoError);
    CHECK(f->call(&src, &same, bg, false, kvImageNoFlags) == kvImageNoError);
    for (size_t y = 0; y < 3; y++)
        CHECK(memcmp(g_src + y * srcRow, separate + y * row, row) == 0);
}

#define UNTOUCHED(call, error) do { CHECK((call) == (error)); CHECK(memcmp(g_dst, clean, sizeof(clean)) == 0); } while (0)

static void test_errors(const Function *f) {
    static uint8_t clean[256];
    size_t size = ELEMENT[f->type];
    bool rgb = f->channels == 3, q12 = f->type == TQ;
    uint8_t bg[16] __attribute__((aligned(16))) = { 0 };
    vImage_Buffer s = { g_src, 4, 8, 8 * 4 * size }, d = { g_dst, 4, 8, 8 * f->channels * size };
    memset(clean, 0xaa, sizeof(clean));
    memset(g_dst, 0xaa, sizeof(clean));
    const vImage_Flags bad = 0x40000000;
    for (int bit = 0; bit < 13; bit++) {
        vImage_Flags flag = (vImage_Flags)1 << bit;
        if (flag != kvImageDoNotTile && flag != kvImageGetTempBufferSize)
            UNTOUCHED(f->call(&s, &d, bg, false, flag), kvImageUnknownFlagsBit);
    }
    UNTOUCHED(f->call(&s, &d, bg, false, kvImageGetTempBufferSize), rgb ? kvImageUnknownFlagsBit : kvImageNoError);
    UNTOUCHED(f->call(NULL, &d, bg, false, 0), kvImageNullPointerArgument);
    UNTOUCHED(f->call(&s, NULL, bg, false, 0), kvImageNullPointerArgument);
    UNTOUCHED(f->call(&s, &d, NULL, false, 0), kvImageNullPointerArgument);
    vImage_Buffer noData = { NULL, 4, 8, s.rowBytes }, small = { g_src, 3, 8, s.rowBytes };
    UNTOUCHED(f->call(&noData, &d, bg, false, 0), kvImageNullPointerArgument);
    UNTOUCHED(f->call(&s, &noData, bg, false, 0), kvImageNullPointerArgument);
    UNTOUCHED(f->call(&noData, &d, bg, false, bad), kvImageUnknownFlagsBit);
    UNTOUCHED(f->call(&small, &d, bg, false, bad), kvImageRoiLargerThanInputBuffer);
    // an empty destination hides an unknown flag, except from the 16Q12 functions
    vImage_Buffer empty = { g_dst, 0, 8, d.rowBytes }, narrow = { g_dst, 4, 0, d.rowBytes };
    UNTOUCHED(f->call(&s, &empty, bg, false, bad), q12 ? kvImageUnknownFlagsBit : kvImageNoError);
    UNTOUCHED(f->call(&s, &narrow, bg, false, bad), q12 ? kvImageUnknownFlagsBit : kvImageNoError);
    UNTOUCHED(f->call(&s, &empty, bg, false, 0), kvImageNoError);
}

// The probe's data cases of Clip_PlanarF and their bounds.
static void test_clip(void) {
    static const int CASES[7] = { 1, 4, 5, 8, 9, 11, 12 };
    static const uint32_t BOUNDS[7][2] = { { 0x3f800000, 0 }, { 0x3f400000, 0x3e800000 }, { 0x3e800000, 0x3f400000 },
        { 0x7f800000, 0xff800000 }, { 0x7fc00000, 0 }, { 0x3f800000, 0x7fc00000 }, { 0, 0x80000000 } };
    static const uint64_t DATA_HASH[7] = { 0x976bafa18b212a89ULL, 0x808e653f59075b03ULL, 0x325c0aee212b2540ULL,
        0xf27bc34d44887903ULL, 0xf27bc34d44887903ULL, 0xf27bc34d44887903ULL,
        0xdb97fd7e55740c83ULL };
    static const uint64_t WIDTH_HASH[2] = { 0x3b6daaf2672da770ULL, 0x37338fc24f035dd0ULL };
    const Function planar = { "Clip_PlanarF", NULL, TF, 1, 0, { 0 }, { 0 }, { 0 }, { 0 }, 0, 0 };
    float *in = (float *)g_src, *out = (float *)g_dst;
    g_name = planar.name;
    for (int k = 0; k < 7; k++) {
        int i = CASES[k], mode = i % 2 ? WILD : UNIT;
        seed(1000 + i);
        fill(&planar, 67 * 16, 1, mode);
        vImage_Buffer src = { in, 16, 67, 67 * 4 }, dst = { out, 16, 67, 67 * 4 };
        CHECK(vImageClip_PlanarF(&src, &dst, float_of(BOUNDS[i / 2][0]), float_of(BOUNDS[i / 2][1]), 0)
              == kvImageNoError);
        uint64_t h = FNV_START;
        for (size_t x = 0; x < 67 * 16; x++)
            h = fnv(h, i == 9 || i == 11 ? one_nan(bits_of(out[x])) : bits_of(out[x]));
        CHECK(h == DATA_HASH[k]);
    }
    // From 8 pixels a row on, -0 is raised to a limit of 0 and a NaN comes back quiet
    for (int i = 0; i < 2; i++) {
        uint64_t h = FNV_START;
        for (int k = 0; k < 21; k++) {
            size_t w = k < 20 ? (size_t)k + 1 : 131;
            seed(4000 + i * 100 + k);
            fill(&planar, w * 3, 1, i ? WILD : PREM);
            vImage_Buffer src = { in, 3, w, w * 4 }, dst = { out, 3, w, w * 4 };
            CHECK(vImageClip_PlanarF(&src, &dst, 1, 0, kvImageDoNotTile) == kvImageNoError);
            for (size_t x = 0; x < w * 3; x++)
                h = fnv(h, bits_of(out[x]));
        }
        CHECK(h == WIDTH_HASH[i]);
    }

    vImage_Buffer s = { in, 2, 9, 36 }, d = { out, 2, 9, 36 }, noData = { NULL, 2, 9, 36 };
    vImage_Buffer small = { in, 1, 9, 36 }, empty = { out, 0, 9, 36 };
    CHECK(vImageClip_PlanarF(NULL, &d, 1, 0, 0) == kvImageNullPointerArgument);
    CHECK(vImageClip_PlanarF(&s, NULL, 1, 0, 0) == kvImageNullPointerArgument);
    CHECK(vImageClip_PlanarF(&noData, &d, 1, 0, 0) == kvImageNullPointerArgument);
    CHECK(vImageClip_PlanarF(&s, &noData, 1, 0, 0) == kvImageNullPointerArgument);
    CHECK(vImageClip_PlanarF(&small, &d, 1, 0, 0x40000000) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImageClip_PlanarF(&s, &empty, 1, 0, 0x40000000) == kvImageUnknownFlagsBit);
    CHECK(vImageClip_PlanarF(&s, &empty, 1, 0, 0) == kvImageNoError);
    CHECK(vImageClip_PlanarF(&s, &d, 1, 0, kvImagePrintDiagnosticsToConsole) == kvImageNoError);
    memset(out, 0xaa, 72);
    CHECK(vImageClip_PlanarF(&s, &d, 1, 0, kvImageGetTempBufferSize) == kvImageNoError);
    CHECK(g_dst[0] == 0xaa);
    for (int x = 0; x < 18; x++)
        in[x] = (float)x - 4;
    CHECK(vImageClip_PlanarF(&s, &s, 3, 0, 0) == kvImageNoError);
    CHECK(in[0] == 0 && in[5] == 1 && in[17] == 3);
}

int main(void) {
    for (size_t i = 0; i < sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0]); i++) {
        const Function *f = &FUNCTIONS[i];
        g_name = f->name;
        test_data(f);
        test_widths(f);
        test_smaller(f);
        test_in_place(f);
        test_errors(f);
    }
    test_clip();
    if (g_failures) {
        printf("vimage_flatten: %d checks failed\n", g_failures);
        return 1;
    }
    printf("vimage_flatten: all checks passed\n");
    return 0;
}
