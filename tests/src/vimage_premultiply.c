// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's premultiply, unpremultiply and clip-to-alpha functions. The expected values come from guest
// probe G-XM45 (Apple's library on arm64): inputs are regenerated with the probe's generator and the outputs compared
// by its FNV hashes, padded and unequal buffers included. Marker: vimage_premultiply_9a3f.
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
    uint64_t data[3], size[4], geom[4];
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
      { 0x94cb3ff04bf223d5ULL, 0, 0 }, { 0x44bd71d473cd6e8bULL, 0xeacb4cc23c7d32acULL, 0x2866293e2d56b804ULL, 0x37317440028311f7ULL },
      { 0xa106b9f59750d06fULL, 0xfc6e4db951107c25ULL, 0x52e2e90deb177c49ULL, 0x732c7f59c83aec7fULL } },
    { "PremultiplyData_ARGB8888", i_PremultiplyData_ARGB8888, T8, AFIRST, kvImageNullPointerArgument,
      { 0x94cb3ff04bf223d5ULL, 0x94cb3ff04bf223d5ULL, 0x94cb3ff04bf223d5ULL }, { 0x2a60ed7688510ef1ULL, 0xa68d98c3b2940050ULL, 0xbff132600bb21398ULL, 0x4b59ae99ec50cdf2ULL },
      { 0x4c567cfbc75c213aULL, 0x972ae57f7a42e2c9ULL, 0x393d10b00599fbb1ULL, 0x5e7501230d51de72ULL } },
    { "PremultiplyData_RGBA8888", i_PremultiplyData_RGBA8888, T8, ALAST, kvImageNullPointerArgument,
      { 0x94cb3ff04bf223d5ULL, 0x94cb3ff04bf223d5ULL, 0x94cb3ff04bf223d5ULL }, { 0xe6230fe81382bbb5ULL, 0xd26d0ba5930fddfaULL, 0xb5ee54feff05849aULL, 0x84e32e2618c3fa90ULL },
      { 0x8d8c17bd8868d5b4ULL, 0x912745027c72c75dULL, 0x1dc3b548683df6c5ULL, 0x49f98cd865a88e0cULL } },
    { "UnpremultiplyData_Planar8", p_UnpremultiplyData_Planar8, T8, PLANAR, kvImageNullPointerArgument,
      { 0x767c65076b1fdbe2ULL, 0, 0 }, { 0x44bd24d473ccebb4ULL, 0xe0e102fc752a6b4cULL, 0xc9fc74071650ff34ULL, 0xa4bc466973386fa3ULL },
      { 0x95dca1999a599df1ULL, 0xdb820c14e7271a03ULL, 0x863cc4db9e551897ULL, 0xaf94867bd62b3904ULL } },
    { "UnpremultiplyData_ARGB8888", i_UnpremultiplyData_ARGB8888, T8, AFIRST, kvImageInternalError,
      { 0xef3b56edb0f32c62ULL, 0xef3b56edb0f32c62ULL, 0xef3b56edb0f32c62ULL }, { 0x23af1479598545fdULL, 0x0d007cf45ce30b25ULL, 0x2da7ab56769ac49fULL, 0xd0662c6577ffa34bULL },
      { 0x2813d579bf2b8c2cULL, 0xa47aa3abb0b56c38ULL, 0x953b26684451f620ULL, 0x58cfc48b2e6ea22cULL } },
    { "UnpremultiplyData_RGBA8888", i_UnpremultiplyData_RGBA8888, T8, ALAST, kvImageInternalError,
      { 0xef3b56edb0f32c62ULL, 0xef3b56edb0f32c62ULL, 0xef3b56edb0f32c62ULL }, { 0xe46f0a66365e04c5ULL, 0x80ef56e5bc2b1b11ULL, 0x4b669c1b53eb40fbULL, 0x38869cf09064580bULL },
      { 0xea7fd8e5623a162eULL, 0x6be8f7a78017197aULL, 0xfea89c337031d0e6ULL, 0x3218851f110a4036ULL } },
    { "ClipToAlpha_Planar8", p_ClipToAlpha_Planar8, T8, PLANAR, kvImageNullPointerArgument,
      { 0xec17bddaf3f5a683ULL, 0, 0 }, { 0x44bcabd473cc1e19ULL, 0xf0893625c3fceb64ULL, 0x8358c3be96a63f65ULL, 0xe06f1883b5f1789aULL },
      { 0x05a649883f4dfbfaULL, 0xf0596c0fc515928fULL, 0xeca014bb6fe2cdb5ULL, 0xba7212880d3cf32fULL } },
    { "ClipToAlpha_ARGB8888", i_ClipToAlpha_ARGB8888, T8, AFIRST, kvImageNullPointerArgument,
      { 0xec17bddaf3f5a683ULL, 0xec17bddaf3f5a683ULL, 0xec17bddaf3f5a683ULL }, { 0x88b7dc77dfbf818aULL, 0xdb914e9867ca1090ULL, 0x45bda130beccd40cULL, 0x4960a452241d49edULL },
      { 0xcb32c2a23c4f9b8fULL, 0x6d304476472125cdULL, 0x5f7b44f975607f30ULL, 0x366bc52805dc38afULL } },
    { "ClipToAlpha_RGBA8888", i_ClipToAlpha_RGBA8888, T8, ALAST, kvImageNullPointerArgument,
      { 0xec17bddaf3f5a683ULL, 0xec17bddaf3f5a683ULL, 0xec17bddaf3f5a683ULL }, { 0x29a24775656b2f08ULL, 0xdef95c7b27a7da8aULL, 0x17731f3df5734832ULL, 0x4df04bf3d39a9d11ULL },
      { 0xefb6ed6af0d2cd17ULL, 0x44e8d75946884b01ULL, 0x9b4027efd632bdbaULL, 0x4c2c3e30a942b623ULL } },
    { "PremultiplyData_PlanarF", p_PremultiplyData_PlanarF, TF, PLANAR, kvImageNullPointerArgument,
      { 0x9b986c6a075197a2ULL, 0, 0 }, { 0x2fa1c3a08531711aULL, 0xcb5551fc5c235f52ULL, 0x5af26942f1d56bf3ULL, 0x31ddb291f1307a6fULL },
      { 0x5fa8cda5735cc5edULL, 0xe51566e4f5036d84ULL, 0xf1baaa019f108041ULL, 0xd355e12e672efba5ULL } },
    { "PremultiplyData_ARGBFFFF", i_PremultiplyData_ARGBFFFF, TF, AFIRST, kvImageNullPointerArgument,
      { 0xe32e22ad5350d068ULL, 0x32e0a4992f432118ULL, 0x88cc991669599d30ULL }, { 0x885c5cb985a8d623ULL, 0xa2f650c7d1f1464fULL, 0xf074af56d09706bfULL, 0x94136a37b73afacbULL },
      { 0x6d3b69768542cf3cULL, 0x765bb40f081093fcULL, 0x15467f8a6fac35b1ULL, 0x3984dd1ff6eb55bbULL } },
    { "PremultiplyData_RGBAFFFF", i_PremultiplyData_RGBAFFFF, TF, ALAST, kvImageNullPointerArgument,
      { 0xe32e22ad5350d068ULL, 0x32e0a4992f432118ULL, 0x88cc991669599d30ULL }, { 0x3450477ae0d5f423ULL, 0xcc225cf0acea8dbbULL, 0x17e85f9527ed90efULL, 0x51b0f3922e4b4233ULL },
      { 0x93fea10181c7e220ULL, 0xdef413616a975feaULL, 0xb2cc3ed033c602a2ULL, 0xa3f8671414468f17ULL } },
    { "UnpremultiplyData_PlanarF", p_UnpremultiplyData_PlanarF, TF, PLANAR, kvImageNullPointerArgument,
      { 0x7b9e8d76346bf906ULL, 0, 0 }, { 0x315446a086a23133ULL, 0x8d0aeb07e91a8326ULL, 0xd2bf0c3a5e694c96ULL, 0xb56b9f2ccbaa40f8ULL },
      { 0x897cd49cdd0e49cbULL, 0x5385de9f0f151223ULL, 0x33a174afdfb08aa0ULL, 0x94b65717d52c9641ULL } },
    { "UnpremultiplyData_ARGBFFFF", i_UnpremultiplyData_ARGBFFFF, TF, AFIRST, kvImageNullPointerArgument,
      { 0x7b9e8d76346bf906ULL, 0xa1853d71c1377158ULL, 0x7c5ee2886a2cae4dULL }, { 0x33376ceb0ed9bc7aULL, 0x89e53a0becbe3d21ULL, 0x5038ddf1060f4ef6ULL, 0xb0cb17888739ba4dULL },
      { 0x9828418328e6c27cULL, 0xe6c4d8b1a7443c97ULL, 0x7a4501849e6b620eULL, 0x91b312a27d4e9fe1ULL } },
    { "UnpremultiplyData_RGBAFFFF", i_UnpremultiplyData_RGBAFFFF, TF, ALAST, kvImageNullPointerArgument,
      { 0x7b9e8d76346bf906ULL, 0xa1853d71c1377158ULL, 0x7c5ee2886a2cae4dULL }, { 0x4d5faee16fadc08aULL, 0x59db293ede8d1a91ULL, 0xc55c24fe5523b9eaULL, 0x98e4ec29f4e3da15ULL },
      { 0xe2e21ff1ef926b1bULL, 0x897951aa1b52bebaULL, 0x5b1d07bb88a256a9ULL, 0x68553f3f6a099f45ULL } },
    { "ClipToAlpha_PlanarF", p_ClipToAlpha_PlanarF, TF, PLANAR, kvImageNullPointerArgument,
      { 0x3cc877a8c073f0d6ULL, 0, 0 }, { 0x872fc26bcc267430ULL, 0x0a98eee73ba6cec9ULL, 0x5b55f6841784bbd7ULL, 0xe5de96aa9b7fde31ULL },
      { 0xe10e295615205e27ULL, 0xd48676e643fad123ULL, 0xaacf00c75551e83dULL, 0xe603ac4797b0ec2eULL } },
    { "ClipToAlpha_ARGBFFFF", i_ClipToAlpha_ARGBFFFF, TF, AFIRST, kvImageNullPointerArgument,
      { 0x3c40c39ea734fe58ULL, 0x4d0fbccc5e8424eeULL, 0xdb8398be07a8f26aULL }, { 0xc6441c6454c70458ULL, 0x3bb3866431628f31ULL, 0x89bd9da6c5846b4dULL, 0xa3b4128f51da96adULL },
      { 0x760c0e5528566c69ULL, 0xf77ba4d33cacf262ULL, 0x70be21676cca960fULL, 0x22886b9d7d901c5eULL } },
    { "ClipToAlpha_RGBAFFFF", i_ClipToAlpha_RGBAFFFF, TF, ALAST, kvImageNullPointerArgument,
      { 0x3c40c39ea734fe58ULL, 0x4d0fbccc5e8424eeULL, 0xdb8398be07a8f26aULL }, { 0x9496dde1dea052a8ULL, 0x49708a5176ed9469ULL, 0x7349b79445899d61ULL, 0x3ba82c7a1a268ae9ULL },
      { 0x1b4363d1f9975a39ULL, 0x36284f5d3a0e3c6eULL, 0xe219cd1c403980c9ULL, 0xf5428d4862ac741aULL } },
    { "PremultiplyData_RGBA16F", i_PremultiplyData_RGBA16F, TH, ALAST, kvImageNullPointerArgument,
      { 0x6610d47ed40df6c6ULL, 0xf97e8cb44951ff30ULL, 0x5f7a15ff9ecf5dc4ULL }, { 0x0d045488d47ba143ULL, 0xce476d8fbe01c19fULL, 0x5a4f2edb5fcb977dULL, 0x860dcd639e4f51b1ULL },
      { 0xbf857f6d1e59768aULL, 0xb4d2b35958fc7662ULL, 0x49fde92964da722cULL, 0x5d4f3f558a901df1ULL } },
    { "UnpremultiplyData_RGBA16F", i_UnpremultiplyData_RGBA16F, TH, ALAST, kvImageNullPointerArgument,
      { 0, 0, 0 }, { 0xf340e97c3b8f98b7ULL, 0x282e07311d54d59dULL, 0xca48ea76288e110bULL, 0 },
      { 0, 0x4a806d1590bb5adbULL, 0x6789e6bcf0799d3dULL, 0 } },
    { "PremultiplyData_ARGB16U", i_PremultiplyData_ARGB16U, T16U, AFIRST, kvImageNullPointerArgument,
      { 0xb7fb4169d75d02cfULL, 0xe44a183558497c5aULL, 0x07019a9b91f098a5ULL }, { 0x29034675a49f07c2ULL, 0xa732796532ffe756ULL, 0xf8333eb5b9dec085ULL, 0xd01c750ddd015a36ULL },
      { 0x508d51e6f3e3a5f1ULL, 0xf526c74e13b6c555ULL, 0x796ce949b907853eULL, 0x5f039ab2f213d0e3ULL } },
    { "PremultiplyData_RGBA16U", i_PremultiplyData_RGBA16U, T16U, ALAST, kvImageNullPointerArgument,
      { 0xb7fb4169d75d02cfULL, 0xe44a183558497c5aULL, 0x07019a9b91f098a5ULL }, { 0x47faa77eaf8b6ebaULL, 0x19b09eb25388bc9aULL, 0x4d2437ebe843c1c5ULL, 0x11233ca1c5245c52ULL },
      { 0xf1bf1795061cd4c9ULL, 0x74b99a73a9090c4dULL, 0x64832536f24e5bbeULL, 0x65c1733d6cd2c5dbULL } },
    { "UnpremultiplyData_ARGB16U", i_UnpremultiplyData_ARGB16U, T16U, AFIRST, kvImageNullPointerArgument,
      { 0x0cc7b57ea6e9ef91ULL, 0xb859abc07b25d4d2ULL, 0x93015b63164197f2ULL }, { 0xd16a84321aa8d0f4ULL, 0xf25a1947bf9c8091ULL, 0x0598aad3809635eeULL, 0xc268be2c424b23cfULL },
      { 0x5f9915047f22819bULL, 0x4083c2cbb9e8ab55ULL, 0x46047277f0531adaULL, 0xcfe6643403f4ebfbULL } },
    { "UnpremultiplyData_RGBA16U", i_UnpremultiplyData_RGBA16U, T16U, ALAST, kvImageNullPointerArgument,
      { 0x0cc7b57ea6e9ef91ULL, 0xb859abc07b25d4d2ULL, 0x93015b63164197f2ULL }, { 0xa1f6a70a894983bcULL, 0x4027201032701bc5ULL, 0x887e1abeb9c47d86ULL, 0x3d8a8561a3d75e13ULL },
      { 0x782bd25994a48643ULL, 0x98f1444e0ab8cca1ULL, 0x8afb6995a7c149f6ULL, 0xd9a132ff0e1786b7ULL } },
    { "PremultiplyData_ARGB16Q12", i_PremultiplyData_ARGB16Q12, TQ12, AFIRST, kvImageNullPointerArgument,
      { 0xfbec245e7400d33aULL, 0x7cde654e50d537d2ULL, 0x04c19fa2fb5708efULL }, { 0x686d78d2eb980b72ULL, 0x70732488b49dcd75ULL, 0xd22fa42e363c429eULL, 0x7ad5e0ef1d0faa63ULL },
      { 0x229cd776828abbbaULL, 0x0753bbb92ab91036ULL, 0x36f7593360b36dfeULL, 0x6e04505aeb3b354eULL } },
    { "PremultiplyData_RGBA16Q12", i_PremultiplyData_RGBA16Q12, TQ12, ALAST, kvImageNullPointerArgument,
      { 0xfbec245e7400d33aULL, 0x7cde654e50d537d2ULL, 0x04c19fa2fb5708efULL }, { 0x435196a8eed2813aULL, 0xf7b5cfff6ea266f9ULL, 0xe0e679f6df3fd21eULL, 0x9d6b8946437829dbULL },
      { 0x4fa658ed6d87e78aULL, 0x891234fb4a360a66ULL, 0xa8f207ae58e668feULL, 0xbd81bb5b069bb89eULL } },
    { "UnpremultiplyData_ARGB16Q12", i_UnpremultiplyData_ARGB16Q12, TQ12, AFIRST, kvImageNullPointerArgument,
      { 0x91563f9ecd687041ULL, 0x0a11bb6ec3a7b362ULL, 0x7d390d53fc25bf6dULL }, { 0x50335c7888d89d1cULL, 0x3c0d3017ec07ba32ULL, 0xfa77b916555cecafULL, 0x882c218423f455a1ULL },
      { 0x96d775f799c91889ULL, 0x01d69dabfbaee33dULL, 0x0bce0dc9c44c972dULL, 0x541c01e4c7c35879ULL } },
    { "UnpremultiplyData_RGBA16Q12", i_UnpremultiplyData_RGBA16Q12, TQ12, ALAST, kvImageNullPointerArgument,
      { 0x91563f9ecd687041ULL, 0x0a11bb6ec3a7b362ULL, 0x7d390d53fc25bf6dULL }, { 0xfa68e21c3e2d9cf4ULL, 0xbe4df7a46d16070aULL, 0xbaeac6ca1378def3ULL, 0x28e5152cde7f9e4dULL },
      { 0x04695a9f847b441dULL, 0xc0b9b9c74e733049ULL, 0x5ace5152e4264a75ULL, 0x61a389e3fa199841ULL } },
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

// The probe's buffers with padded rows: an 8x4 destination, then one change each. src, alpha and dest sit in fixed
// slots, and every byte of the destination slot outside the rows of dest must stay as it was.
enum { SLOT = 8192 };
static void test_geometry(const Function *f, int hashed) {
    size_t b = pixel_bytes(f), tight = 8 * b + 8;
    for (int i = 0; i < 4; i++) {
        seed(300);
        for (size_t p = 0; p < SLOT / 16; p++) {
            uint32_t colour[3], alpha = mixed(f->type);
            for (int k = 0; k < 3; k++) colour[k] = mixed(f->type);
            set_pixel(f, p, colour, alpha);
        }
        vImage_Buffer s = { g_src, 4, 8, tight }, a = { g_alpha, 4, 8, tight }, d = { g_dest, 4, 8, tight };
        if (i == 0) {  // padded: three different rowBytes
            s.rowBytes = 8 * b + 40;
            a.rowBytes = 8 * b + 16;
            d.rowBytes = 8 * b + 24;
        } else if (i == 1) {  // dst-narrower
            d.width = 5;
        } else if (i == 2) {  // dst-3x2
            d.width = 3;
            d.height = 2;
        } else {  // src-larger, the alpha plane too
            s.width = a.width = 9;
            s.height = a.height = 5;
            s.rowBytes = a.rowBytes = 9 * b + 8;
        }
        memset(g_dest, 0xaa, SLOT);
        CHECK(f->call(&s, &a, &d, 0) == kvImageNoError);
        uint64_t hash = FNV_START;
        for (size_t y = 0; y < d.height; y++) {
            uint8_t *row = g_dest + y * d.rowBytes;
            for (size_t j = 0; j < d.width * b; j++)
                hash = fnv(hash, row[j], 1);
            memset(row, 0xaa, d.width * b);
        }
        if (hashed && f->geom[i]) CHECK(hash == f->geom[i]);
        size_t outside = 0;
        for (size_t j = 0; j < SLOT; j++)
            outside += g_dest[j] != 0xaa;
        CHECK(outside == 0);
    }
}

// ---- arguments, flags and buffers

static void test_arguments(const Function *f) {
    enum { W = 5, H = 3 };
    size_t row = W * pixel_bytes(f), bytes = row * H;
    for (size_t j = 0; j < 2 * bytes; j++) {
        g_src[j] = (uint8_t)(j * 37 + 1);
        g_alpha[j] = (uint8_t)(j * 11 + 3);
    }
    vImage_Buffer s = { g_src, H, W, row }, a = { g_alpha, H, W, row }, d = { g_dest, H, W, row };
    memset(g_dest, 0xaa, bytes);
    CHECK(f->call(&s, &a, &d, 0) == kvImageNoError);
    memcpy(g_copy, g_dest, bytes);

    // flags are ignored, the temp buffer query included
    memset(g_dest, 0xaa, bytes);
    CHECK(f->call(&s, &a, &d, kvImageGetTempBufferSize | 0x40000000) == kvImageNoError);
    CHECK(memcmp(g_dest, g_copy, bytes) == 0);

    // in place
    memcpy(g_dest, g_src, bytes);
    CHECK(f->call(&d, &a, &d, 0) == kvImageNoError);
    CHECK(memcmp(g_dest, g_copy, bytes) == 0);
    if (f->layout == PLANAR) {
        memcpy(g_dest, g_alpha, bytes);
        CHECK(f->call(&s, &d, &d, 0) == kvImageNoError);
        CHECK(memcmp(g_dest, g_copy, bytes) == 0);
    }

    // a destination larger than a source
    vImage_Buffer wider = d, taller = d, narrow = s;
    wider.width++;
    taller.height++;
    narrow.width = 0;
    CHECK(f->call(&s, &a, &wider, 0) == kvImageRoiLargerThanInputBuffer);
    CHECK(f->call(&s, &a, &taller, 0) == kvImageRoiLargerThanInputBuffer);
    CHECK(f->call(&narrow, &a, &d, 0) == kvImageRoiLargerThanInputBuffer);
    if (f->layout == PLANAR)
        CHECK(f->call(&s, &narrow, &d, 0) == kvImageRoiLargerThanInputBuffer);

    // NULL data matters only when there is something to do
    vImage_Buffer none = { NULL, 0, 0, row }, noSrc = s, noDest = d;
    noSrc.data = noDest.data = NULL;
    CHECK(f->call(&none, &none, &none, 0) == kvImageNoError);
    CHECK(f->call(&noSrc, &a, &d, 0) == f->nullData);
    CHECK(f->call(&s, &a, &noDest, 0) == f->nullData);
    // the sizes are checked before the data
    CHECK(f->call(&noSrc, &a, &wider, 0) == kvImageRoiLargerThanInputBuffer);

    // Darling's choice: Apple's library crashes on these
    CHECK(f->call(NULL, &a, &d, 0) == kvImageNullPointerArgument);
    CHECK(f->call(&s, &a, NULL, 0) == kvImageNullPointerArgument);
    if (f->layout == PLANAR) {
        CHECK(f->call(&s, NULL, &d, 0) == kvImageNullPointerArgument);
        vImage_Buffer noAlpha = a;
        noAlpha.data = NULL;
        CHECK(f->call(&s, &noAlpha, &d, 0) == kvImageNullPointerArgument);
    }
}

// Single values from the probe's pos and edge lines.
static void test_values(void) {
    g_name = "values";
    Pixel_8888 in = { 25, 50, 100, 200 }, out;
    vImage_Buffer s = { in, 1, 1, 4 }, d = { out, 1, 1, 4 };
    CHECK(vImageUnpremultiplyData_ARGB8888(&s, &d, 0) == kvImageNoError);
    CHECK(out[0] == 25 && out[1] == 255 && out[2] == 255 && out[3] == 255);
    CHECK(vImagePremultiplyData_BGRA8888(&s, &d, 0) == kvImageNoError);
    CHECK(out[0] == 20 && out[1] == 39 && out[2] == 78 && out[3] == 200);

    // alpha of 16Q12 is clamped to 0...1.0
    int16_t q[4] = { 8192, 2048, 1000, -4096 }, qo[4];
    vImage_Buffer qs = { q, 1, 1, 8 }, qd = { qo, 1, 1, 8 };
    CHECK(vImageUnpremultiplyData_ARGB16Q12(&qs, &qd, 0) == kvImageNoError);
    CHECK(qo[0] == 4096 && qo[1] == 2048 && qo[2] == 1000 && qo[3] == -4096);
    CHECK(vImagePremultiplyData_RGBA16Q12(&qs, &qd, 0) == kvImageNoError);
    CHECK(qo[0] == 0 && qo[1] == 0 && qo[2] == 0 && qo[3] == 0);

    // the one pair on which Apple's Planar8 differs from its interleaved functions, in a group of four pixels
    Pixel_8 c[4] = { 0x81, 0x81, 0x81, 0x81 }, a[4] = { 1, 1, 1, 1 }, r[4];
    vImage_Buffer cs = { c, 1, 4, 4 }, as = { a, 1, 4, 4 }, rd = { r, 1, 4, 4 };
    CHECK(vImageUnpremultiplyData_Planar8(&cs, &as, &rd, 0) == kvImageNoError);
    CHECK(r[0] == 0x7f && r[3] == 0x7f);
    cs.width = as.width = rd.width = 1;
    CHECK(vImageUnpremultiplyData_Planar8(&cs, &as, &rd, 0) == kvImageNoError);
    CHECK(r[0] == 0xff);
}

// Exact float and half values, the same on every architecture.
static void test_exact(void) {
    g_name = "exact";
    float f[4] = { 0.5f, 2, -1, 0.5f }, fo[4];
    vImage_Buffer fs = { f, 1, 1, 16 }, fd = { fo, 1, 1, 16 };
    CHECK(vImagePremultiplyData_RGBAFFFF(&fs, &fd, 0) == kvImageNoError);
    CHECK(fo[0] == 0.25f && fo[1] == 1 && fo[2] == -0.5f && fo[3] == 0.5f);
    CHECK(vImageUnpremultiplyData_RGBAFFFF(&fd, &fd, 0) == kvImageNoError);
    CHECK(fo[0] == 0.5f && fo[1] == 2 && fo[2] == -1 && fo[3] == 0.5f);
    CHECK(vImageClipToAlpha_RGBAFFFF(&fs, &fd, 0) == kvImageNoError);
    CHECK(fo[0] == 0.5f && fo[1] == 0.5f && fo[2] == -1 && fo[3] == 0.5f);

    uint16_t h[4] = { 0x3800, 0x4000, 0xbc00, 0x3800 }, ho[4];
    vImage_Buffer hs = { h, 1, 1, 8 }, hd = { ho, 1, 1, 8 };
    CHECK(vImagePremultiplyData_RGBA16F(&hs, &hd, 0) == kvImageNoError);
    CHECK(ho[0] == 0x3400 && ho[1] == 0x3c00 && ho[2] == 0xb800 && ho[3] == 0x3800);
    CHECK(vImageUnpremultiplyData_RGBA16F(&hd, &hd, 0) == kvImageNoError);
    CHECK(ho[0] == 0x3800 && ho[1] == 0x4000 && ho[2] == 0xbc00 && ho[3] == 0x3800);
}

// What differs after the last whole group of a row: pixel 0 is in a group, the last pixel is not.
static void test_tails(void) {
    g_name = "tails";
    // alpha NaN: ClipToAlpha_PlanarF keeps it in a group and returns the colour after it
    uint32_t c[5], a[5], r[5];
    vImage_Buffer cs = { c, 1, 5, 20 }, as = { a, 1, 5, 20 }, rd = { r, 1, 5, 20 };
    for (int i = 0; i < 5; i++) {
        c[i] = 0x437f0000;
        a[i] = 0x7fc00000;
    }
    CHECK(vImageClipToAlpha_PlanarF(&cs, &as, &rd, 0) == kvImageNoError);
    CHECK(r[0] == 0x7fc00000 && r[4] == 0x437f0000);
#if defined(__arm64__)
    // a zero alpha after the last group comes back with its sign
    for (int i = 0; i < 5; i++) {
        c[i] = 0x3f800000;
        a[i] = 0x80000000;
    }
    CHECK(vImageUnpremultiplyData_PlanarF(&cs, &as, &rd, 0) == kvImageNoError);
    CHECK(r[0] == 0 && r[4] == 0x80000000);
#endif

    // a signalling NaN alpha is quietened in a group only
    uint32_t p[20], po[20];
    vImage_Buffer ps = { p, 1, 5, 80 }, pd = { po, 1, 5, 80 };
    for (int i = 0; i < 20; i++)
        p[i] = i % 4 ? 0x3f800000 : 0x7fa00001;
    CHECK(vImagePremultiplyData_ARGBFFFF(&ps, &pd, 0) == kvImageNoError);
    CHECK(po[0] == 0x7fe00001 && po[16] == 0x7fa00001);
    CHECK(vImageUnpremultiplyData_ARGBFFFF(&ps, &pd, 0) == kvImageNoError);
    CHECK(po[0] == 0x7fe00001 && po[16] == 0x7fa00001);

    // RGBA16F, groups of 8: the sign of 0 * colour in a group, +0 after it, and the signalling NaN again
    uint16_t h[36], ho[36];
    vImage_Buffer hs = { h, 1, 9, 72 }, hd = { ho, 1, 9, 72 };
    for (int i = 0; i < 36; i++)
        h[i] = i % 4 == 3 ? 0 : 0xbc00;
    CHECK(vImageUnpremultiplyData_RGBA16F(&hs, &hd, 0) == kvImageNoError);
    CHECK(ho[0] == 0x8000 && ho[32] == 0);
    for (int i = 3; i < 36; i += 4)
        h[i] = 0x7d00;
    CHECK(vImagePremultiplyData_RGBA16F(&hs, &hd, 0) == kvImageNoError);
    CHECK(ho[3] == 0x7f00 && ho[35] == 0x7d00);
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
#if defined(__arm64__)
        test_geometry(f, 1);
#else
        test_geometry(f, f->type != TF && f->type != TH);
#endif
        test_arguments(f);
    }
    test_values();
    test_exact();
    test_tails();
    printf("vimage_premultiply_9a3f: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures ? 1 : 0;
}
