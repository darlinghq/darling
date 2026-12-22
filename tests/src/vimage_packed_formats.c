// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for the vImage packed, indexed, chunky and float conversions. Expected values are what Apple's vImage gave in
// guest probe G-XM50 (arm64), except where a comment says otherwise. Marker: vimage_packed_formats_7c1e.
#include <Accelerate/Accelerate.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// ---- one pixel (eight for the indexed sources) through every function, rounding and channel order

enum { BYTES = 48 };

typedef struct {
    vImage_Buffer s[4], d[4];
    int dither;
    vImage_Flags flags;
} Args;

static const Pixel_F zeros[3] = { 0, 0, 0 }, ones[3] = { 1, 1, 1 };

#define CALL(expression) do { \
        const vImage_Buffer *s = a->s, *d = a->d; \
        const int dither = a->dither; \
        const vImage_Flags flags = a->flags; \
        Pixel_8 colors1[2] = { 0, 255 }, colors2[4] = { 0, 85, 170, 255 }, colors4[16]; \
        const bool from = d[0].width == 8; \
        for (int i = 0; i < 16; i++) \
            colors4[i] = (Pixel_8)(from ? i * 16 + 3 : i * 17); \
        if (from) { \
            colors1[0] = 5, colors1[1] = 250; \
            colors2[0] = 9, colors2[1] = 80, colors2[2] = 170, colors2[3] = 245; \
        } \
        (void)s, (void)dither, (void)colors1, (void)colors2, (void)colors4; \
        return expression; \
    } while (0)

static vImage_Error call_ARGB1555toPlanar8(Args *a) { CALL(vImageConvert_ARGB1555toPlanar8(&s[0], &d[0], &d[1], &d[2],
    &d[3], flags)); }
static vImage_Error call_ARGB1555toRGB565(Args *a) { CALL(vImageConvert_ARGB1555toRGB565(&s[0], &d[0], flags)); }
static vImage_Error call_ARGB8888toARGB1555_dithered(Args *a) { CALL(vImageConvert_ARGB8888toARGB1555_dithered(&s[0],
    &d[0], NULL, dither, flags)); }
static vImage_Error call_ARGB8888toPlanar8(Args *a) { CALL(vImageConvert_ARGB8888toPlanar8(&s[0], &d[0], &d[1], &d[2],
    &d[3], flags)); }
static vImage_Error call_ARGB8888toRGB565(Args *a) { CALL(vImageConvert_ARGB8888toRGB565(&s[0], &d[0], flags)); }
static vImage_Error call_ARGB8888toRGB565_dithered(Args *a) { CALL(vImageConvert_ARGB8888toRGB565_dithered(&s[0], &d[0],
    NULL, dither, flags)); }
static vImage_Error call_ARGB8888toRGB888(Args *a) { CALL(vImageConvert_ARGB8888toRGB888(&s[0], &d[0], flags)); }
static vImage_Error call_BGRA8888toRGB565_dithered(Args *a) { CALL(vImageConvert_BGRA8888toRGB565_dithered(&s[0], &d[0],
    NULL, dither, flags)); }
static vImage_Error call_BGRA8888toRGB888(Args *a) { CALL(vImageConvert_BGRA8888toRGB888(&s[0], &d[0], flags)); }
static vImage_Error call_BGRX8888ToPlanar8(Args *a) { CALL(vImageConvert_BGRX8888ToPlanar8(&s[0], &d[0], &d[1], &d[2],
    flags)); }
static vImage_Error call_Indexed1toPlanar8(Args *a) { CALL(vImageConvert_Indexed1toPlanar8(&s[0], &d[0], colors1,
    flags)); }
static vImage_Error call_Indexed2toPlanar8(Args *a) { CALL(vImageConvert_Indexed2toPlanar8(&s[0], &d[0], colors2,
    flags)); }
static vImage_Error call_Indexed4toPlanar8(Args *a) { CALL(vImageConvert_Indexed4toPlanar8(&s[0], &d[0], colors4,
    flags)); }
static vImage_Error call_Planar8ToBGRX8888(Args *a) { CALL(vImageConvert_Planar8ToBGRX8888(&s[0], &s[1], &s[2], 200,
    &d[0], flags)); }
static vImage_Error call_Planar8ToXRGB8888(Args *a) { CALL(vImageConvert_Planar8ToXRGB8888(200, &s[0], &s[1], &s[2],
    &d[0], flags)); }
static vImage_Error call_Planar8toARGB1555(Args *a) { CALL(vImageConvert_Planar8toARGB1555(&s[0], &s[1], &s[2], &s[3],
    &d[0], flags)); }
static vImage_Error call_Planar8toARGB8888(Args *a) { CALL(vImageConvert_Planar8toARGB8888(&s[0], &s[1], &s[2], &s[3],
    &d[0], flags)); }
static vImage_Error call_Planar8toIndexed1(Args *a) { CALL(vImageConvert_Planar8toIndexed1(&s[0], &d[0], NULL, colors1,
    dither, flags)); }
static vImage_Error call_Planar8toIndexed2(Args *a) { CALL(vImageConvert_Planar8toIndexed2(&s[0], &d[0], NULL, colors2,
    dither, flags)); }
static vImage_Error call_Planar8toIndexed4(Args *a) { CALL(vImageConvert_Planar8toIndexed4(&s[0], &d[0], NULL, colors4,
    dither, flags)); }
static vImage_Error call_Planar8toRGB565(Args *a) { CALL(vImageConvert_Planar8toRGB565(&s[0], &s[1], &s[2], &d[0],
    flags)); }
static vImage_Error call_Planar8toRGB888(Args *a) { CALL(vImageConvert_Planar8toRGB888(&s[0], &s[1], &s[2], &d[0],
    flags)); }
static vImage_Error call_RGB565toARGB1555(Args *a) { CALL(vImageConvert_RGB565toARGB1555(&s[0], &d[0], dither, flags));
    }
static vImage_Error call_RGB565toPlanar8(Args *a) { CALL(vImageConvert_RGB565toPlanar8(&s[0], &d[0], &d[1], &d[2],
    flags)); }
static vImage_Error call_RGB565toRGB888(Args *a) { CALL(vImageConvert_RGB565toRGB888(&s[0], &d[0], flags)); }
static vImage_Error call_RGB565toRGBA5551(Args *a) { CALL(vImageConvert_RGB565toRGBA5551(&s[0], &d[0], dither, flags));
    }
static vImage_Error call_RGB565toRGBA8888(Args *a) { CALL(vImageConvert_RGB565toRGBA8888(200, &s[0], &d[0], flags)); }
static vImage_Error call_RGB888toARGB8888(Args *a) { CALL(vImageConvert_RGB888toARGB8888(&s[0], &s[1], 200, &d[0],
    false, flags)); }
static vImage_Error call_RGB888toBGRA8888(Args *a) { CALL(vImageConvert_RGB888toBGRA8888(&s[0], &s[1], 200, &d[0],
    false, flags)); }
static vImage_Error call_RGB888toPlanar8(Args *a) { CALL(vImageConvert_RGB888toPlanar8(&s[0], &d[0], &d[1], &d[2],
    flags)); }
static vImage_Error call_RGB888toRGB565_dithered(Args *a) { CALL(vImageConvert_RGB888toRGB565_dithered(&s[0], &d[0],
    NULL, dither, flags)); }
static vImage_Error call_RGB888toRGBA8888(Args *a) { CALL(vImageConvert_RGB888toRGBA8888(&s[0], &s[1], 200, &d[0],
    false, flags)); }
// A NULL aSrc: the constant alpha 127, here premultiplied too.
static vImage_Error call_ARGB_constant(Args *a) { CALL(vImageConvert_RGB888toARGB8888(&s[0], NULL, 127, &d[0], true,
    flags)); }
static vImage_Error call_BGRA_constant(Args *a) { CALL(vImageConvert_RGB888toBGRA8888(&s[0], NULL, 127, &d[0], true,
    flags)); }
static vImage_Error call_RGBA_constant(Args *a) { CALL(vImageConvert_RGB888toRGBA8888(&s[0], NULL, 127, &d[0], true,
    flags)); }
static vImage_Error call_ARGB_premultiplied(Args *a) { CALL(vImageConvert_RGB888toARGB8888(&s[0], &s[1], 200, &d[0],
    true, flags)); }
static vImage_Error call_RGBA5551toRGB565(Args *a) { CALL(vImageConvert_RGBA5551toRGB565(&s[0], &d[0], flags)); }
static vImage_Error call_RGBA5551toRGBA8888(Args *a) { CALL(vImageConvert_RGBA5551toRGBA8888(&s[0], &d[0], flags)); }
static vImage_Error call_RGBA8888toRGB565_dithered(Args *a) { CALL(vImageConvert_RGBA8888toRGB565_dithered(&s[0], &d[0],
    NULL, dither, flags)); }
static vImage_Error call_RGBA8888toRGB888(Args *a) { CALL(vImageConvert_RGBA8888toRGB888(&s[0], &d[0], flags)); }
static vImage_Error call_RGBA8888toRGBA5551(Args *a) { CALL(vImageConvert_RGBA8888toRGBA5551(&s[0], &d[0], flags)); }
static vImage_Error call_RGBA8888toRGBA5551_dithered(Args *a) { CALL(vImageConvert_RGBA8888toRGBA5551_dithered(&s[0],
    &d[0], NULL, dither, flags)); }
static vImage_Error call_RGBFFFtoRGB888_dithered(Args *a) { CALL(vImageConvert_RGBFFFtoRGB888_dithered(&s[0], &d[0],
    ones, zeros, dither, flags)); }
static vImage_Error call_XRGB8888ToPlanar8(Args *a) { CALL(vImageConvert_XRGB8888ToPlanar8(&s[0], &d[0], &d[1], &d[2],
    flags)); }

// in and out as the probe printed them: one row per buffer, separated by '|', with ".." for a byte left untouched.
static const struct {
    vImage_Error (*call)(Args *);
    vImage_Error rc;
    int width;
    const char *in, *out;
} pixels[] = {
    { call_ARGB1555toPlanar8, 0, 1, "0080", "ff|00|00|00" },
    { call_ARGB1555toPlanar8, 0, 1, "e003", "00|00|ff|00" },
    { call_ARGB1555toPlanar8, 0, 1, "3412", "00|21|8c|a5" },
    { call_ARGB1555toRGB565, 0, 1, "0080", "0000" },
    { call_ARGB1555toRGB565, 0, 1, "e003", "e007" },
    { call_ARGB1555toRGB565, 0, 1, "3412", "7424" },
    { call_ARGB8888toARGB1555_dithered, -21773, 1, "114488cc", "...." },
    { call_ARGB8888toARGB1555_dithered, -21773, 1, "4080c0ff", "...." },
    { call_ARGB8888toPlanar8, 0, 1, "114488cc", "11|44|88|cc" },
    { call_ARGB8888toPlanar8, 0, 1, "4080c0ff", "40|80|c0|ff" },
    { call_ARGB8888toRGB565, 0, 1, "114488cc", "5944" },
    { call_ARGB8888toRGB565, 0, 1, "4080c0ff", "ff85" },
    { call_ARGB8888toRGB565_dithered, -21773, 1, "114488cc", "...." },
    { call_ARGB8888toRGB565_dithered, -21773, 1, "4080c0ff", "...." },
    { call_ARGB8888toRGB888, 0, 1, "114488cc", "4488cc" },
    { call_ARGB8888toRGB888, 0, 1, "4080c0ff", "80c0ff" },
    { call_BGRA8888toRGB565_dithered, -21773, 1, "114488cc", "...." },
    { call_BGRA8888toRGB565_dithered, -21773, 1, "4080c0ff", "...." },
    { call_BGRA8888toRGB888, 0, 1, "114488cc", "884411" },
    { call_BGRA8888toRGB888, 0, 1, "4080c0ff", "c08040" },
    { call_BGRX8888ToPlanar8, 0, 1, "114488cc", "11|44|88" },
    { call_BGRX8888ToPlanar8, 0, 1, "4080c0ff", "40|80|c0" },
    { call_Indexed1toPlanar8, 0, 8, "11", "050505fa050505fa" },
    { call_Indexed1toPlanar8, 0, 8, "40", "05fa050505050505" },
    { call_Indexed2toPlanar8, 0, 8, "1144", "0950095050095009" },
    { call_Indexed2toPlanar8, 0, 8, "4080", "50090909aa090909" },
    { call_Indexed4toPlanar8, 0, 8, "114488cc", "131343438383c3c3" },
    { call_Indexed4toPlanar8, 0, 8, "4080c0ff", "43038303c303f3f3" },
    { call_Planar8ToBGRX8888, 0, 1, "11|cc|99", "11cc99c8" },
    { call_Planar8ToBGRX8888, 0, 1, "40|ff|a0", "40ffa0c8" },
    { call_Planar8ToXRGB8888, 0, 1, "11|cc|99", "c811cc99" },
    { call_Planar8ToXRGB8888, 0, 1, "40|ff|a0", "c840ffa0" },
    { call_Planar8toARGB1555, 0, 1, "11|cc|99|66", "6c66" },
    { call_Planar8toARGB1555, 0, 1, "40|ff|a0|50", "6a7e" },
    { call_Planar8toARGB8888, 0, 1, "11|cc|99|66", "11cc9966" },
    { call_Planar8toARGB8888, 0, 1, "40|ff|a0|50", "40ffa050" },
    { call_Planar8toIndexed1, 0, 1, "11", "00" },
    { call_Planar8toIndexed1, 0, 1, "40", "00" },
    { call_Planar8toIndexed2, 0, 1, "11", "00" },
    { call_Planar8toIndexed2, 0, 1, "40", "40" },
    { call_Planar8toIndexed4, 0, 1, "11", "10" },
    { call_Planar8toIndexed4, 0, 1, "40", "40" },
    { call_Planar8toRGB565, 0, 1, "11|cc|99", "5316" },
    { call_Planar8toRGB565, 0, 1, "40|ff|a0", "f347" },
    { call_Planar8toRGB888, 0, 1, "11|cc|99", "11cc99" },
    { call_Planar8toRGB888, 0, 1, "40|ff|a0", "40ffa0" },
    { call_RGB565toARGB1555, 0, 1, "0080", "00c0" },
    { call_RGB565toARGB1555, 0, 1, "e003", "e081" },
    { call_RGB565toARGB1555, 0, 1, "3412", "1489" },
    { call_RGB565toPlanar8, 0, 1, "0080", "84|00|00" },
    { call_RGB565toPlanar8, 0, 1, "e003", "00|7d|00" },
    { call_RGB565toPlanar8, 0, 1, "3412", "10|45|a5" },
    { call_RGB565toRGB888, 0, 1, "0080", "840000" },
    { call_RGB565toRGB888, 0, 1, "e003", "007d00" },
    { call_RGB565toRGB888, 0, 1, "3412", "1045a5" },
    { call_RGB565toRGBA5551, 0, 1, "0080", "0180" },
    { call_RGB565toRGBA5551, 0, 1, "e003", "c103" },
    { call_RGB565toRGBA5551, 0, 1, "3412", "2912" },
    { call_RGB565toRGBA8888, 0, 1, "0080", "840000c8" },
    { call_RGB565toRGBA8888, 0, 1, "e003", "007d00c8" },
    { call_RGB565toRGBA8888, 0, 1, "3412", "1045a5c8" },
    { call_RGB888toARGB8888, 0, 1, "114488|cc", "cc114488" },
    { call_RGB888toARGB8888, 0, 1, "4080c0|ff", "ff4080c0" },
    { call_RGB888toBGRA8888, 0, 1, "114488|cc", "884411cc" },
    { call_RGB888toBGRA8888, 0, 1, "4080c0|ff", "c08040ff" },
    { call_RGB888toPlanar8, 0, 1, "114488", "11|44|88" },
    { call_RGB888toPlanar8, 0, 1, "4080c0", "40|80|c0" },
    { call_RGB888toRGB565_dithered, -21773, 1, "114488", "...." },
    { call_RGB888toRGB565_dithered, -21773, 1, "4080c0", "...." },
    { call_RGB888toRGBA8888, 0, 1, "114488|cc", "114488cc" },
    { call_RGB888toRGBA8888, 0, 1, "4080c0|ff", "4080c0ff" },
    { call_RGBA5551toRGB565, 0, 1, "0080", "0080" },
    { call_RGBA5551toRGB565, 0, 1, "e003", "d003" },
    { call_RGBA5551toRGB565, 0, 1, "3412", "1a12" },
    { call_RGBA5551toRGBA8888, 0, 1, "0080", "84000000" },
    { call_RGBA5551toRGBA8888, 0, 1, "e003", "007b8400" },
    { call_RGBA5551toRGBA8888, 0, 1, "3412", "1042d600" },
    { call_RGBA8888toRGB565_dithered, -21773, 1, "114488cc", "...." },
    { call_RGBA8888toRGB565_dithered, -21773, 1, "4080c0ff", "...." },
    { call_RGBA8888toRGB888, 0, 1, "114488cc", "114488" },
    { call_RGBA8888toRGB888, 0, 1, "4080c0ff", "4080c0" },
    { call_RGBA8888toRGBA5551, 0, 1, "114488cc", "2312" },
    { call_RGBA8888toRGBA5551, 0, 1, "4080c0ff", "2f44" },
    { call_RGBA8888toRGBA5551_dithered, -21773, 1, "114488cc", "...." },
    { call_RGBA8888toRGBA5551_dithered, -21773, 1, "4080c0ff", "...." },
    { call_RGBFFFtoRGB888_dithered, 0, 1, "0000803e0000003f0000403f", "4080bf" },
    { call_RGBFFFtoRGB888_dithered, 0, 1, "000000000000803f00000000", "00ff00" },
    { call_ARGB_constant, 0, 1, "218fe3", "7f104771" },
    { call_BGRA_constant, 0, 1, "218fe3", "7147107f" },
    { call_RGBA_constant, 0, 1, "218fe3", "1047717f" },
    { call_ARGB_premultiplied, 0, 1, "218fe3|5b", "5b0c3351" },
    { call_XRGB8888ToPlanar8, 0, 1, "114488cc", "44|88|cc" },
    { call_XRGB8888ToPlanar8, 0, 1, "4080c0ff", "80|c0|ff" },
};

static void parse(const char *text, uint8_t rows[4][16]) {
    memset(rows, 0xAA, 4 * 16);
    for (int row = 0, i = 0; *text; ) {
        unsigned byte;
        if (*text == '|') {
            row++, i = 0, text++;
            continue;
        }
        if (sscanf(text, "%2x", &byte) == 1)
            rows[row][i] = (uint8_t)byte;
        i++, text += 2;
    }
}

static void test_pixels(void) {
    for (size_t n = 0; n < sizeof(pixels) / sizeof(*pixels); n++) {
        uint8_t in[4][16], out[4][16], want[4][16];
        Args a = { .dither = 0 };
        parse(pixels[n].in, in);
        parse(pixels[n].out, want);
        memset(out, 0xAA, sizeof(out));
        for (int i = 0; i < 4; i++) {
            a.s[i] = (vImage_Buffer){ in[i], 1, pixels[n].width, sizeof(in[i]) };
            a.d[i] = (vImage_Buffer){ out[i], 1, pixels[n].width, sizeof(out[i]) };
        }
        vImage_Error rc = pixels[n].call(&a);
        if (rc != pixels[n].rc || memcmp(out, want, sizeof(out)) != 0) {
            printf("FAIL pixel table row %zu: rc=%zd\n", n, rc);
            g_failures++;
        }
    }
}

// ---- argument errors and which of them wins

static void test_errors(void) {
    uint8_t in[64] = { 0 }, out[64] = { 0 };
    vImage_Buffer s = { in, 2, 3, 16 }, d = { out, 2, 3, 16 }, wide = { out, 2, 4, 16 }, none = { out, 0, 0, 16 };
    vImage_Buffer nodata = { NULL, 2, 3, 16 };
    const vImage_Flags bad = 0x40000000, size = kvImageGetTempBufferSize;

    CHECK(vImageConvert_ARGB8888toRGB888(&s, &wide, 0) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImageConvert_ARGB8888toRGB888(&s, &d, bad) == kvImageNoError);
    // Apple's library crashes on this NULL and on the others below that are marked; the error is ours.
    CHECK(vImageConvert_ARGB8888toRGB888(&s, &nodata, 0) == kvImageNullPointerArgument); // NULL
    CHECK(vImageConvert_ARGB8888toRGB888(&s, &none, 0) == kvImageNoError);
    CHECK(vImageConvert_ARGB1555toRGB565(&s, &d, bad | size) == kvImageUnknownFlagsBit);
    CHECK(vImageConvert_RGB565toRGB888(&s, &d, bad | size) == kvImageUnknownFlagsBit);
    CHECK(vImageConvert_Planar8toARGB8888(&s, &s, &s, &s, &d, bad | size) == kvImageNoError);
    CHECK(vImageConvert_Planar8toARGB8888(&s, &s, &s, &s, &none, bad) == kvImageNoError);
    CHECK(vImageConvert_RGB565toRGB888(&s, &none, bad) == kvImageUnknownFlagsBit);
    CHECK(vImageConvert_RGB888toPlanar8(&s, &d, &wide, &d, bad) == kvImageBufferSizeMismatch);
    CHECK(vImageConvert_RGB888toPlanar8(NULL, &none, &none, &none, 0) == kvImageNoError);
    CHECK(vImageConvert_ARGB8888toRGB565_dithered(&s, &d, NULL, 0, 0) == kvImageInvalidParameter);
    CHECK(vImageConvert_ARGB8888toRGB565_dithered(&s, &d, NULL, 0, size) == kvImageNoError);
    CHECK(vImageConvert_ARGB8888toRGB565_dithered(&s, &none, NULL, 0, 0) == kvImageNoError);
    CHECK(vImageConvert_RGB565toARGB1555(&s, &none, 3, 0) == kvImageInvalidParameter);
    CHECK(vImageConvert_RGBFFFtoRGB888_dithered(NULL, &d, ones, zeros, 99, bad) == kvImageInvalidParameter);
    CHECK(vImageConvert_RGBFFFtoRGB888_dithered(&s, &d, NULL, zeros, 0, 0) == kvImageNullPointerArgument); // NULL
    Pixel_8 colors[2] = { 0, 255 };
    CHECK(vImageConvert_Planar8toIndexed1(&s, &none, NULL, colors, 99, 0) == kvImageNoError);
    CHECK(vImageConvert_Planar8toIndexed1(&s, &d, NULL, colors, 99, size) == kvImageInvalidParameter);
    CHECK(vImageConvert_Indexed1toPlanar8(&s, &d, NULL, size) == kvImageNoError);
    CHECK(vImageConvert_Indexed1toPlanar8(&s, &d, NULL, 0) == kvImageNullPointerArgument); // NULL
}

// ---- ordered dithers: our noise is not Apple's, so only the promise of the header and of the probe is checked

enum { DW = 67, DH = 5 };

// A field of a destination pixel. The exact value lies between low and low + 1, or is low.
typedef struct { uint8_t shift, width, low, exact; } Field;

static const struct {
    vImage_Error (*call)(Args *);
    uint8_t in[12], inBytes, outBytes;
    Field field[4];  // unused ones are of width 0
} dithered[] = {
    { call_ARGB8888toRGB565_dithered, { 0x64, 0x40, 0x80, 0xd0 }, 4, 2, { { 11, 5, 7 }, { 5, 6, 31 }, { 0, 5, 25 } } },
    { call_RGBA8888toRGB565_dithered, { 0x40, 0x80, 0xd0, 0x64 }, 4, 2, { { 11, 5, 7 }, { 5, 6, 31 }, { 0, 5, 25 } } },
    { call_BGRA8888toRGB565_dithered, { 0xd0, 0x80, 0x40, 0x64 }, 4, 2, { { 11, 5, 7 }, { 5, 6, 31 }, { 0, 5, 25 } } },
    { call_RGB888toRGB565_dithered, { 0x40, 0x80, 0xd0 }, 3, 2, { { 11, 5, 7 }, { 5, 6, 31 }, { 0, 5, 25 } } },
    { call_ARGB8888toARGB1555_dithered, { 0x64, 0x40, 0x80, 0xd0 }, 4, 2,
        { { 15, 1, 0 }, { 10, 5, 7 }, { 5, 5, 15 }, { 0, 5, 25 } } },
    { call_RGBA8888toRGBA5551_dithered, { 0x40, 0x80, 0xd0, 0x64 }, 4, 2,
        { { 11, 5, 7 }, { 6, 5, 15 }, { 1, 5, 25 }, { 0, 1, 0 } } },
    // r = 5, g = 25, b = 20; only green is not exact
    { call_RGB565toARGB1555, { 0x34, 0x2b }, 2, 2, { { 15, 1, 1, 1 }, { 10, 5, 5, 1 }, { 5, 5, 12 }, { 0, 5, 20, 1 } } },
    { call_RGB565toRGBA5551, { 0x34, 0x2b }, 2, 2, { { 11, 5, 5, 1 }, { 6, 5, 12 }, { 1, 5, 20, 1 }, { 0, 1, 1, 1 } } },
    // 0.1, 0.25 and 0.35
    { call_RGBFFFtoRGB888_dithered, { 0xcd, 0xcc, 0xcc, 0x3d, 0, 0, 0x80, 0x3e, 0x33, 0x33, 0xb3, 0x3e }, 12, 3,
        { { 0, 8, 25 }, { 8, 8, 63 }, { 16, 8, 89 } } },
};

// Converts a flat image and returns, for each field, how many pixels got low + 1. -1 if a pixel got another value.
static void dither_flat(size_t n, int dither, int ups[4]) {
    static uint8_t in[DH][DW * 12], out[DH][DW * 3], again[DH][DW * 3];
    for (int i = 0; i < DH * DW; i++)
        memcpy(&in[0][0] + i / DW * sizeof(in[0]) + i % DW * dithered[n].inBytes, dithered[n].in, dithered[n].inBytes);
    Args a = { .s = { { in, DH, DW, sizeof(in[0]) } }, .d = { { out, DH, DW, sizeof(out[0]) } }, .dither = dither };
    CHECK(dithered[n].call(&a) == kvImageNoError);
    a.d[0].data = again;
    CHECK(dithered[n].call(&a) == kvImageNoError);
    CHECK(memcmp(out, again, sizeof(out)) == 0);
    memset(ups, 0, 4 * sizeof(*ups));
    for (int y = 0; y < DH; y++) {
        for (int x = 0; x < DW; x++) {
            uint32_t word = 0;
            memcpy(&word, out[y] + x * dithered[n].outBytes, dithered[n].outBytes);
            for (int c = 0; c < 4; c++) {
                const Field *f = &dithered[n].field[c];
                int got = (int)(word >> f->shift & ((1u << f->width) - 1));
                if (!f->width || ups[c] < 0)
                    continue;
                ups[c] = got == f->low ? ups[c] : !f->exact && got == f->low + 1 ? ups[c] + 1 : -1;
            }
        }
    }
}

static void test_dithers(void) {
    static const int shapes[] = { kvImageConvert_DitherOrderedReproducible,
        kvImageConvert_DitherOrderedReproducible | kvImageConvert_OrderedUniformBlue };
    for (size_t n = 0; n < sizeof(dithered) / sizeof(*dithered); n++) {
        for (int shape = 0; shape < 2; shape++) {
            int ups[4];
            dither_flat(n, shapes[shape], ups);
            for (int c = 0; c < 4; c++) {
                const Field *f = &dithered[n].field[c];
                if (f->width && (f->exact ? ups[c] != 0 : ups[c] <= 0 || ups[c] >= DW * DH)) {
                    printf("FAIL dithered row %zu shape %d field %d: %d\n", n, shape, c, ups[c]);
                    g_failures++;
                }
            }
        }
    }

    // Close to the value below, only uniform noise reaches the value above: 1 of 255 is 0.12 of a red or blue step, 9 is 0.11 of 85.
    uint8_t ones8[8 * 32], out[8 * 16], zero[8 * 16] = { 0 };
    for (size_t n = 0; n < sizeof(ones8); n++)
        ones8[n] = n % 4 != 2; // ARGB 1, 1, 0, 1: green stays exact
    vImage_Buffer s = { ones8, 8, 8, 32 }, d = { out, 8, 8, 16 };
    Pixel_8 table[4] = { 0, 85, 170, 255 };
    uint8_t nines[64], packed[16];
    memset(nines, 9, sizeof(nines));
    vImage_Buffer f = { nines, 8, 8, 8 }, i = { packed, 8, 8, 2 };
    for (int shape = 0; shape < 2; shape++) {
        memset(out, 0xAA, sizeof(out));
        CHECK(vImageConvert_ARGB8888toRGB565_dithered(&s, &d, NULL, shapes[shape], 0) == 0);
        CHECK(vImageConvert_Planar8toIndexed2(&f, &i, NULL, table, shapes[shape], 0) == 0);
        CHECK((memcmp(out, zero, sizeof(out)) == 0) == (shape == 0));
        CHECK((memcmp(packed, zero, sizeof(packed)) == 0) == (shape == 0));
    }
}

// Planes smaller than the source get only their own pixels.
static void test_smaller_dests(void) {
    uint8_t in[2][16], out[4][2][8];
    memset(in, 7, sizeof(in));
    memset(out, 0xAA, sizeof(out));
    vImage_Buffer s = { in, 2, 4, 16 }, d[4];
    for (int c = 0; c < 4; c++)
        d[c] = (vImage_Buffer){ out[c], 1, 2, 8 };
    CHECK(vImageConvert_ARGB8888toPlanar8(&s, &d[0], &d[1], &d[2], &d[3], 0) == 0);
    for (int c = 0; c < 4; c++)
        CHECK(out[c][0][0] == 7 && out[c][0][1] == 7 && out[c][0][2] == 0xAA && out[c][1][0] == 0xAA);
}

// ---- indexed

// FNV-1a, with the starting value of the probe.
static uint64_t fnv(const uint8_t *p, size_t n) {
    uint64_t h = 1469598103934665603u;
    while (n--)
        h = (h ^ *p++) * 1099511628211u;
    return h;
}

// Error diffusion of the probe's flat 67x5 image, against the hashes of Apple's output.
static void test_diffusion(void) {
    static const struct { int bits, dither; uint8_t value; uint64_t hash; } flat[] = {
        { 1, 4, 0x9d, 0x6d933cbdd13c27feu },
        { 2, 4, 0x9d, 0xe1822013163429a1u },
        { 4, 4, 0x9d, 0x84044287ede45c3cu },
        { 4, 3, 0x9d, 0x9f864eb331236ebau },
    };
    for (size_t n = 0; n < sizeof(flat) / sizeof(*flat); n++) {
        uint8_t in[5][67], out[5 * 34];
        memset(in, flat[n].value, sizeof(in));
        size_t rowBytes = (67 * flat[n].bits + 7) / 8;
        vImage_Buffer s = { in, 5, 67, 67 }, d = { out, 5, 67, rowBytes };
        Pixel_8 table[16];
        for (int i = 0; i < 1 << flat[n].bits; i++)
            table[i] = (Pixel_8)(i * 255 / ((1 << flat[n].bits) - 1));
        vImage_Error rc = flat[n].bits == 1 ? vImageConvert_Planar8toIndexed1(&s, &d, NULL, table, flat[n].dither, 0)
            : flat[n].bits == 2 ? vImageConvert_Planar8toIndexed2(&s, &d, NULL, table, flat[n].dither, 0)
            : vImageConvert_Planar8toIndexed4(&s, &d, NULL, table, flat[n].dither, 0);
        CHECK(rc == kvImageNoError && fnv(out, 5 * rowBytes) == flat[n].hash);
    }
}

static void test_indexed(void) {
    uint8_t ramp[256], packed[128];
    for (int i = 0; i < 256; i++)
        ramp[i] = (uint8_t)i;
    vImage_Buffer s = { ramp, 1, 256, 256 }, d = { packed, 1, 256, sizeof(packed) };

    Pixel_8 two[2] = { 0, 0 }, four[4] = { 0 }, sixteen[16] = { 0 };
     static const uint8_t zero1[] = { 0x3f, 0xbf }, zero2[] = { 0x1f, 0x5f, 0x9f, 0xdf }, zero4[] = { 0x07, 0x17, 0x27,
        0x37, 0x47, 0x57, 0x67, 0x77, 0x87, 0x97, 0xa7, 0xb7, 0xc7, 0xd7, 0xe7, 0xf7 };
    CHECK(vImageConvert_Planar8toIndexed1(&s, &d, NULL, two, kvImageConvert_DitherNone, 0) == 0);
    CHECK(vImageConvert_Planar8toIndexed2(&s, &d, NULL, four, kvImageConvert_DitherNone, 0) == 0);
    CHECK(vImageConvert_Planar8toIndexed4(&s, &d, NULL, sixteen, kvImageConvert_DitherNone, 0) == 0);
    CHECK(memcmp(two, zero1, 2) == 0 && memcmp(four, zero2, 4) == 0 && memcmp(sixteen, zero4, 16) == 0);

    Pixel_8 uneven[4] = { 0x0a, 0x1f, 0x5e, 0xc8 }, descending[2] = { 0xfa, 0xed };
     static const uint8_t wantUneven[] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x15, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
        0x55, 0x55, 0x56, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
        0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
     static const uint8_t wantDescending[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xf0, 0x00 };
    CHECK(vImageConvert_Planar8toIndexed2(&s, &d, NULL, uneven, kvImageConvert_DitherNone, 0) == 0);
    CHECK(memcmp(packed, wantUneven, sizeof(wantUneven)) == 0);
    CHECK(vImageConvert_Planar8toIndexed2(&s, &d, NULL, uneven, kvImageConvert_DitherFloydSteinberg, 0) == 0);
    CHECK(fnv(packed, 256 / 4) == 0x5ab99fbfdff2e4b6u); // the hash of Apple's bytes
    CHECK(vImageConvert_Planar8toIndexed1(&s, &d, NULL, descending, kvImageConvert_DitherNone, 0) == 0);
    CHECK(memcmp(packed, wantDescending, sizeof(wantDescending)) == 0);

    // every dither keeps a value that is in the table
    static const int dithers[] = { 1, 2, 3, 4, 0x10000001, 0x20000002 };
    for (size_t n = 0; n < sizeof(dithers) / sizeof(*dithers); n++) {
        uint8_t flat[16], out[4];
        memset(flat, 170, sizeof(flat));
        vImage_Buffer f = { flat, 1, 16, 16 }, o = { out, 1, 16, 4 };
        Pixel_8 table[4] = { 0, 85, 170, 255 };
        CHECK(vImageConvert_Planar8toIndexed2(&f, &o, NULL, table, dithers[n], 0) == 0);
        CHECK(out[0] == 0xaa && out[1] == 0xaa && out[2] == 0xaa && out[3] == 0xaa);
    }

    // A dither fills an all-zero table for a full ramp as Apple does.
    static const uint8_t dithered4[] = { 0x00, 0x14, 0x26, 0x37, 0x47, 0x57, 0x67, 0x77, 0x87, 0x97, 0xa7, 0xb7, 0xc7,
        0xd8, 0xeb, 0xff };
    for (int dither = kvImageConvert_DitherOrderedReproducible; dither <= kvImageConvert_DitherFloydSteinberg; dither++) {
        Pixel_8 a[2] = { 0 }, b[4] = { 0 }, c[16] = { 0 };
        CHECK(vImageConvert_Planar8toIndexed1(&s, &d, NULL, a, dither, 0) == 0);
        CHECK(vImageConvert_Planar8toIndexed2(&s, &d, NULL, b, dither, 0) == 0);
        CHECK(vImageConvert_Planar8toIndexed4(&s, &d, NULL, c, dither, 0) == 0);
        CHECK(memcmp(a, (const Pixel_8[]){ 0x00, 0xff }, 2) == 0);
        CHECK(memcmp(b, (const Pixel_8[]){ 0x00, 0x55, 0xaa, 0xff }, 4) == 0);
        CHECK(memcmp(c, dithered4, 16) == 0);
    }

    test_diffusion();

    // in place, both ways
    uint8_t buf[8] = { 200, 10, 200, 10, 10 };
    Pixel_8 ends[2] = { 10, 200 };
    vImage_Buffer wide = { buf, 1, 5, 8 }, narrow = { buf, 1, 5, 8 };
    CHECK(vImageConvert_Planar8toIndexed1(&wide, &narrow, NULL, ends, kvImageConvert_DitherNone, 0) == 0);
    CHECK(buf[0] == 0xa0);
    CHECK(vImageConvert_Indexed1toPlanar8(&narrow, &wide, ends, 0) == 0);
    CHECK(memcmp(buf, (const uint8_t[]){ 200, 10, 200, 10, 10 }, 5) == 0);
}

// ---- chunky

static void test_chunky(void) {
    uint8_t chunky[64], plane[4][16];
    for (int i = 0; i < 64; i++)
        chunky[i] = (uint8_t)(0x10 + i);
    memset(plane, 0xAA, sizeof(plane));
    vImage_Buffer p[4];
    const vImage_Buffer *planes[4];
    const void *sources[4];
    void *dests[4];
    for (int c = 0; c < 4; c++) {
        p[c] = (vImage_Buffer){ plane[c], 1, 1, 8 }; // the sizes of the planes are not looked at
        planes[c] = &p[c];
        sources[c] = chunky + c;
    }
    CHECK(vImageConvert_ChunkyToPlanar8(sources, planes, 4, 7, 3, 2, 21, 0x40000000) == 0);
    static const uint8_t want[4][3] = { { 0x10, 0x17, 0x1e }, { 0x11, 0x18, 0x1f }, { 0x12, 0x19, 0x20 },
                                        { 0x13, 0x1a, 0x21 } };
    for (int c = 0; c < 4; c++)
        CHECK(memcmp(plane[c], want[c], 3) == 0 && plane[c][3] == 0xAA);

    memset(chunky, 0, sizeof(chunky));
    for (int c = 0; c < 4; c++)
        dests[c] = chunky + c;
    CHECK(vImageConvert_PlanarToChunky8(planes, dests, 4, 7, 3, 2, 21, 0) == 0);
    CHECK(chunky[0] == 0x10 && chunky[1] == 0x11 && chunky[3] == 0x13 && chunky[7] == 0x17 && chunky[11] == 0);

    Pixel_F floats[2][2] = { { 1.5f, 2.5f }, { -1.0f, 4.0f } }, mixed[4] = { 0 };
    vImage_Buffer fp[2] = { { floats[0], 1, 2, 8 }, { floats[1], 1, 2, 8 } };
    const vImage_Buffer *fplanes[2] = { &fp[0], &fp[1] };
    void *fdests[2] = { &mixed[0], &mixed[1] };
    CHECK(vImageConvert_PlanarToChunkyF(fplanes, fdests, 2, 8, 2, 1, 16, 0) == 0);
    CHECK(mixed[0] == 1.5f && mixed[1] == -1.0f && mixed[2] == 2.5f && mixed[3] == 4.0f);

    CHECK(vImageConvert_ChunkyToPlanar8(NULL, NULL, 4, 4, 0, 2, 16, 0) == 0);
    sources[2] = NULL; // Apple's library crashes on this NULL
    plane[0][0] = 0xAA;
    CHECK(vImageConvert_ChunkyToPlanar8(sources, planes, 4, 4, 3, 1, 16, 0) == kvImageNullPointerArgument);
    CHECK(plane[0][0] == 0xAA);
}

// ---- float to RGB888

static void test_float(void) {
    static const float x[16] = { -2, -1, -.5, -.25, 0, .25, .5, .75, 1, 2, 3, 100, 32767.5, 65535, __builtin_nanf(""),
                                 __builtin_inff() };
    Pixel_F in[16][3];
    uint8_t out[48];
    for (int i = 0; i < 16; i++)
        in[i][0] = in[i][1] = in[i][2] = x[i];
    vImage_Buffer s = { in, 1, 16, sizeof(in) }, d = { out, 1, 16, sizeof(out) };
     static const uint8_t half[] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x40, 0x40, 0x80, 0x80,
        0x80, 0xbf, 0xbf, 0xbf, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff };
     static const uint8_t u16[] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x80, 0x80, 0x80, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff };
    Pixel_F low[3] = { -.5f, -.5f, -.5f }, high[3] = { .5f, .5f, .5f };
    CHECK(vImageConvert_RGBFFFtoRGB888_dithered(&s, &d, high, low, kvImageConvert_DitherNone, 0) == 0);
    CHECK(memcmp(out, half, sizeof(half)) == 0);
    Pixel_F big[3] = { 65535, 65535, 65535 };
    CHECK(vImageConvert_RGBFFFtoRGB888_dithered(&s, &d, big, zeros, kvImageConvert_DitherNone, 0) == 0);
    CHECK(memcmp(out, u16, sizeof(u16)) == 0);
}

int main(void) {
    test_pixels();
    test_errors();
    test_dithers();
    test_smaller_dests();
    test_indexed();
    test_chunky();
    test_float();
    printf("vimage_packed_formats_7c1e: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures != 0;
}
