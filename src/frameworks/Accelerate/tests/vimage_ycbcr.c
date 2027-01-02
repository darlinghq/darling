/*
 * Clean-room test suite for vImage YpCbCr -> ARGB conversion.
 * Expectations follow the Accelerate/vImage public headers and ITU-R BT.601-4 / BT.709-2.
 */

#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); \
        g_failures++; \
    } \
} while (0)

static vImage_Buffer make_buf(void *data, vImagePixelCount w, vImagePixelCount h, size_t rowBytes) {
    vImage_Buffer b = { data, h, w, rowBytes };
    return b;
}

static void *null_arg(void) {
    static void *volatile p = NULL;
    return p;
}

static uint8_t ref_clamp_u8(double v) {
    if (v <= 0.0)
        return 0;
    if (v >= 255.0)
        return 255;
    return (uint8_t)(v + 0.5);
}

static void ref_ypcbcr_pixel(const vImage_YpCbCrToARGBMatrix *m, const vImage_YpCbCrPixelRange *r,
                             uint8_t raw_yp, uint8_t raw_cb, uint8_t raw_cr, uint8_t alpha,
                             uint8_t out_argb[4]) {
    int32_t yp = raw_yp < r->YpMin ? r->YpMin : (raw_yp > r->YpMax ? r->YpMax : raw_yp);
    int32_t cb = raw_cb < r->CbCrMin ? r->CbCrMin : (raw_cb > r->CbCrMax ? r->CbCrMax : raw_cb);
    int32_t cr = raw_cr < r->CbCrMin ? r->CbCrMin : (raw_cr > r->CbCrMax ? r->CbCrMax : raw_cr);

    double fy = ((double)(yp - r->Yp_bias) / (double)(r->YpRangeMax - r->Yp_bias)) * (double)m->Yp * 255.0;
    double fcb = ((double)(cb - r->CbCr_bias) / (2.0 * (double)(r->CbCrRangeMax - r->CbCr_bias))) * 255.0;
    double fcr = ((double)(cr - r->CbCr_bias) / (2.0 * (double)(r->CbCrRangeMax - r->CbCr_bias))) * 255.0;

    out_argb[0] = alpha;
    out_argb[1] = ref_clamp_u8(fy + fcr * (double)m->Cr_R);
    out_argb[2] = ref_clamp_u8(fy + fcb * (double)m->Cb_G + fcr * (double)m->Cr_G);
    out_argb[3] = ref_clamp_u8(fy + fcb * (double)m->Cb_B);
}

static void test_matrices_and_generate_validation(void) {
    CHECK(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4 != NULL);
    CHECK(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2 != NULL);

    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4->Yp - 1.0f) < 1e-6f);
    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4->Cr_R - 1.402f) < 1e-5f);
    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4->Cr_G - (-0.714136286f)) < 1e-6f);
    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4->Cb_G - (-0.344136286f)) < 1e-6f);
    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4->Cb_B - 1.772f) < 1e-5f);

    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2->Yp - 1.0f) < 1e-6f);
    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2->Cr_R - 1.5748f) < 1e-5f);
    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2->Cr_G - (-0.468124273f)) < 1e-6f);
    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2->Cb_G - (-0.187324273f)) < 1e-6f);
    CHECK(fabsf(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2->Cb_B - 1.8556f) < 1e-5f);

    vImage_YpCbCrPixelRange video = { 16, 128, 235, 240, 255, 0, 255, 0 };
    vImage_YpCbCrToARGB info;

    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion((const vImage_YpCbCrToARGBMatrix *)null_arg(), &video, &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNullPointerArgument);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, (const vImage_YpCbCrPixelRange *)null_arg(), &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNullPointerArgument);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, (vImage_YpCbCrToARGB *)null_arg(), kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNullPointerArgument);

    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, kvImage422YpCbYpCr8, kvImageARGB8888, kvImageGetTempBufferSize) == kvImageUnknownFlagsBit);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, kvImage422YpCbYpCr8, kvImageARGB8888, kvImagePrintDiagnosticsToConsole) == kvImageNoError);

    /* Conversion table coverage */
    static const vImageYpCbCrType yuv8_types[] = {
        kvImage422CbYpCrYp8, kvImage422YpCbYpCr8, kvImage422CbYpCrYp8_AA8,
        kvImage420Yp8_Cb8_Cr8, kvImage420Yp8_CbCr8, kvImage444AYpCbCr8,
        kvImage444CrYpCb8, kvImage444CbYpCrA8
    };
    for (size_t i = 0; i < sizeof(yuv8_types) / sizeof(yuv8_types[0]); i++) {
        CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, yuv8_types[i], kvImageARGB8888, 0) == kvImageNoError);
        CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, yuv8_types[i], kvImageARGB16U, 0) == kvImageUnsupportedConversion);
        CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, yuv8_types[i], kvImageARGB16Q12, 0) == kvImageUnsupportedConversion);
    }

    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, kvImage444CrYpCb10, kvImageARGB8888, 0) == kvImageNoError);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, kvImage444CrYpCb10, kvImageARGB16Q12, 0) == kvImageNoError);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, kvImage444CrYpCb10, kvImageARGB16U, 0) == kvImageUnsupportedConversion);

    vImage_YpCbCrPixelRange video16 = { 4096, 32768, 60160, 61440, 65535, 0, 65535, 0 };
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, kvImage422CbYpCrYp16, kvImageARGB8888, 0) == kvImageInvalidParameter);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video16, &info, kvImage422CbYpCrYp16, kvImageARGB8888, 0) == kvImageNoError);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video16, &info, kvImage422CbYpCrYp16, kvImageARGB16U, 0) == kvImageNoError);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video16, &info, kvImage422CbYpCrYp16, kvImageARGB16Q12, 0) == kvImageUnsupportedConversion);

    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, (vImageYpCbCrType)999, kvImageARGB8888, 0) == kvImageUnsupportedConversion);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, kvImage422YpCbYpCr8, (vImageARGBType)999, 0) == kvImageUnsupportedConversion);

    /* Invalid pixelRange checks: negative spans and codes outside the source depth */
    vImage_YpCbCrPixelRange bad = video;
    bad.YpRangeMax = bad.Yp_bias - 1;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &bad, &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageInvalidParameter);

    bad = video;
    bad.CbCrRangeMax = 256;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &bad, &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageInvalidParameter);

    /* Zero spans, reversed clamping limits and NaN entries are accepted, as by Apple's library */
    bad = video;
    bad.YpRangeMax = bad.Yp_bias;
    bad.YpMin = 200;
    bad.YpMax = 100;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &bad, &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNoError);

    vImage_YpCbCrToARGBMatrix odd_matrix = *kvImage_YpCbCrToARGBMatrix_ITU_R_601_4;
    odd_matrix.Cr_R = NAN;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(&odd_matrix, &video, &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNoError);
    odd_matrix.Cr_R = -1.0f;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(&odd_matrix, &video, &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageInvalidParameter);
}

static void test_convert_errors(void) {
    vImage_YpCbCrPixelRange video = { 16, 128, 235, 240, 255, 0, 255, 0 };
    vImage_YpCbCrToARGB info;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNoError);

    uint8_t src_bytes[16] = { 0 };
    uint8_t dst_bytes[32] = { 0 };
    vImage_Buffer src = make_buf(src_bytes, 4, 2, 8);
    vImage_Buffer dest = make_buf(dst_bytes, 4, 2, 16);

    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888((const vImage_Buffer *)null_arg(), &dest, &info, NULL, 255, 0) == kvImageNullPointerArgument);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, (const vImage_Buffer *)null_arg(), &info, NULL, 255, 0) == kvImageNullPointerArgument);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &dest, (const vImage_YpCbCrToARGB *)null_arg(), NULL, 255, 0) == kvImageNullPointerArgument);

    vImage_Buffer null_data = make_buf(NULL, 4, 2, 16);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&null_data, &dest, &info, NULL, 255, 0) == kvImageNullPointerArgument);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &null_data, &info, NULL, 255, 0) == kvImageNullPointerArgument);

    /* kvImageGetTempBufferSize succeeds without reading pixel pointers */
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&null_data, &null_data, &info, NULL, 255, kvImageGetTempBufferSize) == 0);

    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &dest, &info, NULL, 255, kvImageLeaveAlphaUnchanged) == kvImageUnknownFlagsBit);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &dest, &info, NULL, 255, kvImagePrintDiagnosticsToConsole) == kvImageUnknownFlagsBit);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &dest, &info, NULL, 255, kvImageDoNotTile) == kvImageNoError);

    vImage_YpCbCrToARGB zero_info;
    memset(&zero_info, 0, sizeof(zero_info));
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &dest, &zero_info, NULL, 255, 0) == kvImageInvalidParameter);

    vImage_YpCbCrToARGB info16;
    vImage_YpCbCrPixelRange video16 = { 4096, 32768, 60160, 61440, 65535, 0, 65535, 0 };
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video16, &info16, kvImage422CbYpCrYp16, kvImageARGB16U, 0) == kvImageNoError);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &dest, &info16, NULL, 255, 0) == kvImageInvalidParameter);

    const uint8_t bad_map[4] = { 0, 1, 2, 4 };
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &dest, &info, bad_map, 255, 0) == kvImageInvalidParameter);

    vImage_Buffer small_src = make_buf(src_bytes, 2, 2, 4);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&small_src, &dest, &info, NULL, 255, 0) == kvImageRoiLargerThanInputBuffer);

    vImage_Buffer bad_src_rb = make_buf(src_bytes, 4, 2, 4);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&bad_src_rb, &dest, &info, NULL, 255, 0) == kvImageInvalidRowBytes);

    vImage_Buffer bad_dst_rb = make_buf(dst_bytes, 4, 2, 8);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &bad_dst_rb, &info, NULL, 255, 0) == kvImageInvalidRowBytes);

    vImage_Buffer empty_dst = make_buf(NULL, 0, 2, 0);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&src, &empty_dst, &info, NULL, 255, 0) == kvImageNoError);
}

static void test_bt601_and_bt709_conversion(void) {
    vImage_YpCbCrPixelRange video = { 16, 128, 235, 240, 255, 0, 255, 0 };
    vImage_YpCbCrPixelRange full = { 0, 128, 255, 255, 255, 0, 255, 1 };

    vImage_YpCbCrToARGB info601v, info601f, info709v;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, &info601v, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNoError);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &full, &info601f, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNoError);
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2, &video, &info709v, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNoError);

    /* 4x2 image: row 0 = black/white pair + mid-gray/saturated pair, row 1 = chroma test pairs */
    uint8_t src_bytes[2 * 8] = {
        16, 128, 235, 128,   128, 90, 200, 240,
        81,  90, 145, 240,    41, 240, 180, 110
    };
    uint8_t dst601v[2 * 16];
    uint8_t dst709v[2 * 16];
    uint8_t dst601f[2 * 16];

    vImage_Buffer s = make_buf(src_bytes, 4, 2, 8);
    vImage_Buffer d601v = make_buf(dst601v, 4, 2, 16);
    vImage_Buffer d709v = make_buf(dst709v, 4, 2, 16);
    vImage_Buffer d601f = make_buf(dst601f, 4, 2, 16);

    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s, &d601v, &info601v, NULL, 0xAB, 0) == kvImageNoError);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s, &d709v, &info709v, NULL, 0xCD, 0) == kvImageNoError);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s, &d601f, &info601f, NULL, 0xFF, 0) == kvImageNoError);

    /* Video range black (16, 128, 128) and white (235, 128, 128) */
    CHECK(dst601v[0] == 0xAB && dst601v[1] == 0 && dst601v[2] == 0 && dst601v[3] == 0);
    CHECK(dst601v[4] == 0xAB && dst601v[5] == 255 && dst601v[6] == 255 && dst601v[7] == 255);

    /* Compare all pixels against reference formulas */
    for (int y = 0; y < 2; y++) {
        for (int p = 0; p < 2; p++) {
            const uint8_t *blk = src_bytes + y * 8 + p * 4;
            uint8_t exp601v[2][4], exp709v[2][4], exp601f[2][4];
            ref_ypcbcr_pixel(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, blk[0], blk[1], blk[3], 0xAB, exp601v[0]);
            ref_ypcbcr_pixel(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &video, blk[2], blk[1], blk[3], 0xAB, exp601v[1]);
            ref_ypcbcr_pixel(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2, &video, blk[0], blk[1], blk[3], 0xCD, exp709v[0]);
            ref_ypcbcr_pixel(kvImage_YpCbCrToARGBMatrix_ITU_R_709_2, &video, blk[2], blk[1], blk[3], 0xCD, exp709v[1]);
            ref_ypcbcr_pixel(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &full, blk[0], blk[1], blk[3], 0xFF, exp601f[0]);
            ref_ypcbcr_pixel(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &full, blk[2], blk[1], blk[3], 0xFF, exp601f[1]);

            for (int k = 0; k < 2; k++) {
                const uint8_t *got601v = dst601v + y * 16 + (p * 2 + k) * 4;
                const uint8_t *got709v = dst709v + y * 16 + (p * 2 + k) * 4;
                const uint8_t *got601f = dst601f + y * 16 + (p * 2 + k) * 4;
                CHECK(got601v[0] == exp601v[k][0] && abs((int)got601v[1] - exp601v[k][1]) <= 1 &&
                      abs((int)got601v[2] - exp601v[k][2]) <= 1 && abs((int)got601v[3] - exp601v[k][3]) <= 1);
                CHECK(got709v[0] == exp709v[k][0] && abs((int)got709v[1] - exp709v[k][1]) <= 1 &&
                      abs((int)got709v[2] - exp709v[k][2]) <= 1 && abs((int)got709v[3] - exp709v[k][3]) <= 1);
                CHECK(got601f[0] == exp601f[k][0] && abs((int)got601f[1] - exp601f[k][1]) <= 1 &&
                      abs((int)got601f[2] - exp601f[k][2]) <= 1 && abs((int)got601f[3] - exp601f[k][3]) <= 1);
            }
        }
    }

    /* BT.601 and BT.709 must produce distinct RGB values on saturated chroma pixels */
    CHECK(memcmp(dst601v + 8, dst709v + 8, 8) != 0);

    /* Full range black (0,128,128) and white (255,128,128) */
    uint8_t fr_src[4] = { 0, 128, 255, 128 };
    uint8_t fr_dst[8];
    vImage_Buffer fs = make_buf(fr_src, 2, 1, 4);
    vImage_Buffer fd = make_buf(fr_dst, 2, 1, 8);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&fs, &fd, &info601f, NULL, 0x77, 0) == kvImageNoError);
    CHECK(fr_dst[0] == 0x77 && fr_dst[1] == 0 && fr_dst[2] == 0 && fr_dst[3] == 0);
    CHECK(fr_dst[4] == 0x77 && fr_dst[5] == 255 && fr_dst[6] == 255 && fr_dst[7] == 255);
}

static void test_permute_clamping_overlap_and_odd_width(void) {
    vImage_YpCbCrPixelRange clamped_range = { 16, 128, 235, 240, 235, 16, 240, 16 };
    vImage_YpCbCrToARGB info;
    CHECK(vImageConvert_YpCbCrToARGB_GenerateConversion(kvImage_YpCbCrToARGBMatrix_ITU_R_601_4, &clamped_range, &info, kvImage422YpCbYpCr8, kvImageARGB8888, 0) == kvImageNoError);

    /* permuteMap variants on a 2x1 buffer */
    uint8_t src_px[4] = { 100, 80, 180, 200 };
    uint8_t argb[8], argb_explicit[8], bgra[8], rgba[8];
    vImage_Buffer s = make_buf(src_px, 2, 1, 4);

    const uint8_t map_argb[4] = { 0, 1, 2, 3 };
    const uint8_t map_bgra[4] = { 3, 2, 1, 0 };
    const uint8_t map_rgba[4] = { 1, 2, 3, 0 };

    vImage_Buffer d_null = make_buf(argb, 2, 1, 8);
    vImage_Buffer d_argb = make_buf(argb_explicit, 2, 1, 8);
    vImage_Buffer d_bgra = make_buf(bgra, 2, 1, 8);
    vImage_Buffer d_rgba = make_buf(rgba, 2, 1, 8);

    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s, &d_null, &info, NULL, 0x5A, 0) == kvImageNoError);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s, &d_argb, &info, map_argb, 0x5A, 0) == kvImageNoError);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s, &d_bgra, &info, map_bgra, 0x5A, 0) == kvImageNoError);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s, &d_rgba, &info, map_rgba, 0x5A, 0) == kvImageNoError);

    CHECK(memcmp(argb, argb_explicit, 8) == 0);
    for (int p = 0; p < 2; p++) {
        uint8_t A = argb[p * 4 + 0];
        uint8_t R = argb[p * 4 + 1];
        uint8_t G = argb[p * 4 + 2];
        uint8_t B = argb[p * 4 + 3];
        CHECK(A == 0x5A);
        CHECK(bgra[p * 4 + 0] == B && bgra[p * 4 + 1] == G && bgra[p * 4 + 2] == R && bgra[p * 4 + 3] == A);
        CHECK(rgba[p * 4 + 0] == R && rgba[p * 4 + 1] == G && rgba[p * 4 + 2] == B && rgba[p * 4 + 3] == A);
    }

    /* Clamping: out-of-range inputs (0, 255) must match clamped inputs (16, 235, 240) */
    uint8_t out_of_range[4] = { 0, 0, 255, 255 };
    uint8_t at_limits[4] = { 16, 16, 235, 240 };
    uint8_t dst_oor[8], dst_lim[8];
    vImage_Buffer s_oor = make_buf(out_of_range, 2, 1, 4);
    vImage_Buffer s_lim = make_buf(at_limits, 2, 1, 4);
    vImage_Buffer d_oor = make_buf(dst_oor, 2, 1, 8);
    vImage_Buffer d_lim = make_buf(dst_lim, 2, 1, 8);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s_oor, &d_oor, &info, NULL, 255, 0) == kvImageNoError);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s_lim, &d_lim, &info, NULL, 255, 0) == kvImageNoError);
    CHECK(memcmp(dst_oor, dst_lim, 8) == 0);

    /* Overlap (src->data == dest->data) on a 4x2 buffer */
    uint8_t shared[2 * 16];
    uint8_t ref_shared[2 * 16];
    memset(shared, 0, sizeof(shared));
    uint8_t seed[2 * 8] = {
        16, 128, 235, 128,  100, 90, 150, 200,
        50, 160, 210,  70,  180, 60, 220, 190
    };
    memcpy(shared, seed, 8);
    memcpy(shared + 16, seed + 8, 8);

    vImage_Buffer s_ref = make_buf(seed, 4, 2, 8);
    vImage_Buffer d_ref = make_buf(ref_shared, 4, 2, 16);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s_ref, &d_ref, &info, NULL, 0xFE, 0) == kvImageNoError);

    vImage_Buffer s_ovl = make_buf(shared, 4, 2, 16);
    vImage_Buffer d_ovl = make_buf(shared, 4, 2, 16);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s_ovl, &d_ovl, &info, NULL, 0xFE, 0) == kvImageNoError);
    CHECK(memcmp(shared, ref_shared, sizeof(shared)) == 0);

    /* Partial pointer overlap (dest->data != src->data, overlapping spans) */
    uint8_t partial_buf[40];
    memset(partial_buf, 0xAA, sizeof(partial_buf));
    memcpy(partial_buf, seed, 8);
    memcpy(partial_buf + 8, seed + 8, 8);
    vImage_Buffer s_part = make_buf(partial_buf, 4, 2, 8);
    vImage_Buffer d_part = make_buf(partial_buf + 4, 4, 2, 16);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s_part, &d_part, &info, NULL, 0xFE, 0) == kvImageNoError);
    CHECK(memcmp(partial_buf + 4, ref_shared, sizeof(ref_shared)) == 0);

    /* Width == 1 (1x2) with trailing guard bytes */
    uint8_t w1_src[2 * 4] = {
        16, 128, 200, 128,
        235, 128, 50, 128
    };
    uint8_t w1_dst[2 * 8];
    memset(w1_dst, 0xDD, sizeof(w1_dst));
    vImage_Buffer s_w1 = make_buf(w1_src, 1, 2, 4);
    vImage_Buffer d_w1 = make_buf(w1_dst, 1, 2, 8);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s_w1, &d_w1, &info, NULL, 0xEE, 0) == kvImageNoError);
    CHECK(w1_dst[0] == 0xEE && w1_dst[1] == 0 && w1_dst[2] == 0 && w1_dst[3] == 0);
    CHECK(w1_dst[4] == 0xDD && w1_dst[5] == 0xDD && w1_dst[6] == 0xDD && w1_dst[7] == 0xDD);
    CHECK(w1_dst[8] == 0xEE && w1_dst[9] == 255 && w1_dst[10] == 255 && w1_dst[11] == 255);
    CHECK(w1_dst[12] == 0xDD && w1_dst[13] == 0xDD && w1_dst[14] == 0xDD && w1_dst[15] == 0xDD);

    /* Odd width (3x1) with trailing guard bytes */
    uint8_t odd_src[8] = { 16, 128, 235, 128, 128, 128, 255, 128 };
    uint8_t odd_dst[16];
    memset(odd_dst, 0xCC, sizeof(odd_dst));
    vImage_Buffer s_odd = make_buf(odd_src, 3, 1, 8);
    vImage_Buffer d_odd = make_buf(odd_dst, 3, 1, 16);
    CHECK(vImageConvert_422YpCbYpCr8ToARGB8888(&s_odd, &d_odd, &info, NULL, 0xFF, 0) == kvImageNoError);
    CHECK(odd_dst[12] == 0xCC && odd_dst[13] == 0xCC && odd_dst[14] == 0xCC && odd_dst[15] == 0xCC);
    CHECK(odd_dst[1] == 0 && odd_dst[5] == 255 && abs((int)odd_dst[9] - 130) <= 1);
}

int main(void) {
    test_matrices_and_generate_validation();
    test_convert_errors();
    test_bt601_and_bt709_conversion();
    test_permute_clamping_overlap_and_odd_width();

    if (g_failures != 0) {
        fprintf(stderr, "%d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
