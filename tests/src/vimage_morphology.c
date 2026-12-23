// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's dilate, erode, max and min functions. The inputs are regenerated with the generators of guest
// probe G-XM65 (Apple's library on arm64) and the outputs compared by its FNV hashes. A pin is Apple's own hash where
// the probe printed one for the case; the others, and those of the float wild and NaN cases, in which every NaN result
// is replaced by 0x7fc00000 before hashing, come from a Python model that reproduces Apple's lines.
// Marker: vimage_morphology_c41e.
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

typedef vImage_Error (*dilate8_t)(const vImage_Buffer *, const vImage_Buffer *, vImagePixelCount, vImagePixelCount,
                                  const unsigned char *, vImagePixelCount, vImagePixelCount, vImage_Flags);
typedef vImage_Error (*dilateF_t)(const vImage_Buffer *, const vImage_Buffer *, vImagePixelCount, vImagePixelCount,
                                  const float *, vImagePixelCount, vImagePixelCount, vImage_Flags);
typedef vImage_Error (*max_t_)(const vImage_Buffer *, const vImage_Buffer *, void *, vImagePixelCount,
                              vImagePixelCount, vImagePixelCount, vImagePixelCount, vImage_Flags);

#define CASES 20
typedef struct {
    const char *name;
    dilate8_t dilate8;      // one of these three is set
    dilateF_t dilateF;
    max_t_ extremum;
    bool isFloat;
    int channels;
    uint64_t hash[CASES];   // 0: not reproduced, so not compared
    uint64_t width;
    uint64_t alpha[2];      // the first channel of the two cases with kvImageLeaveAlphaUnchanged
} Function;

#define D8(n) #n, vImage##n, NULL, NULL
#define DF(n) #n, NULL, vImage##n, NULL
#define M(n) #n, NULL, NULL, vImage##n

static const Function FUNCTIONS[] = {
    { D8(Dilate_Planar8), false, 1,
      { 0xc12390a8fc674fe1ULL, 0xd7c1d85663a9d422ULL, 0x511c133b99abe61eULL, 0x26706dae0e2aeb2cULL,
        0xee6b43c522ce722cULL, 0xb132fd221f001d96ULL, 0x9f85fd5ee7e0c2f9ULL, 0x511c133b99abe61eULL,
        0x7c9c6415fb28c1abULL, 0x1bf3d4e00945a90fULL, 0x7c9c6415fb28c1abULL, 0xd17992662b2a093cULL,
        0x62c16c76b09f0ecaULL, 0x6c9ac106604d7d8aULL, 0x31ff358e6180e513ULL, 0xfd83e8e7f6ffe5f3ULL,
        0x0c31f160230b16adULL, 0xd37a213b3fe76777ULL, 0x784418d3c1ba3b94ULL, 0xce03de2cfeee108eULL },
      0x550ecf3206a7cd27ULL, { 0, 0 } },
    { DF(Dilate_PlanarF), true, 1,
      { 0xd0797fffea1acc83ULL, 0x12b6ee0d0359412fULL, 0xf7a39e0bc6b448c6ULL, 0x615c248ccb4e2e04ULL,
        0xec64644fb4410aa9ULL, 0x50ceba14d46929a7ULL, 0xbf3ff469fe93d3c7ULL, 0xf7a39e0bc6b448c6ULL,
        0x76fbd5f6e895cc96ULL, 0x0cba2c1f51e3c0bfULL, 0x76fbd5f6e895cc96ULL, 0x31141fe3fd678419ULL,
        0xc83bace25c5d9cd5ULL, 0xd949c93916428065ULL, 0x56bd4a0412981337ULL, 0x8b4bbe68c41400c6ULL,
        0xf5aaf8f847d614e5ULL, 0xfaf751db521695eaULL, 0x094a5c67f067946aULL, 0x0b94036311af1108ULL },
      0xd054d4489a6cc477ULL, { 0, 0 } },
    { D8(Dilate_ARGB8888), false, 4,
      { 0x1d24c5d27abf4df8ULL, 0x7b83cecf7b004e0bULL, 0x306dd6da20b4a5d9ULL, 0xb41aa895099afd08ULL,
        0xa828d25e912fd6e3ULL, 0x369b3721b40390dcULL, 0x4f7903948d39282eULL, 0xd00a4eaaf7289209ULL,
        0x8a9e1d50f8a0b590ULL, 0x0c8a0c8708d6d911ULL, 0x0014d10de14f773fULL, 0xf4fea7a6395ceec9ULL,
        0x5deea83b31f77130ULL, 0x2d589b9a7ad7d1a2ULL, 0x7fb7688de0861e23ULL, 0x95946c349bf497f2ULL,
        0xb54c445186ccab57ULL, 0xeaba6b73664b2cdeULL, 0xf631c191de988d8aULL, 0xf2e342d76705e974ULL },
      0xa2c69e1c088d2b51ULL, { 0x8bfa3f7f8bb4a3a8ULL, 0x4bbd1e8376356773ULL } },
    { DF(Dilate_ARGBFFFF), true, 4,
      { 0x1035f8f3f2399776ULL, 0xc236c3a663e5be65ULL, 0xb7a0d0d620e463beULL, 0x3bfa3dfc690de2abULL,
        0xa09a5a469610eb95ULL, 0xf56521e11f45cf91ULL, 0x83b19f7f7459892fULL, 0xd855c7050677842eULL,
        0xe02635a7c617751fULL, 0xa6d7b8b8d80a33c3ULL, 0x23db638d4cfffdb3ULL, 0x4bfc8623949528e5ULL,
        0xa5de76428dacdaa6ULL, 0xa8c99b60a198441bULL, 0xb6e598a933605867ULL, 0x187c4d54c54cad76ULL,
        0xe00c7e5523adc9fbULL, 0xb8270988ca868ee3ULL, 0xe08b8c7999307ce3ULL, 0xfa9f1fd5f07ccb2bULL },
      0x7c30d0f3335a8640ULL, { 0xdbf6ed20553f43f5ULL, 0x8ca6e4d994734b7cULL } },
    { D8(Erode_Planar8), false, 1,
      { 0x309588ce720673c1ULL, 0xd7c1d85663a9d422ULL, 0x781f8bf588d510a8ULL, 0x3d153e22e311f522ULL,
        0x0b9a339977b25cd3ULL, 0x34df319f7366e20dULL, 0x0f47a174fd59a4c7ULL, 0x781f8bf588d510a8ULL,
        0xbac13fbcbd42e4a6ULL, 0xd2977408e7793276ULL, 0xbac13fbcbd42e4a6ULL, 0xd12452eb8e85d24cULL,
        0xa480eedb1b672983ULL, 0xb321032048fa3875ULL, 0x918fda6397f3ea53ULL, 0x305bb66eb85ed4a4ULL,
        0xaaa990712d12d2d9ULL, 0x5dee42b57ca655e8ULL, 0x8dcfefa77d9c6bdbULL, 0x03f9e6b68b820604ULL },
      0xe75d2cc401d9d32aULL, { 0, 0 } },
    { DF(Erode_PlanarF), true, 1,
      { 0xb2ff34324423522cULL, 0x12b6ee0d0359412fULL, 0x12df97c988c00db3ULL, 0x1e3e8fe3f888ed24ULL,
        0xb679770f3ba5f25aULL, 0x720468c3e2625b4bULL, 0xc25b4c7a17f7fcf4ULL, 0x12df97c988c00db3ULL,
        0xf57a873017b7134aULL, 0x7469b071ed683decULL, 0xf57a873017b7134aULL, 0x574f51bf3e503edaULL,
        0x060cc128ff0db0d1ULL, 0x9dac7fcbe8e58832ULL, 0x1246ad4ea0ee1843ULL, 0xaac4fba3b9befa40ULL,
        0x731cdacd2f3fb248ULL, 0xfaf751db521695eaULL, 0x094a5c67f067946aULL, 0x485d316630da107cULL },
      0xdf602f98dbb40ae9ULL, { 0, 0 } },
    { D8(Erode_ARGB8888), false, 4,
      { 0xf4961e8e5b74afcaULL, 0x7b83cecf7b004e0bULL, 0x3db2e4a7d38bd6c8ULL, 0x3cbaaf8029223b0fULL,
        0x98daf2237e831ac3ULL, 0x2dcfe5a2abfd2ae0ULL, 0x79ee7515fe870b0fULL, 0xdc4b36fbc723b4caULL,
        0x47feda9bce033388ULL, 0x3a35fad93b9757c8ULL, 0x66f650d1a2c4f573ULL, 0x8bddecf4fca5b9feULL,
        0x48cce87ec1f59d34ULL, 0xb3ba246c12fac618ULL, 0xac7f7a3230520ea3ULL, 0x00c133694b5a2a7bULL,
        0x668da0dcc0395c5fULL, 0xdc14f1c325171e86ULL, 0xc9c1b61b39a0365cULL, 0xce1511e883d12d93ULL },
      0x65a5e70e7343c2c7ULL, { 0x8bfa3f7f8bb4a3a8ULL, 0x4bbd1e8376356773ULL } },
    { DF(Erode_ARGBFFFF), true, 4,
      { 0xcfe40fece9d421ddULL, 0xc236c3a663e5be65ULL, 0x8ef725259f470bb9ULL, 0x5ce81274113360c8ULL,
        0x2265d6026693223eULL, 0xea1479f3d41e261fULL, 0x43a5ee655ff030a9ULL, 0xf8d01a61a1523ca9ULL,
        0x8ab6fb894ad49689ULL, 0x6c7d7014036d1e06ULL, 0x0157a191d52f128aULL, 0xfb0586cd66325ba3ULL,
        0xf41b2b460f083109ULL, 0x3c120502fadb4d0fULL, 0x521c13fc82670df7ULL, 0x6394e4a7ebae3bc5ULL,
        0x5be3fc18dcc84329ULL, 0xb8270988ca868ee3ULL, 0xe08b8c7999307ce3ULL, 0xb677e2fda539bf55ULL },
      0x95a9bf6f3c73fe6eULL, { 0xdbf6ed20553f43f5ULL, 0x8ca6e4d994734b7cULL } },
    { M(Max_Planar8), false, 1,
      { 0x8afc0b5a64b9998dULL, 0xd7c1d85663a9d422ULL, 0x2c1c13c2d5d3ea4bULL, 0xd03e10c2d977171fULL,
        0xee6b43c522ce722cULL, 0x8afc0b5a64b9998dULL, 0x8afc0b5a64b9998dULL, 0x2c1c13c2d5d3ea4bULL,
        0xdfdf0fbe26673e37ULL, 0xb4907d811707ca60ULL, 0xdfdf0fbe26673e37ULL, 0xd17992662b2a093cULL,
        0x62c16c76b09f0ecaULL, 0x330e4fa14a7ae48aULL, 0x31ff358e6180e513ULL, 0x61105ee2ab0cb80aULL,
        0x0c31f160230b16adULL, 0xa6519d75095505a9ULL, 0x8afc0b5a64b9998dULL, 0xce03de2cfeee108eULL },
      0xa1a0acc75fcd9734ULL, { 0, 0 } },
    { M(Max_PlanarF), true, 1,
      { 0x07bb0a48c4596431ULL, 0x12b6ee0d0359412fULL, 0x580f6130d1378f02ULL, 0xe63d034b73685f73ULL,
        0x2e373951fb3d35eaULL, 0x07bb0a48c4596431ULL, 0x07bb0a48c4596431ULL, 0x580f6130d1378f02ULL,
        0xf5132007e1478bb8ULL, 0xb9e2725dcf898568ULL, 0xf5132007e1478bb8ULL, 0x2fa183a08531045aULL,
        0xc83bace25c5d9cd5ULL, 0x7327b3ac456d67b5ULL, 0x56bd4a0412981337ULL, 0xb414ba17c22ca796ULL,
        0, 0xbee2cde8d1d2e46cULL, 0x07bb0a48c4596431ULL, 0 },
      0xf259e767a6bd0941ULL, { 0, 0 } },
    { M(Max_ARGB8888), false, 4,
      { 0x4d74bd501253a357ULL, 0x7b83cecf7b004e0bULL, 0xbb2bf2a3f59597a2ULL, 0x1c3fcede8880292cULL,
        0x2062aa9777cdaba3ULL, 0x4d74bd501253a357ULL, 0x4d74bd501253a357ULL, 0xc7aecc17cbe0d35aULL,
        0xb4b641a969387e97ULL, 0x72024a5ad87aec43ULL, 0x25681650eed6fd9aULL, 0x450af9e490b57e9aULL,
        0x5deea83b31f77130ULL, 0x803ab7bf97d00cc2ULL, 0x7fb7688de0861e23ULL, 0x419d5f336b47d34fULL,
        0xb54c445186ccab57ULL, 0x9b39b08e938f4b30ULL, 0x4d74bd501253a357ULL, 0xf2e342d76705e974ULL },
      0x74da94884d77cee4ULL, { 0xd1a6cae9733506ebULL, 0xf96f111216e1e06eULL } },
    { M(Max_ARGBFFFF), true, 4,
      { 0x4b54f1fc9f2835b0ULL, 0xc236c3a663e5be65ULL, 0x54de6a59f6828f5eULL, 0x38dc9a5fa6bbc900ULL,
        0x5b3d0a53b6c010e3ULL, 0x4b54f1fc9f2835b0ULL, 0x4b54f1fc9f2835b0ULL, 0x31b4970f79a2dafeULL,
        0x13a69c8bb4c48b1cULL, 0x72a7b514348abe90ULL, 0x78dbe85113811ec2ULL, 0x430bea4d90416bc1ULL,
        0xa5de76428dacdaa6ULL, 0xe4729fced3f3176aULL, 0xb6e598a933605867ULL, 0xbeb5116e68a6ab07ULL,
        0x36ec68d7ba384a75ULL, 0x519b602a6ef200d6ULL, 0x4b54f1fc9f2835b0ULL, 0 },
      0xc9d48b58359e72d9ULL, { 0xf1a171d3dbe1775bULL, 0xbac2f1fa633b8101ULL } },
    { M(Min_Planar8), false, 1,
      { 0xdf2ba7a6feaf991eULL, 0xd7c1d85663a9d422ULL, 0xceee6bc11c5a0bb7ULL, 0xe4fb6d11883d2955ULL,
        0x0b9a339977b25cd3ULL, 0xdf2ba7a6feaf991eULL, 0xdf2ba7a6feaf991eULL, 0xceee6bc11c5a0bb7ULL,
        0x9b881047245e1dcaULL, 0xcbfffff322cbbc15ULL, 0x9b881047245e1dcaULL, 0x912efadae21a592aULL,
        0xa480eedb1b672983ULL, 0xe82d4e17b2b692d7ULL, 0x918fda6397f3ea53ULL, 0xd6cc803de60dff29ULL,
        0xaaa990712d12d2d9ULL, 0xd6feb7406939b430ULL, 0xdf2ba7a6feaf991eULL, 0x03f9e6b68b820604ULL },
      0xab03167b075331abULL, { 0, 0 } },
    { M(Min_PlanarF), true, 1,
      { 0x3b53ee61fd238e5aULL, 0x12b6ee0d0359412fULL, 0x912eec45391d40dfULL, 0xfb678c167420dd72ULL,
        0x0b9a339977b25cd3ULL, 0x3b53ee61fd238e5aULL, 0x3b53ee61fd238e5aULL, 0x912eec45391d40dfULL,
        0xfe634b32a3969455ULL, 0xe9d48682cba22bf8ULL, 0xfe634b32a3969455ULL, 0xea1e9a25c16623cbULL,
        0x060cc128ff0db0d1ULL, 0x1f4a1fc2260613d6ULL, 0x1246ad4ea0ee1843ULL, 0x08374058e824c718ULL,
        0, 0xe960ad9a56122beeULL, 0x3b53ee61fd238e5aULL, 0 },
      0xfee347d085c43148ULL, { 0, 0 } },
    { M(Min_ARGB8888), false, 4,
      { 0xab62fe8248b69132ULL, 0x7b83cecf7b004e0bULL, 0xe53374e0fb456109ULL, 0xbe828c48a3aba087ULL,
        0x98daf2237e831ac3ULL, 0xab62fe8248b69132ULL, 0xab62fe8248b69132ULL, 0xce0212453adbd9c8ULL,
        0xfd38f5ee0f25b0e8ULL, 0x56eb418c0300d48aULL, 0x0882a909942afae0ULL, 0xe7b853bd0a101948ULL,
        0x48cce87ec1f59d34ULL, 0xb1517b3cbfea4599ULL, 0xac7f7a3230520ea3ULL, 0xbfa8f38b0947d1efULL,
        0x668da0dcc0395c5fULL, 0x7667376d4df39df6ULL, 0xab62fe8248b69132ULL, 0xce1511e883d12d93ULL },
      0x8009d43d0b43c064ULL, { 0xfde1befb35a3cea2ULL, 0x61d0a1e248786dabULL } },
    { M(Min_ARGBFFFF), true, 4,
      { 0xb598eb8c17acfa7eULL, 0xc236c3a663e5be65ULL, 0x4b8f6cc54355e568ULL, 0x707b3b43a6cfa372ULL,
        0x98daf2237e831ac3ULL, 0xb598eb8c17acfa7eULL, 0xb598eb8c17acfa7eULL, 0x0943dcf4bf181126ULL,
        0x0b684168dd5fd279ULL, 0xf886a69f9852391aULL, 0x037d2e6781907ef2ULL, 0x058cd1cf1f159929ULL,
        0xf41b2b460f083109ULL, 0x3101244ba5d5689cULL, 0x521c13fc82670df7ULL, 0xaa54d293a2d732b9ULL,
        0xd834da6123ae12e1ULL, 0x31e99bf0fe7b4b1fULL, 0xb598eb8c17acfa7eULL, 0 },
      0x82318f3bb70f9b77ULL, { 0x5e4370cee875aea9ULL, 0x2b66f7f83f1f4d30ULL } },
};
#define FUNCTION_COUNT (sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0]))

enum { RANDOM, WILD, NAN_PIXEL };
typedef struct {
    int sw, sh, dw, dh, ox, oy, kh, kw, kind, seed, input;
    bool leave;
    int pad;                // bytes after each source row
} Case;

static const Case CASE[CASES] = {
    { 37, 19, 37, 19, 0, 0, 3, 3, 1, 6000 }, { 37, 19, 37, 19, 0, 0, 1, 1, 1, 6001 },
    { 37, 19, 37, 19, 0, 0, 5, 7, 1, 6004 }, { 37, 19, 37, 19, 0, 0, 1, 41, 1, 6010 },
    { 37, 19, 37, 19, 0, 0, 23, 41, 1, 6012 }, { 37, 19, 37, 19, 0, 0, 3, 3, 3, 6000 },
    { 37, 19, 37, 19, 0, 0, 3, 3, 2, 6000 }, { 37, 19, 37, 19, 0, 0, 5, 7, 1, 6004, RANDOM, true },
    // regions of interest
    { 23, 17, 11, 7, 5, 3, 5, 5, 1, 6700 }, { 23, 17, 11, 7, 12, 10, 5, 5, 1, 6700 },
    { 23, 17, 11, 7, 5, 3, 5, 5, 1, 6700, RANDOM, true }, { 23, 17, 1, 1, 22, 16, 5, 5, 1, 6700 },
    // small images, one with a kernel larger than the image, and padded source rows
    { 5, 3, 5, 3, 0, 0, 3, 3, 0, 6606 }, { 5, 3, 5, 3, 0, 0, 3, 3, 1, 6607 },
    { 3, 2, 3, 2, 0, 0, 7, 9, 0, 6610 }, { 13, 5, 13, 5, 0, 0, 3, 3, 1, 9668, RANDOM, false, 32 },
    // a NaN pixel, a NaN in the kernel, and NaN, infinities and -0 in the kernel or the image
    { 7, 5, 7, 5, 0, 0, 3, 3, 0, 6608, NAN_PIXEL }, { 5, 3, 5, 3, 0, 0, 3, 3, 4, 6609 },
    { 37, 19, 37, 19, 0, 0, 3, 3, 4, 6000 }, { 37, 19, 37, 19, 0, 0, 3, 3, 0, 6000, WILD },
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

static const uint32_t SPECIAL[] = { 0x7fc00001, 0x7fa00002, 0xffc00003, 0x7f800000, 0xff800000, 0x80000000, 0,
                                    0x3f800000, 0xbf000000, 0x40200000, 0x00000001, 0x7f7fffff };

static uint32_t element(bool isFloat, bool wild) {
    uint32_t r = random32();
    if (!isFloat)
        return !wild && r % 8 == 0 ? (r & 256 ? 255 : 0) : r & 255;
    if (wild)
        return r % 2 ? SPECIAL[(r >> 3) % 12] : bits_of((float)((r >> 8) % 4001) / 1000 - 2);
    return r % 8 == 0 ? bits_of(r & 256 ? 1 : 0) : bits_of((float)(r >> 8) / 16777216.0f);
}

#define MAX_BYTES (37 * 19 * 4 * 4)
#define GUARD 64
static uint8_t g_src[MAX_BYTES], g_dst[MAX_BYTES + GUARD];
static uint8_t g_kernel8[23 * 41];
static float g_kernelF[23 * 41];

static void make_kernel(int count, int centre, int kind) {
    seed(700 + kind);
    for (int i = 0; i < count; i++) {
        uint32_t v = 0;
        if (kind == 1) v = random32() % 40;
        if (kind == 2) v = i == centre ? 30 : 10;
        if (kind == 3) v = i == 0 ? 0 : 100;
        g_kernelF[i] = (float)v / 255.0f;
        if (kind == 4) {
            g_kernelF[i] = float_of(element(true, true));
            v = random32();
        }
        g_kernel8[i] = (uint8_t)v;
    }
}

static void make_image(const Function *f, const Case *c, size_t rowBytes) {
    const size_t size = f->isFloat ? 4 : 1;
    seed(c->seed);
    for (int y = 0; y < c->sh; y++)
        for (int x = 0; x < c->sw; x++)
            for (int k = 0; k < f->channels; k++) {
                uint32_t v;
                if (c->input == NAN_PIXEL) {
                    bool hit = x == 1 + k && y == 1 + (k & 1);
                    v = 100 + x + 10 * y;
                    if (f->isFloat)
                        v = hit ? SPECIAL[0] : bits_of((float)v / 255.0f);
                    else if (hit)
                        v = 255;
                } else {
                    v = element(f->isFloat, c->input == WILD);
                }
                memcpy(g_src + y * rowBytes + (x * f->channels + k) * size, &v, size);
            }
}

static vImage_Error call(const Function *f, const vImage_Buffer *src, const vImage_Buffer *dst, void *temp,
                         vImagePixelCount ox, vImagePixelCount oy, vImagePixelCount kh, vImagePixelCount kw,
                         vImage_Flags flags) {
    if (f->dilate8)
        return f->dilate8(src, dst, ox, oy, g_kernel8, kh, kw, flags);
    if (f->dilateF)
        return f->dilateF(src, dst, ox, oy, g_kernelF, kh, kw, flags);
    return f->extremum(src, dst, temp, ox, oy, kh, kw, flags);
}

static uint64_t fnv(uint64_t h, uint32_t value) {
    for (int i = 0; i < 4; i++)
        h = (h ^ ((value >> (8 * i)) & 255)) * 1099511628211ULL;
    return h;
}
#define FNV_START 1469598103934665603ULL

// Runs a case and adds the destination's elements to *hash, and the first channel's to *alpha when the case leaves it.
static void run(const Function *f, const Case *c, bool oneNan, uint64_t *hash, uint64_t *alpha) {
    const size_t size = f->isFloat ? 4 : 1, pixel = size * f->channels;
    const bool flat = f->extremum != NULL;
    make_kernel(c->kh * c->kw, c->kh / 2 * c->kw + c->kw / 2, flat ? 0 : c->kind);
    make_image(f, c, c->sw * pixel + c->pad);
    vImage_Buffer src = { g_src, c->sh, c->sw, c->sw * pixel + c->pad };
    vImage_Buffer dst = { g_dst, c->dh, c->dw, c->dw * pixel };
    const size_t bytes = c->dh * dst.rowBytes;
    memset(g_dst, 0xaa, sizeof(g_dst));
    CHECK(call(f, &src, &dst, NULL, c->ox, c->oy, c->kh, c->kw,
               kvImageDoNotTile | (c->leave ? kvImageLeaveAlphaUnchanged : 0)) == kvImageNoError);
    for (size_t i = 0; i < bytes / size; i++) {
        uint32_t v = 0;
        memcpy(&v, g_dst + i * size, size);
        if (oneNan && (v & 0x7fffffff) > 0x7f800000)
            v = 0x7fc00000;
        if (c->leave && f->channels == 4 && i % 4 == 0)
            *alpha = fnv(*alpha, v);
        else
            *hash = fnv(*hash, v);
    }
    for (size_t i = bytes; i < bytes + GUARD; i++)
        CHECK(g_dst[i] == 0xaa);
}

static void test_hashes(const Function *f) {
    int leaveCase = 0;
    for (int i = 0; i < CASES; i++) {
        uint64_t hash = FNV_START, alpha = FNV_START;
        run(f, &CASE[i], f->isFloat && i >= 16, &hash, &alpha);
        if (f->hash[i] && hash != f->hash[i]) {
            printf("case %d: %016llx\n", i, (unsigned long long)hash);
            CHECK(hash == f->hash[i]);
        }
        if (CASE[i].leave && f->channels == 4)
            CHECK(alpha == f->alpha[leaveCase++]);
    }
    // widths 1 to 20 and 131
    uint64_t hash = FNV_START;
    for (int w = 0; w < 21; w++) {
        const int width = w < 20 ? w + 1 : 131;
        const Case c = { width, 5, width, 5, 0, 0, 5, 5, 1, 6550 + w };
        run(f, &c, false, &hash, &hash);
    }
    CHECK(hash == f->width);
}

// A call that must return rc and leave the destination alone.
#define UNTOUCHED(c, rc) do { memset(g_dst, 0xaa, 64); CHECK((c) == (rc)); \
        for (int u = 0; u < 64; u++) CHECK(g_dst[u] == 0xaa); } while (0)

static void test_errors(const Function *f) {
    const size_t pixel = (f->isFloat ? 4 : 1) * f->channels;
    // only the Planar8 forms of dilate and erode, and max and min, look at the kernel of an empty destination
    const bool emptyFirst = !f->extremum && (f->isFloat || f->channels == 4);
    memset(g_src, 0, sizeof(g_src));
    make_kernel(16, 5, 0);
    vImage_Buffer src = { g_src, 4, 12, 12 * pixel }, dst = { g_dst, 4, 4, 12 * pixel };
    vImage_Buffer noSrc = src, noDst = dst, empty = dst, wide = dst, tall = dst;
    noSrc.data = noDst.data = NULL;
    empty.height = 0;
    wide.width = 13;
    tall.height = 5;

    UNTOUCHED(call(f, NULL, &dst, NULL, 0, 0, 3, 3, 0), kvImageNullPointerArgument);
    UNTOUCHED(call(f, &src, NULL, NULL, 0, 0, 3, 3, 0), kvImageNullPointerArgument);
    UNTOUCHED(call(f, &noSrc, &dst, NULL, 0, 0, 3, 3, 0), kvImageNullPointerArgument);
    UNTOUCHED(call(f, &src, &noDst, NULL, 0, 0, 3, 3, 0), kvImageNullPointerArgument);
    if (f->dilate8)
        UNTOUCHED(f->dilate8(&src, &dst, 0, 0, NULL, 3, 3, 0), kvImageNullPointerArgument);
    if (f->dilateF)
        UNTOUCHED(f->dilateF(&src, &dst, 0, 0, NULL, 3, 3, 0), kvImageNullPointerArgument);

    UNTOUCHED(call(f, &src, &dst, NULL, 0, 0, 4, 3, 0), kvImageInvalidKernelSize);
    UNTOUCHED(call(f, &src, &dst, NULL, 0, 0, 3, 4, 0), kvImageInvalidKernelSize);
    UNTOUCHED(call(f, &src, &dst, NULL, 0, 0, 0, 3, 0), kvImageInvalidKernelSize);
    // the kernel size before the region of interest
    UNTOUCHED(call(f, &src, &wide, NULL, 100, 0, 4, 4, 0), kvImageInvalidKernelSize);
    UNTOUCHED(call(f, &src, &empty, NULL, 100, 0, 4, 4, 0),
              emptyFirst ? kvImageNoError : kvImageInvalidKernelSize);
    UNTOUCHED(call(f, &src, &empty, NULL, 100, 0, 3, 3, 0), kvImageNoError);
    UNTOUCHED(call(f, &src, &wide, NULL, 0, 0, 3, 3, 0), kvImageRoiLargerThanInputBuffer);
    UNTOUCHED(call(f, &src, &tall, NULL, 0, 0, 3, 3, 0), kvImageRoiLargerThanInputBuffer);
    UNTOUCHED(call(f, &src, &wide, NULL, (vImagePixelCount)-1, 0, 3, 3, 0), kvImageRoiLargerThanInputBuffer);
    UNTOUCHED(call(f, &src, &dst, NULL, 9, 0, 3, 3, 0), kvImageRoiLargerThanInputBuffer);
    UNTOUCHED(call(f, &src, &dst, NULL, 0, 1, 3, 3, 0), kvImageRoiLargerThanInputBuffer);
    // no flag is refused, and an offset of -1 is accepted
    CHECK(call(f, &src, &dst, NULL, 0, 0, 3, 3, 0x40000000) == kvImageNoError);
    CHECK(call(f, &src, &dst, NULL, (vImagePixelCount)-1, (vImagePixelCount)-1, 3, 3, 0) == kvImageNoError);
    if (!f->extremum) {
        UNTOUCHED(call(f, &src, &dst, NULL, 0, 0, 3, 3, kvImageGetTempBufferSize), 0);
        // kernels that cannot exist
        UNTOUCHED(call(f, &src, &dst, NULL, 0, 0, 1, SIZE_MAX, 0), kvImageInvalidKernelSize);
        UNTOUCHED(call(f, &src, &dst, NULL, 0, 0, SIZE_MAX, 3, 0), kvImageInvalidKernelSize);
    }
}

// The sizes of the probe for one 8-bit channel; a wider pixel multiplies all but the 16 bytes at the end.
static void test_temp(const Function *f) {
    static const struct { int w, h, kh, kw; size_t bytes; } SIZES[] = {
        { 37, 19, 3, 3, 1736 }, { 37, 19, 1, 1, 1042 }, { 131, 5, 9, 9, 10796 }, { 5, 131, 9, 9, 2858 },
        { 37, 19, 23, 41, 15850 }, { 1024, 768, 31, 31, 1071896 },
    };
    static uint8_t temp[63352 * 4 + GUARD], first[MAX_BYTES];
    const size_t pixel = (f->isFloat ? 4 : 1) * f->channels;
    for (int i = 0; i < 6; i++) {
        vImage_Buffer src = { g_src, SIZES[i].h, SIZES[i].w, SIZES[i].w * pixel }, dst = src;
        dst.data = g_dst;
        const vImage_Error need = call(f, &src, &dst, NULL, 0, 0, SIZES[i].kh, SIZES[i].kw, kvImageGetTempBufferSize);
        CHECK(need == (vImage_Error)((SIZES[i].bytes - 16) * pixel + 16));
        if (i == 5 || need < 0 || (size_t)need + GUARD > sizeof(temp) || SIZES[i].h * src.rowBytes > MAX_BYTES)
            continue;
        for (size_t k = 0; k < SIZES[i].h * src.rowBytes; k++)
            g_src[k] = (uint8_t)(k * 37 % 61);
        CHECK(call(f, &src, &dst, NULL, 0, 0, SIZES[i].kh, SIZES[i].kw, 0) == kvImageNoError);
        memcpy(first, g_dst, SIZES[i].h * src.rowBytes);
        memset(temp, 0x5a, sizeof(temp));
        CHECK(call(f, &src, &dst, temp, 0, 0, SIZES[i].kh, SIZES[i].kw, 0) == kvImageNoError);
        CHECK(memcmp(first, g_dst, SIZES[i].h * src.rowBytes) == 0);
        for (size_t k = need; k < (size_t)need + GUARD; k++)
            CHECK(temp[k] == 0x5a);
    }
    vImage_Buffer src = { g_src, 3, 5, 5 * pixel }, dst = { g_dst, 3, 5, 5 * pixel };
    UNTOUCHED(call(f, &src, &dst, NULL, 0, 0, SIZE_MAX, 3, kvImageGetTempBufferSize), kvImageMemoryAllocationError);
    // a kernel far larger than the image gives one value per channel everywhere
    memset(g_src, 7, sizeof(g_src));
    CHECK(call(f, &src, &dst, NULL, 0, 0, SIZE_MAX, SIZE_MAX, 0) == kvImageNoError);
    CHECK(memcmp(g_src, g_dst, 3 * dst.rowBytes) == 0);
}

// In place, Max and Min give what they give out of place.
static void test_in_place(const Function *f) {
    static uint8_t expected[MAX_BYTES];
    const Case c = { 37, 19, 37, 19, 0, 0, 5, 7, 0, 6004 };
    const size_t pixel = (f->isFloat ? 4 : 1) * f->channels;
    make_image(f, &c, c.sw * pixel);
    vImage_Buffer src = { g_src, c.sh, c.sw, c.sw * pixel }, dst = src;
    dst.data = expected;
    CHECK(call(f, &src, &dst, NULL, 0, 0, c.kh, c.kw, 0) == kvImageNoError);
    CHECK(call(f, &src, &src, NULL, 0, 0, c.kh, c.kw, 0) == kvImageNoError);
    CHECK(memcmp(g_src, expected, c.sh * src.rowBytes) == 0);
}

// Float Max and Min order -0 below +0 and keep every NaN of a window.
static void test_float_order(void) {
    float in[5] = { -0.0f, 0.0f, -0.0f, 1.0f, NAN }, out[5];
    vImage_Buffer src = { in, 1, 5, sizeof(in) }, dst = { out, 1, 5, sizeof(out) };
    g_name = "float order";
    CHECK(vImageMax_PlanarF(&src, &dst, NULL, 0, 0, 1, 3, 0) == kvImageNoError);
    CHECK(bits_of(out[0]) == 0 && bits_of(out[1]) == 0 && out[2] == 1 && isnan(out[3]) && isnan(out[4]));
    CHECK(vImageMin_PlanarF(&src, &dst, NULL, 0, 0, 1, 3, 0) == kvImageNoError);
    CHECK(bits_of(out[0]) == 0x80000000 && bits_of(out[1]) == 0x80000000 && bits_of(out[2]) == 0x80000000);
    CHECK(isnan(out[3]) && isnan(out[4]));
}

// Which columns use FMAX depends on the offset and on the source's width. Inferred: the probe has no NaN with an
// offset. A column that used the header's MAX would drop the NaN, as two numbers follow it.
static void test_fmax_columns(void) {
    float in[8] = { 0, NAN }, out[4];
    const float kernel[3] = { 0 };
    vImage_Buffer src = { in, 1, 8, sizeof(in) }, dst = { out, 1, 4, sizeof(out) };
    g_name = "FMAX columns";
    CHECK(vImageDilate_PlanarF(&src, &dst, 2, 0, kernel, 1, 3, 0) == kvImageNoError);
    CHECK(isnan(out[0]) && out[1] == 0 && out[2] == 0 && out[3] == 0);
    CHECK(vImageErode_PlanarF(&src, &dst, 2, 0, kernel, 1, 3, 0) == kvImageNoError);
    CHECK(isnan(out[0]) && out[1] == 0 && out[2] == 0 && out[3] == 0);
    // the range also ends earlier: with 3 columns left of the source's edge no group of 4 fits
    in[3] = NAN;
    CHECK(vImageDilate_PlanarF(&src, &dst, 4, 0, kernel, 1, 3, 0) == kvImageNoError);
    CHECK(out[0] == 0);
}

int main(void) {
    for (size_t i = 0; i < FUNCTION_COUNT; i++) {
        g_name = FUNCTIONS[i].name;
        test_hashes(&FUNCTIONS[i]);
        test_errors(&FUNCTIONS[i]);
        if (FUNCTIONS[i].extremum) {
            test_temp(&FUNCTIONS[i]);
            test_in_place(&FUNCTIONS[i]);
        }
    }
    test_float_order();
    test_fmax_columns();
    if (g_failures) {
        printf("vimage_morphology: %d checks failed\n", g_failures);
        return 1;
    }
    printf("vimage_morphology: all checks passed\n");
    return 0;
}
