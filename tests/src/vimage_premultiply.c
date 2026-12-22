// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's premultiply, unpremultiply and clip-to-alpha functions. The expected values come from guest
// probe G-XM45 (Apple's library on arm64): inputs are regenerated with the probe's generator and the outputs compared
// by its FNV hashes. Marker: vimage_premultiply_9a3f.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s line %d: %s\n", g_name, __LINE__, #cond); g_failures++; } } while (0)

static const char *g_name = "";

typedef vImage_Error (*call_t)(const vImage_Buffer *, const vImage_Buffer *, const vImage_Buffer *, vImage_Flags);

enum { T8, T16U, TQ12, TF, TH };
enum { PLANAR, AFIRST, ALAST };

typedef struct {
    const char *name;
    call_t call;
    int type, layout;
    vImage_Error nullData;
    // 0: not checked. In RGBA16F unpremultiply Apple flips the sign of some NaNs when alpha is NaN; that is not copied.
    uint64_t data[3], size[4];
} Function;

#define PLANAR_CALL(n) \
    static vImage_Error p_##n(const vImage_Buffer *s, const vImage_Buffer *a, const vImage_Buffer *d, vImage_Flags f) { \
        return vImage##n(s, a, d, f); \
    }
#define INTERLEAVED_CALL(n) \
    static vImage_Error i_##n(const vImage_Buffer *s, const vImage_Buffer *a, const vImage_Buffer *d, vImage_Flags f) { \
        (void)a; \
        return vImage##n(s, d, f); \
    }

#define PLANAR_CASES(X) \
    X(PremultiplyData_Planar8) \
    X(UnpremultiplyData_Planar8) \
    X(ClipToAlpha_Planar8) \
    X(PremultiplyData_PlanarF) \
    X(UnpremultiplyData_PlanarF) \
    X(ClipToAlpha_PlanarF)
#define INTERLEAVED_CASES(X) \
    X(PremultiplyData_ARGB8888) \
    X(PremultiplyData_RGBA8888) \
    X(PremultiplyData_ARGBFFFF) \
    X(PremultiplyData_RGBAFFFF) \
    X(PremultiplyData_RGBA16F) \
    X(PremultiplyData_ARGB16U) \
    X(PremultiplyData_RGBA16U) \
    X(PremultiplyData_ARGB16Q12) \
    X(PremultiplyData_RGBA16Q12) \
    X(UnpremultiplyData_ARGB8888) \
    X(UnpremultiplyData_RGBA8888) \
    X(UnpremultiplyData_ARGBFFFF) \
    X(UnpremultiplyData_RGBAFFFF) \
    X(UnpremultiplyData_RGBA16F) \
    X(UnpremultiplyData_ARGB16U) \
    X(UnpremultiplyData_RGBA16U) \
    X(UnpremultiplyData_ARGB16Q12) \
    X(UnpremultiplyData_RGBA16Q12) \
    X(ClipToAlpha_ARGB8888) \
    X(ClipToAlpha_RGBA8888) \
    X(ClipToAlpha_ARGBFFFF) \
    X(ClipToAlpha_RGBAFFFF)
PLANAR_CASES(PLANAR_CALL)
INTERLEAVED_CASES(INTERLEAVED_CALL)

static const Function FUNCTIONS[] = {
    { "PremultiplyData_Planar8", p_PremultiplyData_Planar8, T8, PLANAR, kvImageNullPointerArgument,
      { 0x94cb3ff04bf223d5ULL, 0, 0 }, { 0x44bd71d473cd6e8bULL, 0xeacb4cc23c7d32acULL, 0x2866293e2d56b804ULL, 0x37317440028311f7ULL } },
    { "PremultiplyData_ARGB8888", i_PremultiplyData_ARGB8888, T8, AFIRST, kvImageNullPointerArgument,
      { 0x94cb3ff04bf223d5ULL, 0x94cb3ff04bf223d5ULL, 0x94cb3ff04bf223d5ULL }, { 0x2a60ed7688510ef1ULL, 0xa68d98c3b2940050ULL, 0xbff132600bb21398ULL, 0x4b59ae99ec50cdf2ULL } },
    { "PremultiplyData_RGBA8888", i_PremultiplyData_RGBA8888, T8, ALAST, kvImageNullPointerArgument,
      { 0x94cb3ff04bf223d5ULL, 0x94cb3ff04bf223d5ULL, 0x94cb3ff04bf223d5ULL }, { 0xe6230fe81382bbb5ULL, 0xd26d0ba5930fddfaULL, 0xb5ee54feff05849aULL, 0x84e32e2618c3fa90ULL } },
    { "UnpremultiplyData_Planar8", p_UnpremultiplyData_Planar8, T8, PLANAR, kvImageNullPointerArgument,
      { 0x767c65076b1fdbe2ULL, 0, 0 }, { 0x44bd24d473ccebb4ULL, 0xe0e102fc752a6b4cULL, 0xc9fc74071650ff34ULL, 0xa4bc466973386fa3ULL } },
    { "UnpremultiplyData_ARGB8888", i_UnpremultiplyData_ARGB8888, T8, AFIRST, kvImageInternalError,
      { 0xef3b56edb0f32c62ULL, 0xef3b56edb0f32c62ULL, 0xef3b56edb0f32c62ULL }, { 0x23af1479598545fdULL, 0x0d007cf45ce30b25ULL, 0x2da7ab56769ac49fULL, 0xd0662c6577ffa34bULL } },
    { "UnpremultiplyData_RGBA8888", i_UnpremultiplyData_RGBA8888, T8, ALAST, kvImageInternalError,
      { 0xef3b56edb0f32c62ULL, 0xef3b56edb0f32c62ULL, 0xef3b56edb0f32c62ULL }, { 0xe46f0a66365e04c5ULL, 0x80ef56e5bc2b1b11ULL, 0x4b669c1b53eb40fbULL, 0x38869cf09064580bULL } },
    { "ClipToAlpha_Planar8", p_ClipToAlpha_Planar8, T8, PLANAR, kvImageNullPointerArgument,
      { 0xec17bddaf3f5a683ULL, 0, 0 }, { 0x44bcabd473cc1e19ULL, 0xf0893625c3fceb64ULL, 0x8358c3be96a63f65ULL, 0xe06f1883b5f1789aULL } },
    { "ClipToAlpha_ARGB8888", i_ClipToAlpha_ARGB8888, T8, AFIRST, kvImageNullPointerArgument,
      { 0xec17bddaf3f5a683ULL, 0xec17bddaf3f5a683ULL, 0xec17bddaf3f5a683ULL }, { 0x88b7dc77dfbf818aULL, 0xdb914e9867ca1090ULL, 0x45bda130beccd40cULL, 0x4960a452241d49edULL } },
    { "ClipToAlpha_RGBA8888", i_ClipToAlpha_RGBA8888, T8, ALAST, kvImageNullPointerArgument,
      { 0xec17bddaf3f5a683ULL, 0xec17bddaf3f5a683ULL, 0xec17bddaf3f5a683ULL }, { 0x29a24775656b2f08ULL, 0xdef95c7b27a7da8aULL, 0x17731f3df5734832ULL, 0x4df04bf3d39a9d11ULL } },
    { "PremultiplyData_PlanarF", p_PremultiplyData_PlanarF, TF, PLANAR, kvImageNullPointerArgument,
      { 0x9b986c6a075197a2ULL, 0, 0 }, { 0x2fa1c3a08531711aULL, 0xcb5551fc5c235f52ULL, 0x5af26942f1d56bf3ULL, 0x31ddb291f1307a6fULL } },
    { "PremultiplyData_ARGBFFFF", i_PremultiplyData_ARGBFFFF, TF, AFIRST, kvImageNullPointerArgument,
      { 0xe32e22ad5350d068ULL, 0x32e0a4992f432118ULL, 0x88cc991669599d30ULL }, { 0x885c5cb985a8d623ULL, 0xa2f650c7d1f1464fULL, 0xf074af56d09706bfULL, 0x94136a37b73afacbULL } },
    { "PremultiplyData_RGBAFFFF", i_PremultiplyData_RGBAFFFF, TF, ALAST, kvImageNullPointerArgument,
      { 0xe32e22ad5350d068ULL, 0x32e0a4992f432118ULL, 0x88cc991669599d30ULL }, { 0x3450477ae0d5f423ULL, 0xcc225cf0acea8dbbULL, 0x17e85f9527ed90efULL, 0x51b0f3922e4b4233ULL } },
    { "UnpremultiplyData_PlanarF", p_UnpremultiplyData_PlanarF, TF, PLANAR, kvImageNullPointerArgument,
      { 0x7b9e8d76346bf906ULL, 0, 0 }, { 0x315446a086a23133ULL, 0x8d0aeb07e91a8326ULL, 0xd2bf0c3a5e694c96ULL, 0xb56b9f2ccbaa40f8ULL } },
    { "UnpremultiplyData_ARGBFFFF", i_UnpremultiplyData_ARGBFFFF, TF, AFIRST, kvImageNullPointerArgument,
      { 0x7b9e8d76346bf906ULL, 0xa1853d71c1377158ULL, 0x7c5ee2886a2cae4dULL }, { 0x33376ceb0ed9bc7aULL, 0x89e53a0becbe3d21ULL, 0x5038ddf1060f4ef6ULL, 0xb0cb17888739ba4dULL } },
    { "UnpremultiplyData_RGBAFFFF", i_UnpremultiplyData_RGBAFFFF, TF, ALAST, kvImageNullPointerArgument,
      { 0x7b9e8d76346bf906ULL, 0xa1853d71c1377158ULL, 0x7c5ee2886a2cae4dULL }, { 0x4d5faee16fadc08aULL, 0x59db293ede8d1a91ULL, 0xc55c24fe5523b9eaULL, 0x98e4ec29f4e3da15ULL } },
    { "ClipToAlpha_PlanarF", p_ClipToAlpha_PlanarF, TF, PLANAR, kvImageNullPointerArgument,
      { 0x3cc877a8c073f0d6ULL, 0, 0 }, { 0x872fc26bcc267430ULL, 0x0a98eee73ba6cec9ULL, 0x5b55f6841784bbd7ULL, 0xe5de96aa9b7fde31ULL } },
    { "ClipToAlpha_ARGBFFFF", i_ClipToAlpha_ARGBFFFF, TF, AFIRST, kvImageNullPointerArgument,
      { 0x3c40c39ea734fe58ULL, 0x4d0fbccc5e8424eeULL, 0xdb8398be07a8f26aULL }, { 0xc6441c6454c70458ULL, 0x3bb3866431628f31ULL, 0x89bd9da6c5846b4dULL, 0xa3b4128f51da96adULL } },
    { "ClipToAlpha_RGBAFFFF", i_ClipToAlpha_RGBAFFFF, TF, ALAST, kvImageNullPointerArgument,
      { 0x3c40c39ea734fe58ULL, 0x4d0fbccc5e8424eeULL, 0xdb8398be07a8f26aULL }, { 0x9496dde1dea052a8ULL, 0x49708a5176ed9469ULL, 0x7349b79445899d61ULL, 0x3ba82c7a1a268ae9ULL } },
    { "PremultiplyData_RGBA16F", i_PremultiplyData_RGBA16F, TH, ALAST, kvImageNullPointerArgument,
      { 0x6610d47ed40df6c6ULL, 0xf97e8cb44951ff30ULL, 0x5f7a15ff9ecf5dc4ULL }, { 0x0d045488d47ba143ULL, 0xce476d8fbe01c19fULL, 0x5a4f2edb5fcb977dULL, 0x860dcd639e4f51b1ULL } },
    { "UnpremultiplyData_RGBA16F", i_UnpremultiplyData_RGBA16F, TH, ALAST, kvImageNullPointerArgument,
      { 0, 0, 0 }, { 0xf340e97c3b8f98b7ULL, 0x282e07311d54d59dULL, 0xca48ea76288e110bULL, 0 } },
    { "PremultiplyData_ARGB16U", i_PremultiplyData_ARGB16U, T16U, AFIRST, kvImageNullPointerArgument,
      { 0xb7fb4169d75d02cfULL, 0xe44a183558497c5aULL, 0x07019a9b91f098a5ULL }, { 0x29034675a49f07c2ULL, 0xa732796532ffe756ULL, 0xf8333eb5b9dec085ULL, 0xd01c750ddd015a36ULL } },
    { "PremultiplyData_RGBA16U", i_PremultiplyData_RGBA16U, T16U, ALAST, kvImageNullPointerArgument,
      { 0xb7fb4169d75d02cfULL, 0xe44a183558497c5aULL, 0x07019a9b91f098a5ULL }, { 0x47faa77eaf8b6ebaULL, 0x19b09eb25388bc9aULL, 0x4d2437ebe843c1c5ULL, 0x11233ca1c5245c52ULL } },
    { "UnpremultiplyData_ARGB16U", i_UnpremultiplyData_ARGB16U, T16U, AFIRST, kvImageNullPointerArgument,
      { 0x0cc7b57ea6e9ef91ULL, 0xb859abc07b25d4d2ULL, 0x93015b63164197f2ULL }, { 0xd16a84321aa8d0f4ULL, 0xf25a1947bf9c8091ULL, 0x0598aad3809635eeULL, 0xc268be2c424b23cfULL } },
    { "UnpremultiplyData_RGBA16U", i_UnpremultiplyData_RGBA16U, T16U, ALAST, kvImageNullPointerArgument,
      { 0x0cc7b57ea6e9ef91ULL, 0xb859abc07b25d4d2ULL, 0x93015b63164197f2ULL }, { 0xa1f6a70a894983bcULL, 0x4027201032701bc5ULL, 0x887e1abeb9c47d86ULL, 0x3d8a8561a3d75e13ULL } },
    { "PremultiplyData_ARGB16Q12", i_PremultiplyData_ARGB16Q12, TQ12, AFIRST, kvImageNullPointerArgument,
      { 0xfbec245e7400d33aULL, 0x7cde654e50d537d2ULL, 0x04c19fa2fb5708efULL }, { 0x686d78d2eb980b72ULL, 0x70732488b49dcd75ULL, 0xd22fa42e363c429eULL, 0x7ad5e0ef1d0faa63ULL } },
    { "PremultiplyData_RGBA16Q12", i_PremultiplyData_RGBA16Q12, TQ12, ALAST, kvImageNullPointerArgument,
      { 0xfbec245e7400d33aULL, 0x7cde654e50d537d2ULL, 0x04c19fa2fb5708efULL }, { 0x435196a8eed2813aULL, 0xf7b5cfff6ea266f9ULL, 0xe0e679f6df3fd21eULL, 0x9d6b8946437829dbULL } },
    { "UnpremultiplyData_ARGB16Q12", i_UnpremultiplyData_ARGB16Q12, TQ12, AFIRST, kvImageNullPointerArgument,
      { 0x91563f9ecd687041ULL, 0x0a11bb6ec3a7b362ULL, 0x7d390d53fc25bf6dULL }, { 0x50335c7888d89d1cULL, 0x3c0d3017ec07ba32ULL, 0xfa77b916555cecafULL, 0x882c218423f455a1ULL } },
    { "UnpremultiplyData_RGBA16Q12", i_UnpremultiplyData_RGBA16Q12, TQ12, ALAST, kvImageNullPointerArgument,
      { 0x91563f9ecd687041ULL, 0x0a11bb6ec3a7b362ULL, 0x7d390d53fc25bf6dULL }, { 0xfa68e21c3e2d9cf4ULL, 0xbe4df7a46d16070aULL, 0xbaeac6ca1378def3ULL, 0x28e5152cde7f9e4dULL } },
};

// ---- the probe's inputs

static const uint32_t E8[] = { 0, 1, 2, 127, 128, 254, 255 };
static const uint32_t E16U[] = { 0, 1, 2, 255, 256, 257, 32767, 32768, 65533, 65534, 65535 };
static const uint32_t EQ12[] = { 0x8000, 0x8001, 0xf000, 0xffff, 0, 1, 2, 2047, 2048, 4095, 4096, 4097, 8192, 32766,
                                 32767 };
static const uint32_t EF[] = { 0, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x40000000, 0x3fc00000, 0xbf000000,
    0x00000001, 0x007fffff, 0x00800000, 0x7f7fffff, 0x7f800000, 0xff800000, 0x7fc00000, 0x7fc12345, 0x7fa00001,
    0xffc00001, 0x3eaaaaab, 0x3dcccccd, 0x437f0000, 0x0da24260, 0x7149f2ca };
static const uint32_t EH[] = { 0, 0x8000, 0x3c00, 0xbc00, 0x3800, 0x4000, 0x3e00, 0xb800, 0x0001, 0x03ff, 0x0400,
    0x7bff, 0x7c00, 0xfc00, 0x7e00, 0x7e12, 0x7d00, 0xfe01, 0x3555, 0x2e66, 0x5bf8, 0x0002, 0x1000 };
static const struct { const uint32_t *v; int n; } EDGE[] = {
    { E8, 7 }, { E16U, 11 }, { EQ12, 15 }, { EF, 23 }, { EH, 23 } };
static const int SIZE[] = { 1, 2, 2, 4, 2 };

static uint64_t g_random;
static void seed(uint64_t s) { g_random = 0x9e3779b97f4a7c15ULL ^ (s * 0x2545f4914f6cdd1dULL); }
static uint32_t rnd(void) {
    g_random ^= g_random << 13;
    g_random ^= g_random >> 7;
    g_random ^= g_random << 17;
    return (uint32_t)(g_random >> 16);
}
static uint32_t sample(int type) {
    uint32_t r = rnd(), v = rnd();
    if (!(r & 15)) return EDGE[type].v[v % EDGE[type].n];
    if (type == T8) return v & 255;
    if (type == T16U) return v & 65535;
    if (type == TQ12) return (r >> 4) % 3 == 0 ? v & 65535 : v % 4097;
    unsigned kind = (r >> 4) & 3;
    float u = (float)(v & 0xffffff) / 16777216.0f;
    if (kind == 3) return type == TF ? v : v & 65535;
    if (kind == 2) u = fmaf(u, 6.0f, -2.0f);
    if (type == TF) {
        uint32_t bits;
        memcpy(&bits, &u, 4);
        return bits;
    }
#if defined(__arm64__)
    __fp16 half = (__fp16)u;
    uint16_t bits;
    memcpy(&bits, &half, 2);
    return bits;
#else
    return 0;  // the half float hashes are not checked
#endif
}
static uint32_t mixed(int type) { return rnd() & 1 ? EDGE[type].v[rnd() % EDGE[type].n] : sample(type); }

enum { PIXELS = 256 * 264, BYTES = PIXELS * 16 };
static uint8_t g_src[BYTES], g_alpha[BYTES], g_dest[BYTES], g_copy[BYTES];

static void put(uint8_t *p, int size, size_t i, uint32_t v) { memcpy(p + i * size, &v, size); }
static uint32_t get(const uint8_t *p, int size, size_t i) {
    uint32_t v = 0;
    memcpy(&v, p + i * size, size);
    return v;
}
static int alpha_index(const Function *f) { return f->layout == AFIRST ? 0 : 3; }
static int colour_index(const Function *f, int k) { return f->layout == AFIRST ? k + 1 : k; }
static void set_pixel(const Function *f, size_t i, const uint32_t colour[3], uint32_t alpha) {
    int size = SIZE[f->type];
    if (f->layout == PLANAR) {
        put(g_src, size, i, colour[0]);
        put(g_alpha, size, i, alpha);
        return;
    }
    for (int k = 0; k < 3; k++)
        put(g_src, size, i * 4 + colour_index(f, k), colour[k]);
    put(g_src, size, i * 4 + alpha_index(f), alpha);
}
static size_t pixel_bytes(const Function *f) { return (size_t)SIZE[f->type] * (f->layout == PLANAR ? 1 : 4); }

static vImage_Error run(const Function *f, size_t width, size_t height, vImage_Flags flags) {
    size_t row = width * pixel_bytes(f);
    vImage_Buffer s = { g_src, height, width, row }, a = { g_alpha, height, width, row },
                  d = { g_dest, height, width, row };
    return f->call(&s, &a, &d, flags);
}

static uint64_t fnv(uint64_t hash, uint32_t v, int size) {
    for (int b = 0; b < size; b++)
        hash = (hash ^ (uint8_t)(v >> (8 * b))) * 1099511628211ULL;
    return hash;
}
static const uint64_t FNV_START = 1469598103934665603ULL;

// ---- the probe's groups

// Every (colour, alpha) pair for 8 bits, else edge pairs and a seeded sample; one hash per colour channel.
static void test_data(const Function *f) {
    int type = f->type, size = SIZE[type], channels = f->layout == PLANAR ? 1 : 4;
    size_t ne = EDGE[type].n, width = 256, height = type == T16U || type == TQ12 ? 264 : 256;
    seed(45 + type);
    for (size_t i = 0; i < width * height; i++) {
        uint32_t colour[3], alpha;
        if (type == T8) {
            alpha = (uint32_t)(i >> 8);
            for (int k = 0; k < 3; k++) colour[k] = (uint32_t)(i + 85 * k) & 255;
        } else if (i < ne * ne) {
            alpha = EDGE[type].v[i / ne];
            for (int k = 0; k < 3; k++) colour[k] = EDGE[type].v[(i + k) % ne];
        } else {
            alpha = sample(type);
            for (int k = 0; k < 3; k++) colour[k] = sample(type);
        }
        set_pixel(f, i, colour, alpha);
    }
    CHECK(run(f, width, height, kvImageDoNotTile) == kvImageNoError);
    for (int k = 0; k < (f->layout == PLANAR ? 1 : 3); k++) {
        int c = f->layout == PLANAR ? 0 : colour_index(f, k);
        static uint32_t ordered[PIXELS];
        for (size_t p = 0; p < width * height; p++) {
            // 8 bits: the probe lists the results in (alpha, colour) order
            size_t at = p;
            if (type == T8) {
                uint32_t alpha = f->layout == PLANAR ? g_alpha[p] : g_src[p * 4 + alpha_index(f)];
                at = alpha * 256 + g_src[p * channels + c];
            }
            ordered[at] = get(g_dest, size, p * channels + c);
        }
        uint64_t hash = FNV_START;
        for (size_t p = 0; p < width * height; p++)
            hash = fnv(hash, ordered[p], size);
        if (f->data[k]) CHECK(hash == f->data[k]);
    }
}

// Mixed edge and random values at sizes with and without a partial group of pixels at the end of a row.
static void test_sizes(const Function *f) {
    static const size_t dim[][2] = { { 1, 1 }, { 5, 3 }, { 16, 2 }, { 67, 5 } };
    for (int i = 0; i < 4; i++) {
        size_t width = dim[i][0], height = dim[i][1];
        seed(100 + i);
        for (size_t p = 0; p < width * height; p++) {
            uint32_t colour[3], alpha = mixed(f->type);
            for (int k = 0; k < 3; k++) colour[k] = mixed(f->type);
            set_pixel(f, p, colour, alpha);
        }
        CHECK(run(f, width, height, 0) == kvImageNoError);
        uint64_t hash = FNV_START;
        for (size_t j = 0; j < width * height * pixel_bytes(f); j++)
            hash = fnv(hash, g_dest[j], 1);
        if (f->size[i]) CHECK(hash == f->size[i]);
    }
}

int main(void) {
    for (size_t i = 0; i < sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0]); i++) {
        const Function *f = &FUNCTIONS[i];
        g_name = f->name;
#if !defined(__arm64__)
        // the float hashes are arm64 results
        if (f->type != TF && f->type != TH)
#endif
        {
            test_data(f);
            test_sizes(f);
        }
    }
    printf("vimage_premultiply_9a3f: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures ? 1 : 0;
}
