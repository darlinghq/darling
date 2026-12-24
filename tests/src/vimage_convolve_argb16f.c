// CFLAGS: -framework Accelerate
// vImageConvolve_ARGB16F and vImageConvolveWithBias_ARGB16F
#include <Accelerate/Accelerate.h>
#include <stdint.h>
#include <stdio.h>

static int failures;
#define CHECK(condition, ...) \
    do { if (!(condition)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// Every channel of the ARGB16F convolutions is what the Planar16F ones make of it.
static void test_argb16f(void) {
    enum { W = 9, H = 7 };
    static const float kernel[9] = { 0.3f, 0.1f, 0, 0.2f, 0.25f, 0.05f, 0, 0.1f, 0.4f };
    static const vImage_Flags edges[] = { kvImageCopyInPlace, kvImageTruncateKernel, kvImageBackgroundColorFill, kvImageEdgeExtend };
    static const Pixel_ARGB_16F back = { 0x3800, 0x3400, 0x3a00, 0x3c00 };
    uint16_t source[H * W * 4], plane[H * W], all[H * W * 4], one[H * W];
    uint32_t random = 5;
    for (int i = 0; i < H * W * 4; i++)
        source[i] = 0x1400 + ((random = random * 1664525u + 1013904223u) >> 16) % 0x2c00;
    vImage_Buffer s = { source, H, W, W * 8 }, d = { all, H, W, W * 8 }, p = { plane, H, W, W * 2 }, q = { one, H, W, W * 2 };
    for (int test = 0; test < 8; test++) {
        vImage_Flags flags = edges[test / 2];
        float bias = test % 2 ? 0.3f : 0;
        vImage_Error rc = test % 2 ? vImageConvolveWithBias_ARGB16F(&s, &d, NULL, 0, 0, kernel, 3, 3, bias, back, flags)
                                   : vImageConvolve_ARGB16F(&s, &d, NULL, 0, 0, kernel, 3, 3, back, flags);
        CHECK(rc == kvImageNoError, "ARGB16F test %d: %zd", test, rc);
        for (int c = 0; c < 4; c++) {
            int wrong = 0;
            for (int i = 0; i < H * W; i++)
                plane[i] = source[i * 4 + c];
            vImageConvolveWithBias_Planar16F(&p, &q, NULL, 0, 0, kernel, 3, 3, bias, back[c], flags);
            for (int i = 0; i < H * W; i++)
                wrong += all[i * 4 + c] != one[i];
            CHECK(!wrong, "ARGB16F test %d, channel %d: %d values", test, c, wrong);
        }
    }
    vImage_Error rc = vImageConvolve_ARGB16F(&s, &d, NULL, 0, 0, kernel, 3, 3, back, kvImageEdgeExtend | kvImageLeaveAlphaUnchanged);
    int wrong = 0;
    for (int i = 0; i < H * W; i++)
        wrong += all[i * 4] != source[i * 4];
    CHECK(rc == kvImageNoError && !wrong, "ARGB16F, alpha: %zd, %d values", rc, wrong);
}

int main(void) {
    test_argb16f();
    printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures != 0;
}
