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

int main(void) {
    test_pixels();
    test_errors();
    printf("vimage_packed_formats_7c1e: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures != 0;
}
