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


int main(void) {
    for (int i = 0; i < COUNT; i++) {
        g_name = FUNCTIONS[i].name;
        test_data(i);
    }
    if (g_failures) {
        printf("FAIL vimage_ycbcr_to_rgb: %d checks\n", g_failures);
        return 1;
    }
    printf("PASS vimage_ycbcr_to_rgb\n");
    return 0;
}
