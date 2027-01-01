// CFLAGS: -framework Accelerate -framework CoreGraphics -framework CoreFoundation
// The colour spaces vImage makes from primaries, a white point and a transfer function: their ICC profile is read
// back. Expected values: the colorants of the BT.709 primaries adapted to D50, as sRGB profiles have them, and the
// transfer function of BT.709.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(condition) \
    do { if (!(condition)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #condition); } } while (0)

static const vImageRGBPrimaries BT709 = { .red_x = 0.64f, .green_x = 0.3f, .blue_x = 0.15f, .white_x = 0.3127f,
    .red_y = 0.33f, .green_y = 0.6f, .blue_y = 0.06f, .white_y = 0.329f };
static const vImageTransferFunction CURVE = { .c0 = 1.099, .c1 = 1, .c2 = 0, .c3 = -0.099, .gamma = 0.45,
    .cutoff = 0.018, .c4 = 4.5, .c5 = 0 };

static uint32_t word(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static double fixed(const uint8_t *p) { return (int32_t)word(p) / 65536.0; }

// The data of a tag, or NULL if it is absent or outside the profile.
static const uint8_t *tag(CFDataRef profile, const char *name) {
    const uint8_t *p = CFDataGetBytePtr(profile);
    size_t size = (size_t)CFDataGetLength(profile);
    for (uint32_t i = 0; i < word(p + 128); i++) {
        const uint8_t *entry = p + 132 + 12 * i;
        if (!memcmp(entry, name, 4))
            return (size_t)word(entry + 4) + word(entry + 8) <= size ? p + word(entry + 4) : NULL;
    }
    return NULL;
}

static double decode(const uint8_t *para, double x) { // a parametric curve of type 4
    double v[7];
    for (int i = 0; i < 7; i++)
        v[i] = fixed(para + 12 + 4 * i); // g a b c d e f
    return x >= v[4] ? pow(v[1] * x + v[2], v[0]) + v[5] : v[3] * x + v[6];
}

static void check_curve(CFDataRef profile, const char *name, const vImageTransferFunction *tf) {
    const uint8_t *para = tag(profile, name);
    CHECK(para && !memcmp(para, "para", 4) && para[9] == 4);
    for (int i = 0; para && i <= 100; i++) {
        double r = i / 100.0;
        double coded = r >= tf->cutoff ? tf->c0 * pow(tf->c1 * r + tf->c2, tf->gamma) + tf->c3 : tf->c4 * r + tf->c5;
        double back = decode(para, coded);
        if (fabs(back - r) > 2e-4) {
            failures++;
            printf("FAIL %s: %g -> %g -> %g\n", name, r, coded, back);
        }
    }
}

static void test_rgb(void) {
    static const char *const names[3][2] = { { "rXYZ", "rTRC" }, { "gXYZ", "gTRC" }, { "bXYZ", "bTRC" } };
    static const double expected[3][3] = {
        { 0.4361, 0.2225, 0.0139 }, { 0.3851, 0.7169, 0.0971 }, { 0.1431, 0.0606, 0.7141 } };
    vImage_Error error = 1;
    CGColorSpaceRef space = vImageCreateRGBColorSpaceWithPrimariesAndTransferFunction(&BT709, &CURVE,
        kCGRenderingIntentDefault, kvImageNoFlags, &error);
    CHECK(space && error == kvImageNoError);
    if (!space)
        return;
    CHECK(CGColorSpaceGetModel(space) == kCGColorSpaceModelRGB && CGColorSpaceGetNumberOfComponents(space) == 3);
    CFDataRef profile = CGColorSpaceCopyICCData(space);
    CHECK(profile);
    if (profile) {
        CHECK(word(CFDataGetBytePtr(profile)) == (uint32_t)CFDataGetLength(profile));
        for (int c = 0; c < 3; c++) {
            const uint8_t *xyz = tag(profile, names[c][0]);
            CHECK(xyz && !memcmp(xyz, "XYZ ", 4));
            for (int i = 0; xyz && i < 3; i++)
                CHECK(fabs(fixed(xyz + 8 + 4 * i) - expected[c][i]) < 3e-4);
            check_curve(profile, names[c][1], &CURVE);
        }
        CFRelease(profile);
    }
    CGColorSpaceRelease(space);
}

static void test_gray(const vImageTransferFunction *tf) {
    static const vImageWhitePoint white = { 0.3127f, 0.329f };
    vImage_Error error = 1;
    CGColorSpaceRef space = vImageCreateMonochromeColorSpaceWithWhitePointAndTransferFunction(&white, tf,
        kCGRenderingIntentDefault, kvImageNoFlags, &error);
    CHECK(space && error == kvImageNoError);
    if (!space)
        return;
    CHECK(CGColorSpaceGetModel(space) == kCGColorSpaceModelMonochrome && CGColorSpaceGetNumberOfComponents(space) == 1);
    CFDataRef profile = CGColorSpaceCopyICCData(space);
    CHECK(profile);
    if (profile) {
        check_curve(profile, "kTRC", tf);
        CFRelease(profile);
    }
    CGColorSpaceRelease(space);
}

static void test_errors(void) {
    vImage_Error error = 0;
    vImageRGBPrimaries line = BT709;
    line.green_x = line.red_x, line.green_y = line.red_y;
    vImageTransferFunction flat = CURVE;
    flat.c4 = 0;
    vImageTransferFunction falling = CURVE, unknown = CURVE;
    falling.c4 = -4.5;
    unknown.cutoff = NAN;
#define MAKE(primaries, curve, flags) \
    vImageCreateRGBColorSpaceWithPrimariesAndTransferFunction(primaries, curve, kCGRenderingIntentDefault, flags, \
                                                              &error)
    CHECK(!MAKE(NULL, &CURVE, 0) && error == kvImageNullPointerArgument);
    CHECK(!MAKE(&BT709, &CURVE, kvImageDoNotTile) && error == kvImageUnknownFlagsBit);
    CHECK(!MAKE(&line, &CURVE, 0) && error == kvImageInvalidParameter);
    CHECK(!MAKE(&BT709, &flat, 0) && error == kvImageInvalidParameter);
    CHECK(!MAKE(&BT709, &falling, 0) && error == kvImageInvalidParameter);
    CHECK(!MAKE(&BT709, &unknown, 0) && error == kvImageInvalidParameter);
}

int main(void) {
    static const vImageTransferFunction power = { .c0 = 1, .c1 = 1, .gamma = 1 / 2.2 };
    // every constant matters, and the two parts meet at the cutoff
    const vImageTransferFunction full = { .c0 = 1.05, .c1 = 0.9, .c2 = 0.05, .c3 = -0.1, .gamma = 0.5, .cutoff = 0.02,
        .c4 = 4, .c5 = 1.05 * sqrt(0.068) - 0.18 };
    test_rgb();
    test_gray(&power);
    test_gray(&full);
    test_errors();
    printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures != 0;
}
