// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for vImageScale_Planar8, vImageConvolve_PlanarF, and
// vImageOverwriteChannels_ARGB8888 against the public vImage specification.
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

#define CHECK_NEAR(a, b, eps) do { \
    float _a = (a), _b = (b); \
    if (!(fabsf(_a - _b) <= (eps))) { \
        printf("FAIL line %d: |%.6f - %.6f| > %.6f\n", __LINE__, _a, _b, (float)(eps)); \
        g_failures++; \
    } \
} while (0)

static const vImage_Buffer *null_buf(void) {
    const vImage_Buffer *volatile p = NULL;
    return p;
}

static void test_scale_planar8(void) {
    uint8_t dummy[16] = {0};
    vImage_Buffer valid = { dummy, 4, 4, 4 };
    vImage_Buffer no_data = { NULL, 4, 4, 4 };
    vImage_Buffer zero_w = { dummy, 4, 0, 4 };
    vImage_Buffer zero_h = { dummy, 0, 4, 4 };
    vImage_Buffer bad_rb = { dummy, 4, 4, 3 };

    CHECK(vImageScale_Planar8(null_buf(), &valid, NULL, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageScale_Planar8(&valid, null_buf(), NULL, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageScale_Planar8(&no_data, &valid, NULL, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageScale_Planar8(&valid, &no_data, NULL, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageScale_Planar8(&zero_w, &valid, NULL, kvImageNoFlags) == kvImageInvalidParameter);
    CHECK(vImageScale_Planar8(&valid, &zero_h, NULL, kvImageNoFlags) == kvImageInvalidParameter);
    CHECK(vImageScale_Planar8(&bad_rb, &valid, NULL, kvImageNoFlags) == kvImageInvalidRowBytes);
    CHECK(vImageScale_Planar8(&valid, &bad_rb, NULL, kvImageNoFlags) == kvImageInvalidRowBytes);
    CHECK(vImageScale_Planar8(&valid, &valid, NULL, 0x10000u) == kvImageUnknownFlagsBit);

    vImage_Error temp_sz = vImageScale_Planar8(&no_data, &no_data, NULL, kvImageGetTempBufferSize);
    CHECK(temp_sz >= 0);

    // 1:1 copy with row padding untouched
    uint8_t s1[3 * 8];
    uint8_t d1[3 * 8];
    for (size_t i = 0; i < sizeof(s1); i++)
        s1[i] = (uint8_t)(10 + i);
    memset(d1, 0xAA, sizeof(d1));
    vImage_Buffer b_s1 = { s1, 3, 5, 8 };
    vImage_Buffer b_d1 = { d1, 3, 5, 8 };
    CHECK(vImageScale_Planar8(&b_s1, &b_d1, NULL, kvImageDoNotTile | kvImageNoAllocate) == kvImageNoError);
    for (size_t y = 0; y < 3; y++) {
        CHECK(memcmp(d1 + y * 8, s1 + y * 8, 5) == 0);
        CHECK(d1[y * 8 + 5] == 0xAA && d1[y * 8 + 7] == 0xAA);
    }

    // 2x1 -> 4x1 upscale ramp: [0, 100] -> [0, 25, 75, 100]
    uint8_t two[2] = { 0, 100 };
    uint8_t four[4] = { 0 };
    vImage_Buffer b_two = { two, 1, 2, 2 };
    vImage_Buffer b_four = { four, 1, 4, 4 };
    CHECK(vImageScale_Planar8(&b_two, &b_four, NULL, kvImageEdgeExtend) == kvImageNoError);
    CHECK(four[0] == 0 && four[1] == 25 && four[2] == 75 && four[3] == 100);

    // 4x1 -> 2x1 downscale: [0, 25, 75, 100] -> [13, 88] (12.5 -> 13, 87.5 -> 88)
    uint8_t down[2] = { 0 };
    vImage_Buffer b_down = { down, 1, 2, 2 };
    CHECK(vImageScale_Planar8(&b_four, &b_down, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(down[0] == 13 && down[1] == 88);

    // 2D bilinear gradient 2x2 -> 4x4 with row padding
    uint8_t g2[2 * 2] = {
        0, 100,
        200, 255
    };
    uint8_t g4[4 * 6];
    memset(g4, 0x5A, sizeof(g4));
    vImage_Buffer b_g2 = { g2, 2, 2, 2 };
    vImage_Buffer b_g4 = { g4, 4, 4, 6 };
    CHECK(vImageScale_Planar8(&b_g2, &b_g4, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(g4[0 * 6 + 0] == 0);
    CHECK(g4[0 * 6 + 3] == 100);
    CHECK(g4[3 * 6 + 0] == 200);
    CHECK(g4[3 * 6 + 3] == 255);
    CHECK(g4[1 * 6 + 4] == 0x5A && g4[3 * 6 + 5] == 0x5A);

    // In-place scale 4x1 -> 2x1 and 2x1 -> 4x1
    uint8_t ip[4] = { 0, 25, 75, 100 };
    vImage_Buffer b_ips = { ip, 1, 4, 4 };
    vImage_Buffer b_ipd = { ip, 1, 2, 2 };
    CHECK(vImageScale_Planar8(&b_ips, &b_ipd, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(ip[0] == 13 && ip[1] == 88);

    uint8_t up_ip[4] = { 0, 100, 0, 0 };
    vImage_Buffer b_up_ips = { up_ip, 1, 2, 2 };
    vImage_Buffer b_up_ipd = { up_ip, 1, 4, 4 };
    CHECK(vImageScale_Planar8(&b_up_ips, &b_up_ipd, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(up_ip[0] == 0 && up_ip[1] == 25 && up_ip[2] == 75 && up_ip[3] == 100);

    // Overlapping 1:1 copy shifted +1 row down
    uint8_t ov[4 * 4];
    for (int y = 0; y < 4; y++)
        memset(ov + y * 4, 10 + y, 4);
    vImage_Buffer b_ov_s = { ov, 3, 4, 4 };
    vImage_Buffer b_ov_d = { ov + 4, 3, 4, 4 };
    CHECK(vImageScale_Planar8(&b_ov_s, &b_ov_d, NULL, kvImageNoFlags) == kvImageNoError);
    for (int y = 0; y < 3; y++)
        for (int x = 0; x < 4; x++)
            CHECK(ov[(y + 1) * 4 + x] == (uint8_t)(10 + y));
}

static void test_convolve_planarf(void) {
    float dummy_src[16] = {0};
    float dummy_dst[16] = {0};
    float k_ident[9] = {
        0, 0, 0,
        0, 1, 0,
        0, 0, 0
    };
    vImage_Buffer valid_s = { dummy_src, 4, 4, 4 * sizeof(float) };
    vImage_Buffer valid_d = { dummy_dst, 4, 4, 4 * sizeof(float) };
    vImage_Buffer no_data = { NULL, 4, 4, 4 * sizeof(float) };
    vImage_Buffer too_big = { dummy_dst, 5, 4, 4 * sizeof(float) };
    vImage_Buffer bad_rb = { dummy_dst, 4, 4, 3 * sizeof(float) };
    const float *volatile null_k = NULL;

    CHECK(vImageConvolve_PlanarF(null_buf(), &valid_d, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNullPointerArgument);
    CHECK(vImageConvolve_PlanarF(&valid_s, null_buf(), NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNullPointerArgument);
    CHECK(vImageConvolve_PlanarF(&valid_s, &valid_d, NULL, 0, 0, null_k, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNullPointerArgument);
    CHECK(vImageConvolve_PlanarF(&no_data, &valid_d, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNullPointerArgument);
    CHECK(vImageConvolve_PlanarF(&valid_s, &no_data, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNullPointerArgument);
    CHECK(vImageConvolve_PlanarF(&valid_s, &valid_d, NULL, 0, 0, k_ident, 2, 3, 0.0f, kvImageEdgeExtend) == kvImageInvalidKernelSize);
    CHECK(vImageConvolve_PlanarF(&valid_s, &valid_d, NULL, 0, 0, k_ident, 3, 0, 0.0f, kvImageEdgeExtend) == kvImageInvalidKernelSize);
    CHECK(vImageConvolve_PlanarF(&valid_s, &valid_d, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageNoFlags) == kvImageInvalidEdgeStyle);
    CHECK(vImageConvolve_PlanarF(&valid_s, &valid_d, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend | kvImageBackgroundColorFill) == kvImageInvalidEdgeStyle);
    CHECK(vImageConvolve_PlanarF(&valid_s, &too_big, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImageConvolve_PlanarF(&valid_s, &valid_d, NULL, 1, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageInvalidOffset_X);
    CHECK(vImageConvolve_PlanarF(&valid_s, &valid_d, NULL, 0, 1, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageInvalidOffset_Y);
    CHECK(vImageConvolve_PlanarF(&valid_s, &bad_rb, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageInvalidRowBytes);
    CHECK(vImageConvolve_PlanarF(&no_data, &no_data, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageGetTempBufferSize | kvImageEdgeExtend) >= 0);

    // 4x4 input with row padding (stride = 5 floats)
    float src_data[4 * 5];
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++)
            src_data[y * 5 + x] = (float)(y * 10 + x + 1);
        src_data[y * 5 + 4] = -999.0f;
    }
    float out_data[4 * 5];
    for (size_t i = 0; i < 20; i++)
        out_data[i] = -777.0f;

    vImage_Buffer s = { src_data, 4, 4, 5 * sizeof(float) };
    vImage_Buffer d = { out_data, 4, 4, 5 * sizeof(float) };

    // Identity kernel preserves input exactly and leaves row padding untouched
    CHECK(vImageConvolve_PlanarF(&s, &d, NULL, 0, 0, k_ident, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNoError);
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++)
            CHECK_NEAR(out_data[y * 5 + x], src_data[y * 5 + x], 1e-6f);
        CHECK_NEAR(out_data[y * 5 + 4], -777.0f, 1e-6f);
    }

    // 3x3 box-blur / averaging kernel
    float k_box[9];
    for (int i = 0; i < 9; i++)
        k_box[i] = 1.0f / 9.0f;

    // BackgroundColorFill: corner (0,0) has 4 in-bounds [1,2,11,12]=26 and 5 bg=9.0 -> (26 + 45)/9
    CHECK(vImageConvolve_PlanarF(&s, &d, NULL, 0, 0, k_box, 3, 3, 9.0f, kvImageBackgroundColorFill) == kvImageNoError);
    CHECK_NEAR(out_data[0 * 5 + 0], (1.0f + 2.0f + 11.0f + 12.0f + 5.0f * 9.0f) / 9.0f, 1e-5f);
    // Interior (1,1) uses 9 real pixels: [1,2,3, 11,12,13, 21,22,23] = 108 / 9 = 12.0
    CHECK_NEAR(out_data[1 * 5 + 1], 12.0f, 1e-5f);

    // EdgeExtend: corner (0,0) replicates [1,1,2, 1,1,2, 11,11,12] = 42 / 9
    CHECK(vImageConvolve_PlanarF(&s, &d, NULL, 0, 0, k_box, 3, 3, 9.0f, kvImageEdgeExtend) == kvImageNoError);
    CHECK_NEAR(out_data[0 * 5 + 0], (1.0f * 4.0f + 2.0f * 2.0f + 11.0f * 2.0f + 12.0f) / 9.0f, 1e-5f);
    CHECK_NEAR(out_data[1 * 5 + 1], 12.0f, 1e-5f);

    // TruncateKernel: corner (0,0) averages only 4 in-bounds pixels [1,2,11,12] = 26 / 4 = 6.5
    CHECK(vImageConvolve_PlanarF(&s, &d, NULL, 0, 0, k_box, 3, 3, 9.0f, kvImageTruncateKernel) == kvImageNoError);
    CHECK_NEAR(out_data[0 * 5 + 0], (1.0f + 2.0f + 11.0f + 12.0f) / 4.0f, 1e-5f);
    CHECK_NEAR(out_data[0 * 5 + 1], (1.0f + 2.0f + 3.0f + 11.0f + 12.0f + 13.0f) / 6.0f, 1e-5f);
    CHECK_NEAR(out_data[1 * 5 + 1], 12.0f, 1e-5f);

    // TruncateKernel with full_sum != 1.0 (sum = 18.0): corner (0,0) = 52 * (18 / 8) = 117.0
    float k_box2[9];
    for (int i = 0; i < 9; i++)
        k_box2[i] = 2.0f;
    CHECK(vImageConvolve_PlanarF(&s, &d, NULL, 0, 0, k_box2, 3, 3, 0.0f, kvImageTruncateKernel) == kvImageNoError);
    CHECK_NEAR(out_data[0 * 5 + 0], 117.0f, 1e-4f);
    CHECK_NEAR(out_data[1 * 5 + 1], 216.0f, 1e-4f);

    // TruncateKernel with full_sum == 0.0: zero-sum edge kernel gives 0.0 on edges, exact diff inside
    float k_zero[9] = {
        -1.0f, 0.0f, 1.0f,
        -1.0f, 0.0f, 1.0f,
        -1.0f, 0.0f, 1.0f
    };
    CHECK(vImageConvolve_PlanarF(&s, &d, NULL, 0, 0, k_zero, 3, 3, 0.0f, kvImageTruncateKernel) == kvImageNoError);
    CHECK_NEAR(out_data[0 * 5 + 0], 0.0f, 1e-6f);
    CHECK_NEAR(out_data[1 * 5 + 1], 6.0f, 1e-5f);

    // CopyInPlace: border copied from src, interior convolved
    CHECK(vImageConvolve_PlanarF(&s, &d, NULL, 0, 0, k_box, 3, 3, 9.0f, kvImageCopyInPlace) == kvImageNoError);
    CHECK_NEAR(out_data[0 * 5 + 0], 1.0f, 1e-5f);
    CHECK_NEAR(out_data[0 * 5 + 1], 2.0f, 1e-5f);
    CHECK_NEAR(out_data[3 * 5 + 3], 34.0f, 1e-5f);
    CHECK_NEAR(out_data[1 * 5 + 1], 12.0f, 1e-5f);
    CHECK_NEAR(out_data[2 * 5 + 2], 23.0f, 1e-5f);

    // In-place src->data == dest->data must match out-of-place EdgeExtend
    float inplace[4 * 5];
    memcpy(inplace, src_data, sizeof(inplace));
    vImage_Buffer b_in = { inplace, 4, 4, 5 * sizeof(float) };
    float ref[4 * 5];
    vImage_Buffer b_ref = { ref, 4, 4, 5 * sizeof(float) };
    CHECK(vImageConvolve_PlanarF(&s, &b_ref, NULL, 0, 0, k_box, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNoError);
    CHECK(vImageConvolve_PlanarF(&b_in, &b_in, NULL, 0, 0, k_box, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNoError);
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++)
            CHECK_NEAR(inplace[y * 5 + x], ref[y * 5 + x], 1e-6f);

    // Non-zero ROI offset (2x2 ROI at offset (1,1)) uses real neighbors outside ROI
    float roi_out[2 * 2] = {0};
    vImage_Buffer b_roi = { roi_out, 2, 2, 2 * sizeof(float) };
    CHECK(vImageConvolve_PlanarF(&s, &b_roi, NULL, 1, 1, k_box, 3, 3, 0.0f, kvImageEdgeExtend) == kvImageNoError);
    CHECK_NEAR(roi_out[0], ref[1 * 5 + 1], 1e-6f);
    CHECK_NEAR(roi_out[1], ref[1 * 5 + 2], 1e-6f);
    CHECK_NEAR(roi_out[2], ref[2 * 5 + 1], 1e-6f);
    CHECK_NEAR(roi_out[3], ref[2 * 5 + 2], 1e-6f);
}

static void test_overwrite_channels_argb8888(void) {
    uint8_t p[16] = {0};
    vImage_Buffer v_planar = { p, 2, 2, 2 };
    vImage_Buffer v_argb = { p, 2, 2, 8 };
    vImage_Buffer v_big = { p, 3, 2, 8 };
    vImage_Buffer v_wide = { p, 2, 3, 12 };
    vImage_Buffer v_no_data = { NULL, 2, 2, 8 };
    vImage_Buffer v_bad_p_rb = { p, 2, 2, 1 };
    vImage_Buffer v_bad_a_rb = { p, 2, 2, 7 };

    CHECK(vImageOverwriteChannels_ARGB8888(null_buf(), &v_argb, &v_argb, 0xF, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_planar, null_buf(), &v_argb, 0xF, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_planar, &v_argb, null_buf(), 0xF, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_no_data, &v_argb, &v_argb, 0xF, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_planar, &v_no_data, &v_argb, 0xF, kvImageNoFlags) == kvImageNullPointerArgument);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_planar, &v_argb, &v_no_data, 0xF, kvImageNoFlags) == kvImageNullPointerArgument);
    vImage_Buffer v_small_pw = { p, 2, 1, 1 };
    vImage_Buffer v_small_ph = { p, 1, 2, 2 };
    CHECK(vImageOverwriteChannels_ARGB8888(&v_small_pw, &v_argb, &v_argb, 0xF, kvImageNoFlags) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_small_ph, &v_argb, &v_argb, 0xF, kvImageNoFlags) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_planar, &v_argb, &v_big, 0xF, kvImageNoFlags) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_planar, &v_argb, &v_wide, 0xF, kvImageNoFlags) == kvImageRoiLargerThanInputBuffer);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_bad_p_rb, &v_argb, &v_argb, 0xF, kvImageNoFlags) == kvImageInvalidRowBytes);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_planar, &v_bad_a_rb, &v_argb, 0xF, kvImageNoFlags) == kvImageInvalidRowBytes);
    CHECK(vImageOverwriteChannels_ARGB8888(&v_planar, &v_argb, &v_bad_a_rb, 0xF, kvImageNoFlags) == kvImageInvalidRowBytes);

    // 3x2 image with row padding
    uint8_t planar[2 * 5];
    uint8_t orig[2 * 16];
    uint8_t dst[2 * 16];
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 3; x++) {
            planar[y * 5 + x] = (uint8_t)(200 + y * 10 + x);
            orig[y * 16 + x * 4 + 0] = (uint8_t)(10 + y * 10 + x);
            orig[y * 16 + x * 4 + 1] = (uint8_t)(20 + y * 10 + x);
            orig[y * 16 + x * 4 + 2] = (uint8_t)(30 + y * 10 + x);
            orig[y * 16 + x * 4 + 3] = (uint8_t)(40 + y * 10 + x);
        }
    }

    vImage_Buffer b_new = { planar, 2, 3, 5 };
    vImage_Buffer b_orig = { orig, 2, 3, 16 };
    vImage_Buffer b_dst = { dst, 2, 3, 16 };

    const uint8_t masks[] = { 0x8, 0x4, 0x2, 0x1, 0xF, 0x0, 0xA };
    for (size_t m = 0; m < sizeof(masks); m++) {
        uint8_t mask = masks[m];
        memset(dst, 0xCC, sizeof(dst));
        CHECK(vImageOverwriteChannels_ARGB8888(&b_new, &b_orig, &b_dst, mask, kvImageDoNotTile) == kvImageNoError);
        for (int y = 0; y < 2; y++) {
            for (int x = 0; x < 3; x++) {
                uint8_t pv = planar[y * 5 + x];
                const uint8_t *o = &orig[y * 16 + x * 4];
                const uint8_t *d = &dst[y * 16 + x * 4];
                CHECK(d[0] == ((mask & 0x8) ? pv : o[0]));
                CHECK(d[1] == ((mask & 0x4) ? pv : o[1]));
                CHECK(d[2] == ((mask & 0x2) ? pv : o[2]));
                CHECK(d[3] == ((mask & 0x1) ? pv : o[3]));
            }
            CHECK(dst[y * 16 + 12] == 0xCC && dst[y * 16 + 15] == 0xCC);
        }
    }

    // In-place origSrc->data == dest->data
    uint8_t inplace[2 * 16];
    memcpy(inplace, orig, sizeof(inplace));
    vImage_Buffer b_inplace = { inplace, 2, 3, 16 };
    CHECK(vImageOverwriteChannels_ARGB8888(&b_new, &b_inplace, &b_inplace, 0x5, kvImageNoFlags) == kvImageNoError);
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 3; x++) {
            uint8_t pv = planar[y * 5 + x];
            const uint8_t *o = &orig[y * 16 + x * 4];
            const uint8_t *d = &inplace[y * 16 + x * 4];
            CHECK(d[0] == o[0]);
            CHECK(d[1] == pv);
            CHECK(d[2] == o[2]);
            CHECK(d[3] == pv);
        }
    }

    // Aliasing newSrc->data == dest->data with differing rowBytes (5 vs 16)
    uint8_t shared[2 * 16];
    memset(shared, 0x77, sizeof(shared));
    for (int y = 0; y < 2; y++)
        memcpy(shared + y * 5, planar + y * 5, 3);
    vImage_Buffer b_sh_new = { shared, 2, 3, 5 };
    vImage_Buffer b_sh_dst = { shared, 2, 3, 16 };
    CHECK(vImageOverwriteChannels_ARGB8888(&b_sh_new, &b_orig, &b_sh_dst, 0xA, kvImageNoFlags) == kvImageNoError);
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 3; x++) {
            uint8_t pv = planar[y * 5 + x];
            const uint8_t *o = &orig[y * 16 + x * 4];
            const uint8_t *d = &shared[y * 16 + x * 4];
            CHECK(d[0] == pv);
            CHECK(d[1] == o[1]);
            CHECK(d[2] == pv);
            CHECK(d[3] == o[3]);
        }
    }

    // Overlapping origSrc shifted +1 row into dest
    uint8_t orig_ov[3 * 16];
    memcpy(orig_ov, orig, sizeof(orig));
    vImage_Buffer b_ov_orig = { orig_ov, 2, 3, 16 };
    vImage_Buffer b_ov_dst = { orig_ov + 16, 2, 3, 16 };
    CHECK(vImageOverwriteChannels_ARGB8888(&b_new, &b_ov_orig, &b_ov_dst, 0x8, kvImageNoFlags) == kvImageNoError);
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 3; x++) {
            const uint8_t *o = &orig[y * 16 + x * 4];
            const uint8_t *d = &orig_ov[(y + 1) * 16 + x * 4];
            CHECK(d[0] == planar[y * 5 + x]);
            CHECK(d[1] == o[1]);
            CHECK(d[2] == o[2]);
            CHECK(d[3] == o[3]);
        }
    }
}

int main(void) {
    test_scale_planar8();
    test_convolve_planarf();
    test_overwrite_channels_argb8888();

    if (g_failures) {
        printf("FAILED: %d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
