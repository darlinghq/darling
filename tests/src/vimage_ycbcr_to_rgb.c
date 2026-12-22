// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImage's YpCbCr to ARGB conversions and their info generator. The expected values come from guest probe
// G-XM60 (Apple's library on arm64): inputs are regenerated with the probe's generators and the outputs compared by
// hashes of the probe's output. Where this differs from Apple on purpose (see vImageYpCbCr.c), the expected value is
// this implementation's and marked so.
// Marker: vimage_ycbcr_to_rgb_7b2a.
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

// Sources in the SDK's argument order, at most three.
typedef vImage_Error (*call_t)(const vImage_Buffer *const s[3], const vImage_Buffer *d, const vImage_YpCbCrToARGB *info,
                               const uint8_t *map, int32_t alpha, vImage_Flags flags);

#define WITH_ALPHA(n, type) static vImage_Error call_##n(const vImage_Buffer *const s[3], const vImage_Buffer *d, \
        const vImage_YpCbCrToARGB *i, const uint8_t *m, int32_t a, vImage_Flags f) { \
        return vImageConvert_##n(s[0], d, i, m, (type)a, f); }
#define NO_ALPHA(n) static vImage_Error call_##n(const vImage_Buffer *const s[3], const vImage_Buffer *d, \
        const vImage_YpCbCrToARGB *i, const uint8_t *m, int32_t a, vImage_Flags f) { \
        return vImageConvert_##n(s[0], d, i, m, f); }

WITH_ALPHA(422CbYpCrYp8ToARGB8888, uint8_t)
WITH_ALPHA(444CrYpCb8ToARGB8888, uint8_t)
WITH_ALPHA(444CrYpCb10ToARGB8888, uint8_t)
WITH_ALPHA(444CrYpCb10ToARGB16Q12, Pixel_16Q12)
WITH_ALPHA(422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB8888, uint8_t)
WITH_ALPHA(422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB16Q12, Pixel_16Q12)
WITH_ALPHA(422CbYpCrYp16ToARGB8888, uint8_t)
WITH_ALPHA(422CbYpCrYp16ToARGB16U, uint16_t)
NO_ALPHA(444AYpCbCr8ToARGB8888)
NO_ALPHA(444CbYpCrA8ToARGB8888)
NO_ALPHA(444AYpCbCr16ToARGB8888)
NO_ALPHA(444AYpCbCr16ToARGB16U)

static vImage_Error call_422CbYpCrYp8_AA8ToARGB8888(const vImage_Buffer *const s[3], const vImage_Buffer *d,
        const vImage_YpCbCrToARGB *i, const uint8_t *m, int32_t a, vImage_Flags f) {
    return vImageConvert_422CbYpCrYp8_AA8ToARGB8888(s[0], s[1], d, i, m, f);
}

static vImage_Error call_420Yp8_Cb8_Cr8ToARGB8888(const vImage_Buffer *const s[3], const vImage_Buffer *d,
        const vImage_YpCbCrToARGB *i, const uint8_t *m, int32_t a, vImage_Flags f) {
    return vImageConvert_420Yp8_Cb8_Cr8ToARGB8888(s[0], s[1], s[2], d, i, m, (uint8_t)a, f);
}

static vImage_Error call_420Yp8_CbCr8ToARGB8888(const vImage_Buffer *const s[3], const vImage_Buffer *d,
        const vImage_YpCbCrToARGB *i, const uint8_t *m, int32_t a, vImage_Flags f) {
    return vImageConvert_420Yp8_CbCr8ToARGB8888(s[0], s[1], d, i, m, (uint8_t)a, f);
}

// ---- the formats: planes, and where the probe puts every field of a block of pixels ----
typedef struct { int uw, ub, xdiv, ydiv; } Plane;           // pixels per unit, bytes per unit, subsampling
typedef struct { int plane, row, unit, off, shift, bits; } Field;
typedef struct {
    int bits, bw, bh, planes;
    Plane plane[3];
    int hasAlpha;
    Field y[6], a[2], cb[3], cr[3];
} Format;

static const Format F_2VUY = { 8, 2, 1, 1,
    { { 2, 4, 1, 1 } }, 0,
    { { 0, 0, 0, 1, 0, 8 }, { 0, 0, 0, 3, 0, 8 } },
    { { 0 } },
    { { 0, 0, 0, 0, 0, 8 } }, { { 0, 0, 0, 2, 0, 8 } } };
static const Format F_A2VY = { 8, 2, 1, 2,
    { { 2, 4, 1, 1 }, { 1, 1, 1, 1 } }, 1,
    { { 0, 0, 0, 1, 0, 8 }, { 0, 0, 0, 3, 0, 8 } },
    { { 1, 0, 0, 0, 0, 8 }, { 1, 0, 1, 0, 0, 8 } },
    { { 0, 0, 0, 0, 0, 8 } }, { { 0, 0, 0, 2, 0, 8 } } };
static const Format F_R408 = { 8, 1, 1, 1,
    { { 1, 4, 1, 1 } }, 1,
    { { 0, 0, 0, 1, 0, 8 } },
    { { 0, 0, 0, 0, 0, 8 } },
    { { 0, 0, 0, 2, 0, 8 } }, { { 0, 0, 0, 3, 0, 8 } } };
static const Format F_V408 = { 8, 1, 1, 1,
    { { 1, 4, 1, 1 } }, 1,
    { { 0, 0, 0, 1, 0, 8 } },
    { { 0, 0, 0, 3, 0, 8 } },
    { { 0, 0, 0, 0, 0, 8 } }, { { 0, 0, 0, 2, 0, 8 } } };
static const Format F_V308 = { 8, 1, 1, 1,
    { { 1, 3, 1, 1 } }, 0,
    { { 0, 0, 0, 1, 0, 8 } },
    { { 0 } },
    { { 0, 0, 0, 2, 0, 8 } }, { { 0, 0, 0, 0, 0, 8 } } };
static const Format F_Y420P3 = { 8, 2, 2, 3,
    { { 1, 1, 1, 1 }, { 1, 1, 2, 2 }, { 1, 1, 2, 2 } }, 0,
    { { 0, 0, 0, 0, 0, 8 }, { 0, 0, 1, 0, 0, 8 }, { 0, 1, 0, 0, 0, 8 }, { 0, 1, 1, 0, 0, 8 } },
    { { 0 } },
    { { 1, 0, 0, 0, 0, 8 } }, { { 2, 0, 0, 0, 0, 8 } } };
static const Format F_Y420P2 = { 8, 2, 2, 2,
    { { 1, 1, 1, 1 }, { 1, 2, 2, 2 } }, 0,
    { { 0, 0, 0, 0, 0, 8 }, { 0, 0, 1, 0, 0, 8 }, { 0, 1, 0, 0, 0, 8 }, { 0, 1, 1, 0, 0, 8 } },
    { { 0 } },
    { { 1, 0, 0, 0, 0, 8 } }, { { 1, 0, 0, 1, 0, 8 } } };
static const Format F_Y416 = { 16, 1, 1, 1,
    { { 1, 8, 1, 1 } }, 1,
    { { 0, 0, 0, 2, 0, 16 } },
    { { 0, 0, 0, 0, 0, 16 } },
    { { 0, 0, 0, 4, 0, 16 } }, { { 0, 0, 0, 6, 0, 16 } } };
static const Format F_V410 = { 10, 1, 1, 1,
    { { 1, 4, 1, 1 } }, 0,
    { { 0, 0, 0, 0, 12, 10 } },
    { { 0 } },
    { { 0, 0, 0, 0, 2, 10 } }, { { 0, 0, 0, 0, 22, 10 } } };
static const Format F_V210 = { 10, 6, 1, 1,
    { { 6, 16, 1, 1 } }, 0,
    { { 0, 0, 0, 0, 10, 10 }, { 0, 0, 0, 4, 0, 10 }, { 0, 0, 0, 4, 20, 10 }, { 0, 0, 0, 8, 10, 10 },
      { 0, 0, 0, 12, 0, 10 }, { 0, 0, 0, 12, 20, 10 } },
    { { 0 } },
    { { 0, 0, 0, 0, 0, 10 }, { 0, 0, 0, 4, 10, 10 }, { 0, 0, 0, 8, 20, 10 } },
    { { 0, 0, 0, 0, 20, 10 }, { 0, 0, 0, 8, 0, 10 }, { 0, 0, 0, 12, 10, 10 } } };
static const Format F_V216 = { 16, 2, 1, 1,
    { { 2, 8, 1, 1 } }, 0,
    { { 0, 0, 0, 2, 0, 16 }, { 0, 0, 0, 6, 0, 16 } },
    { { 0 } },
    { { 0, 0, 0, 0, 0, 16 } }, { { 0, 0, 0, 4, 0, 16 } } };

typedef struct {
    const char *name;
    call_t call;
    const Format *format;
    int yuvType, argbType, alphaSource;
    int32_t alpha;      // the probe's alpha argument
    int hasAlphaArgument;
} Function;

static const Function FUNCTIONS[] = {
    { "422CbYpCrYp8ToARGB8888", call_422CbYpCrYp8ToARGB8888, &F_2VUY,
      0, kvImageARGB8888, 0, 200, 1 },
    { "422CbYpCrYp8_AA8ToARGB8888", call_422CbYpCrYp8_AA8ToARGB8888, &F_A2VY,
      2, kvImageARGB8888, 1, 200, 0 },
    { "444AYpCbCr8ToARGB8888", call_444AYpCbCr8ToARGB8888, &F_R408,
      5, kvImageARGB8888, 0, 200, 0 },
    { "444CbYpCrA8ToARGB8888", call_444CbYpCrA8ToARGB8888, &F_V408,
      7, kvImageARGB8888, 0, 200, 0 },
    { "444CrYpCb8ToARGB8888", call_444CrYpCb8ToARGB8888, &F_V308,
      6, kvImageARGB8888, 0, 200, 1 },
    { "420Yp8_Cb8_Cr8ToARGB8888", call_420Yp8_Cb8_Cr8ToARGB8888, &F_Y420P3,
      3, kvImageARGB8888, 0, 200, 1 },
    { "420Yp8_CbCr8ToARGB8888", call_420Yp8_CbCr8ToARGB8888, &F_Y420P2,
      4, kvImageARGB8888, 0, 200, 1 },
    { "444AYpCbCr16ToARGB8888", call_444AYpCbCr16ToARGB8888, &F_Y416,
      14, kvImageARGB8888, 0, 200, 0 },
    { "444AYpCbCr16ToARGB16U", call_444AYpCbCr16ToARGB16U, &F_Y416,
      14, kvImageARGB16U, 0, 200, 0 },
    { "444CrYpCb10ToARGB8888", call_444CrYpCb10ToARGB8888, &F_V410,
      8, kvImageARGB8888, 0, 200, 1 },
    { "444CrYpCb10ToARGB16Q12", call_444CrYpCb10ToARGB16Q12, &F_V410,
      8, kvImageARGB16Q12, 0, 3000, 1 },
    { "422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB8888", call_422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB8888, &F_V210,
      9, kvImageARGB8888, 0, 200, 1 },
    { "422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB16Q12", call_422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB16Q12, &F_V210,
      9, kvImageARGB16Q12, 0, 3000, 1 },
    { "422CbYpCrYp16ToARGB8888", call_422CbYpCrYp16ToARGB8888, &F_V216,
      13, kvImageARGB8888, 0, 200, 1 },
    { "422CbYpCrYp16ToARGB16U", call_422CbYpCrYp16ToARGB16U, &F_V216,
      13, kvImageARGB16U, 0, 40000, 1 },
};

#define COUNT ((int)(sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0])))

// ---- the probe's generators and hash ----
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

// ---- the probe's matrices and ranges ----
static const vImage_YpCbCrToARGBMatrix MATRIX[] = {     // 601, 709, custom, odd
    { 1, 1.402f, -0.714136286f, -0.344136286f, 1.772f }, { 1, 1.5748f, -0.468124273f, -0.187324273f, 1.8556f },
    { 1, 1.402f, -0.7141f, -0.3441f, 1.772f }, { 1.25f, 0.5f, 0.25f, -0.75f, 2.5f } };

// video, video with clamping limits, full; for 8, 10 and 16 bits
static const vImage_YpCbCrPixelRange RANGE[3][3] = {
    { { 16, 128, 235, 240, 255, 0, 255, 1 }, { 16, 128, 235, 240, 235, 16, 240, 16 },
      { 0, 128, 255, 255, 255, 1, 255, 0 } },
    { { 64, 512, 940, 960, 1023, 0, 1023, 0 }, { 64, 512, 940, 960, 940, 64, 960, 64 },
      { 0, 512, 1023, 1023, 1023, 0, 1023, 0 } },
    { { 4096, 32768, 60160, 61440, 65535, 0, 65535, 0 }, { 4096, 32768, 60160, 61440, 60160, 4096, 61440, 4096 },
      { 0, 32768, 65535, 65535, 65535, 0, 65535, 0 } } };

// The probe's cases: matrix, range.
static const int CASE[6][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 1, 0 }, { 1, 2 }, { 2, 0 } };

static int depth_index(const Format *f) {
    return f->bits == 8 ? 0 : f->bits == 10 ? 1 : 2;
}

static void make_info(const Function *f, int c, vImage_YpCbCrToARGB *info) {
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(&MATRIX[CASE[c][0]], &RANGE[depth_index(f->format)][CASE[c][1]],
            info, (vImageYpCbCrType)f->yuvType, (vImageARGBType)f->argbType, kvImageNoFlags) == kvImageNoError);
}

// ---- buffers ----
typedef struct {
    int sources;
    vImage_Buffer b[4];     // the sources, then the destination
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
    Buffers l = { .sources = f->format->planes };
    for (int i = 0; i <= l.sources; i++) {
        const Plane destination = { 1, 4 * (int)element(f), 1, 1 };
        const Plane p = i < l.sources ? f->format->plane[i] : destination;
        l.plane[i] = p;
        l.b[i].width = (width + p.xdiv - 1) / p.xdiv;
        l.b[i].height = (height + p.ydiv - 1) / p.ydiv;
        l.b[i].rowBytes = row_length(p, l.b[i].width) + pad;
    }
    return l;
}

static size_t fill_size(const Buffers *l, int i) {
    return l->b[i].rowBytes * l->b[i].height + 64;
}

static vImage_Error convert(const Function *f, Buffers *l, const vImage_YpCbCrToARGB *info, const uint8_t *map,
                            int32_t alpha, vImage_Flags flags) {
    const vImage_Buffer *const s[3] = { &l->b[0], &l->b[1], &l->b[2] };
    return f->call(s, &l->b[l->sources], info, map, alpha, flags);
}

// ---- the probe's data images: every Y against every Cb and Cr for 8 bits, ramps, then random blocks ----
static void put(uint8_t *const mem[], const Buffers *l, const Format *f, Field d, size_t bx, size_t by,
                uint32_t value) {
    const Plane p = f->plane[d.plane];
    const size_t row = (by * f->bh + d.row) / p.ydiv, unit = bx * (f->bw / (p.xdiv * p.uw)) + d.unit;
    uint8_t *to = mem[d.plane] + row * l->b[d.plane].rowBytes + unit * p.ub + d.off;
    value <<= d.shift;
    for (int i = 0; i < (d.shift + d.bits + 7) / 8; i++)
        to[i] |= (uint8_t)(value >> (8 * i));
}

static void yuv_image(const Format *f, uint8_t *const mem[], const Buffers *l, size_t blocks) {
    const uint32_t top = (1u << f->bits) - 1, middle = 1u << (f->bits - 1);
    const size_t samples = f->bw * f->bh, chroma = f->bw == 6 ? 3 : 1;
    const size_t pairs = f->bits == 8 ? (256 / samples + (256 % samples != 0)) * 256 : 0;
    seed(60);
    for (size_t n = 0; n < blocks; n++) {
        uint32_t y[6], a[6], cb[3], cr[3], w[18];
        for (int i = 0; i < 18; i++)
            w[i] = random32() & top;
        for (int i = 0; i < 6; i++)
            y[i] = w[2 * i], a[i] = w[2 * i + 1];
        for (int i = 0; i < 3; i++)
            cb[i] = w[12 + 2 * i], cr[i] = w[13 + 2 * i];
        if (n < 2 * pairs) {
            const size_t q = n % pairs, per = pairs / 256;
            for (size_t i = 0; i < samples; i++)
                y[i] = (q * samples + i) & 255;
            for (size_t i = 0; i < chroma; i++) {
                cb[i] = n < pairs ? q / per : 128;
                cr[i] = n < pairs ? 128 : q / per;
            }
        } else if (f->bits != 8 && n < 9 * 1024) {
            const uint32_t vary = n / 3072, set = n / 1024 % 3;
            const uint32_t value = f->bits == 10 ? n % 1024 : n % 1024 * 64 + n % 64;
            const uint32_t fixed = set == 0 ? 0 : set == 1 ? middle : top;
            for (int i = 0; i < 6; i++)
                y[i] = vary == 0 ? value : fixed;
            for (int i = 0; i < 3; i++) {
                cb[i] = vary == 1 ? value : set == 1 ? middle : fixed;
                cr[i] = vary == 2 ? value : set == 1 ? middle : fixed;
            }
        }
        for (size_t i = 0; i < samples; i++) {
            put(mem, l, f, f->y[i], n % 128, n / 128, y[i]);
            if (f->hasAlpha)
                put(mem, l, f, f->a[i], n % 128, n / 128, a[i]);
        }
        for (size_t i = 0; i < chroma; i++) {
            put(mem, l, f, f->cb[i], n % 128, n / 128, cb[i]);
            put(mem, l, f, f->cr[i], n % 128, n / 128, cr[i]);
        }
    }
}

// One hash per function and case, over the hashes of the probe's four output channels.
static const uint64_t DATA[15][6] = {
    { 0x009ff43d94db99f6ULL, 0x009ff43d94db99f6ULL, 0xf36570e006ae3828ULL, 0x8dae6798086b6068ULL,
      0xfbcf3dbadb21fc07ULL, 0x6137e93de7924168ULL },
    { 0x4d22766fc77a24acULL, 0x4d22766fc77a24acULL, 0xa167ca32fa20bf02ULL, 0x9f3052b3b5482e36ULL,
      0x050f9838485dc0bdULL, 0x2d18e69bf259e8d6ULL },
    { 0xe80f59a38387f597ULL, 0xe80f59a38387f597ULL, 0xf56866f563d35a42ULL, 0x3ca04dfe2d689e36ULL,
      0xc85b1e3221321ef1ULL, 0xebab1a1131761316ULL },
    { 0xe80f59a38387f597ULL, 0xe80f59a38387f597ULL, 0xf56866f563d35a42ULL, 0x3ca04dfe2d689e36ULL,
      0xc85b1e3221321ef1ULL, 0xebab1a1131761316ULL },
    { 0xdbe92d5785b0a0d5ULL, 0xdbe92d5785b0a0d5ULL, 0x4582fe23d171cf38ULL, 0x8d6d5e001cbfb2c8ULL,
      0x5bb7f14f4d1a15fbULL, 0x04188a0eaa8436dcULL },
    { 0xb075ab187bfd59d5ULL, 0xb075ab187bfd59d5ULL, 0xc6de63b69ac3a0d7ULL, 0xc473b87654e294c9ULL,
      0x041172878c6381e2ULL, 0xca69e20dc9df2a3cULL },
    { 0xb075ab187bfd59d5ULL, 0xb075ab187bfd59d5ULL, 0xc6de63b69ac3a0d7ULL, 0xc473b87654e294c9ULL,
      0x041172878c6381e2ULL, 0xca69e20dc9df2a3cULL },
    { 0x67c370bb73094ab9ULL, 0x67c370bb73094ab9ULL, 0x4dbc53070eca25fcULL, 0x7e9a9301b004eab0ULL,
      0x233175caa3130389ULL, 0xc9f51ba703e1006aULL },
    { 0x6cacc593098d6bb0ULL, 0x6cacc593098d6bb0ULL, 0x355fff61ca2a06ecULL, 0xc015fd03422c24c3ULL,
      0x7a77017bc0e73cadULL, 0xa42fe1f4294782f8ULL },
    { 0xa1eeaed8e06a57b9ULL, 0xa1eeaed8e06a57b9ULL, 0x9920e3787d5950c0ULL, 0x481cf698b41e700aULL,
      0x710202242afbbdb1ULL, 0x2ddf0d2102d5b750ULL },
    { 0x1b7b137a775a0a8fULL, 0x1b7b137a775a0a8fULL, 0x2250b0eb96265837ULL, 0x982eaab4817b51e0ULL,
      0x0f6dc0d9805a74b0ULL, 0x3cda7c8e157e14f7ULL },
    { 0xbbb4af413d02e0eaULL, 0xbbb4af413d02e0eaULL, 0xd8ea242c59bd7c2dULL, 0x6b2a639241cec206ULL,
      0xfae42044800ee457ULL, 0xfa2496e260143f84ULL },
    { 0xa04c88006ac36a96ULL, 0xa04c88006ac36a96ULL, 0x4bc7b38829d78a76ULL, 0x4b9027c5a775398bULL,
      0xe3b250289e5ce8bbULL, 0xefc66d79ff671241ULL },
    { 0x3ba693f140e0bef9ULL, 0x3ba693f140e0bef9ULL, 0xc2209521ff6de57bULL, 0x2da5dcfc27f165b2ULL,
      0xa61307646e7d5b1bULL, 0x5a345605b4c0baa4ULL },
    { 0xce334b55574d6711ULL, 0xce334b55574d6711ULL, 0xc366e671e0da0d39ULL, 0xfdb015d49f2b7053ULL,
      0x7d1849d081f4af6aULL, 0x8a6f28cec43336a4ULL },
};

static void test_data(int index) {
    const Function *f = &FUNCTIONS[index];
    const Format *format = f->format;
    const size_t samples = format->bw * format->bh, es = element(f);
    const size_t pairs = format->bits == 8 ? (256 / samples + (256 % samples != 0)) * 256 : 0;
    const size_t rows = (2 * pairs + (format->bits == 8 ? 0 : 9 * 1024) + 24576 + 127) / 128;
    const size_t width = 128 * format->bw, height = rows * format->bh;
    Buffers l = layout(f, width, height, 0);
    uint8_t *mem[4];
    for (int i = 0; i <= l.sources; i++) {
        mem[i] = calloc(1, fill_size(&l, i));
        l.b[i].data = mem[i];
    }
    yuv_image(format, mem, &l, rows * 128);
    for (int c = 0; c < 6; c++) {
        vImage_YpCbCrToARGB info;
        make_info(f, c, &info);
        CHECK(convert(f, &l, &info, NULL, f->alpha, kvImageDoNotTile) == kvImageNoError);
        uint64_t channel[4] = { FNV_START, FNV_START, FNV_START, FNV_START }, all = FNV_START;
        for (size_t n = 0; n < width * height; n++)
            for (int k = 0; k < 4; k++) {
                uint32_t value = 0;
                memcpy(&value, mem[l.sources] + (n * 4 + k) * es, es);
                channel[k] = fnv(channel[k], value, 4);
            }
        for (int k = 0; k < 4; k++)
            all = fnv(all, channel[k], 8);
        if (all != DATA[index][c] && g_failures < 100)
            printf("data %s case %d: %016llx\n", f->name, c, (unsigned long long)all);
        CHECK(all == DATA[index][c]);
    }
    for (int i = 0; i <= l.sources; i++)
        free(mem[i]);
}

// ---- the info generator ----
static int code_of(char c) {
    return c == '0' || c == 'w' ? kvImageNoError : c == 'r' ? kvImageRoiLargerThanInputBuffer :
           c == 'f' ? kvImageUnknownFlagsBit : c == 'i' ? kvImageInvalidParameter :
           c == 'n' ? kvImageNullPointerArgument : kvImageUnsupportedConversion;
}

// Expected results. The 'u' of ARGB types -1 and 3 and of the YpCbCr type 15 differ from Apple, which accepts them.
static const char GENERATE[] =
    "uuuuuu0uuuu0uuuu0uuuu0uuuu0uuuu0uuuu0uuuu0uuuu0u0uu0u0uuuuuuuuuuuuuuuuiiiiiiiiiiuuuuuffff0fff0ff000i"
    "i00iii000iiii00ii00iinnnnffffuff";
// Apple's six converted pixels after each accepted call that is not about the types, else 0.
static const uint64_t SAMPLE[47] = {
    0, 0, 0, 0,
    0x8660bcf560fbcb68ULL, 0, 0, 0,
    0x8660bcf560fbcb68ULL, 0, 0, 0x8660bcf560fbcb68ULL,
    0xcd0302b646676429ULL, 0x9cb417bbc0d3e5c7ULL, 0, 0,
    0x8660bcf560fbcb68ULL, 0x8660bcf560fbcb68ULL, 0, 0,
    0, 0x0a741c68b63c0b0cULL, 0x55949147ba94f0a6ULL, 0xa76ccb9b612ef955ULL,
    0, 0, 0, 0,
    0x55949147ba94f0a6ULL, 0xa76ccb9b612ef955ULL, 0, 0,
    0x55949147ba94f0a6ULL, 0xa76ccb9b612ef955ULL, 0, 0,
    0, 0, 0, 0,
    0, 0, 0, 0,
    0, 0, 0 };

// Six pixels as A, Y, Cb, Cr, converted with a generated info.
static uint64_t sample_hash(const vImage_YpCbCrToARGB *info) {
    uint8_t in[24] = { 255, 0, 128, 128, 200, 16, 16, 240, 10, 235, 240, 16, 0, 126, 90, 200, 128, 255, 255, 255,
                       64, 1, 1, 1 }, out[24];
    const uint8_t map[4] = { 0, 1, 2, 3 };
    vImage_Buffer s = { in, 1, 6, 24 }, d = { out, 1, 6, 24 };
    CHECK(vImageConvert_444AYpCbCr8ToARGB8888(&s, &d, info, map, kvImageDoNotTile) == kvImageNoError);
    uint64_t h = FNV_START;
    for (int i = 0; i < 24; i++)
        h = fnv(h, out[i], 1);
    return h;
}

// The probe's seventh case, an odd matrix with a weird range, for which every converter's generator call was refused.
// The probe does not show whether Apple refused the matrix or the range; here the positive Cr_G refuses it.
static void test_refused_case(const Function *f) {
    static const vImage_YpCbCrPixelRange WEIRD[3] = { { 20, 100, 200, 220, 180, 40, 200, 50 },
        { 80, 400, 800, 880, 720, 160, 800, 200 }, { 5000, 25000, 51000, 56000, 46000, 10000, 50000, 12000 } };
    vImage_YpCbCrToARGB info;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(&MATRIX[3], &WEIRD[depth_index(f->format)], &info,
            (vImageYpCbCrType)f->yuvType, (vImageARGBType)f->argbType, kvImageNoFlags) == kvImageInvalidParameter);
}

// Limits inferred by this implementation, not Apple data: Cb_G in -4...0 and Cb_B in 0...4.
static void test_cb_limits(void) {
    static const float BAD[4][2] = { { 0.25f, 1 }, { -4.5f, 1 }, { -0.5f, -1 }, { -0.5f, 4.5f } };     // Cb_G, Cb_B
    for (int i = 0; i < 4; i++) {
        vImage_YpCbCrToARGBMatrix m = MATRIX[0];
        m.Cb_G = BAD[i][0];
        m.Cb_B = BAD[i][1];
        vImage_YpCbCrToARGB info;
        CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(&m, &RANGE[0][0], &info, (vImageYpCbCrType)5,
                (vImageARGBType)0, kvImageNoFlags) == kvImageInvalidParameter);
    }
}

// The probe's generator calls in order: every pair of types, then flags, ranges, matrices, NULLs and pairs of errors.
static void test_generator(void) {
    static const int TYPE[17] = { -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    static const int ARGB_TYPE[5] = { -1, 0, 1, 2, 3 };
    static const uint32_t FLAG[11] = { 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 0x40000000 };
    static const vImage_YpCbCrPixelRange ODD_RANGE[11] = {
        { 16, 128, 235, 240, 255, 0, 255, 1 }, { 16, 128, 16, 240, 255, 0, 255, 0 },
        { 16, 128, 235, 128, 255, 0, 255, 0 }, { 235, 128, 16, 240, 255, 0, 255, 0 },
        { 16, 240, 235, 128, 255, 0, 255, 0 }, { 16, 128, 235, 240, 50, 200, 255, 0 },
        { 16, 128, 235, 240, 255, 0, 50, 200 }, { -100, -50, 400, 300, 500, -500, 500, -500 },
        { 0, 128, 1023, 960, 2000, -2000, 2000, -2000 },
        { INT32_MIN, 0, INT32_MAX, INT32_MAX, INT32_MAX, INT32_MIN, INT32_MAX, INT32_MIN },
        { 0, 0, 0, 0, 0, 0, 0, 0 } };
    const float BAD[7] = { 0, -1, 1e20f, 1e-20f, INFINITY, NAN, 100 };
    g_name = "generator";
    for (int i = 0; i < 132; i++) {
        vImage_YpCbCrToARGBMatrix m = MATRIX[0];
        vImage_YpCbCrPixelRange range = RANGE[0][0];
        int yuv = 5, argb = 0, null = -1, j = i;
        uint32_t flags = 0;
        if (j < 85) {
            yuv = TYPE[j / 5];
            argb = ARGB_TYPE[j % 5];
        } else if (j - 85 < 11) {
            flags = FLAG[j - 85];
        } else if (j - 96 < 11) {
            range = ODD_RANGE[j - 96];
        } else if (j - 107 < 14) {
            j -= 107;
            if (j & 1)
                m.Cr_R = BAD[j / 2];
            else
                m.Yp = BAD[j / 2];
        } else if (j - 121 < 8) {
            j -= 121;
            null = j % 4;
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
        vImage_YpCbCrToARGB info, before;
        CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(&MATRIX[0], &RANGE[0][2], &info, (vImageYpCbCrType)5,
                (vImageARGBType)0, 0) == kvImageNoError);
        before = info;
        const vImage_Error error = vImageConvert_YpCbCrToARGB_GenerateConversion(null == 0 || null == 3 ? NULL : &m,
                null == 1 || null == 3 ? NULL : &range, null >= 2 ? NULL : &info, (vImageYpCbCrType)yuv,
                (vImageARGBType)argb, flags);
        if (error != code_of(GENERATE[i]) && g_failures < 100)
            printf("generate %d: %ld\n", i, (long)error);
        CHECK(error == code_of(GENERATE[i]));
        if (error)
            CHECK(!memcmp(&info, &before, sizeof(info)));   // Apple writes to it in some refused calls
        else if (i >= 85 && SAMPLE[i - 85])
            CHECK(sample_hash(&info) == SAMPLE[i - 85]);
    }
    test_cb_limits();
    for (int i = 0; i < COUNT; i++) {
        g_name = FUNCTIONS[i].name;
        test_refused_case(&FUNCTIONS[i]);
    }
}

// ---- small cases: two runs over different fills tell which bytes are written ----
#define SLOT 4096

static uint8_t g_source[3][SLOT], g_first[SLOT], g_second[SLOT];

static int written(size_t o) {
    return !(g_first[o] == 0xAA && g_second[o] == 0x55);
}

static vImage_Error twice(const Function *f, Buffers *l, const vImage_YpCbCrToARGB *info, const uint8_t *map,
                          int32_t alpha, vImage_Flags flags) {
    memset(g_first, 0xAA, SLOT);
    memset(g_second, 0x55, SLOT);
    l->b[l->sources].data = g_first;
    const vImage_Error error = convert(f, l, info, map, alpha, flags);
    l->b[l->sources].data = g_second;
    CHECK(convert(f, l, info, map, alpha, flags) == error);
    l->b[l->sources].data = g_first;
    return error;
}

// The sources' bytes are random, one sequence over all planes, each as long as size says.
static void random_sources(Buffers *l, uint64_t s, int whole_slot) {
    seed(s);
    for (int i = 0; i < l->sources; i++) {
        const size_t size = whole_slot ? SLOT : fill_size(l, i);
        for (size_t o = 0; o < size; o++)
            g_source[i][o] = (uint8_t)random32();
        l->b[i].data = g_source[i];
    }
}

// The destination's rows of rowlen bytes, an unwritten byte as 0x100.
static uint64_t rows_hash(uint64_t h, size_t height, size_t rowBytes, size_t length) {
    for (size_t y = 0; y < height; y++)
        for (size_t o = y * rowBytes; o < y * rowBytes + length; o++)
            h = fnv(h, written(o) ? g_first[o] : 0x100, 2);
    return h;
}

// One block of the format: the probe's fixed patterns, or one byte everywhere.
static uint64_t block_hash(const Function *f, int c, int32_t alpha, int pattern) {
    static const uint8_t BY[4][16] = {
        { 0x11, 0x44, 0x88, 0xcc, 0x22, 0x55, 0x99, 0xdd, 0x33, 0x66, 0xaa, 0xee, 0x77, 0xbb, 0x1f, 0xf1 },
        { 0xee, 0xaa, 0x66, 0x33, 0xdd, 0x99, 0x55, 0x22, 0xcc, 0x88, 0x44, 0x11, 0x0e, 0xe0, 0x5c, 0xc5 },
        { 0xff, 0x03, 0, 0, 0, 0xfc, 0x0f, 0, 0, 0, 0xf0, 0x3f, 0, 0, 0, 0xc0 },
        { 0, 0x80, 0, 0x80, 0xff, 0x7f, 0, 0x10, 0, 0x80, 0, 0x80, 0x34, 0x12, 0x78, 0x56 } };
    Buffers l = layout(f, f->format->bw, f->format->bh, 0);
    for (int i = 0; i < l.sources; i++) {
        for (size_t o = 0; o < fill_size(&l, i); o++)
            g_source[i][o] = pattern < 0 ? 0x5a : BY[pattern][(o + 5 * i) % 16];
        l.b[i].data = g_source[i];
    }
    vImage_YpCbCrToARGB info;
    make_info(f, c, &info);
    CHECK(twice(f, &l, &info, NULL, alpha, kvImageDoNotTile) == kvImageNoError);
    const vImage_Buffer d = l.b[l.sources];
    return rows_hash(FNV_START, d.height, d.rowBytes, row_length(l.plane[l.sources], d.width));
}

static const uint64_t POSITION[15][4] = {
    { 0x6651f2b7575287ccULL, 0x0f420ccb23ede41fULL, 0x991af7263462f63fULL, 0x19d92483b878e1e3ULL },
    { 0xc023a70f69066d10ULL, 0xe735c7149cda8c73ULL, 0xe4b91930c04e008cULL, 0xadc7859646898b1cULL },
    { 0xec64b89ad0665b3cULL, 0x2880b9da2932e635ULL, 0x4c934440ced4e4a7ULL, 0x7fe07f35df9a318fULL },
    { 0x1e77edcb571ad89dULL, 0x7403b1c1b69ba7cdULL, 0x6c1805d5856ef4adULL, 0x6cbf519e884a630cULL },
    { 0xddbc6f21ab961a68ULL, 0x8e9f8fe19a827524ULL, 0xe1b42eedbd51ee4dULL, 0x20f28fcf5319bbc4ULL },
    { 0xd29fd296374adadbULL, 0xccd178fbd3a02967ULL, 0xf503173fa9d67e4eULL, 0x47a98ba7c73cd803ULL },
    { 0xcecc9a28a961aaa3ULL, 0xf099795371e70240ULL, 0x30721e1f97dfa812ULL, 0x47a98ba7c73cd803ULL },
    { 0xecef4ed94114a8b8ULL, 0x42015f31ee06d95dULL, 0x275c260a5d12c4f5ULL, 0x6afddd2eb1b92a1bULL },
    { 0x0d4d97bd46bd9535ULL, 0x79afc424fb79f484ULL, 0x38252a03b347b5edULL, 0xed96d0b56f1bcb71ULL },
    { 0x23614f5e6b6e81d7ULL, 0x6f1eb3f563acb2f8ULL, 0xe37c93d63d7ddeaaULL, 0x88aae202fc2f82f7ULL },
    { 0x61888fdaf200c458ULL, 0xe0e6d4ee8c28e0c8ULL, 0x5e2ee466ca8e20bbULL, 0xf162cc1239a97b7dULL },
    { 0xe9a4cacb6e3e3ac5ULL, 0xeae466a55d0c8d5eULL, 0x27eeb0268393c503ULL, 0x85760ecfd14514b3ULL },
    { 0x3d5939e14cc9f3eaULL, 0x000e0cf8ae39ca53ULL, 0x7a02f5a4c6c59f83ULL, 0xf358082730dcda44ULL },
    { 0x098b347df414a8d3ULL, 0xb035e72fc82d62a0ULL, 0x0cc3c8d080e2e8b3ULL, 0x95631675b52c33c4ULL },
    { 0x89fa8edf7edf0299ULL, 0x70e946b8fc728a67ULL, 0xc3aca5c299b6aeb0ULL, 0x21dd7980d23e5ea3ULL },
};
static const uint64_t ARGUMENT[15][6] = {
    { 0x93ede4115d89da83ULL, 0xf0b09217ab425d63ULL, 0xd9c851e0f1e7a2c3ULL, 0x53fbdb278d1ff883ULL,
      0xfcdf3b5242a46c83ULL, 0x949d520210c7e1c3ULL },
    { 0, 0, 0, 0,
      0, 0 },
    { 0, 0, 0, 0,
      0, 0 },
    { 0, 0, 0, 0,
      0, 0 },
    { 0x5e1a909ef8d24a77ULL, 0x084facc4ccd13156ULL, 0x75193c6e29f9fbc8ULL, 0xe60b03c34b70a8f7ULL,
      0x7800e02824ae9c89ULL, 0xfd09af927c985a48ULL },
    { 0xe78fa2fd99d47183ULL, 0x81f928657dd27e43ULL, 0x533c3c19f0e85103ULL, 0xe66ae6b667582d83ULL,
      0x96060b37225e1583ULL, 0x7b8f0550b411f103ULL },
    { 0xe78fa2fd99d47183ULL, 0x81f928657dd27e43ULL, 0x533c3c19f0e85103ULL, 0xe66ae6b667582d83ULL,
      0x96060b37225e1583ULL, 0x7b8f0550b411f103ULL },
    { 0, 0, 0, 0,
      0, 0 },
    { 0, 0, 0, 0,
      0, 0 },
    { 0x42b5db77956a4c53ULL, 0x144fe88404832fc2ULL, 0x296dc95c6adbccdcULL, 0xc8b856f220a864d3ULL,
      0x9365954f88169aadULL, 0xaf7044d6f619e55cULL },
    { 0xfda248c7a2385ae2ULL, 0x7cba14f8b929ba8aULL, 0xf4ad5a19b6bed962ULL, 0x4a651396ad445f72ULL,
      0x1648813ab6fa34a3ULL, 0x7e371434ef1bf70aULL },
    { 0xdc17394cce0c8208ULL, 0xfdca9aeb822977f8ULL, 0x31f4b8f90c75b0b8ULL, 0x2fe01cb8166f2908ULL,
      0xdd4d84936a06b4e8ULL, 0xbd542e348ef975b8ULL },
    { 0x80edf3a29f6b9dbbULL, 0xc8f11b1d8dac17bbULL, 0x0a87a5d0074aadbbULL, 0xeffe6e065814fa9bULL,
      0x5a85145aaa5f86abULL, 0x86f6559715517abbULL },
    { 0xe87fa2b01c03d443ULL, 0xcb638b0918b6ce93ULL, 0x6dfc99f76c18b383ULL, 0xa88d99c64b99f243ULL,
      0x929bb3222a1e57b3ULL, 0x28d19a188af8f283ULL },
    { 0x5c64e37a8dbedfc3ULL, 0x94324d1dcee25e23ULL, 0x016bf29846f46b23ULL, 0x61a50f865c571dc3ULL,
      0xafb4b1fdb2242423ULL, 0x620e1ae16f660a23ULL },
};

static void test_blocks(int index) {
    static const int32_t ALPHA[3][6] = { { 0, 1, 127, 128, 254, 255 }, { -32768, -1, 0, 4096, 4097, 32767 },
                                         { 0, 1, 32767, 32768, 65534, 65535 } };
    const Function *f = &FUNCTIONS[index];
    for (int i = 0; i < 4; i++)
        CHECK(block_hash(f, 2, f->alpha, i) == POSITION[index][i]);
    if (!f->hasAlphaArgument)
        return;
    const int kind = f->argbType == kvImageARGB8888 ? 0 : f->argbType == kvImageARGB16Q12 ? 1 : 2;
    for (int i = 0; i < 6; i++)
        CHECK(block_hash(f, 0, ALPHA[kind][i], -1) == ARGUMENT[index][i]);
}

// Every permute map against the identity's output, and maps out of range.
static void test_permute(const Function *f) {
    static uint8_t identity[SLOT];
    static const uint8_t BAD[4][4] = { { 4, 1, 2, 3 }, { 0, 1, 2, 255 }, { 1, 1, 1, 4 }, { 128, 0, 0, 0 } };
    Buffers l = layout(f, 8 * f->format->bw, 2 * f->format->bh, 0);
    random_sources(&l, 63, 0);
    vImage_YpCbCrToARGB info;
    make_info(f, 0, &info);
    CHECK(twice(f, &l, &info, NULL, f->alpha, kvImageDoNotTile) == kvImageNoError);
    memcpy(identity, g_first, SLOT);
    const size_t es = element(f), size = fill_size(&l, l.sources) - 64;
    for (int m = 0; m < 256; m++) {
        const uint8_t map[4] = { m >> 6, (m >> 4) & 3, (m >> 2) & 3, m & 3 };
        CHECK(twice(f, &l, &info, map, f->alpha, kvImageDoNotTile) == kvImageNoError);
        for (size_t o = 0; o < size; o += 4 * es)
            for (int c = 0; c < 4; c++)
                CHECK(!memcmp(g_first + o + c * es, identity + o + map[c] * es, es));
    }
    for (int i = 0; i < 4; i++)
        CHECK(twice(f, &l, &info, BAD[i], f->alpha, kvImageDoNotTile) == kvImageInvalidParameter);
}


int main(void) {
    for (int i = 0; i < COUNT; i++) {
        g_name = FUNCTIONS[i].name;
        test_data(i);
        test_blocks(i);
        test_permute(&FUNCTIONS[i]);
    }
    test_generator();
    if (g_failures) {
        printf("FAIL vimage_ycbcr_to_rgb: %d checks\n", g_failures);
        return 1;
    }
    printf("PASS vimage_ycbcr_to_rgb\n");
    return 0;
}
