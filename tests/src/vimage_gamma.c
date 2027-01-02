// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for the vImage gamma, piecewise gamma, piecewise polynomial and rational functions. The hashes and the values
// are Apple's results for inputs this file rebuilds, except where a comment says otherwise.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        g_failures++; \
    } \
} while (0)

static const vImage_Buffer *null_buf(void) {
    const vImage_Buffer *volatile p = NULL;
    return p;
}

static uint64_t rs;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)(rs >> 16); }
static void seed(uint64_t s) { rs = 0x9e3779b97f4a7c15ULL ^ (s * 0x2545f4914f6cdd1dULL); }
static float u2f(uint32_t u) { float x; memcpy(&x, &u, 4); return x; }
static uint32_t f2u(float x) { uint32_t u; memcpy(&u, &x, 4); return u; }
static int near(float x, uint32_t want, int ulps) { return abs((int32_t)(f2u(x) - want)) <= ulps; }

static float CO[16][20], BO[16][20], BND[17];
static const float *COP[16], *BOP[16];
static const float EX[3] = { 0.9f, 0.1f, 0.05f }, LIN[2] = { 0.25f, 0.01f };
#define GAMMA 2.2f

// two segments of order 3 (denominator order 2) over 0 ... scale
static void set_poly(float scale) {
    seed(77 + 3 * 31 + 1);
    for (int s = 0; s < 16; s++) {
        double pw = 1;
        for (int k = 0; k < 20; k++) {
            CO[s][k] = (float)(((int)(rnd() % 2001) - 1000) / 997.0 / pw);
            BO[s][k] = (float)((k ? (rnd() % 1000) / 2999.0 : 1.0 + (rnd() % 1000) / 1999.0) / pw);
            pw *= scale;
        }
        COP[s] = CO[s], BOP[s] = BO[s];
    }
    BND[0] = 0, BND[1] = scale / 2, BND[2] = scale;
}

enum { U8, Q12, F32 };
static const size_t SIZE[] = { 1, 2, 4 };
#define AREA (1 << 19)
static uint8_t IN[AREA], OUT[AREA];

static void fill(int type, const vImage_Buffer *b) {
    static const uint32_t SPECIAL[30] = {
        0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0xbf000000, 0x7f800000, 0xff800000, 0x7fc00001,
        0x7fa00002, 0xffc00003, 0x00000001, 0x80000001, 0x007fffff, 0x00800000, 0x7f7fffff, 0xff7fffff, 0x3f7fffff,
        0x3f800001, 0x40000000, 0x437f0000, 0x43800000, 0x3e800000, 0x3e7fffff, 0x3e800001, 0x39800000, 0x397fffff,
        0x3f7ff000, 0x40ffffff, 0xc1000000 };
    seed(101);
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = 0; x < b->width; x++) {
            uint32_t r = rnd(), v = r & (type == Q12 ? 65535 : 255);
            if (type == F32) {
                float f = (float)(r >> 8) / 11184810.0f - 0.25f;
                if (r % 16 == 0)
                    v = SPECIAL[(r >> 4) % 30];
                else
                    memcpy(&v, &f, 4);
            }
            memcpy((uint8_t *)b->data + y * b->rowBytes + x * SIZE[type], &v, SIZE[type]);
        }
}

// FNV over the destination area with a marker for the bytes outside the rows, NaNs as 7fc00000
static uint64_t hash(int type, const vImage_Buffer *d) {
    uint64_t h = 1469598103934665603ULL;
    size_t row = d->width * SIZE[type], n = d->rowBytes * d->height + 64;
    for (size_t o = 0; o < (type == F32 ? n & ~(size_t)3 : n); o++) {
        unsigned v = 256;
        size_t x = o % d->rowBytes;
        if (o / d->rowBytes < d->height && x < row) {
            v = OUT[o];
            if (type == F32) {
                float f;
                memcpy(&f, OUT + o - x % 4, 4);
                if (isnan(f))
                    v = (0x7fc00000u >> (8 * (x % 4))) & 255;
            }
        } else {
            CHECK(OUT[o] == 0xaa);
        }
        h = (h ^ (v & 255)) * 1099511628211ULL;
        h = (h ^ (v >> 8)) * 1099511628211ULL;
    }
    return h;
}

static void buffers(int in, int out, size_t w, size_t h, vImage_Buffer *s, vImage_Buffer *d) {
    *s = (vImage_Buffer){ IN, h, w, (w + 3) * SIZE[in] };
    *d = (vImage_Buffer){ OUT, h, w, (w + 5) * SIZE[out] };
    memset(OUT, 0xaa, sizeof(OUT));
    fill(in, s);
}

static void test_polynomials(void) {
    static const struct {
        vImage_Error (*call)(const vImage_Buffer *, const vImage_Buffer *, const float **, const float *, uint32_t,
                             uint32_t, vImage_Flags);
        int in, out;
        size_t w;
        uint64_t hash;
    } T[] = {
        { vImagePiecewisePolynomial_PlanarF, F32, F32, 128, 0xb83fe453b4a0f0caULL },
        { vImagePiecewisePolynomial_Planar8toPlanarF, U8, F32, 64, 0x6335b4b29a005315ULL },
        { vImagePiecewisePolynomial_PlanarFtoPlanar8, F32, U8, 128, 0x3886257efefd03c8ULL },
        { vImageSymmetricPiecewisePolynomial_PlanarF, F32, F32, 128, 0x223104f34d38e05dULL },
    };
    vImage_Buffer s, d;
    for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++) {
        set_poly(T[i].in == U8 ? 255.0f : 1.0f);
        if (T[i].out == U8)
            for (int k = 0; k < 16; k++) {
                for (int j = 0; j < 20; j++) CO[k][j] *= 128.0f;
                CO[k][0] += 127.5f;
            }
        buffers(T[i].in, T[i].out, T[i].w, 16, &s, &d);
        CHECK(T[i].call(&s, &d, COP, BND, 3, 1, kvImageDoNotTile) == kvImageNoError);
        CHECK(hash(T[i].out, &d) == T[i].hash);
    }
    set_poly(1.0f);
    buffers(F32, F32, 128, 16, &s, &d);
    CHECK(vImagePiecewiseRational_PlanarF(&s, &d, COP, BOP, BND, 3, 2, 1, kvImageDoNotTile) == kvImageNoError);
    CHECK(hash(F32, &d) == 0xde69cc96f638d119ULL);

    // reversed bounds: the row tail of the symmetric form clamps in the other order
    float x[32], y[32];
    const float c[1][2] = { { 0, 1 } };
    const float *cp[1] = { c[0] };
    const float reversed[2] = { 1, 0 };
    for (int i = 0; i < 32; i++) x[i] = 0.5f;
    vImage_Buffer fs = { x, 1, 30, sizeof(x) }, fd = { y, 1, 30, sizeof(y) };
    CHECK(vImageSymmetricPiecewisePolynomial_PlanarF(&fs, &fd, cp, reversed, 1, 0, kvImageNoFlags) == kvImageNoError);
    CHECK(y[0] == 0.0f && y[29] == 1.0f);
}

static void test_piecewise_gamma(void) {
    vImage_Buffer s, d;
    buffers(U8, U8, 64, 16, &s, &d);
    CHECK(vImagePiecewiseGamma_Planar8(&s, &d, EX, GAMMA, LIN, 64, kvImageDoNotTile) == kvImageNoError);
    CHECK(hash(U8, &d) == 0xd1b63c87a55147ccULL);
    buffers(U8, Q12, 64, 16, &s, &d);
    CHECK(vImagePiecewiseGamma_Planar8toPlanar16Q12(&s, &d, EX, GAMMA, LIN, 64, kvImageDoNotTile) == kvImageNoError);
    // one result is 1 ulp from a rounding boundary, so compare with the header formula instead of a hash
    for (size_t y = 0; y < 16; y++)
        for (size_t x = 0; x < 64; x++) {
            uint8_t v = IN[y * s.rowBytes + x];
            float t = (v < 64 ? LIN[0] : EX[0]) * (v / 255.0f) + (v < 64 ? LIN[1] : EX[1]);
            long want = lrintf((v < 64 ? t : powf(t, GAMMA) + EX[2]) * 4096), got;
            int16_t q;
            memcpy(&q, OUT + y * d.rowBytes + 2 * x, 2);
            got = q;
            CHECK(labs(got - want) <= 1);
        }
    buffers(Q12, U8, 512, 128, &s, &d);
    CHECK(vImagePiecewiseGamma_Planar16Q12toPlanar8(&s, &d, EX, GAMMA, LIN, 1024, kvImageDoNotTile) == kvImageNoError);
    CHECK(hash(U8, &d) == 0xf9748fbae31711ebULL);
    buffers(F32, U8, 128, 16, &s, &d);
    CHECK(vImagePiecewiseGamma_PlanarFtoPlanar8(&s, &d, EX, GAMMA, LIN, 0.25f, kvImageDoNotTile) == kvImageNoError);
    CHECK(hash(U8, &d) == 0xc541274f87326bafULL);

    // the power of a negative number: 0 from float input, the largest value from integer input
    const float minus[3] = { -1, 0, 0 };
    float f = 0.5f, fr = 9;
    uint8_t u = 128, ur = 9;
    int16_t q = 2048, qr = 9;
    vImage_Buffer fs = { &f, 1, 1, 4 }, fd = { &fr, 1, 1, 4 }, us = { &u, 1, 1, 1 }, ud = { &ur, 1, 1, 1 };
    vImage_Buffer qs = { &q, 1, 1, 2 }, qd = { &qr, 1, 1, 2 };
    CHECK(vImagePiecewiseGamma_PlanarF(&fs, &fd, minus, 0.5f, LIN, 0, 0) == kvImageNoError && fr == 0);
    CHECK(vImagePiecewiseGamma_Planar8(&us, &ud, minus, 0.5f, LIN, 0, 0) == kvImageNoError && ur == 255);
    CHECK(vImagePiecewiseGamma_Planar16Q12(&qs, &qd, minus, 0.5f, LIN, 0, 0) == kvImageNoError && qr == 0);
    const float identity[3] = { 1, 0, 0 };
    q = -2048;
    CHECK(vImageSymmetricPiecewiseGamma_Planar16Q12(&qs, &qd, identity, 1, LIN, 0, 0) == kvImageNoError && qr == -2048);

    // float input: the multiply and add are fused and the power is exp2(gamma * log2(t))
    const float steep[3] = { 100, 0, -3 }, steepLin[2] = { 100, -5 }, unit[2] = { 1, 0 };
    float x3[2] = { u2f(0x3d45dff0), u2f(0x437f0000) }, y3[2], tiny = u2f(0x39800000);
    vImage_Buffer x3b = { x3, 1, 2, 8 }, y3b = { y3, 1, 2, 8 }, tb = { &tiny, 1, 1, 4 };
    CHECK(vImagePiecewiseGamma_PlanarF(&x3b, &y3b, steep, 1.5f, steepLin, 0.5f, 0) == kvImageNoError);
    CHECK(f2u(y3[0]) == 0xbe2d2190 && near(y3[1], 0x4a788948, 2));
    CHECK(vImagePiecewiseGamma_PlanarF(&tb, &fd, identity, GAMMA, unit, 0, 0) == kvImageNoError);
    CHECK(near(fr, 0x324202f2, 2));

    // Q12 to Q12 is fused too; these two values are from a transcription of this code whose hash of all inputs
    // differs from Apple's in 2 elements
    int16_t q2[2] = { 2475, 8884 }, r2[2];
    vImage_Buffer q2b = { q2, 1, 2, 4 }, r2b = { r2, 1, 2, 4 };
    CHECK(vImagePiecewiseGamma_Planar16Q12(&q2b, &r2b, EX, GAMMA, LIN, 1024, 0) == kvImageNoError);
    CHECK(r2[0] == 0x6df && r2[1] == 0x4e98);

    // 8 bit output rounds half up
    const float low[2] = { 4.5f, 0 };
    u = 1;
    CHECK(vImagePiecewiseGamma_Planar8(&us, &ud, identity, 0.45f, low, 255, 0) == kvImageNoError && ur == 5);

    // 8 bit input to float output: a * v / 255 in the linear segment
    const float curved[3] = { 0.9479f, 0.0521f, 0 }, slope[2] = { 0.0774f, 0 };
    CHECK(vImagePiecewiseGamma_Planar8toPlanarF(&us, &fd, curved, 2.4f, slope, 10, 0) == kvImageNoError);
    CHECK(f2u(fr) == 0x399f2307);
    uint8_t u2[2] = { 0x40, 0xa6 };
    vImage_Buffer u2b = { u2, 1, 2, 2 };
    CHECK(vImagePiecewiseGamma_Planar8toPlanarF(&u2b, &y3b, EX, GAMMA, LIN, 64, 0) == kvImageNoError);
    CHECK(near(y3[0], 0x3e0a1a51, 3) && near(y3[1], 0x3ef8f791, 3));

    // in place with wider output: 8 pixels, then 4, are read before they are written
    float m[12], o[12], o4[4];
    for (size_t i = 0; i < sizeof(m); i++) ((uint8_t *)m)[i] = ((uint8_t *)o)[i] = (uint8_t)(i * 7);
    vImage_Buffer mb = { m, 1, 12, sizeof(m) }, ob = { o, 1, 12, sizeof(o) }, copy = { m, 1, 12, 12 };
    CHECK(vImagePiecewiseGamma_Planar8toPlanarF(&copy, &ob, EX, GAMMA, LIN, 64, 0) == kvImageNoError);
    CHECK(vImagePiecewiseGamma_Planar8toPlanarF(&mb, &mb, EX, GAMMA, LIN, 64, 0) == kvImageNoError);
    vImage_Buffer second = { (uint8_t *)o + 8, 1, 4, 4 }, o4b = { o4, 1, 4, sizeof(o4) };
    CHECK(vImagePiecewiseGamma_Planar8toPlanarF(&second, &o4b, EX, GAMMA, LIN, 64, 0) == kvImageNoError);
    CHECK(memcmp(m, o, 8 * 4) == 0 && memcmp(m + 8, o4, sizeof(o4)) == 0);

    // in place, with rows narrower than rowBytes
    uint8_t a[3 * 40], b[3 * 40], c[3 * 40];
    for (size_t i = 0; i < sizeof(a); i++) a[i] = b[i] = c[i] = (uint8_t)(i * 7);
    vImage_Buffer in = { a, 3, 37, 40 }, same = { b, 3, 37, 40 }, other = { c, 3, 37, 40 };
    CHECK(vImagePiecewiseGamma_Planar8(&in, &other, EX, GAMMA, LIN, 64, kvImageDoNotTile) == kvImageNoError);
    CHECK(vImagePiecewiseGamma_Planar8(&same, &same, EX, GAMMA, LIN, 64, kvImageDoNotTile) == kvImageNoError);
    CHECK(memcmp(b, c, sizeof(b)) == 0);
}

static void test_gamma_function(void) {
    // Apple's results for the exponent 0.25 and for the half precision 5/9 curve
    static const uint32_t FULL[8] = { 0, 0x3e802014, 0x3e985e16, 0x3ea89f55, 0x3eb53251, 0x3ebf978f, 0x3ec886e6,
                                      0x3ed067d7 };
    static const uint32_t HALF[8] = { 0x397182ea, 0x3d3be767, 0x3d8b0b9a, 0x3dadbc38, 0x3dcb2691, 0x3de6239e,
                                      0x3dff0987, 0x3e0b127e };
    uint8_t in[8] = { 0, 1, 2, 3, 4, 5, 6, 7 }, back[8];
    float out[8];
    vImage_Buffer s = { in, 1, 8, 8 }, d = { out, 1, 8, sizeof(out) }, b = { back, 1, 8, 8 };
    GammaFunction full = vImageCreateGammaFunction(0.25f, kvImageGamma_UseGammaValue, kvImageNoFlags);
    GammaFunction half = vImageCreateGammaFunction(1, kvImageGamma_5_over_9_half_precision, kvImageNoFlags);
    CHECK(full && half);
    CHECK(vImageCreateGammaFunction(1, 12, kvImageNoFlags) == NULL);
    CHECK(vImageCreateGammaFunction(1, -1, kvImageNoFlags) == NULL);
    vImageDestroyGammaFunction(NULL);
    if (!full || !half)
        return;
    CHECK(vImageGamma_Planar8toPlanarF(&s, &d, full, kvImageNoFlags) == kvImageNoError);
    for (int i = 0; i < 8; i++) CHECK(fabsf(out[i] - u2f(FULL[i])) <= 6e-8f);
    CHECK(vImageGamma_Planar8toPlanarF(&s, &d, half, kvImageNoFlags) == kvImageNoError);
    for (int i = 0; i < 8; i++) CHECK(fabsf(out[i] - u2f(HALF[i])) <= 1.0f / 4096);

    // only the 8 bit input form rejects unknown flags; out of range half precision input is clamped
    CHECK(vImageGamma_Planar8toPlanarF(&s, &d, full, 0x40000000) == kvImageUnknownFlagsBit);
    for (int i = 0; i < 8; i++) out[i] = i < 4 ? -1.0f : 2.0f;
    CHECK(vImageGamma_PlanarFtoPlanar8(&d, &b, half, 0x40000000) == kvImageNoError);
    CHECK(back[0] == 0 && back[7] == 255);
    CHECK(vImageGamma_PlanarF(&d, &d, full, 0x40000000) == kvImageNoError);
    CHECK(out[0] == -1.0f && fabsf(out[7] - powf(2, 0.25f)) <= 5e-7f);

    CHECK(vImageGamma_Planar8toPlanarF(null_buf(), &d, full, 0) == kvImageNullPointerArgument);
    CHECK(vImageGamma_PlanarF(&d, &d, NULL, 0) == kvImageNullPointerArgument);
    vImageDestroyGammaFunction(full);
    vImageDestroyGammaFunction(half);
}

static void test_gamma_types(void) {
    // Apple's results for the inputs 5 and 128, exponent 2.2, types 2 ... 11; we compute these types to full precision
    static const uint32_t WANT[10][2] = {
        { 0x3de6239e, 0x3f2e7fd4 }, { 0x3a722529, 0x3e94093e }, { 0x3e2ba751, 0x3f3b1bf9 }, { 0x3908fb9f, 0x3e60bc4e },
        { 0x3ac6eb61, 0x3e5d03f1 }, { 0x3e19b6b6, 0x3f3c8d42 }, { 0x3c067dbf, 0x3edc867d }, { 0x3d25105b, 0x3f11af4f },
        { 0x3b8ec7ac, 0x3e85ff92 }, { 0x3db4dcb7, 0x3f34eb67 } };
    uint8_t in[2] = { 5, 128 }, back[2];
    float out[2];
    vImage_Buffer s = { in, 1, 2, 2 }, d = { out, 1, 2, 8 }, b = { back, 1, 2, 2 };
    for (int type = 2; type < 12; type++) {
        GammaFunction g = vImageCreateGammaFunction(2.2f, type, kvImageNoFlags);
        CHECK(vImageGamma_Planar8toPlanarF(&s, &d, g, 0) == kvImageNoError);
        for (int i = 0; i < 2; i++) CHECK(fabsf(out[i] - u2f(WANT[type - 2][i])) <= 1.0f / 4096);
        vImageDestroyGammaFunction(g);
    }

    // the exponents 12 and -12 on 8 bit input are repeated multiplication, exact to the bit
    for (int sign = 1; sign >= -1; sign -= 2) {
        GammaFunction g = vImageCreateGammaFunction(12.0f * sign, kvImageGamma_UseGammaValue, kvImageNoFlags);
        in[0] = sign > 0 ? 3 : 1;
        CHECK(vImageGamma_Planar8toPlanarF(&s, &d, g, 0) == kvImageNoError);
        CHECK(f2u(out[0]) == (sign > 0 ? 0x1907fc4c : 0x6f74411a));
        vImageDestroyGammaFunction(g);
    }

    // half precision user exponent, 8 bit output: NaN input is 0, and a non finite exponent gives 0
    static const struct { float gamma; uint8_t nan, half; } T[] = { { 0, 255, 255 }, { -1, 255, 255 }, { NAN, 0, 0 } };
    for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++) {
        GammaFunction g = vImageCreateGammaFunction(T[i].gamma, kvImageGamma_UseGammaValue_half_precision, 0);
        float x[2] = { NAN, 0.5f };
        vImage_Buffer f = { x, 1, 2, 8 };
        CHECK(vImageGamma_PlanarFtoPlanar8(&f, &b, g, 0) == kvImageNoError);
        CHECK(back[0] == T[i].nan && back[1] == T[i].half);
        vImageDestroyGammaFunction(g);
    }
}

// a NaN bound: float input stays below it, 8 bit input goes above it
static void test_nan_bound(void) {
    const float c0[2] = { 1, 0 }, c1[2] = { 2, 0 }, bounds[3] = { 0, NAN, 1 };
    const float *c[2] = { c0, c1 };
    float x = 0.5f, y = 0;
    uint8_t u = 128;
    vImage_Buffer fs = { &x, 1, 1, 4 }, fd = { &y, 1, 1, 4 }, us = { &u, 1, 1, 1 };
    CHECK(vImagePiecewisePolynomial_PlanarF(&fs, &fd, c, bounds, 1, 1, 0) == kvImageNoError && y == 1);
    CHECK(vImagePiecewisePolynomial_Planar8toPlanarF(&us, &fd, c, bounds, 1, 1, 0) == kvImageNoError && y == 2);
}

static void test_errors(void) {
    uint8_t a[64] = { 0 };
    vImage_Buffer v = { a, 4, 4, 16 }, big = { a, 5, 4, 16 }, none = { NULL, 4, 4, 16 }, empty = { a, 0, 0, 16 };
    const float *top[1] = { LIN };
    CHECK(vImagePiecewiseGamma_Planar8(&v, &big, EX, 1, LIN, 0, 0) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImagePiecewiseGamma_Planar8(&v, &big, NULL, 1, LIN, 0, 0) == kvImageNullPointerArgument);
    CHECK(vImagePiecewiseGamma_Planar8(&v, &v, EX, 1, LIN, 0, 0x40000000) == kvImageUnknownFlagsBit);
    CHECK(vImagePiecewiseGamma_Planar8(&v, &empty, EX, 1, LIN, 0, 0x40000000) == kvImageUnknownFlagsBit);
    CHECK(vImagePiecewiseGamma_PlanarF(&v, &empty, EX, 1, LIN, 0, 0x40000000) == kvImageNoError);
    CHECK(vImagePiecewiseGamma_Planar8(&none, &v, EX, 1, LIN, 0, 0) == kvImageNullPointerArgument);
    CHECK(vImagePiecewisePolynomial_PlanarF(&v, &big, NULL, LIN, 1, 0, 0) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImagePiecewisePolynomial_PlanarF(&v, &v, NULL, LIN, 1, 0, 0x40000000) == kvImageNullPointerArgument);
    CHECK(vImagePiecewisePolynomial_PlanarF(&v, &empty, top, LIN, 1, 0, 0x40000000) == kvImageUnknownFlagsBit);
    CHECK(vImagePiecewisePolynomial_PlanarF(null_buf(), &v, top, LIN, 1, 0, 0) == kvImageNullPointerArgument);
    CHECK(vImagePiecewiseRational_PlanarF(&v, &v, top, NULL, LIN, 1, 1, 0, 0) == kvImageNullPointerArgument);
}

int main(void) {
    test_polynomials();
    test_piecewise_gamma();
    test_gamma_function();
    test_gamma_types();
    test_nan_bound();
    test_errors();
    printf("vimage_gamma: %d failures\n", g_failures);
    return g_failures != 0;
}
