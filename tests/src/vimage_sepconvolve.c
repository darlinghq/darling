// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers

// vImageSepConvolve. The images in APPLE and the error codes are Apple's, from guest probe G-XM55 (macOS vImage called
// in a Darling guest, arm64 only); the probe's sources and kernels are rebuilt here. The images differ from ours in
// the last bits. Where test_errors expects success, the probe only showed that the arguments pass the checks.
// Everything else is compared with the definition, a sum over both kernels, which is exact for these numbers.

#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
#define CHECK(cond, ...) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s: ", __LINE__, #cond); \
        printf(__VA_ARGS__); \
        printf("\n"); \
        g_failures++; \
    } \
} while (0)

#define FILL 0xA5

static vImage_Buffer make(size_t width, size_t height, size_t pixel) {
    vImage_Buffer b = { NULL, height, width, width * pixel + 12 };
    b.data = malloc(height * b.rowBytes);
    if (!b.data)
        exit(2);
    memset(b.data, FILL, height * b.rowBytes);
    return b;
}

// ---- Apple's results

static const struct {
    unsigned srcWidth, srcHeight, width, height, x, y, across, down;
    uint32_t bits[30];
} APPLE[] = {
    { 6, 5, 6, 5, 0, 0, 3, 3, {
        0xbbe96d47, 0x3ecc3400, 0x3e21e553, 0x3ef884e9, 0x3d58fb2d, 0x3c809136, 0xbd11a714, 0x3e909ce8, 0x3d35a3c8,
        0x3f0a8c2a, 0x3e67084d, 0x3e728fe3, 0xbe13847e, 0xbd7b33d8, 0xbe385065, 0x3f5005be, 0x3f403def, 0x3f5c536d,
        0xbe47df62, 0x3e50d515, 0x3e22f7b8, 0x3f40f61c, 0x3f87e5ba, 0x3fa223f8, 0xbe81bfa7, 0x3eca0eb9, 0x3f1a9066,
        0x3f3d1d92, 0x3f9411fa, 0x3faa3202 } },
    { 6, 5, 6, 5, 0, 0, 11, 9, {
        0x3edf6a13, 0x3edf7154, 0x3edf78bc, 0x3edf804e, 0x3edf880d, 0x3edf8ff1, 0x3edf716d, 0x3edf78af, 0x3edf801b,
        0x3edf87b0, 0x3edf8f6d, 0x3edf9755, 0x3edf7909, 0x3edf8050, 0x3edf87bb, 0x3edf8f50, 0x3edf970b, 0x3edf9ef1,
        0x3edf80e7, 0x3edf882d, 0x3edf8f98, 0x3edf972f, 0x3edf9eec, 0x3edfa6d3, 0x3edf890e, 0x3edf9052, 0x3edf97c1,
        0x3edf9f54, 0x3edfa715, 0x3edfaefb } },
    { 6, 5, 3, 2, 3, 3, 5, 3, {
        0x3f1778fd, 0x3f57094d, 0x3f58e833, 0x3f38760a, 0x3f76c9b5, 0x3f6c882c } },
    { 6, 5, 3, 2, 1, 2, 5, 3, {
        0xbcaa6aa2, 0x3eb23fca, 0x3eeca6ea, 0x3e4546e3, 0x3ea61518, 0x3f1778fd } },
    { 1, 1, 1, 1, 0, 0, 3, 3, {
        0x3f03a4c2 } },
    { 5, 3, 5, 3, 0, 0, 21, 31, {
        0x3ecea576, 0x3ece8ac2, 0x3ece6f26, 0x3ece528c, 0x3ece34ec, 0x3ecea2e3, 0x3ece882e, 0x3ece6c89, 0x3ece4fea,
        0x3ece3247, 0x3ecea020, 0x3ece8566, 0x3ece69be, 0x3ece4d17, 0x3ece2f6f } },
};

static void fill_noise(const vImage_Buffer *b) {
    uint64_t state = 0x9e3779b97f4a7c15ull ^ (55 * 0x2545f4914f6cdd1dull);
    for (size_t y = 0; y < b->height; y++)
        for (size_t x = 0; x < b->width; x++) {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            ((float *)((char *)b->data + y * b->rowBytes))[x] =
                (float)((double)((uint32_t)(state >> 16) & 0xffffff) / 16777216.0 * 3.0 - 1.0);
        }
}

static void test_apple(void) {
    for (size_t i = 0; i < sizeof(APPLE) / sizeof(APPLE[0]); i++) {
        const unsigned across = APPLE[i].across, down = APPLE[i].down;
        float kx[31], ky[31];
        for (unsigned j = 0; j < 31; j++) {
            kx[j] = i == 0 ? (j + 1) / 6.0f : 1.0f / across + 0.001f * j;
            ky[j] = i == 0 ? (3.0f - j) / 6.0f : 1.0f / down + 0.002f * j;
        }
        vImage_Buffer s = make(APPLE[i].srcWidth, APPLE[i].srcHeight, 4), d = make(APPLE[i].width, APPLE[i].height, 4);
        fill_noise(&s);
        vImage_Error error = vImageSepConvolve_PlanarF(&s, &d, NULL, APPLE[i].x, APPLE[i].y, kx, across, ky, down, 0, 0,
                                                       kvImageTruncateKernel);
        CHECK(error == kvImageNoError, "image %zu: %ld", i, (long)error);
        for (size_t k = 0; k < d.width * d.height; k++) {
            int32_t bits, apple = (int32_t)APPLE[i].bits[k];
            memcpy(&bits, (char *)d.data + k / d.width * d.rowBytes + k % d.width * 4, 4);
            CHECK((bits ^ apple) >= 0 && abs(bits - apple) <= 16, "image %zu, value %zu: %08x", i, k, bits);
        }
        free(s.data);
        free(d.data);
    }
}

// ---- the definition

enum { P8, PF, P16F, P16U, P8TO16U, ARGB, KINDS };
enum { U8, U16, F16, F32 };
static const struct { const char *name; int from, to, channels; } KIND[KINDS] = {
    { "Planar8", U8, U8, 1 }, { "PlanarF", F32, F32, 1 }, { "Planar16F", F16, F16, 1 }, { "Planar16U", U16, U16, 1 },
    { "Planar8to16U", U8, U16, 1 }, { "ARGB8888", U8, U8, 4 },
};
static const size_t SIZE[] = { 1, 2, 2, 4 };
static const int COLOUR[4] = { 9, 70, 130, 251 };
#define SCALE 3

static double get(const vImage_Buffer *b, int type, size_t i, size_t y) {
    const char *at = (const char *)b->data + y * b->rowBytes + i * SIZE[type];
    if (type == U8)
        return *(const uint8_t *)at;
    if (type == F32)
        return *(const float *)at;
    const uint16_t bits = *(const uint16_t *)at;
    if (type == U16)
        return bits;
    const double value = bits & 0x7c00 ? ldexp((bits & 0x3ff) | 0x400, (bits >> 10 & 31) - 25) :
                         ldexp(bits & 0x3ff, -24);
    return bits & 0x8000 ? -value : value;
}

static void put(const vImage_Buffer *b, int type, size_t i, size_t y, int value) {
    static const uint16_t HALVES[8] = { 0, 0x3c00, 0x4000, 0x4200, 0x4400, 0x4500, 0x4600, 0x4700 }; // 0 to 7
    char *at = (char *)b->data + y * b->rowBytes + i * SIZE[type];
    if (type == U8)
        *(uint8_t *)at = (uint8_t)value;
    else if (type == F32)
        *(float *)at = value;
    else
        *(uint16_t *)at = type == U16 ? (uint16_t)value : HALVES[value & 7];
}

static vImage_Error call(int kind, const vImage_Buffer *s, const vImage_Buffer *d, size_t x, size_t y, const float *kx,
                         uint32_t across, const float *ky, uint32_t down, float bias, vImage_Flags flags) {
    const Pixel_8888 colour = { COLOUR[0], COLOUR[1], COLOUR[2], COLOUR[3] };
    switch (kind) {
    case P8: return vImageSepConvolve_Planar8(s, d, NULL, x, y, kx, across, ky, down, bias, COLOUR[0], flags);
    case PF: return vImageSepConvolve_PlanarF(s, d, NULL, x, y, kx, across, ky, down, bias, COLOUR[0], flags);
    case P16F: return vImageSepConvolve_Planar16F(s, d, NULL, x, y, kx, across, ky, down, bias, 0x4880, flags); // 9
    case P16U: return vImageSepConvolve_Planar16U(s, d, NULL, x, y, kx, across, ky, down, bias, COLOUR[0], flags);
    case P8TO16U:
        return vImageSepConvolve_Planar8to16U(s, d, NULL, x, y, kx, across, ky, down, SCALE, bias, COLOUR[0], flags);
    default: return vImageSepConvolve_ARGB8888(s, d, NULL, x, y, kx, across, ky, down, bias, colour, flags);
    }
}

static double expected(int kind, const vImage_Buffer *s, long x, long y, int channel, const float *kx, int across,
                       const float *ky, int down, double bias, vImage_Flags flags) {
    const long width = (long)s->width, height = (long)s->height;
    const int from = KIND[kind].from, channels = KIND[kind].channels, to = KIND[kind].to;
    double sum = 0;
    for (int i = 0; i < down; i++)
        for (int j = 0; j < across; j++) {
            long u = x + j - across / 2, v = y + i - down / 2;
            const int outside = u < 0 || u >= width || v < 0 || v >= height;
            if (outside && (flags & kvImageCopyInPlace))
                return get(s, from, x * channels + channel, y) * (kind == P8TO16U ? SCALE : 1);
            u = u < 0 ? 0 : u >= width ? width - 1 : u;
            v = v < 0 ? 0 : v >= height ? height - 1 : v;
            sum += (double)kx[j] * ky[i] * (outside && (flags & kvImageBackgroundColorFill) ? COLOUR[channel] :
                                            get(s, from, u * channels + channel, v));
        }
    sum = sum * (kind == P8TO16U ? SCALE : 1) + bias;
    const double top = to == U8 ? 255 : to == U16 ? 65535 : INFINITY;
    return to == F16 || to == F32 ? sum : sum < 0 ? 0 : sum > top ? top : sum;
}

// macOS ignores kvImageLeaveAlphaUnchanged (guest probe G-XM80), so expected() does not know it.
static void test_definition(void) {
    static const float kx[7] = { 1, -2, 3, 1, 0, 2, -1 }, ky[7] = { 2, 1, -1, 3, 1, -2, 1 };
    static const struct { size_t width, height, x, y; uint32_t across, down; } AREA[] = {
        { 11, 9, 0, 0, 3, 3 }, { 11, 9, 0, 0, 5, 1 }, { 11, 9, 0, 0, 1, 7 }, { 6, 4, 0, 5, 7, 5 }, { 6, 4, 5, 0, 5, 7 },
        { 3, 3, 4, 3, 3, 3 }, { 1, 1, 10, 8, 7, 7 },
    };
    static const vImage_Flags EDGE[] = { kvImageEdgeExtend, kvImageBackgroundColorFill, kvImageCopyInPlace,
        kvImageEdgeExtend | kvImageLeaveAlphaUnchanged | kvImageDoNotTile };
    for (int kind = 0; kind < KINDS; kind++) {
        const int channels = KIND[kind].channels, to = KIND[kind].to;
        vImage_Buffer s = make(11, 9, SIZE[KIND[kind].from] * channels);
        for (size_t y = 0; y < s.height; y++)
            for (size_t i = 0; i < s.width * channels; i++)
                put(&s, KIND[kind].from, i, y, (int)((i * 31 + y * 57 + i * y * 5) % 97));
        for (size_t a = 0; a < sizeof(AREA) / sizeof(AREA[0]); a++)
            for (size_t e = 0; e < 4; e++) {
                vImage_Buffer d = make(AREA[a].width, AREA[a].height, SIZE[to] * channels);
                const uint32_t across = AREA[a].across, down = AREA[a].down;
                vImage_Error error = call(kind, &s, &d, AREA[a].x, AREA[a].y, kx, across, ky, down, 20, EDGE[e]);
                CHECK(error == kvImageNoError, "%s: %ld", KIND[kind].name, (long)error);
                for (size_t y = 0; y < d.height; y++) {
                    for (size_t i = 0; i < d.width * channels; i++) {
                        const double got = get(&d, to, i, y);
                        const double want = expected(kind, &s, (long)(AREA[a].x + i / channels), (long)(AREA[a].y + y),
                                                     (int)(i % channels), kx, across, ky, down, 20, EDGE[e]);
                        CHECK(got == want, "%s area %zu edge %zu at %zu, %zu: %g, not %g", KIND[kind].name, a, e, i, y,
                              got, want);
                    }
                    for (size_t k = d.width * channels * SIZE[to]; k < d.rowBytes; k++)
                        CHECK(((uint8_t *)d.data)[y * d.rowBytes + k] == FILL, "row padding written");
                }
                free(d.data);
            }
        free(s.data);
    }
}

// What macOS copies in Planar8to16U (guest probe G-XM83): the pixels times the scale, rounded, without the bias.
static void test_copied_scale(void) {
    static const float kx[3] = { 0, 2, 0 }, ky[3] = { 0, 3, 0 };
    static const uint8_t in[9] = { 0, 1, 2, 5, 133, 7, 128, 200, 255 };
    static const struct { float scale, bias; uint16_t out[9]; } CASES[] = {
        { 1, 10, { 0, 1, 2, 5, 808, 7, 128, 200, 255 } },
        { 0.5f, 0.5f, { 0, 1, 1, 3, 400, 4, 64, 100, 128 } },
        { 100.3f, 10, { 0, 100, 201, 502, 65535, 702, 12838, 20060, 25577 } },
        { 300, -300, { 0, 300, 600, 1500, 65535, 2100, 38400, 60000, 65535 } },
        { -1, 10, { 0 } },
    };
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        uint16_t out[9];
        const vImage_Buffer s = { (void *)in, 3, 3, 3 }, d = { out, 3, 3, 6 };
        const vImage_Error error = vImageSepConvolve_Planar8to16U(&s, &d, NULL, 0, 0, kx, 3, ky, 3, CASES[i].scale,
                                                                  CASES[i].bias, 0, kvImageCopyInPlace);
        CHECK(error == kvImageNoError, "copied, scale %g: %ld", CASES[i].scale, (long)error);
        for (int k = 0; k < 9; k++)
            CHECK(out[k] == CASES[i].out[k], "copied, scale %g, pixel %d: %u, not %u", CASES[i].scale, k, out[k],
                  CASES[i].out[k]);
    }
}

// Halves are rounded up. NaN gives 0 and no background colour is black: our choices.
static void test_values(void) {
    static const float half[1] = { 0.5f }, one[1] = { 1 }, nan[1] = { NAN }, side[3] = { 1, 0, 1 };
    static const uint8_t in[4] = { 1, 3, 5, 6 }, rounded[4] = { 1, 2, 3, 3 }, black[4] = { 0, 0, 0, 0 };
    uint8_t out[4];
    uint16_t wide[4] = { 7, 7, 7, 7 };
    const vImage_Buffer s = { (void *)in, 1, 4, 4 }, d = { out, 1, 4, 4 }, w = { wide, 1, 4, 8 };
    const vImage_Buffer color = { (void *)in, 1, 1, 4 }, colorResult = { out, 1, 1, 4 };

    vImageSepConvolve_Planar8(&s, &d, NULL, 0, 0, half, 1, one, 1, 0, 0, kvImageEdgeExtend);
    CHECK(!memcmp(out, rounded, 4), "rounding: %u %u %u %u", out[0], out[1], out[2], out[3]);
    vImageSepConvolve_Planar8(&s, &d, NULL, 0, 0, nan, 1, one, 1, 0, 0, kvImageEdgeExtend);
    CHECK(!memcmp(out, black, 4), "NaN in 8 bits: %u", out[0]);
    vImageSepConvolve_Planar8to16U(&s, &w, NULL, 0, 0, nan, 1, one, 1, 1, 0, 0, kvImageEdgeExtend);
    CHECK(!wide[0] && !wide[3], "NaN in 16 bits: %u", wide[0]);
    memset(out, FILL, 4);
    vImage_Error error = vImageSepConvolve_ARGB8888(&color, &colorResult, NULL, 0, 0, side, 3, one, 1, 0, NULL,
                                                    kvImageBackgroundColorFill);
    CHECK(error == kvImageNoError && !memcmp(out, black, 4), "no background colour: %ld, %u", (long)error, out[0]);
}

// Our choice: the source and the destination may overlap. shift: rows between them.
static void test_overlap(void) {
    static const float kx[5] = { 1, -2, 3, 1, 0 }, ky[3] = { 2, 1, -1 };
    for (int kind = 0; kind < KINDS; kind++)
        for (size_t shift = 0; shift < 2; shift++) {
            const int from = KIND[kind].from, to = KIND[kind].to, channels = KIND[kind].channels;
            vImage_Buffer s = make(11, 9, SIZE[to] * channels), d = make(11, 8, SIZE[to] * channels), shared = s;
            for (size_t y = 0; y < s.height; y++)
                for (size_t i = 0; i < s.width * channels; i++)
                    put(&s, from, i, y, (int)((i * 31 + y * 57 + i * y * 5) % 97));
            shared.data = (char *)s.data + shift * s.rowBytes;
            shared.height = d.height;
            call(kind, &s, &d, 0, 0, kx, 5, ky, 3, 0, kvImageEdgeExtend);
            CHECK(call(kind, &s, &shared, 0, 0, kx, 5, ky, 3, 0, kvImageEdgeExtend) == kvImageNoError, "%s",
                  KIND[kind].name);
            for (size_t y = 0; y < d.height; y++)
                CHECK(!memcmp((char *)shared.data + y * shared.rowBytes, (char *)d.data + y * d.rowBytes,
                              d.width * SIZE[to] * channels), "%s shift %zu row %zu", KIND[kind].name, shift, y);
            free(s.data);
            free(d.data);
        }
}

// A constant image stays constant with a truncated kernel, whose taps inside weigh half of it at the edges here; large
// results are clamped.
static void test_constant(void) {
    static const float k[3] = { 2, 0, 2 };
    for (int kind = 0; kind < KINDS; kind++) {
        const int from = KIND[kind].from, to = KIND[kind].to, channels = KIND[kind].channels;
        const double top = to == U8 ? 255 : 65535;
        vImage_Buffer s = make(6, 5, SIZE[from] * channels), d = make(6, 5, SIZE[to] * channels);
        for (size_t y = 0; y < s.height; y++)
            for (size_t i = 0; i < s.width * channels; i++)
                put(&s, from, i, y, 5);
        for (int large = 0; large < 2; large++) {
            if (large ? to == F16 || to == F32 : kind == ARGB)
                continue;
            const double want = large ? top : 80 * (kind == P8TO16U ? SCALE : 1) + 10;
            const vImage_Flags edge = kind == ARGB ? kvImageEdgeExtend : kvImageTruncateKernel;
            CHECK(call(kind, &s, &d, 0, 0, k, 3, k, 3, large ? 70000 : 10, edge) == kvImageNoError, "%s",
                  KIND[kind].name);
            for (size_t i = 0; i < d.width * d.height * channels; i++) {
                const double got = get(&d, to, i % (d.width * channels), i / (d.width * channels));
                CHECK(got == want, "%s value %zu: %g, not %g", KIND[kind].name, i, got, want);
            }
        }
        free(s.data);
        free(d.data);
    }
}

// ---- errors, in the order in which they are found

static void test_errors(void) {
    static const float k[4] = { 0, 1, 0, 0 };
    for (int kind = 0; kind < KINDS; kind++) {
        const size_t from = SIZE[KIND[kind].from] * KIND[kind].channels, to = SIZE[KIND[kind].to] * KIND[kind].channels;
        vImage_Buffer s = make(8, 6, from), d = make(5, 4, to), none = d, noData = s, noDest = d, wide = d, high = d;
        none.width = 0;
        noData.data = NULL;
        noDest.data = NULL;
        wide.width = 9;
        high.height = 7;
        const vImage_Flags edge = kvImageEdgeExtend, truncate = kvImageTruncateKernel;
#define ERROR_Y(src, dst, x, y, kx, across, ky, down, flags, code) do { \
        vImage_Error error = call(kind, src, dst, x, y, kx, across, ky, down, 0, flags); \
        CHECK(error == (code), "%s: %ld", KIND[kind].name, (long)error); \
    } while (0)
#define ERROR(src, dst, x, y, kx, across, down, flags, code) \
    ERROR_Y(src, dst, x, y, kx, across, k, down, flags, code)
        ERROR(&noData, &none, 9, 9, NULL, 2, 2, 0, kvImageNoError);
        ERROR(&noData, &wide, 9, 9, k, 2, 2, 0, kvImageNullPointerArgument);
        ERROR(&s, &noDest, 9, 9, k, 2, 2, 0, kvImageNullPointerArgument);
        ERROR(&s, &wide, 9, 9, NULL, 2, 2, 0, kvImageNullPointerArgument);
        ERROR(&s, &wide, 9, 9, k, 2, 2, 0, kvImageRoiLargerThanInputBuffer);
        ERROR(&s, &high, 4, 9, k, 2, 2, 0, kvImageInvalidOffset_X);
        ERROR(&s, &high, 3, 9, k, 2, 2, 0, kvImageRoiLargerThanInputBuffer);
        ERROR(&s, &d, 3, 3, k, 2, 2, 0, kvImageInvalidOffset_Y);
        ERROR(&s, &d, 3, 2, k, 2, 3, 0x800, kvImageInvalidKernelSize);
        ERROR(&s, &d, 3, 2, k, 3, 0, 0x800, kvImageInvalidKernelSize);
        ERROR(&s, &d, 3, 2, k, 3, 3, 0x800, kvImageUnknownFlagsBit);
        ERROR(&s, &d, 3, 2, k, 3, 3, edge | kvImageHighQualityResampling, kvImageUnknownFlagsBit);
        ERROR(&s, &d, 3, 2, k, 3, 3, kvImageDoNotTile, kvImageInvalidEdgeStyle);
        ERROR(&s, &d, 3, 2, k, 3, 3, edge | kvImageCopyInPlace, kvImageInvalidEdgeStyle);
        ERROR(&s, &d, 3, 2, k, 3, 3, truncate, kind == ARGB ? kvImageUnknownFlagsBit : kvImageNoError);
        ERROR(&s, &d, 3, 2, k, 3, 3, edge | kvImageUseFP16Accumulator | kvImagePrintDiagnosticsToConsole,
              kvImageNoError);
        // our choice
        ERROR(NULL, &d, 0, 0, k, 3, 3, edge, kvImageNullPointerArgument);
        ERROR(&s, NULL, 0, 0, k, 3, 3, edge, kvImageNullPointerArgument);
        ERROR_Y(&s, &d, 0, 0, k, 3, NULL, 3, edge, kvImageNullPointerArgument);
        memset(s.data, 0, s.height * s.rowBytes);
        memset(d.data, FILL, d.height * d.rowBytes);
        ERROR(&s, &d, 0, 0, k, 3, 3, edge | kvImageGetTempBufferSize, 0);
        for (size_t i = 0; i < d.height * d.rowBytes; i++)
            CHECK(((uint8_t *)d.data)[i] == FILL, "%s: the size query wrote", KIND[kind].name);
        free(s.data);
        free(d.data);
    }
}

int main(void) {
    test_apple();
    test_definition();
    test_copied_scale();
    test_values();
    test_overlap();
    test_constant();
    test_errors();
    if (g_failures) {
        printf("%d checks failed\n", g_failures);
        return 1;
    }
    puts("PASS vimage_sepconvolve");
    return 0;
}
