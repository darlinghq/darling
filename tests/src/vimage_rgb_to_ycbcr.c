// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's ARGB to YpCbCr conversions and their info generator. The expected values come from guest probes
// G-XM60, G-XM66 and G-XM68 (Apple's library on arm64): inputs are regenerated with the probes' generators and the
// outputs compared with the probes' raw values or with hashes of them. Where this differs from Apple on purpose (see
// vImageRGBToYpCbCr.c), the expected value is this implementation's and marked "ours".
// Marker: vimage_rgb_to_ycbcr_4c1d.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
static const char *g_name = "";

#define CHECK(cond) do { if (!(cond)) { \
        if (g_failures++ < 100) printf("FAIL %s line %d: %s\n", g_name, __LINE__, #cond); } } while (0)

// The source, then the destinations, in the SDK's argument order.
typedef vImage_Error (*call_t)(vImage_Buffer *const b[4], const vImage_ARGBToYpCbCr *info, const uint8_t *map,
                               vImage_Flags flags);

#define ONE(n) static vImage_Error call_##n(vImage_Buffer *const b[4], const vImage_ARGBToYpCbCr *i, \
        const uint8_t *m, vImage_Flags f) { return vImageConvert_##n(b[0], b[1], i, m, f); }
#define TWO(n) static vImage_Error call_##n(vImage_Buffer *const b[4], const vImage_ARGBToYpCbCr *i, \
        const uint8_t *m, vImage_Flags f) { return vImageConvert_##n(b[0], b[1], b[2], i, m, f); }
#define THREE(n) static vImage_Error call_##n(vImage_Buffer *const b[4], const vImage_ARGBToYpCbCr *i, \
        const uint8_t *m, vImage_Flags f) { return vImageConvert_##n(b[0], b[1], b[2], b[3], i, m, f); }

ONE(ARGB8888To422CbYpCrYp8)
ONE(ARGB8888To422YpCbYpCr8)
TWO(ARGB8888To422CbYpCrYp8_AA8)
ONE(ARGB8888To444AYpCbCr8)
ONE(ARGB8888To444CbYpCrA8)
ONE(ARGB8888To444CrYpCb8)
THREE(ARGB8888To420Yp8_Cb8_Cr8)
TWO(ARGB8888To420Yp8_CbCr8)
ONE(ARGB8888To444AYpCbCr16)
ONE(ARGB16UTo444AYpCbCr16)
ONE(ARGB8888To444CrYpCb10)
ONE(ARGB16Q12To444CrYpCb10)
ONE(ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10)
ONE(ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10)
ONE(ARGB8888To422CbYpCrYp16)
ONE(ARGB16UTo422CbYpCrYp16)

// ---- the formats: planes, and where the probe puts every field of a block of pixels ----
typedef struct { int uw, ub, xdiv, ydiv; } Plane;           // pixels per unit, bytes per unit, subsampling
typedef struct { int plane, row, unit, off, shift, bits; } Field;
typedef struct {
    int bits, bw, bh, planes;       // planes: of the destination
    Plane plane[3];
    int ny, na, nc;
    Field y[6], a[2], cb[3], cr[3];
} Format;

static const Format F_2VUY = { 8, 2, 1, 1, { { 2, 4, 1, 1 } }, 2, 0, 1,
    { { 0, 0, 0, 1, 0, 8 }, { 0, 0, 0, 3, 0, 8 } }, { { 0 } },
    { { 0, 0, 0, 0, 0, 8 } }, { { 0, 0, 0, 2, 0, 8 } } };
static const Format F_YUVS = { 8, 2, 1, 1, { { 2, 4, 1, 1 } }, 2, 0, 1,
    { { 0, 0, 0, 0, 0, 8 }, { 0, 0, 0, 2, 0, 8 } }, { { 0 } },
    { { 0, 0, 0, 1, 0, 8 } }, { { 0, 0, 0, 3, 0, 8 } } };
static const Format F_A2VY = { 8, 2, 1, 2, { { 2, 4, 1, 1 }, { 1, 1, 1, 1 } }, 2, 2, 1,
    { { 0, 0, 0, 1, 0, 8 }, { 0, 0, 0, 3, 0, 8 } }, { { 1, 0, 0, 0, 0, 8 }, { 1, 0, 1, 0, 0, 8 } },
    { { 0, 0, 0, 0, 0, 8 } }, { { 0, 0, 0, 2, 0, 8 } } };
static const Format F_R408 = { 8, 1, 1, 1, { { 1, 4, 1, 1 } }, 1, 1, 1,
    { { 0, 0, 0, 1, 0, 8 } }, { { 0, 0, 0, 0, 0, 8 } },
    { { 0, 0, 0, 2, 0, 8 } }, { { 0, 0, 0, 3, 0, 8 } } };
static const Format F_V408 = { 8, 1, 1, 1, { { 1, 4, 1, 1 } }, 1, 1, 1,
    { { 0, 0, 0, 1, 0, 8 } }, { { 0, 0, 0, 3, 0, 8 } },
    { { 0, 0, 0, 0, 0, 8 } }, { { 0, 0, 0, 2, 0, 8 } } };
static const Format F_V308 = { 8, 1, 1, 1, { { 1, 3, 1, 1 } }, 1, 0, 1,
    { { 0, 0, 0, 1, 0, 8 } }, { { 0 } },
    { { 0, 0, 0, 2, 0, 8 } }, { { 0, 0, 0, 0, 0, 8 } } };
static const Format F_Y420P3 = { 8, 2, 2, 3, { { 1, 1, 1, 1 }, { 1, 1, 2, 2 }, { 1, 1, 2, 2 } }, 4, 0, 1,
    { { 0, 0, 0, 0, 0, 8 }, { 0, 0, 1, 0, 0, 8 }, { 0, 1, 0, 0, 0, 8 }, { 0, 1, 1, 0, 0, 8 } }, { { 0 } },
    { { 1, 0, 0, 0, 0, 8 } }, { { 2, 0, 0, 0, 0, 8 } } };
static const Format F_Y420P2 = { 8, 2, 2, 2, { { 1, 1, 1, 1 }, { 1, 2, 2, 2 } }, 4, 0, 1,
    { { 0, 0, 0, 0, 0, 8 }, { 0, 0, 1, 0, 0, 8 }, { 0, 1, 0, 0, 0, 8 }, { 0, 1, 1, 0, 0, 8 } }, { { 0 } },
    { { 1, 0, 0, 0, 0, 8 } }, { { 1, 0, 0, 1, 0, 8 } } };
static const Format F_Y416 = { 16, 1, 1, 1, { { 1, 8, 1, 1 } }, 1, 1, 1,
    { { 0, 0, 0, 2, 0, 16 } }, { { 0, 0, 0, 0, 0, 16 } },
    { { 0, 0, 0, 4, 0, 16 } }, { { 0, 0, 0, 6, 0, 16 } } };
static const Format F_V410 = { 10, 1, 1, 1, { { 1, 4, 1, 1 } }, 1, 0, 1,
    { { 0, 0, 0, 0, 12, 10 } }, { { 0 } },
    { { 0, 0, 0, 0, 2, 10 } }, { { 0, 0, 0, 0, 22, 10 } } };
static const Format F_V210 = { 10, 6, 1, 1, { { 6, 16, 1, 1 } }, 6, 0, 3,
    { { 0, 0, 0, 0, 10, 10 }, { 0, 0, 0, 4, 0, 10 }, { 0, 0, 0, 4, 20, 10 }, { 0, 0, 0, 8, 10, 10 },
      { 0, 0, 0, 12, 0, 10 }, { 0, 0, 0, 12, 20, 10 } }, { { 0 } },
    { { 0, 0, 0, 0, 0, 10 }, { 0, 0, 0, 4, 10, 10 }, { 0, 0, 0, 8, 20, 10 } },
    { { 0, 0, 0, 0, 20, 10 }, { 0, 0, 0, 8, 0, 10 }, { 0, 0, 0, 12, 10, 10 } } };
static const Format F_V216 = { 16, 2, 1, 1, { { 2, 8, 1, 1 } }, 2, 0, 1,
    { { 0, 0, 0, 2, 0, 16 }, { 0, 0, 0, 6, 0, 16 } }, { { 0 } },
    { { 0, 0, 0, 0, 0, 16 } }, { { 0, 0, 0, 4, 0, 16 } } };

typedef struct {
    const char *name;
    call_t call;
    const Format *format;
    int yuvType, argbType;
} Function;

#define F(n, format, yuv, argb) { #n, call_##n, &format, yuv, argb }
static const Function FUNCTIONS[] = {
    F(ARGB8888To422CbYpCrYp8, F_2VUY, 0, 0),
    F(ARGB8888To422YpCbYpCr8, F_YUVS, 1, 0),
    F(ARGB8888To422CbYpCrYp8_AA8, F_A2VY, 2, 0),
    F(ARGB8888To444AYpCbCr8, F_R408, 5, 0),
    F(ARGB8888To444CbYpCrA8, F_V408, 7, 0),
    F(ARGB8888To444CrYpCb8, F_V308, 6, 0),
    F(ARGB8888To420Yp8_Cb8_Cr8, F_Y420P3, 3, 0),
    F(ARGB8888To420Yp8_CbCr8, F_Y420P2, 4, 0),
    F(ARGB8888To444AYpCbCr16, F_Y416, 14, 0),
    F(ARGB16UTo444AYpCbCr16, F_Y416, 14, 1),
    F(ARGB8888To444CrYpCb10, F_V410, 8, 0),
    F(ARGB16Q12To444CrYpCb10, F_V410, 8, 2),
    F(ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10, F_V210, 9, 0),
    F(ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10, F_V210, 9, 2),
    F(ARGB8888To422CbYpCrYp16, F_V216, 13, 0),
    F(ARGB16UTo422CbYpCrYp16, F_V216, 13, 1),
};

#define COUNT ((int)(sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0])))
_Static_assert(COUNT == 16, "16 ARGB to YpCbCr conversions");

// ---- expected values ----
// Per case. Apple's, except ours for 10-bit odd/weird where the two differ.
static const uint64_t DATA_HASH[16][7] = {
    { // ARGB8888To422CbYpCrYp8
        0xa072226049929609ULL, 0xa072226049929609ULL, 0x811ca2a7e26e782eULL, 0x89348092a5bce592ULL,
        0x413b69b9f5a2769fULL, 0xd559cce2b30e8837ULL, 0xbb2e0651dd25f943ULL, },
    { // ARGB8888To422YpCbYpCr8
        0xa072226049929609ULL, 0xa072226049929609ULL, 0xf24464499ec209abULL, 0x89348092a5bce592ULL,
        0x7749d4f15baf0400ULL, 0xd559cce2b30e8837ULL, 0x2d534e32f603ea21ULL, },
    { // ARGB8888To422CbYpCrYp8_AA8
        0x76085a69aa50d80aULL, 0x76085a69aa50d80aULL, 0x628c79bac841e401ULL, 0x62c33d328cd0aae5ULL,
        0x8ec0a8cf6192bd00ULL, 0xdd4213fdfebd37c4ULL, 0x3d258975b36c31d4ULL, },
    { // ARGB8888To444AYpCbCr8
        0xb32b16dc4a1de3c1ULL, 0xb32b16dc4a1de3c1ULL, 0x8f84fd69be450246ULL, 0xca29936ecfd87114ULL,
        0x4ff801573d19562cULL, 0x7b22297dcaa6c299ULL, 0xc6a8b56bc3d85f8fULL, },
    { // ARGB8888To444CbYpCrA8
        0xb32b16dc4a1de3c1ULL, 0xb32b16dc4a1de3c1ULL, 0x8f84fd69be450246ULL, 0xca29936ecfd87114ULL,
        0x4ff801573d19562cULL, 0x7b22297dcaa6c299ULL, 0xc6a8b56bc3d85f8fULL, },
    { // ARGB8888To444CrYpCb8
        0x95bbfd4babc7fdfbULL, 0x95bbfd4babc7fdfbULL, 0x39e98339019bd1e8ULL, 0xb64c68a70d82a5e6ULL,
        0xf53d936573fd3dfeULL, 0x127d33392e209293ULL, 0x8e2187374a00572dULL, },
    { // ARGB8888To420Yp8_Cb8_Cr8
        0x5507a2c29bf7722cULL, 0x5507a2c29bf7722cULL, 0xd7f696e424522ad0ULL, 0x5c4df6b1f9883566ULL,
        0x308c35f2e595bdd0ULL, 0xca5bc5f02f54b609ULL, 0x99028fd272111308ULL, },
    { // ARGB8888To420Yp8_CbCr8
        0x5507a2c29bf7722cULL, 0x5507a2c29bf7722cULL, 0xd7f696e424522ad0ULL, 0x5c4df6b1f9883566ULL,
        0x308c35f2e595bdd0ULL, 0xca5bc5f02f54b609ULL, 0x99028fd272111308ULL, },
    { // ARGB8888To444AYpCbCr16
        0xd35b2306fef5b648ULL, 0xd35b2306fef5b648ULL, 0x6f32a738797ba24bULL, 0xd4a6e5c32d3c6699ULL,
        0xb467e0b69241e8b4ULL, 0x665b538bce50948fULL, 0x63a48b97dae0d5e8ULL, },
    { // ARGB16UTo444AYpCbCr16
        0xf10571e13b24fb3eULL, 0xf10571e13b24fb3eULL, 0x99a47c5bfd15bedfULL, 0x43f47283fbe987f6ULL,
        0x3bea4598b1c77606ULL, 0x9a4413d876ea2cf7ULL, 0xc92f2c3fe31263a3ULL, },
    { // ARGB8888To444CrYpCb10
        0x500af07f242b8a2dULL, 0x500af07f242b8a2dULL, 0x17f1ed1b7ee3fe1fULL, 0x3482c5d8b54aef07ULL,
        0x79382442476a2edaULL, 0xe7c890d24a3d7e70ULL, 0x92166c132fc5aa04ULL, },
    { // ARGB16Q12To444CrYpCb10
        0x62ac707fe77a1011ULL, 0x7ab9a39a635641c5ULL, 0x1acad6b44c9197b1ULL, 0x62226d573a73a9feULL,
        0xe2fd998a4d08d6fcULL, 0x306c9606215bf8bfULL, 0x4296f7a33f11c382ULL, },
    { // ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10
        0xd0f28e81d9438b8dULL, 0xd0f28e81d9438b8dULL, 0xb102ab2be89ff132ULL, 0xc5d8ad7e25024214ULL,
        0xae8ad9bafc6838ddULL, 0xa7064d2adb28b752ULL, 0x12ae1ed3e387d7c3ULL, },
    { // ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10
        0x73bb695402bea8a6ULL, 0x833e8456002cfefeULL, 0x0cd21e52ffedb9b3ULL, 0x3fc951200305c982ULL,
        0xfcde02f7796e5872ULL, 0x8cf7937a91b726f5ULL, 0x556dfd7dcde84fbdULL, },
    { // ARGB8888To422CbYpCrYp16
        0xf642c1fdc3a41eb2ULL, 0xf642c1fdc3a41eb2ULL, 0x82dc71ec23574f01ULL, 0xdba259646e4372a1ULL,
        0x4c7940dbd178a2eaULL, 0xec42e2c8828f06c6ULL, 0x80dfab12d6b0a570ULL, },
    { // ARGB16UTo422CbYpCrYp16
        0x6842e2559928df8cULL, 0x6842e2559928df8cULL, 0xc06d3fe00b136356ULL, 0x0df324d5704cb19dULL,
        0x7b84fcdb270c56fcULL, 0x484ebfbcb8a34246ULL, 0x0e5aee359d59f0aeULL, },
};

// Apple's bytes.
static const char *const POSITIONS[16][4] = {
    { // ARGB8888To422CbYpCrYp8
        "ad7b598c", "5b75a664", "6801bc54", "8e35ba28", },
    { // ARGB8888To422YpCbYpCr8
        "7bad8c59", "755b64a6", "016854bc", "358e28ba", },
    { // ARGB8888To422CbYpCrYp8_AA8
        "ad7b598c|1122", "5b75a664|eedd", "6801bc54|ff00", "8e35ba28|00ff", },
    { // ARGB8888To444AYpCbCr8
        "117bad59", "ee755ba6", "ff018082", "0035aab5", },
    { // ARGB8888To444CbYpCrA8
        "ad7b5911", "5b75a6ee", "800182ff", "aa35b500", },
    { // ARGB8888To444CrYpCb8
        "597bad", "a6755b", "820180", "b535aa", },
    { // ARGB8888To420Yp8_Cb8_Cr8
        "7b8c9d66|b6|72", "7564538f|6c|ab", "01549416|80|80", "35283556|92|9e", },
    { // ARGB8888To420Yp8_CbCr8
        "7b8c9d66|b672", "7564538f|6cab", "01549416|8080", "35283556|929e", },
    { // ARGB8888To444AYpCbCr16
        "1111e77ba7ad5158", "eeeef974e25a4ca6", "ffffe7007e7f8181", "0000123591aacdb5", },
    { // ARGB16UTo444AYpCbCr16
        "1144648816b09ab0", "eeaa9a6d86557d56", "ff03ee938d2c7d16", "00803b7301481c89", },
    { // ARGB8888To444CrYpCb10
        "d8fa9e58", "b0355da6", "f8478081", "a84acdb5", },
    { // ARGB16Q12To444CrYpCb10
        "00f03f00", "fc0fc0ff", "5c09c09a", "00f03f00", },
    { // ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10
        "b6be271633e68b272b62662bef893523", "6c4d97298fc9b714c0fec816d365fa18", "a011302f528129250d61011a04cc2b15",
        "3a52832ea054490d0b62a523d4a00b0a", },
    { // ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10
        "00fc0f000000f03f00000000ff030000", "ff03f03f00fc0f00ff03f03f00fc0f00", "0000f03ff4020000ffd30b0000fc4f2f",
        "ffff0f0000fcff3f0000f03fff030000", },
    { // ARGB8888To422CbYpCrYp16
        "a7ade77b5158f88c", "e25af9744ca6e863", "e967e700d8bc7b54", "8b8e12351fbaf427", },
    { // ARGB16UTo422CbYpCrYp16
        "23a16488eba2e4d0", "89759a6da2382e9f", "e280ee936c530129", "ce6b3b733a9dd13a", },
};

// Ours: Apple writes more.
static const uint64_t ODD_HASH[16][24] = {
    { // ARGB8888To422CbYpCrYp8
        0xae086a8ef997a68eULL, 0x45c362a603716b65ULL, 0x5bcfe9d4efcb5d03ULL, 0xe72565ff5a0089b9ULL, },
    { // ARGB8888To422YpCbYpCr8
        0x1d2a67c6519da088ULL, 0x4ba8496149a69845ULL, 0x3729d56a410c57fbULL, 0x9c573a650444c491ULL, },
    { // ARGB8888To422CbYpCrYp8_AA8
        0x1518143eb251af25ULL, 0xcebf3a9e58e9f9b9ULL, 0x83df6944b33b4841ULL, 0x120fd9f7b46b6228ULL, },
    { // ARGB8888To444AYpCbCr8
        0, },
    { // ARGB8888To444CbYpCrA8
        0, },
    { // ARGB8888To444CrYpCb8
        0, },
    { // ARGB8888To420Yp8_Cb8_Cr8
        0x45a890bc919c317aULL, 0x228f47cf8d7698c9ULL, 0xb76537c1a6b1f891ULL, 0xd70ba58bf454968fULL,
        0x55a1ce3d2aa259d4ULL, 0xae8c93a29424c019ULL, 0x7dca32d88fdbf08dULL, 0xb3afc8c876d6c240ULL,
        0x131e3aadb9664f8cULL, 0xdc5134d540bf383dULL, 0xc6356f50fb017fd5ULL, 0x81ff0ad4de00a490ULL, },
    { // ARGB8888To420Yp8_CbCr8
        0x5f103be73e0b017aULL, 0xaa43f6f053789bc9ULL, 0x2a1892e4ad78bdffULL, 0x07ac2ab74b534401ULL,
        0xc120d535739ef3faULL, 0x205e4fc31857c587ULL, 0x2b10ef9c82c0736dULL, 0x7acc50c9478de85aULL,
        0x2fb631ce7a88befcULL, 0xe5d51e3d4ebea6e1ULL, 0xb6341874041f0c39ULL, 0x5a74a7c4592143b0ULL, },
    { // ARGB8888To444AYpCbCr16
        0, },
    { // ARGB16UTo444AYpCbCr16
        0, },
    { // ARGB8888To444CrYpCb10
        0, },
    { // ARGB16Q12To444CrYpCb10
        0, },
    { // ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10
        0xd20d08d9a7a6fe45ULL, 0xe1631a0d29e8abaaULL, 0xaa13d84f9ee98ec8ULL, 0xcaa6a64cc9e6ee4fULL,
        0x990ade8085ede4a5ULL, 0xc0f7ada278a3164bULL, 0x22772e4b305a9d7bULL, 0xafe268561bc2224aULL, },
    { // ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10
        0xe2faf24a26dd3198ULL, 0xbc1999558c2d74ebULL, 0x79d7ecae610ef969ULL, 0x6fe4577c8212023fULL,
        0x5fee3cced26ac7d3ULL, 0x4082284d03f34d83ULL, 0x82bacfce0f30a9ddULL, 0x3e644a96385a9313ULL, },
    { // ARGB8888To422CbYpCrYp16
        0xd69b1e0324438ec8ULL, 0x9e540e395189eddcULL, 0xca7beca35face58aULL, 0xbd61031303511fddULL, },
    { // ARGB16UTo422CbYpCrYp16
        0xf9c09409acb090b2ULL, 0x44fbcc43b6e89e29ULL, 0x700cf665069486f6ULL, 0x4ba807b9c15c4cbcULL, },
};

// Apple's, except ours where Apple writes past the described pixels.
static const uint64_t GEOMETRY_HASH[16][34] = {
    { // ARGB8888To422CbYpCrYp8
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x08553dd863080650ULL, 0xeb1583f34d89a43bULL,
        0xf750b5a3b7e21b1bULL, 0x87593ff22ff5c48fULL, 0x851655ceb9de81adULL, 0xa7dcdc840e5c865bULL,
        0xc305d0a3c199aaadULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0xb9c09abc812e9569ULL,
        0xde28fb2c9945da6eULL, 0x4c597d14f3669a09ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0x589266f0b575c74dULL, 0xe2e353ce31947283ULL, 0xb5260909a60ab07dULL, },
    { // ARGB8888To422YpCbYpCr8
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0xd3f3610e16312ee3ULL, 0x8e4d8ec4972ea1f9ULL,
        0x60340b41e1a7ca6dULL, 0xb6b821b621e265f7ULL, 0x470a1df12724bf35ULL, 0xcdfada6d023687d5ULL,
        0xba7ce0215b63388cULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x00f4e3da082a0416ULL,
        0xbfcc22bfb8686972ULL, 0x0bd665bd3cce9285ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0x8e5c21e55dbf65c1ULL, 0x007ca3da73a015b7ULL, 0x265a92e2c631ba33ULL, },
    { // ARGB8888To422CbYpCrYp8_AA8
        0x668879bb6df7b27dULL, 0x668879bb6df7b27dULL, 0x5d47eba6c2155220ULL, 0xe97b81aa5f27d875ULL,
        0x7d6de39cd7d88980ULL, 0xa0a4f5845354f44fULL, 0x4edde651c5914232ULL, 0x06c1155c85e4d401ULL,
        0xbd865ce6319378b5ULL, 0x668879bb6df7b27dULL, 0x668879bb6df7b27dULL, 0xf98deb2b70935fd7ULL,
        0xebd656ac133b907cULL, 0x1be8ab5652d1eb37ULL, 0x3790d18f14890421ULL, 0x32bebfa37e11b9c7ULL,
        0xde478d261276934bULL, 0xe97b81aa5f27d875ULL, 0xcc9734120031828fULL, 0x01d1bd7eefb89c41ULL,
        0xde478d261276934bULL, 0xaf0aecc4d71c36cfULL, 0xaf0aecc4d71c36cfULL, 0xaf0aecc4d71c36cfULL,
        0x4e4fe3e800379269ULL, 0xab0a30a79dd6fafaULL, 0x2a845264c9c4d5adULL, },
    { // ARGB8888To444AYpCbCr8
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x99b1583c93bb637dULL, 0x193d527b6e631d57ULL,
        0x4765be5d7fd33154ULL, 0x01e250600279305eULL, 0x787438c16fbf0608ULL, 0x8831789501d1b623ULL,
        0x40f310b5a06d8f90ULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0xc4cac473940bcf70ULL,
        0x3c1e8a7bb06b4440ULL, 0x07da3f4f916de3b0ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xb3822ab218fc8382ULL, 0x24ba9f330fc7e418ULL, 0x4b3ccb721f305f0eULL, },
    { // ARGB8888To444CbYpCrA8
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x7509b092e2fb180eULL, 0xcc22fa2309fd4c60ULL,
        0x572b60d17e29a99bULL, 0x9aa522db241e55fcULL, 0x7f9ff65e20b0758aULL, 0xe886568d013a722dULL,
        0x4c86cd32d097f375ULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0xe1dfdeaee952a27cULL,
        0xca01cf01e88a45e0ULL, 0xe977a749881b360dULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xca80508fcd8f300dULL, 0x52c8d65d63b68615ULL, 0xa0982854207430dfULL, },
    { // ARGB8888To444CrYpCb8
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x07d53aba49b4e044ULL, 0x2aaabbdb209bb624ULL,
        0x22316780200ebe75ULL, 0x811028aceabd7d88ULL, 0x0d22ddb7d38c3a95ULL, 0x567a62ad3f050264ULL,
        0x64deec6d95233e47ULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x08a1e41eeaa61d8eULL,
        0x67aedec74329f240ULL, 0x52e19a0f61afa9b2ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xc4530fe7944b64bcULL, 0x9b6705fc221d6542ULL, 0xf2881339d770f7bbULL, },
    { // ARGB8888To420Yp8_Cb8_Cr8
        0x39617e96fd0e48c3ULL, 0x39617e96fd0e48c3ULL, 0x88e8bee91be383e2ULL, 0x8bb21c5dd65f504eULL,
        0x33a9e9bf43859571ULL, 0xef59905a9c96fb12ULL, 0x0b5514785f4a4246ULL, 0xdbda1fcfaef965a7ULL,
        0x90a5eed6d61d989dULL, 0x39617e96fd0e48c3ULL, 0x39617e96fd0e48c3ULL, 0x45b8d868fba00dbbULL,
        0x16eac20786412f32ULL, 0x81438aba7f499980ULL, 0xb48f4cfdb3df41a7ULL, 0x25891b98038811bcULL,
        0x7590208c84910aa8ULL, 0x8bb21c5dd65f504eULL, 0x2b440de975effed3ULL, 0x8af7693d50f92492ULL,
        0x7590208c84910aa8ULL, 0xe305afdd2c41c2d6ULL, 0x90f35619181b2740ULL, 0xfe69bf4e2abd3eeaULL,
        0x8bb21c5dd65f504eULL, 0x9df94dc16a1f35b4ULL, 0x3b62c2b26e053c4bULL, 0xfe69bf4e2abd3eeaULL,
        0x45b41898f9aec5a5ULL, 0x45b41898f9aec5a5ULL, 0x45b41898f9aec5a5ULL, 0x4757373a9ed6d908ULL,
        0x0a4fa213937c3b40ULL, 0x5d2a1d38aed7d12cULL, },
    { // ARGB8888To420Yp8_CbCr8
        0x668879bb6df7b27dULL, 0x668879bb6df7b27dULL, 0xd86bf5aedfc8ba16ULL, 0x6b56978efad3b3acULL,
        0xc956af012fe03133ULL, 0x6331d2c12133f96dULL, 0x2be582163c5e0e8fULL, 0x711d8961bf252423ULL,
        0x81a92981cb63ab21ULL, 0x668879bb6df7b27dULL, 0x668879bb6df7b27dULL, 0x515c728e885c3719ULL,
        0xbe63aeddc410c9b8ULL, 0x4c5a3d4ec193b586ULL, 0xd504bf8d5189656eULL, 0xd5ab1c4df4658f96ULL,
        0x0c9787d6c46fce60ULL, 0x6b56978efad3b3acULL, 0x743527caab4b35c8ULL, 0x21f8dba2cbabd1d3ULL,
        0x956dd6f1ffacd15dULL, 0xaf0aecc4d71c36cfULL, 0xaf0aecc4d71c36cfULL, 0xaf0aecc4d71c36cfULL,
        0x6380818279a805b3ULL, 0x88875abdfc57c527ULL, 0xdddc95157bb99713ULL, },
    { // ARGB8888To444AYpCbCr16
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x23862a1705eb6da1ULL, 0x73ef5a119ab0c994ULL,
        0x9a9db3406c3fb209ULL, 0xcfc45761db16b128ULL, 0x6d9484ed6a522269ULL, 0xbc6e2588caf79180ULL,
        0xdd0fc1440893ecd4ULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x777330cf92f982bdULL,
        0x98a0654b35ccd71dULL, 0x838ed3f0b3f5ec77ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xd64899fc0f93f1adULL, 0x1d474549677f50b6ULL, 0xf4a89ea70695bb35ULL, },
    { // ARGB16UTo444AYpCbCr16
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x3501fd7283ff6457ULL, 0xec5c1908a74a3ffaULL,
        0xe1151d56074d13e9ULL, 0x70b9d9550be90d7fULL, 0xf1cbe10f829bba55ULL, 0x2caa8ad587852dd1ULL,
        0x66ea96962da393ceULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x44af983eb49bdd0eULL,
        0x0f29a34e3ebc8e61ULL, 0x29202eb764524bd2ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xe3eb8b8c1662129bULL, 0x82e2423778e191eeULL, 0x9535959d663277dcULL, },
    { // ARGB8888To444CrYpCb10
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x60468b27a664fa53ULL, 0x4899aa56c4bf85eaULL,
        0x9abc5587bc240364ULL, 0x31896c2f75085e06ULL, 0xc491b15f104c2f97ULL, 0x4ff2b1ee048825bdULL,
        0x70f3aa6f62da5c91ULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x2eb4ebeb9498eb4eULL,
        0xab3688a43856cf6eULL, 0x3a4a209f05129d63ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xc2d78ca0d23b3483ULL, 0xed8f196d300f2275ULL, 0x2dd540934c453f8dULL, },
    { // ARGB16Q12To444CrYpCb10
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0xdb0bcbe56ceab1acULL, 0xee1119dd9bf6dc4cULL,
        0x9ce4638d4763433cULL, 0x415c3f5e0f84c58aULL, 0x9fcfaef40da6f1baULL, 0x616aa53c03d334acULL,
        0xdfa7480e2040300eULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x80d90ce92be3ceefULL,
        0xd44d3d50273965ccULL, 0x7621bc6e5f280decULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xe1a40715cc5e300cULL, 0x33d9fcc53715291dULL, 0xf2cb707af1a29a6dULL, },
    { // ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x21906cc887343b71ULL, 0x755882ffc56b097aULL,
        0x1fa2684e3eb015aaULL, 0xd000fd37cf52205fULL, 0xc7370cf810c8ad78ULL, 0x360eb0fc32acfb20ULL,
        0xd92c74ff9156c2efULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0xf14b049562631d12ULL,
        0x2067b1d173dc8e2cULL, 0x7b74c38944c11153ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0x8ff2ec07e121fa92ULL, 0x3336d03962b12709ULL, 0x9eeba8c91ac28f3eULL, },
    { // ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x5eae384caee3836bULL, 0x9989be25fdcd0070ULL,
        0xc873977329ba22cbULL, 0x8ff3739f16722543ULL, 0x4d5dfbf35936ad4cULL, 0x5cf29715b8d6b63dULL,
        0x29a3032c300e6441ULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x481b2578b171c761ULL,
        0xde892df03c354497ULL, 0x77e59d11fdc13d81ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xf4f0045026968c76ULL, 0x1161f168df9e5848ULL, 0x9650c9c0ef489244ULL, },
    { // ARGB8888To422CbYpCrYp16
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x947861782a355851ULL, 0xc87a2dd1c528d0efULL,
        0x7dbbd85a91c9940eULL, 0x93e941d065d01ee6ULL, 0xe450113c530764a2ULL, 0xce7b0e35bb9854e2ULL,
        0xbb53dd1c71d1adf1ULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0x591e5f349a6d9e3eULL,
        0x250533d0f809b282ULL, 0x402653ad756458c9ULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xe8c2108e2f363dc7ULL, 0xfb1429691840b45eULL, 0xb3f0c35ca63bdaccULL, },
    { // ARGB16UTo422CbYpCrYp16
        0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0xca65fb00546011e7ULL, 0x0252a71444c850f6ULL,
        0xb7c8c75642c3f669ULL, 0x3a97b24069a7feb6ULL, 0xe14c3881e73daac3ULL, 0x83af154d7ffd6c8bULL,
        0x3ea59ada027c6a56ULL, 0xcbe3262620ee4cc7ULL, 0xcbe3262620ee4cc7ULL, 0xae14b8ede41dc80cULL,
        0x234952c5668cacf2ULL, 0x91c7e620acb3f5aeULL, 0x6f2d6fc81a5db659ULL, 0x6f2d6fc81a5db659ULL,
        0x6f2d6fc81a5db659ULL, 0xe728cf15d9457e5cULL, 0xa6bed485ae7fe113ULL, 0x7fc1d458e4241a1aULL, },
};

// Apple's counts.
static const int IN_PLACE[16][6] = {
    { // ARGB8888To422CbYpCrYp8
        0, 0, },
    { // ARGB8888To422YpCbYpCr8
        0, 0, },
    { // ARGB8888To422CbYpCrYp8_AA8
        0, 0, 0, 0, },
    { // ARGB8888To444AYpCbCr8
        0, 0, },
    { // ARGB8888To444CbYpCrA8
        0, 0, },
    { // ARGB8888To444CrYpCb8
        0, 0, },
    { // ARGB8888To420Yp8_Cb8_Cr8
        0, 0, 0, 0, 0, 0, },
    { // ARGB8888To420Yp8_CbCr8
        0, 0, 0, 0, },
    { // ARGB8888To444AYpCbCr16
        326, 320, },
    { // ARGB16UTo444AYpCbCr16
        0, 0, },
    { // ARGB8888To444CrYpCb10
        0, 0, },
    { // ARGB16Q12To444CrYpCb10
        0, 0, },
    { // ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10
        0, 0, },
    { // ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10
        0, 0, },
    { // ARGB8888To422CbYpCrYp16
        0, 0, },
    { // ARGB16UTo422CbYpCrYp16
        0, 0, },
};

// Error and whether anything was written, for each fault and each pair.
static const struct { int error, writes; } ORDER[] = {
    { -21766, 0 }, { -21775, 0 }, { 0, 0 }, { 0, 0 }, { -21772, 0 }, { -21772, 0 }, { 0, 1 }, { 0, 1 }, { -21772, 0 },
    { -21772, 0 }, { -21772, 0 }, { -21773, 0 }, { -21773, 0 }, { -21766, 0 }, { -21766, 0 }, { 0, 0 }, { -21766, 0 },
    { -21766, 0 }, { -21766, 0 }, { -21766, 0 }, { -21772, 0 }, { -21772, 0 }, { -21766, 0 }, { -21766, 0 },
    { -21766, 0 }, { -21775, 0 }, { -21775, 0 }, { -21775, 0 }, { -21775, 0 }, { -21775, 0 }, { -21775, 0 },
    { -21772, 0 }, { -21772, 0 }, { -21775, 0 }, { -21775, 0 }, { -21775, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { -21772, 0 }, { -21772, 0 }, { -21772, 0 }, { -21773, 0 }, { -21773, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { -21772, 0 }, { -21772, 0 }, { -21772, 0 }, { -21773, 0 }, { -21773, 0 }, { -21772, 0 }, { -21772, 0 },
    { -21772, 0 }, { -21772, 0 }, { -21772, 0 }, { -21772, 0 }, { -21773, 0 }, { -21773, 0 }, { -21772, 0 },
    { -21772, 0 }, { -21772, 0 }, { -21772, 0 }, { -21772, 0 }, { -21773, 0 }, { -21773, 0 }, { 0, 1 }, { -21772, 0 },
    { -21772, 0 }, { -21772, 0 }, { -21773, 0 }, { -21773, 0 }, { -21772, 0 }, { -21772, 0 }, { -21772, 0 },
    { -21773, 0 }, { -21773, 0 }, { -21772, 0 }, { -21772, 0 }, { -21772, 0 }, { -21772, 0 }, { -21772, 0 },
    { -21772, 0 }, { -21772, 0 }, { -21773, 0 }, { -21773, 0 }, { -21773, 0 },
};

// Error and, from call 85 on, what the info does afterwards. Apple's but for the differences in the header.
static const struct { int error; uint64_t sample; } GENERATOR[132] = {
    { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { 0, 0 }, { -21783, 0 },
    { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { 0, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 },
    { 0, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { 0, 0 }, { -21783, 0 }, { -21783, 0 },
    { -21783, 0 }, { -21783, 0 }, { 0, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { 0, 0 },
    { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { 0, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 },
    { -21783, 0 }, { 0, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { 0, 0 }, { -21783, 0 },
    { 0, 0 }, { -21783, 0 }, { -21783, 0 }, { 0, 0 }, { -21783, 0 }, { 0, 0 }, { -21783, 0 }, { -21783, 0 },
    { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 },
    { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 },
    { -21783, 0 }, { 0, 0 }, { 0, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { 0, 0 }, { 0, 0 }, { -21783, 0 },
    { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 }, { -21783, 0 },
    { -21775, 0xd54f9b5391f63febULL }, { -21775, 0xd54f9b5391f63febULL }, { -21775, 0xd54f9b5391f63febULL },
    { -21775, 0xd54f9b5391f63febULL }, { 0, 0xdef255a74afbf1ffULL }, { -21775, 0xd54f9b5391f63febULL },
    { -21775, 0xd54f9b5391f63febULL }, { -21775, 0xd54f9b5391f63febULL }, { 0, 0xdef255a74afbf1ffULL },
    { -21775, 0xd54f9b5391f63febULL }, { -21775, 0xd54f9b5391f63febULL }, { 0, 0xdef255a74afbf1ffULL },
    { 0, 0x87ecfc1bad6a09b4ULL }, { 0, 0x04efacc7cd6911a9ULL }, { -21773, 0xd54f9b5391f63febULL },
    { -21773, 0xd54f9b5391f63febULL }, { 0, 0x9d11b102f37ea15eULL }, { 0, 0xc5a89a1896e6d8e7ULL },
    { -21773, 0xd54f9b5391f63febULL }, { -21773, 0xd54f9b5391f63febULL }, { -21773, 0xd54f9b5391f63febULL },
    { 0, 0xf3c299d8ef273dfeULL }, { 0, 0x911e63f772eaeafcULL }, { 0, 0xf2cb3c90000f2f3dULL },
    { 0, 0x88fb4d53c5b9dd69ULL }, { 0, 0x6613dd5fcf86eb5bULL }, { -21773, 0xd54f9b5391f63febULL },
    { -21773, 0xd54f9b5391f63febULL }, { 0, 0x911e63f772eaeafcULL }, { 0, 0xf2cb3c90000f2f3dULL },
    { -21773, 0xd54f9b5391f63febULL }, { -21773, 0xd54f9b5391f63febULL }, { 0, 0x911e63f772eaeafcULL },
    { 0, 0xf2cb3c90000f2f3dULL }, { -21773, 0xd54f9b5391f63febULL }, { -21773, 0xd54f9b5391f63febULL },
    { -21772, 0xd54f9b5391f63febULL }, { -21772, 0xd54f9b5391f63febULL }, { -21772, 0xd54f9b5391f63febULL },
    { -21772, 0xd54f9b5391f63febULL }, { -21775, 0xd54f9b5391f63febULL }, { -21775, 0xd54f9b5391f63febULL },
    { -21775, 0xd54f9b5391f63febULL }, { -21775, 0xd54f9b5391f63febULL }, { -21783, 0xd54f9b5391f63febULL },
    { -21775, 0xd54f9b5391f63febULL }, { -21775, 0xd54f9b5391f63febULL },
};

// G-XM68: function, input, full range, the hash of Apple's bytes and the matrix's bits.
typedef struct { int function, p2, full; uint64_t hash; uint32_t matrix[8]; } Xm68;
static const Xm68 XM68[] = {
    { 14, 0, 0, 0x1fff8e993ca5c17fULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P1.v216.601.video
    { 14, 0, 1, 0x7029162e748db34fULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P1.v216.601.full
    { 14, 0, 0, 0x7b53f37a39ac0959ULL,
      { 0x3e59b3d0, 0x3f371759, 0x3d93dd98, 0xbdeaa4c8, 0xbec556ce, 0x3f000000, 0xbee886bb, 0xbd3bca29 } }, // P1.v216.709.video
    { 14, 0, 1, 0x33c6a14d91a6ddb2ULL,
      { 0x3e59b3d0, 0x3f371759, 0x3d93dd98, 0xbdeaa4c8, 0xbec556ce, 0x3f000000, 0xbee886bb, 0xbd3bca29 } }, // P1.v216.709.full
    { 8, 0, 0, 0x2505a4d4c468a99aULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P1.y416.601.video
    { 8, 0, 1, 0xf9fe53f885965fd7ULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P1.y416.601.full
    { 8, 0, 0, 0x64943eef02d7e8afULL,
      { 0x3e59b3d0, 0x3f371759, 0x3d93dd98, 0xbdeaa4c8, 0xbec556ce, 0x3f000000, 0xbee886bb, 0xbd3bca29 } }, // P1.y416.709.video
    { 8, 0, 1, 0x93d21bbc51eabf21ULL,
      { 0x3e59b3d0, 0x3f371759, 0x3d93dd98, 0xbdeaa4c8, 0xbec556ce, 0x3f000000, 0xbee886bb, 0xbd3bca29 } }, // P1.y416.709.full
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.601
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f16464a, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.G_Yp+1e-5
    { 5, 1, 1, 0x0dfa9e0f15e832baULL,
      { 0x3e991687, 0x3f164c30, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.G_Yp+1e-4
    { 5, 1, 1, 0x608ae51f2d1baf32ULL,
      { 0x3e991687, 0x3f16872b, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.G_Yp+1e-3
    { 5, 1, 1, 0xff4636896ad68603ULL,
      { 0x3e991687, 0x3f18d4fe, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.G_Yp+1e-2
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc67b, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.R_Cb+1e-5
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2caee3, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.R_Cb+1e-4
    { 5, 1, 1, 0xd2ef574c33171336ULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2bc2f5, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.R_Cb+1e-3
    { 5, 1, 1, 0x3078c4ec8e3419fdULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe228ba9, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.R_Cb+1e-2
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99a23, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.G_Cb+1e-5
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea98e58, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.G_Cb+1e-4
    { 5, 1, 1, 0x0ee8dcc960723262ULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea91861, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.G_Cb+1e-3
    { 5, 1, 1, 0xf6ee01121637a0fdULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea47cbb, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.v308.G_Cb+1e-2
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65ce8, 0xbda6871f } }, // P2.v308.G_Cr+1e-5
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed6511d, 0xbda6871f } }, // P2.v308.G_Cr+1e-4
    { 5, 1, 1, 0x53373bff47ac0fc4ULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed5db26, 0xbda6871f } }, // P2.v308.G_Cr+1e-3
    { 5, 1, 1, 0xb1e2634abd48178fULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed13f80, 0xbda6871f } }, // P2.v308.G_Cr+1e-2
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda681e1 } }, // P2.v308.B_Cr+1e-5
    { 5, 1, 1, 0xa047b756f2e1c9daULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda652b1 } }, // P2.v308.B_Cr+1e-4
    { 5, 1, 1, 0x2ecf3820ed797052ULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda47ad5 } }, // P2.v308.B_Cr+1e-3
    { 5, 1, 1, 0xe81b47214d5ea29fULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbd920c3e } }, // P2.v308.B_Cr+1e-2
    { 5, 1, 1, 0xa9b47eb5fe5609a8ULL,
      { 0x3f000000, 0x3ec00000, 0x3e000000, 0xbedb6db7, 0xbea49249, 0x3f400000, 0xbf100000, 0xbe400000 } }, // P2.v308.cons1
    { 5, 1, 1, 0xb46b4c54a726153bULL,
      { 0x3ee00000, 0x3ee00000, 0x3e000000, 0xbea00000, 0xbea00000, 0x3f200000, 0xbef8e38e, 0xbe0e38e4 } }, // P2.v308.cons2
    { 0, 1, 1, 0x683c8267a011cfafULL,
      { 0x3e991687, 0x3f1645a2, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.2vuy.601
    { 0, 1, 1, 0x9c7583cbce434c38ULL,
      { 0x3e991687, 0x3f18d4fe, 0x3de978d5, 0xbe2cc91a, 0xbea99b73, 0x3f000000, 0xbed65e38, 0xbda6871f } }, // P2.2vuy.G_Yp+1e-2
    { 0, 1, 1, 0x8c9c5f4fffaf2660ULL,
      { 0x3f000000, 0x3ec00000, 0x3e000000, 0xbedb6db7, 0xbea49249, 0x3f400000, 0xbf100000, 0xbe400000 } }, // P2.2vuy.cons1
};

// ---- the probes' generators and hash ----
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

static uint64_t fnv(uint64_t h, uint64_t value, int bytes) {
    for (int i = 0; i < bytes; i++)
        h = (h ^ ((value >> (8 * i)) & 255)) * 1099511628211ULL;
    return h;
}

#define FNV_START 1469598103934665603ULL

static void fill_random(uint8_t *p, size_t n) {
    for (size_t i = 0; i < n; i++)
        p[i] = (uint8_t)random32();
}

// ---- the probes' matrices and ranges ----
static const vImage_ARGBToYpCbCrMatrix MATRIX[] = {     // 601, 709, custom, odd
    { 0.299f, 0.587f, 0.114f, -0.168735892f, -0.331264108f, 0.5f, -0.418687589f, -0.081312411f },
    { 0.2126f, 0.7152f, 0.0722f, -0.114572106f, -0.385427894f, 0.5f, -0.454152908f, -0.045847092f },
    { 0.2989f, 0.5866f, 0.1144f, -0.1688f, -0.3312f, 0.5f, -0.4183f, -0.0816f },
    { 0.5f, 0.25f, 0.125f, -0.25f, -0.5f, 0.75f, -0.625f, -0.125f } };

// video, video with clamping limits, full, odd; for 8, 10 and 16 bits
static const vImage_YpCbCrPixelRange RANGE[3][4] = {
    { { 16, 128, 235, 240, 255, 0, 255, 1 }, { 16, 128, 235, 240, 235, 16, 240, 16 },
      { 0, 128, 255, 255, 255, 1, 255, 0 }, { 20, 100, 200, 220, 180, 40, 200, 50 } },
    { { 64, 512, 940, 960, 1023, 0, 1023, 0 }, { 64, 512, 940, 960, 940, 64, 960, 64 },
      { 0, 512, 1023, 1023, 1023, 0, 1023, 0 }, { 80, 400, 800, 880, 720, 160, 800, 200 } },
    { { 4096, 32768, 60160, 61440, 65535, 0, 65535, 0 }, { 4096, 32768, 60160, 61440, 60160, 4096, 61440, 4096 },
      { 0, 32768, 65535, 65535, 65535, 0, 65535, 0 }, { 5000, 25000, 51000, 56000, 46000, 10000, 50000, 12000 } } };

// The probe's cases: matrix, range.
static const int CASE[7][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 1, 0 }, { 1, 2 }, { 2, 0 }, { 3, 3 } };

static int depth_index(int bits) {
    return bits == 8 ? 0 : bits == 10 ? 1 : 2;
}

static void make_info(const Function *f, int c, vImage_ARGBToYpCbCr *info) {
    CHECK(vImageConvert_ARGBToYpCbCr_GenerateConversion(&MATRIX[CASE[c][0]],
            &RANGE[depth_index(f->format->bits)][CASE[c][1]], info, (vImageARGBType)f->argbType,
            (vImageYpCbCrType)f->yuvType, kvImageNoFlags) == kvImageNoError);
}

// ---- buffers ----
typedef struct {
    int count;              // the source, then the destinations
    vImage_Buffer b[4];
    Plane plane[4];
} Buffers;

static size_t element(const Function *f) {
    return f->argbType == kvImageARGB8888 ? 1 : 2;
}

static size_t row_length(Plane p, size_t width) {
    return (width + p.uw - 1) / p.uw * p.ub;
}

// The buffers of a width x height image, rows padded by pad bytes. No memory is attached.
static Buffers layout(const Function *f, size_t width, size_t height, size_t pad) {
    Buffers l = { .count = f->format->planes + 1 };
    for (int i = 0; i < l.count; i++) {
        const Plane source = { 1, 4 * (int)element(f), 1, 1 };
        const Plane p = i ? f->format->plane[i - 1] : source;
        l.plane[i] = p;
        l.b[i].width = (width + p.xdiv - 1) / p.xdiv;
        l.b[i].height = (height + p.ydiv - 1) / p.ydiv;
        l.b[i].rowBytes = row_length(p, l.b[i].width) + pad;
    }
    return l;
}

static vImage_Error convert(const Function *f, Buffers *l, const vImage_ARGBToYpCbCr *info, const uint8_t *map,
                            vImage_Flags flags) {
    vImage_Buffer *const b[4] = { &l->b[0], &l->b[1], &l->b[2], &l->b[3] };
    return f->call(b, info, map, flags);
}

// ---- the probe's data image: ramps of every channel, then random blocks ----
static uint32_t channel_random(int type) {
    const uint32_t x = random32();
    if (type == kvImageARGB8888)
        return x & 255;
    if (type == kvImageARGB16U)
        return x & 65535;
    return (x & 4 ? (x >> 8) % 4097 : x >> 8) & 0xffff;
}

// The pixels of the image, four values each; width and height are set.
static uint16_t *data_image(int type, int bw, int bh, size_t *width, size_t *height) {
    const size_t values = type == kvImageARGB8888 ? 256 : type == kvImageARGB16U ? 1024 : 5121;
    const size_t ramps = values * 10, blocks = ramps + 32768 / (bw * bh > 1 ? 2 : 1), rows = (blocks + 127) / 128;
    const uint32_t top = type == kvImageARGB8888 ? 255 : type == kvImageARGB16U ? 65535 : 4096;
    const uint32_t mid = type == kvImageARGB8888 ? 127 : type == kvImageARGB16U ? 32767 : 2048;
    *width = 128 * bw;
    *height = rows * bh;
    uint16_t *image = malloc(*width * *height * 8);
    seed(61);
    for (size_t n = 0; n < rows * 128; n++) {
        uint32_t flat[4] = { channel_random(type), 0, 0, 0 };
        if (n < ramps) {
            const size_t stage = n / values, varying = stage / 3;
            uint32_t v = n % values;
            if (type == kvImageARGB16U)
                v = v == 1023 ? 65535 : v * 64 + v % 64;
            else if (type == kvImageARGB16Q12 && v >= 4097)
                v = ((v - 4097) * 64 + (v - 4097) % 64 - 32768) & 0xffff;
            const uint32_t fixed = stage % 3 == 0 ? 0 : stage % 3 == 1 ? mid : top;
            for (int c = 1; c < 4; c++)
                flat[c] = stage == 9 || varying == (size_t)c - 1 ? v : fixed;
            flat[0] = v;
        }
        for (int y = 0; y < bh; y++)
            for (int x = 0; x < bw; x++) {
                uint16_t *p = image + ((n / 128 * bh + y) * *width + n % 128 * bw + x) * 4;
                for (int c = 0; c < 4; c++)
                    p[c] = (uint16_t)(n < ramps ? flat[c] : channel_random(type));
            }
    }
    return image;
}

static uint32_t read_field(const Buffers *l, const Format *f, Field d, size_t by, size_t bx) {
    const Plane p = f->plane[d.plane];
    const uint8_t *row = (const uint8_t *)l->b[1 + d.plane].data + (by * f->bh + d.row) / p.ydiv *
                         l->b[1 + d.plane].rowBytes;
    const uint8_t *at = row + (bx * (f->bw / (p.xdiv * p.uw)) + d.unit) * p.ub + d.off;
    uint32_t v = 0;
    for (int i = 0; i < (d.shift + d.bits + 7) / 8; i++)
        v |= (uint32_t)at[i] << (8 * i);
    return (v >> d.shift) & ((1u << d.bits) - 1);
}

static uint64_t hash_channel(const Buffers *l, const Format *f, const Field *fields, int n) {
    uint64_t h = FNV_START;
    for (size_t by = 0; by < l->b[0].height / f->bh; by++)
        for (size_t bx = 0; bx < l->b[0].width / f->bw; bx++)
            for (int i = 0; i < n; i++)
                h = fnv(h, read_field(l, f, fields[i], by, bx), 4);
    return h;
}

// Every case of the probe's data image: the hash of the Y, A, Cb and Cr hashes.
static void test_data(int n) {
    const Function *f = &FUNCTIONS[n];
    const Format *format = f->format;
    size_t width, height;
    uint16_t *image = data_image(f->argbType, format->bw, format->bh, &width, &height);
    uint8_t *source = (uint8_t *)image;
    if (f->argbType == kvImageARGB8888)
        for (size_t i = 0; i < width * height * 4; i++)
            source[i] = (uint8_t)image[i];
    Buffers l = layout(f, width, height, 0);
    l.b[0].data = source;
    for (int i = 1; i < l.count; i++)
        l.b[i].data = malloc(l.b[i].rowBytes * l.b[i].height);
    for (int c = 0; c < 7; c++) {
        vImage_ARGBToYpCbCr info;
        make_info(f, c, &info);
        for (int i = 1; i < l.count; i++)
            memset(l.b[i].data, 0, l.b[i].rowBytes * l.b[i].height);
        CHECK(convert(f, &l, &info, NULL, kvImageDoNotTile) == kvImageNoError);
        uint64_t h = fnv(FNV_START, hash_channel(&l, format, format->y, format->ny), 8);
        if (format->na)
            h = fnv(h, hash_channel(&l, format, format->a, format->na), 8);
        h = fnv(h, hash_channel(&l, format, format->cb, format->nc), 8);
        h = fnv(h, hash_channel(&l, format, format->cr, format->nc), 8);
        CHECK(h == DATA_HASH[n][c]);
    }
    for (int i = 1; i < l.count; i++)
        free(l.b[i].data);
    free(image);
}

// ---- small buffers ----
#define SLOT 4096

typedef struct {
    Buffers l;
    uint8_t mem[4][SLOT];
} Small;

static void attach(Small *s, Buffers l, int fill) {
    s->l = l;
    for (int i = 0; i < l.count; i++) {
        s->l.b[i].data = s->mem[i];
        if (i)
            memset(s->mem[i], fill, SLOT);
    }
}

// The probe's 12 x 4 image with rows padded by 8 bytes, the destinations filled with 0xAA.
static void gsetup(const Function *f, Small *s) {
    attach(s, layout(f, 12, 4, 8), 0xAA);
    seed(65);
    fill_random(s->mem[0], SLOT);
}

static int untouched(const Small *s) {
    for (int i = 1; i < s->l.count; i++)
        for (size_t o = 0; o < SLOT; o++)
            if (s->mem[i][o] != 0xAA)
                return 0;
    return 1;
}

// One block of the probe's position patterns, 601 full range: the bytes of every destination.
static void test_positions(int n) {
    static const uint8_t PATTERN[4][16] = {
        { 0x11, 0x44, 0x88, 0xcc, 0x22, 0x55, 0x99, 0xdd, 0x33, 0x66, 0xaa, 0xee, 0x77, 0xbb, 0x1f, 0xf1 },
        { 0xee, 0xaa, 0x66, 0x33, 0xdd, 0x99, 0x55, 0x22, 0xcc, 0x88, 0x44, 0x11, 0x0e, 0xe0, 0x5c, 0xc5 },
        { 0xff, 0x03, 0, 0, 0, 0xfc, 0x0f, 0, 0, 0, 0xf0, 0x3f, 0, 0, 0, 0xc0 },
        { 0, 0x80, 0, 0x80, 0xff, 0x7f, 0, 0x10, 0, 0x80, 0, 0x80, 0x34, 0x12, 0x78, 0x56 } };
    const Function *f = &FUNCTIONS[n];
    vImage_ARGBToYpCbCr info;
    make_info(f, 2, &info);
    for (int i = 0; i < 4; i++) {
        Small s;
        attach(&s, layout(f, f->format->bw, f->format->bh, 0), 0xAA);
        for (int o = 0; o < SLOT; o++)
            s.mem[0][o] = PATTERN[i][o % 16];
        CHECK(convert(f, &s.l, &info, NULL, kvImageDoNotTile) == kvImageNoError);
        char got[256];
        size_t length = 0;
        for (int p = 1; p < s.l.count; p++) {
            if (p > 1)
                got[length++] = '|';
            for (size_t y = 0; y < s.l.b[p].height; y++)
                for (size_t x = 0; x < row_length(s.l.plane[p], s.l.b[p].width); x++)
                    length += snprintf(got + length, 3, "%02x", s.mem[p][y * s.l.b[p].rowBytes + x]);
        }
        got[length] = 0;
        CHECK(strcmp(got, POSITIONS[n][i]) == 0);
    }
}

// Odd sizes, rows padded by 64 bytes: every byte of every destination, so that nothing is written past the last
// macropixel or block of a row, or past the last row (ours where Apple writes whole blocks).
static void test_odd(int n) {
    const Function *f = &FUNCTIONS[n];
    const Format *format = f->format;
    const int bw = format->bw, bh = format->bh;
    if (bw == 1)
        return;
    const int six[8] = { 1, 2, 3, bw - 1, bw, bw + 1, 2 * bw - 1, 2 * bw + 1 }, two[4] = { 1, 3, 5, 7 };
    const int widths = bw == 6 ? 8 : 4, heights = bh == 2 ? 3 : 1;
    int index = 0;
    for (int a = 0; a < widths; a++)
        for (int b = 0; b < heights; b++, index++) {
            const int width = bw == 6 ? six[a] : two[a], height = bh == 2 ? b + 1 : 2;
            Small s;
            attach(&s, layout(f, width, height, 64), 0xAA);
            const size_t size = s.l.b[0].rowBytes * height + 64;
            seed(64 + index);
            fill_random(s.mem[0], size);
            if (f->argbType == kvImageARGB16Q12)
                for (size_t o = 0; o + 2 <= size; o += 2) {
                    const uint16_t v = random32() % 4097;
                    memcpy(s.mem[0] + o, &v, sizeof(v));
                }
            vImage_ARGBToYpCbCr info;
            make_info(f, 0, &info);
            CHECK(convert(f, &s.l, &info, NULL, kvImageDoNotTile) == kvImageNoError);
            uint64_t h = FNV_START;
            for (int p = 1; p < s.l.count; p++) {
                const size_t rowBytes = s.l.b[p].rowBytes, row = row_length(s.l.plane[p], s.l.b[p].width);
                for (size_t o = 0; o < rowBytes * s.l.b[p].height + 64; o++) {
                    if (o / rowBytes >= s.l.b[p].height || o % rowBytes >= row)
                        CHECK(s.mem[p][o] == 0xAA);
                    h = fnv(h, s.mem[p][o], 1);
                }
            }
            CHECK(h == ODD_HASH[n][index]);
        }
}

// The probe's changed buffers: a hash over the result, the counts of bytes written inside and outside the described
// rows and where and what was written.
static void test_geometry(int n) {
    const Function *f = &FUNCTIONS[n];
    const int count = f->format->planes + 1;
    for (int i = 0; i < 7 * count + 6; i++) {
        static Small s, other;
        gsetup(f, &s);
        if (i < 7 * count) {
            const int b = i / 7, what = i % 7;
            vImage_Buffer *x = &s.l.b[b];
            const Plane p = s.l.plane[b];
            if (what == 0) x->width--;
            else if (what == 1) x->height--;
            else if (what == 2) { x->width++; x->rowBytes = row_length(p, x->width) + 8; }
            else if (what == 3) x->height++;
            else if (what == 4) x->rowBytes = row_length(p, x->width) - p.ub;
            else if (what == 5) x->rowBytes = 0;
            else x->rowBytes++;
        } else {
            const int what = i - 7 * count;
            for (int b = 0; b < count; b++) {
                vImage_Buffer *x = &s.l.b[b];
                const Plane p = s.l.plane[b];
                if (what == 0 || what == 2) x->width = 0;
                if (what == 1 || what == 2) x->height = 0;
                if (what == 3) x->rowBytes += 8 + 8 * b;
                if (what == 4 && b) { x->width = (6 + p.xdiv - 1) / p.xdiv; x->height = (2 + p.ydiv - 1) / p.ydiv; }
                if (what == 5 && !b) { x->width += 6; x->height += 2; x->rowBytes = row_length(p, x->width) + 8; }
            }
        }
        attach(&other, s.l, 0x55);
        memcpy(other.mem[0], s.mem[0], SLOT);
        vImage_ARGBToYpCbCr info;
        make_info(f, 0, &info);
        const vImage_Error error = convert(f, &s.l, &info, NULL, kvImageDoNotTile);
        CHECK(convert(f, &other.l, &info, NULL, kvImageDoNotTile) == error);
        CHECK(memcmp(other.mem[0], s.mem[0], SLOT) == 0);
        uint64_t h = fnv(FNV_START, (uint64_t)error, 4);
        for (int p = 1; p < count; p++) {
            const size_t rowBytes = s.l.b[p].rowBytes, row = row_length(s.l.plane[p], s.l.b[p].width);
            uint32_t inside = 0, outside = 0;
            uint64_t written = FNV_START;
            for (size_t o = 0; o < SLOT; o++) {
                if (s.mem[p][o] == 0xAA && other.mem[p][o] == 0x55)
                    continue;
                if (rowBytes && o / rowBytes < s.l.b[p].height && o % rowBytes < row)
                    inside++;
                else
                    outside++;
                written = fnv(fnv(written, o, 2), s.mem[p][o], 1);
            }
            h = fnv(fnv(fnv(h, inside, 4), outside, 4), written, 8);
        }
        CHECK(h == GEOMETRY_HASH[n][i]);
    }
}

// In place over each destination, with the source's rowBytes and with tight rows: Apple's counts of bytes that differ
// from a separate conversion.
static void test_in_place(int n) {
    const Function *f = &FUNCTIONS[n];
    vImage_ARGBToYpCbCr info;
    make_info(f, 0, &info);
    for (int i = 0; i < 2 * f->format->planes; i++) {
        const int p = 1 + i / 2, tight = i & 1;
        static Small separate, s;
        gsetup(f, &separate);
        CHECK(convert(f, &separate.l, &info, NULL, kvImageDoNotTile) == kvImageNoError);
        gsetup(f, &s);
        const size_t rowBytes = separate.l.b[p].rowBytes;
        const size_t row = row_length(s.l.plane[p], s.l.b[p].width);
        s.l.b[p].data = s.mem[0];
        s.l.b[p].rowBytes = tight ? row : s.l.b[0].rowBytes;
        CHECK(convert(f, &s.l, &info, NULL, kvImageDoNotTile) == kvImageNoError);
        int differ = 0;
        for (size_t y = 0; y < s.l.b[p].height; y++)
            for (size_t x = 0; x < row; x++)
                differ += s.mem[0][y * s.l.b[p].rowBytes + x] != separate.mem[p][y * rowBytes + x];
        CHECK(differ == IN_PLACE[n][i]);
    }
}

// Apple's flags: DoNotTile, GetTempBufferSize (0, nothing written), PrintDiagnostics; anything else is unknown.
static void test_flags(int n) {
    static const struct { uint32_t flags; int error; } FLAGS[] = {
        { 0, 0 }, { 1, -21775 }, { 2, -21775 }, { 4, -21775 }, { 8, -21775 }, { 16, 0 }, { 32, -21775 },
        { 64, -21775 }, { 128, 0 }, { 256, 0 }, { 512, -21775 }, { 1024, -21775 }, { 2048, -21775 },
        { 4096, -21775 }, { 8192, -21775 }, { 0x40000000, -21775 }, { 128 | 16, 0 }, { 128 | 0x40000000, -21775 },
        { 0x80000000, -21775 } };
    const Function *f = &FUNCTIONS[n];
    vImage_ARGBToYpCbCr info;
    make_info(f, 0, &info);
    for (size_t i = 0; i < sizeof(FLAGS) / sizeof(FLAGS[0]); i++) {
        static Small s;
        gsetup(f, &s);
        CHECK(convert(f, &s.l, &info, NULL, FLAGS[i].flags) == FLAGS[i].error);
        CHECK(untouched(&s) == (FLAGS[i].error != 0 || (FLAGS[i].flags & kvImageGetTempBufferSize) != 0));
    }
}

// Apple's error order over every pair of faults, on the 12 x 4 image. Where Apple crashes on NULL, ours.
enum { ROI, FLAG, TMP, EMPTY, SRCDATA, DSTDATA, SRCROW, DSTROW, NULLSRC, NULLDST, NULLINFO, ZEROINFO, BADMAP, FAULTS };

static void test_order(int n) {
    const Function *f = &FUNCTIONS[n];
    int entry = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int a = 0; a < FAULTS; a++)
            for (int b = pass ? a + 1 : -1; b < (pass ? FAULTS : 0); b++, entry++) {
                static Small s;
                gsetup(f, &s);
                vImage_ARGBToYpCbCr info, zero;
                make_info(f, 0, &info);
                memset(&zero, 0, sizeof(zero));
                const vImage_ARGBToYpCbCr *i = &info;
                static const uint8_t bad[4] = { 9, 0, 0, 0 };
                const uint8_t *map = NULL;
                vImage_Flags flags = kvImageDoNotTile;
                vImage_Buffer *buffers[4] = { &s.l.b[0], &s.l.b[1], &s.l.b[2], &s.l.b[3] };
                // EMPTY is applied last, so that it also empties buffers that a second fault changed.
                const int faults[3] = { a == EMPTY ? -1 : a, b, a == EMPTY ? a : -1 };
                for (int k = 0; k < 3; k++)
                    switch (faults[k]) {
                        case ROI: s.l.b[1].width += 7; s.l.b[1].height += 3; break;
                        case FLAG: flags |= 0x40000000; break;
                        case TMP: flags |= kvImageGetTempBufferSize; break;
                        case EMPTY:
                            for (int p = 0; p < s.l.count; p++)
                                s.l.b[p].width = s.l.b[p].height = 0;
                            break;
                        case SRCDATA: s.l.b[0].data = NULL; break;
                        case DSTDATA: s.l.b[1].data = NULL; break;
                        case SRCROW: s.l.b[0].rowBytes = row_length(s.l.plane[0], 2) - 1; break;
                        case DSTROW: s.l.b[1].rowBytes = row_length(s.l.plane[1], 2) - 1; break;
                        case NULLSRC: buffers[0] = NULL; break;
                        case NULLDST: buffers[1] = NULL; break;
                        case NULLINFO: i = NULL; break;
                        case ZEROINFO: i = &zero; break;
                        case BADMAP: map = bad; break;
                        default: break;
                    }
                CHECK(f->call(buffers, i, map, flags) == ORDER[entry].error);
                CHECK(untouched(&s) == !ORDER[entry].writes);
            }
}

// Ours: every NULL buffer, data pointer and info is an error (Apple crashes).
static void test_null(int n) {
    const Function *f = &FUNCTIONS[n];
    const int count = f->format->planes + 1;
    vImage_ARGBToYpCbCr info;
    make_info(f, 0, &info);
    for (int i = 0; i < 2 * count + 1; i++) {
        static Small s;
        gsetup(f, &s);
        vImage_Buffer *buffers[4] = { &s.l.b[0], &s.l.b[1], &s.l.b[2], &s.l.b[3] };
        if (i < count)
            buffers[i] = NULL;
        else if (i < 2 * count)
            s.l.b[i - count].data = NULL;
        CHECK(f->call(buffers, i < 2 * count ? &info : NULL, NULL, kvImageDoNotTile) == kvImageNullPointerArgument);
        CHECK(untouched(&s));
    }
}

// All 256 maps give the result of the source permuted by hand; an entry above 3 is refused.
static void test_permute(int n) {
    static const uint8_t BAD[4][4] = { { 4, 1, 2, 3 }, { 0, 1, 2, 255 }, { 1, 1, 1, 4 }, { 128, 0, 0, 0 } };
    const Function *f = &FUNCTIONS[n];
    const size_t es = element(f);
    vImage_ARGBToYpCbCr info;
    make_info(f, 0, &info);
    static Small mapped, moved;
    for (int m = 0; m < 260; m++) {
        uint8_t map[4];
        for (int c = 0; c < 4; c++)
            map[c] = m < 256 ? (m >> (6 - 2 * c)) & 3 : BAD[m - 256][c];
        attach(&mapped, layout(f, 8 * f->format->bw, 2 * f->format->bh, 0), 0xAA);
        seed(63);
        fill_random(mapped.mem[0], SLOT);
        const vImage_Error error = convert(f, &mapped.l, &info, map, kvImageDoNotTile);
        if (m >= 256) {
            CHECK(error == kvImageInvalidParameter);
            CHECK(untouched(&mapped));
            continue;
        }
        CHECK(error == kvImageNoError);
        attach(&moved, mapped.l, 0xAA);
        for (size_t o = 0; o + 4 * es <= SLOT; o += 4 * es)
            for (int c = 0; c < 4; c++)
                memcpy(moved.mem[0] + o + c * es, mapped.mem[0] + o + map[c] * es, es);
        CHECK(convert(f, &moved.l, &info, NULL, kvImageDoNotTile) == kvImageNoError);
        for (int p = 1; p < mapped.l.count; p++)
            CHECK(memcmp(mapped.mem[p], moved.mem[p], SLOT) == 0);
    }
}

// The info does not fix the conversion's types: one of another depth is accepted, as on Apple. Ours: one made for
// another type of the same depth gives the same bytes (across ARGB types, Apple's differ). An info that the generator
// did not fill in is refused.
static void test_info(int n) {
    static const int TYPES[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 13, 14 };
    const Function *f = &FUNCTIONS[n];
    static Small own, s;
    vImage_ARGBToYpCbCr info, other;
    make_info(f, 0, &info);
    gsetup(f, &own);
    CHECK(convert(f, &own.l, &info, NULL, kvImageDoNotTile) == kvImageNoError);
    for (int t = 0; t < 12; t++) {
        const int bits = TYPES[t] < 8 ? 8 : TYPES[t] < 10 ? 10 : 16;
        CHECK(vImageConvert_ARGBToYpCbCr_GenerateConversion(&MATRIX[0], &RANGE[depth_index(bits)][0], &other,
                kvImageARGB8888, (vImageYpCbCrType)TYPES[t], kvImageNoFlags) == kvImageNoError);
        gsetup(f, &s);
        CHECK(convert(f, &s.l, &other, NULL, kvImageDoNotTile) == kvImageNoError);
        if (bits == f->format->bits)
            for (int p = 1; p < s.l.count; p++)
                CHECK(memcmp(s.mem[p], own.mem[p], SLOT) == 0);
    }
    // Ours: a zeroed, a foreign and a damaged info (bytes 4 to 7 are the stored range's Yp_bias).
    for (int i = 0; i < 3; i++) {
        other = info;
        if (i == 0)
            memset(&other, 0, sizeof(other));
        else if (i == 1)
            memset(&other, 0x7f, sizeof(other));
        else
            memset(other.opaque + 4, 0xff, 4);
        gsetup(f, &s);
        CHECK(convert(f, &s.l, &other, NULL, kvImageDoNotTile) == kvImageInvalidParameter);
        CHECK(untouched(&s));
    }
}

// ---- the generator ----
// 6 pixels converted to 444AYpCbCr8, to see what an info does.
static uint64_t sample_info(const vImage_ARGBToYpCbCr *info) {
    static const uint8_t PIXELS[24] = { 255, 0, 128, 128, 200, 16, 16, 240, 10, 235, 240, 16,
                                        0, 126, 90, 200, 128, 255, 255, 255, 64, 1, 1, 1 };
    uint8_t source[24], destination[24];
    memcpy(source, PIXELS, sizeof(source));
    memset(destination, 0xAA, sizeof(destination));
    const vImage_Buffer s = { source, 1, 6, 24 }, d = { destination, 1, 6, 24 };
    CHECK(vImageConvert_ARGB8888To444AYpCbCr8(&s, &d, info, NULL, kvImageNoFlags) == kvImageNoError);
    uint64_t h = FNV_START;
    for (int i = 0; i < 24; i++)
        h = fnv(h, destination[i], 1);
    return h;
}

// The probe's generator calls, each on an info that holds 601 full range.
static void test_generator(void) {
    static const vImage_YpCbCrPixelRange ODD_RANGE[11] = {
        { 16, 128, 235, 240, 255, 0, 255, 1 }, { 16, 128, 16, 240, 255, 0, 255, 0 },
        { 16, 128, 235, 128, 255, 0, 255, 0 }, { 235, 128, 16, 240, 255, 0, 255, 0 },
        { 16, 240, 235, 128, 255, 0, 255, 0 }, { 16, 128, 235, 240, 50, 200, 255, 0 },
        { 16, 128, 235, 240, 255, 0, 50, 200 }, { -100, -50, 400, 300, 500, -500, 500, -500 },
        { 0, 128, 1023, 960, 2000, -2000, 2000, -2000 },
        { INT32_MIN, 0, INT32_MAX, INT32_MAX, INT32_MAX, INT32_MIN, INT32_MAX, INT32_MIN }, { 0 } };
    static const uint32_t FLAGS[11] = { 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 0x40000000 };
    static const float ENTRY[7] = { 0, -1, 1e20f, 1e-20f, INFINITY, NAN, 100 };
    for (int i = 0; i < 132; i++) {
        vImage_ARGBToYpCbCrMatrix matrix = MATRIX[0];
        vImage_YpCbCrPixelRange range = RANGE[0][0];
        int yuv = 5, argb = 0, null = -1;
        vImage_Flags flags = 0;
        int j = i;
        if (j < 85) {
            yuv = j / 5 - 1;
            argb = j % 5 - 1;
        } else if (j < 96) {
            flags = FLAGS[j - 85];
        } else if (j < 107) {
            range = ODD_RANGE[j - 96];
        } else if (j < 121) {
            j -= 107;
            *(j & 1 ? &matrix.G_Cr : &matrix.R_Yp) = ENTRY[j / 2];
        } else if (j < 129) {
            j -= 121;
            null = j % 4;       // matrix, range, info, matrix and range
            if (j >= 4) {
                yuv = 10;
                flags = 0x40000000;
            }
        } else {
            j -= 129;
            yuv = j == 2 ? 5 : 10;
            argb = j == 1 ? 0 : 3;
            flags = j ? 0x40000000 : 0;
        }
        vImage_ARGBToYpCbCr info;
        CHECK(vImageConvert_ARGBToYpCbCr_GenerateConversion(&MATRIX[0], &RANGE[0][2], &info, kvImageARGB8888,
                kvImage444AYpCbCr8, kvImageNoFlags) == kvImageNoError);
        const vImage_ARGBToYpCbCr before = info;
        const vImage_Error error = vImageConvert_ARGBToYpCbCr_GenerateConversion(
                null == 0 || null == 3 ? NULL : &matrix, null == 1 || null == 3 ? NULL : &range,
                null >= 2 ? NULL : &info, (vImageARGBType)argb, (vImageYpCbCrType)yuv, flags);
        CHECK(error == GENERATOR[i].error);
        if (error)
            CHECK(memcmp(&info, &before, sizeof(info)) == 0);       // ours
        if (i >= 85)
            CHECK(sample_info(&info) == GENERATOR[i].sample);
    }
}

// ---- G-XM68: ARGB8888 to the 16-bit forms, and which kernel the 8-bit 4:4:4 forms take ----
static uint32_t g_linear;

static uint8_t random8(void) {
    g_linear = g_linear * 1664525u + 1013904223u;
    return (uint8_t)(g_linear >> 24);
}

// One tight image of width x height pixels; the hash of the destination's bytes.
static uint64_t hash_case(int n, const uint8_t *source, size_t width, size_t height, const uint32_t bits[8], int full) {
    const Function *f = &FUNCTIONS[n];
    vImage_ARGBToYpCbCrMatrix matrix;
    memcpy(&matrix, bits, sizeof(matrix));
    vImage_ARGBToYpCbCr info;
    CHECK(vImageConvert_ARGBToYpCbCr_GenerateConversion(&matrix, &RANGE[depth_index(f->format->bits)][full ? 2 : 0],
            &info, kvImageARGB8888, (vImageYpCbCrType)f->yuvType, kvImageNoFlags) == kvImageNoError);
    Buffers l = layout(f, width, height, 0);
    l.b[0].data = (void *)source;
    const size_t size = l.b[1].rowBytes * height;
    l.b[1].data = malloc(size);
    CHECK(convert(f, &l, &info, NULL, kvImageDoNotTile) == kvImageNoError);
    uint64_t h = FNV_START;
    for (size_t o = 0; o < size; o++)
        h = fnv(h, ((const uint8_t *)l.b[1].data)[o], 1);
    free(l.b[1].data);
    return h;
}

static void test_xm68(void) {
    static uint8_t p1[1024 * 16], p2[1024 * 5];
    g_name = "G-XM68";
    g_linear = 21;
    for (size_t i = 0; i < sizeof(p1); i++)
        p1[i] = random8();
    // Rows of red, green, blue and grey ramps, then random pixels.
    g_linear = 22;
    for (int y = 0; y < 5; y++)
        for (int v = 0; v < 256; v++) {
            uint8_t *p = p2 + 4 * (y * 256 + v);
            for (int c = 0; c < 4; c++)
                p[c] = y == 4 ? random8() : c == 0 ? 255 : (y == c - 1 || y == 3 ? v : 0);
        }
    for (size_t i = 0; i < sizeof(XM68) / sizeof(XM68[0]); i++) {
        const Xm68 *x = &XM68[i];
        CHECK(hash_case(x->function, x->p2 ? p2 : p1, 256, x->p2 ? 5 : 16, x->matrix, x->full) == x->hash);
    }
    // Inferred: the other 4:4:4 forms take the same kernel as 444CrYpCb8, for a matrix of either.
    static const vImage_ARGBToYpCbCrMatrix direct = {
        0.5f, 0.375f, 0.125f, -0.428571429f, -0.321428571f, 0.75f, -0.5625f, -0.1875f };
    for (int m = 0; m < 2; m++) {
        vImage_ARGBToYpCbCr info;
        CHECK(vImageConvert_ARGBToYpCbCr_GenerateConversion(m ? &direct : &MATRIX[0], &RANGE[0][2], &info,
                kvImageARGB8888, kvImage444CrYpCb8, kvImageNoFlags) == kvImageNoError);
        static uint8_t v308[1024 * 3], r408[1024 * 4], v408[1024 * 4];
        const vImage_Buffer s = { p2, 1, 1024, 4096 }, a = { v308, 1, 1024, 3072 }, b = { r408, 1, 1024, 4096 },
                            c = { v408, 1, 1024, 4096 };
        CHECK(vImageConvert_ARGB8888To444CrYpCb8(&s, &a, &info, NULL, 0) == kvImageNoError);
        CHECK(vImageConvert_ARGB8888To444AYpCbCr8(&s, &b, &info, NULL, 0) == kvImageNoError);
        CHECK(vImageConvert_ARGB8888To444CbYpCrA8(&s, &c, &info, NULL, 0) == kvImageNoError);
        for (int i = 0; i < 1024; i++) {        // Cr Y Cb; A Y Cb Cr; Cb Y Cr A
            const uint8_t cr = v308[3 * i], y = v308[3 * i + 1], cb = v308[3 * i + 2];
            CHECK(r408[4 * i + 1] == y && r408[4 * i + 2] == cb && r408[4 * i + 3] == cr);
            CHECK(v408[4 * i] == cb && v408[4 * i + 1] == y && v408[4 * i + 2] == cr);
        }
    }
}

// ---- rules that no probe line needs ----
static void convert_v308(const vImage_ARGBToYpCbCr *info, uint8_t *source, size_t width, uint8_t *destination) {
    const vImage_Buffer s = { source, 1, width, 4 * width }, d = { destination, 1, width, 3 * width };
    CHECK(vImageConvert_ARGB8888To444CrYpCb8(&s, &d, info, NULL, kvImageNoFlags) == kvImageNoError);
}

static void test_own_choices(void) {
    g_name = "own choices";
    vImage_ARGBToYpCbCr info;
    // Inferred: a negative Yp_bias or CbCr_bias is refused.
    static const vImage_YpCbCrPixelRange NEGATIVE[2] = {
        { -1, 128, 235, 240, 255, 0, 255, 1 }, { 16, -1, 235, 240, 255, 0, 255, 1 } };
    for (int i = 0; i < 2; i++)
        CHECK(vImageConvert_ARGBToYpCbCr_GenerateConversion(&MATRIX[0], &NEGATIVE[i], &info, kvImageARGB8888,
                kvImage444CrYpCb8, kvImageNoFlags) == kvImageInvalidParameter);
    // Ours: consistent chroma with a luma sum of 0.75 takes the direct kernel.
    static const vImage_ARGBToYpCbCrMatrix sum = {
        0.25f, 0.25f, 0.25f, -0.166666667f, -0.166666667f, 0.5f, -0.166666667f, -0.166666667f };
    uint8_t three[12] = { 255, 0, 5, 95, 255, 0, 5, 245, 255, 0, 20, 200 }, got[9];
    static const uint8_t DIRECT[9] = { 111, 25, 174, 86, 63, 249, 92, 55, 224 };        // Cr Y Cb
    CHECK(vImageConvert_ARGBToYpCbCr_GenerateConversion(&sum, &RANGE[0][2], &info, kvImageARGB8888,
            kvImage444CrYpCb8, kvImageNoFlags) == kvImageNoError);
    convert_v308(&info, three, 3, got);
    CHECK(memcmp(got, DIRECT, sizeof(DIRECT)) == 0);
    // Ours: the difference kernel's luma scale saturates, here for an info made for a 16-bit type.
    static const vImage_YpCbCrPixelRange deep = { 0, 32768, 65535, 32880, 65535, 0, 65535, 0 };
    uint8_t two[8] = { 255, 200, 100, 50, 255, 10, 20, 30 };
    static const uint8_t SATURATED[6] = { 255, 124, 255, 255, 18, 255 };
    CHECK(vImageConvert_ARGBToYpCbCr_GenerateConversion(&MATRIX[0], &deep, &info, kvImageARGB8888,
            kvImage444AYpCbCr16, kvImageNoFlags) == kvImageNoError);
    convert_v308(&info, two, 2, got);
    CHECK(memcmp(got, SATURATED, sizeof(SATURATED)) == 0);
}

int main(void) {
    for (int n = 0; n < COUNT; n++) {
        g_name = FUNCTIONS[n].name;
        test_data(n);
        test_positions(n);
        test_odd(n);
        test_geometry(n);
        test_in_place(n);
        test_flags(n);
        test_order(n);
        test_null(n);
        test_permute(n);
        test_info(n);
    }
    g_name = "GenerateConversion";
    test_generator();
    test_xm68();
    test_own_choices();
    if (g_failures) {
        printf("FAIL vimage_rgb_to_ycbcr: %d failed checks\n", g_failures);
        return 1;
    }
    printf("PASS vimage_rgb_to_ycbcr\n");
    return 0;
}
