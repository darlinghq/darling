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

int main(void) {
    for (int n = 0; n < COUNT; n++) {
        g_name = FUNCTIONS[n].name;
        test_data(n);
    }
    if (g_failures) {
        printf("FAIL vimage_rgb_to_ycbcr: %d failed checks\n", g_failures);
        return 1;
    }
    printf("PASS vimage_rgb_to_ycbcr\n");
    return 0;
}
