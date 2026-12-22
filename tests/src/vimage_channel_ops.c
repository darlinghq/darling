// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Tests for the vImage functions that move channels around, against reference loops written from the SDK's
// Conversion.h. What the header leaves open is in test_probed(). Marker: vimage_channel_ops_4d2b.
#include <Accelerate/Accelerate.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { W = 5, H = 3, PAD = 8, WORDS = 128 };

// An image with padded rows; the store beyond and between the rows is the guard.
typedef struct {
    uint32_t store[WORDS];
    vImage_Buffer b;
} Image;

static void init(Image *im, int width, int height, int pixelBytes, int seed) {
    uint8_t *bytes = (uint8_t *)im->store;
    for (size_t i = 0; i < sizeof(im->store); i++)
        bytes[i] = (uint8_t)(i * 37 + seed);
    im->b = (vImage_Buffer){ im->store, height, width, (size_t)width * pixelBytes + PAD };
}

static uint8_t *at(const Image *im, int x, int y, int pixelBytes) {
    return (uint8_t *)im->b.data + y * im->b.rowBytes + x * pixelBytes;
}

// Compares the whole store, padding and guard included.
#define SAME(a, b) CHECK(memcmp((a).store, (b).store, sizeof((a).store)) == 0)

// ---- reference loops

// dest[c] = bit (0x8 >> c) of mask ? fill[c] : src[map[c]]
static void ref_permute(Image *dest, const Image *src, int channels, int size, const uint8_t *map, int mask,
                        const void *fill) {
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            for (int c = 0; c < channels; c++) {
                const uint8_t *from = (mask & (0x8 >> c)) ? (const uint8_t *)fill + c * size
                                                         : at(src, x, y, channels * size) + map[c] * size;
                memcpy(at(dest, x, y, channels * size) + c * size, from, size);
            }
        }
    }
}

// dest[c] = bit (0x8 >> c) of mask ? newSrc[c], or the plane : origSrc[c]
static void ref_replace(Image *dest, const Image *newSrc, int planar, const Image *orig, int mask) {
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            for (int c = 0; c < 4; c++) {
                const uint8_t *from = !(mask & (0x8 >> c)) ? at(orig, x, y, 16) + c * 4
                                      : planar ? at(newSrc, x, y, 4) : at(newSrc, x, y, 16) + c * 4;
                memcpy(at(dest, x, y, 16) + c * 4, from, 4);
            }
        }
    }
}

static void ref_extract(Image *dest, const Image *src, int index, int size) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            memcpy(at(dest, x, y, size), at(src, x, y, 4 * size) + index * size, size);
}

static void ref_lookup(Image *dest, const Image *src, int channels, const Pixel_8 (*tables)[256]) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            for (int c = 0; c < channels; c++)
                at(dest, x, y, channels)[c] = tables[c][at(src, x, y, channels)[c]];
}

static void ref_fill(Image *dest, const void *color, int pixelBytes) {
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            memcpy(at(dest, x, y, pixelBytes), color, pixelBytes);
}

// ---- runners

// Out of place from a larger source, then in place, then in place into narrower rows.
#define RUN_UNARY(pixelBytes, reference, call) do { \
        Image s, d, e, before; \
        init(&s, W + 1, H + 1, pixelBytes, 1); \
        init(&d, W, H, pixelBytes, 2); \
        e = d; e.b.data = e.store; \
        { Image *dest = &e; const Image *src = &s; reference; } \
        { const vImage_Buffer *src = &s.b, *dest = &d.b; CHECK((call) == kvImageNoError); } \
        SAME(d, e); \
        for (int shrink = 0; shrink <= PAD; shrink += PAD) { \
            init(&s, W, H, pixelBytes, 3); \
            before = s; before.b.data = before.store; \
            e = s; e.b.data = e.store; e.b.rowBytes -= shrink; \
            d.b = s.b; d.b.data = s.store; d.b.rowBytes -= shrink; \
            { Image *dest = &e; const Image *src = &before; reference; } \
            { const vImage_Buffer *src = &s.b, *dest = &d.b; CHECK((call) == kvImageNoError); } \
            SAME(s, e); \
        } \
    } while (0)

// A destination wider or taller than the source.
#define RUN_TOO_SMALL(pixelBytes, destBytes, call) do { \
        Image s, d; \
        init(&d, W, H, destBytes, 2); \
        for (int tall = 0; tall < 2; tall++) { \
            init(&s, W - !tall, H - tall, pixelBytes, 1); \
            const vImage_Buffer *src = &s.b, *dest = &d.b; \
            CHECK((call) == kvImageRoiLargerThanInputBuffer); \
        } \
    } while (0)

#define RUN_FILL(pixelBytes, color, call) do { \
        Image d, e; \
        init(&d, W, H, pixelBytes, 4); \
        e = d; e.b.data = e.store; \
        ref_fill(&e, color, pixelBytes); \
        const vImage_Buffer *dest = &d.b; \
        CHECK((call) == kvImageNoError); \
        SAME(d, e); \
    } while (0)

// ---- tests

static const uint8_t maps[][4] = { { 0, 1, 2, 3 }, { 3, 2, 1, 0 }, { 1, 2, 3, 0 }, { 2, 2, 2, 2 } };
static const uint8_t identity[4] = { 0, 1, 2, 3 };

#define TEST_PERMUTE(T, size) do { \
        for (size_t m = 0; m < sizeof(maps) / sizeof(maps[0]); m++) { \
            RUN_UNARY(4 * size, ref_permute(dest, src, 4, size, maps[m], 0, NULL), \
                      vImagePermuteChannels_##T(src, dest, maps[m], kvImageNoFlags)); \
        } \
        const uint8_t bad[4] = { 0, 1, 2, 4 }; \
        Image im; init(&im, W, H, 4 * size, 1); \
        CHECK(vImagePermuteChannels_##T(&im.b, &im.b, bad, kvImageNoFlags) == kvImageInvalidParameter); \
        RUN_TOO_SMALL(4 * size, 4 * size, vImagePermuteChannels_##T(src, dest, identity, kvImageNoFlags)); \
    } while (0)

// Masked insert, overwrite with a pixel and with a scalar, for every mask.
#define TEST_INSERT(T, type, size, color) do { \
        const type bg = color; \
        for (int mask = 0; mask < 16; mask++) { \
            RUN_UNARY(4 * size, ref_permute(dest, src, 4, size, maps[1], mask, bg), \
                      vImagePermuteChannelsWithMaskedInsert_##T(src, dest, maps[1], mask, bg, kvImageDoNotTile)); \
            RUN_UNARY(4 * size, ref_permute(dest, src, 4, size, identity, mask, bg), \
                      vImageOverwriteChannelsWithPixel_##T(bg, src, dest, mask, kvImageNoFlags)); \
        } \
        Image im; init(&im, W, H, 4 * size, 1); \
        /* 16 is refused as the header says, except by the 16-bit function (G-XM40) */ \
        CHECK(vImageOverwriteChannelsWithPixel_##T(bg, &im.b, &im.b, 16, kvImageNoFlags) == \
              (size == 2 ? kvImageNoError : kvImageInvalidParameter)); \
        const uint8_t bad[4] = { 4, 1, 2, 3 }; \
        CHECK(vImagePermuteChannelsWithMaskedInsert_##T(&im.b, &im.b, bad, 0, bg, 0) == kvImageInvalidParameter); \
        CHECK(vImagePermuteChannelsWithMaskedInsert_##T(&im.b, &im.b, identity, 15, bg, kvImageGetTempBufferSize) == 0); \
        RUN_TOO_SMALL(4 * size, 4 * size, \
                      vImagePermuteChannelsWithMaskedInsert_##T(src, dest, identity, 1, bg, kvImageNoFlags)); \
        RUN_TOO_SMALL(4 * size, 4 * size, vImageOverwriteChannelsWithPixel_##T(bg, src, dest, 1, kvImageNoFlags)); \
    } while (0)

#define TEST_SCALAR(T, type, size, value) do { \
        const type splat[4] = { value, value, value, value }; \
        for (int mask = 0; mask < 16; mask++) { \
            RUN_UNARY(4 * size, ref_permute(dest, src, 4, size, identity, mask, splat), \
                      vImageOverwriteChannelsWithScalar_##T(value, src, dest, mask, kvImageNoFlags)); \
        } \
        Image im; init(&im, W, H, 4 * size, 1); \
        CHECK(vImageOverwriteChannelsWithScalar_##T(value, &im.b, &im.b, 16, 0) == kvImageInvalidParameter); \
        RUN_TOO_SMALL(4 * size, 4 * size, vImageOverwriteChannelsWithScalar_##T(value, src, dest, 1, 0)); \
    } while (0)

#define COLOR8 { 11, 22, 33, 44 }
#define COLOR16 { 0x1122, 0x3344, 0x5566, 0x7788 }
#define COLORF { 0.25f, -0.0f, 3.5f, -7.0f }

static void test_permute_and_insert(void) {
    { TEST_PERMUTE(ARGB8888, 1); }
    { TEST_PERMUTE(ARGB16U, 2); }
    { TEST_PERMUTE(ARGB16F, 2); }
    { TEST_PERMUTE(ARGBFFFF, 4); }
    { TEST_INSERT(ARGB8888, Pixel_8888, 1, COLOR8); }
    { TEST_INSERT(ARGB16U, Pixel_ARGB_16U, 2, COLOR16); }
    { TEST_INSERT(ARGBFFFF, Pixel_FFFF, 4, COLORF); }
    { TEST_SCALAR(ARGB8888, Pixel_8, 1, 200); }
    { TEST_SCALAR(ARGBFFFF, Pixel_F, 4, -1.5f); }
}

static void test_rgb888(void) {
    static const uint8_t rgb[][3] = { { 0, 1, 2 }, { 2, 1, 0 }, { 1, 1, 0 } };
    for (size_t m = 0; m < 3; m++) {
        RUN_UNARY(3, ref_permute(dest, src, 3, 1, rgb[m], 0, NULL),
                  vImagePermuteChannels_RGB888(src, dest, rgb[m], kvImageNoFlags));
    }
    RUN_UNARY(3, ref_permute(dest, src, 3, 1, rgb[0], 0, NULL),
              vImagePermuteChannels_RGB888(src, dest, NULL, kvImageNoFlags));
    RUN_TOO_SMALL(3, 3, vImagePermuteChannels_RGB888(src, dest, rgb[1], kvImageNoFlags));
    Image im; init(&im, W, H, 3, 1);
    CHECK(vImagePermuteChannels_RGB888(&im.b, &im.b, rgb[1], 0x40000000) == kvImageUnknownFlagsBit);
}

static void test_byte_swap(void) {
    static const uint8_t swapped[2] = { 1, 0 };
    RUN_UNARY(2, ref_permute(dest, src, 2, 1, swapped, 0, NULL),
              vImageByteSwap_Planar16U(src, dest, kvImageNoFlags));
    RUN_TOO_SMALL(2, 2, vImageByteSwap_Planar16U(src, dest, kvImageNoFlags));
    Image im, was; init(&im, W, H, 2, 1); was = im;
    CHECK(vImageByteSwap_Planar16U(&im.b, &im.b, 0x40000000) == kvImageUnknownFlagsBit);
    CHECK(vImageByteSwap_Planar16U(&im.b, &im.b, kvImageGetTempBufferSize) == 0);
    SAME(im, was);
}

#define TEST_EXTRACT(T, size) do { \
        for (int index = 0; index < 4; index++) { \
            Image s, d, e; \
            init(&s, W + 1, H + 1, 4 * size, 1); \
            init(&d, W, H, size, 2); \
            e = d; e.b.data = e.store; \
            ref_extract(&e, &s, index, size); \
            CHECK(vImageExtractChannel_##T(&s.b, &d.b, index, kvImagePrintDiagnosticsToConsole) == 0); \
            SAME(d, e); \
            /* in place: same start and rowBytes */ \
            init(&s, W, H, 4 * size, 3); \
            d = s; d.b.data = d.store; \
            e = s; e.b.data = e.store; \
            ref_extract(&e, &d, index, size); \
            vImage_Buffer plane = { s.store, H, W, s.b.rowBytes }; \
            s.b.data = s.store; \
            CHECK(vImageExtractChannel_##T(&s.b, &plane, index, kvImageNoFlags) == 0); \
            SAME(s, e); \
        } \
        Image im, was; init(&im, W, H, 4 * size, 1); was = im; \
        CHECK(vImageExtractChannel_##T(&im.b, &im.b, -1, 0) == kvImageInvalidParameter); \
        CHECK(vImageExtractChannel_##T(&im.b, &im.b, 4, 0) == kvImageInvalidParameter); \
        CHECK(vImageExtractChannel_##T(&im.b, &im.b, 0, 0x40000000) == kvImageUnknownFlagsBit); \
        CHECK(vImageExtractChannel_##T(&im.b, &im.b, 0, kvImageGetTempBufferSize) == 0); \
        SAME(im, was); \
        RUN_TOO_SMALL(4 * size, size, vImageExtractChannel_##T(src, dest, 0, kvImageNoFlags)); \
    } while (0)

// With dest as the planar newSrc this is the header's formula; Apple's library reads pixels it has already written
// there (G-XM40), which is not copied.
static void test_replace(void) {
    for (int planar = 0; planar < 2; planar++) {
        for (int mask = 0; mask < 16; mask++) {
            // alias: 0 none, 1 dest is origSrc, 2 dest is newSrc
            for (int alias = 0; alias < 3; alias++) {
                Image n, o, d, e, newWas, origWas;
                init(&n, W, H, planar ? 4 : 16, 5);
                init(&o, W, H, 16, 6);
                init(&d, W, H, 16, 7);
                newWas = n; newWas.b.data = newWas.store;
                origWas = o; origWas.b.data = origWas.store;
                Image *target = alias == 0 ? &d : alias == 1 ? &o : &n;
                vImage_Buffer out = { target->store, H, W, W * 16 + PAD };
                e = *target; e.b = out; e.b.data = e.store;
                ref_replace(&e, &newWas, planar, &origWas, mask);
                vImage_Error error = planar ? vImageOverwriteChannels_ARGBFFFF(&n.b, &o.b, &out, mask, kvImageDoNotTile)
                                            : vImageSelectChannels_ARGBFFFF(&n.b, &o.b, &out, mask, 0);
                CHECK(error == kvImageNoError);
                SAME(*target, e);
            }
        }
    }
    RUN_TOO_SMALL(16, 16, vImageOverwriteChannels_ARGBFFFF(dest, src, dest, 1, kvImageNoFlags));
    RUN_TOO_SMALL(16, 16, vImageSelectChannels_ARGBFFFF(dest, src, dest, 1, kvImageNoFlags));
    RUN_TOO_SMALL(16, 16, vImageSelectChannels_ARGBFFFF(src, dest, dest, 1, kvImageNoFlags));
}

static void test_lookup(void) {
    Pixel_8 tables[4][256];
    for (int c = 0; c < 4; c++)
        for (int i = 0; i < 256; i++)
            tables[c][i] = (Pixel_8)(255 - i + c * 17);
    RUN_UNARY(1, ref_lookup(dest, src, 1, (const Pixel_8 (*)[256])tables),
              vImageTableLookUp_Planar8(src, dest, tables[0], kvImageNoFlags));
    RUN_UNARY(4, ref_lookup(dest, src, 4, (const Pixel_8 (*)[256])tables),
              vImageTableLookUp_ARGB8888(src, dest, tables[0], tables[1], tables[2], tables[3], kvImageDoNotTile));
    RUN_TOO_SMALL(1, 1, vImageTableLookUp_Planar8(src, dest, tables[0], kvImageNoFlags));
    RUN_TOO_SMALL(4, 4, vImageTableLookUp_ARGB8888(src, dest, tables[0], tables[1], tables[2], tables[3], 0));
}

static void test_fills(void) {
    const Pixel_8888 argb8 = COLOR8;
    const Pixel_ARGB_16U argb16u = COLOR16;
    const Pixel_ARGB_16S argb16s = { -1, 2, -300, 32767 };
    const Pixel_ARGB_16F argb16f = COLOR16;
    const Pixel_FFFF argbf = COLORF;
    const Pixel_88 cbcr8 = { 12, 34 };
    const Pixel_16U16U cbcr16u = { 0x1234, 0xfedc };
    const Pixel_16S16S cbcr16s = { -1234, 4321 };
    const Pixel_8 p8 = 7;
    const Pixel_16U p16u = 0xbeef;
    const Pixel_16S p16s = -12345;
    const Pixel_16F p16f = 0x3c00;
    const Pixel_F pf = -2.5f;

    RUN_FILL(4, argb8, vImageBufferFill_ARGB8888(dest, argb8, kvImageNoFlags));
    RUN_FILL(8, argb16u, vImageBufferFill_ARGB16U(dest, argb16u, kvImageNoFlags));
    RUN_FILL(8, argb16s, vImageBufferFill_ARGB16S(dest, argb16s, kvImageDoNotTile));
    RUN_FILL(8, argb16f, vImageBufferFill_ARGB16F(dest, argb16f, kvImageNoFlags));
    RUN_FILL(16, argbf, vImageBufferFill_ARGBFFFF(dest, argbf, kvImageNoFlags));
    RUN_FILL(2, cbcr8, vImageBufferFill_CbCr8(dest, cbcr8, kvImageNoFlags));
    RUN_FILL(4, cbcr16u, vImageBufferFill_CbCr16U(dest, cbcr16u, kvImageNoFlags));
    RUN_FILL(4, cbcr16s, vImageBufferFill_CbCr16S(dest, cbcr16s, kvImageNoFlags));
    RUN_FILL(1, &p8, vImageOverwriteChannelsWithScalar_Planar8(p8, dest, kvImageNoFlags));
    RUN_FILL(2, &p16u, vImageOverwriteChannelsWithScalar_Planar16U(p16u, dest, kvImageNoFlags));
    RUN_FILL(2, &p16s, vImageOverwriteChannelsWithScalar_Planar16S(p16s, dest, kvImageDoNotTile));
    RUN_FILL(2, &p16f, vImageOverwriteChannelsWithScalar_Planar16F(p16f, dest, kvImageNoFlags));
    RUN_FILL(4, &pf, vImageOverwriteChannelsWithScalar_PlanarF(pf, dest, kvImageNoFlags));
}

// Expected values from guest probe G-XM40 (Apple's library, arm64), not from the header.
#define UNKNOWN 0x40000000u
#define TEMP kvImageGetTempBufferSize
// The call returns code and writes nothing.
#define REFUSES(code, call) do { was = im; CHECK((call) == (code)); SAME(im, was); } while (0)
// The call succeeds and writes.
#define WRITES(call) do { init(&im, W, H, 16, 1); was = im; CHECK((call) == kvImageNoError); \
        CHECK(memcmp(im.store, was.store, sizeof(im.store)) != 0); } while (0)

static void test_probed(void) {
    static const uint8_t bad[4] = { 0, 1, 2, 9 };
    const Pixel_8888 c8 = COLOR8;
    const Pixel_ARGB_16U c16 = COLOR16;
    const Pixel_FFFF cf = COLORF;
    const Pixel_8 t[256] = { 0 };
    Image im, was;
    init(&im, W, H, 16, 1);
    vImage_Buffer *b = &im.b, empty = im.b;
    empty.width = empty.height = 0;

    // PermuteChannels 8888 and FFFF ignore unknown flags but not the temp buffer query
    WRITES(vImagePermuteChannels_ARGB8888(b, b, maps[1], UNKNOWN));
    WRITES(vImagePermuteChannels_ARGBFFFF(b, b, maps[1], UNKNOWN));
    REFUSES(kvImageNoError, vImagePermuteChannels_ARGB8888(b, b, maps[1], TEMP | UNKNOWN));
    // a bad map or index is reported before the flags, the query and the empty destination
    REFUSES(kvImageInvalidParameter, vImagePermuteChannels_ARGB16U(b, b, bad, UNKNOWN));
    REFUSES(kvImageInvalidParameter, vImagePermuteChannels_ARGB8888(&empty, &empty, bad, 0));
    REFUSES(kvImageInvalidParameter, vImagePermuteChannelsWithMaskedInsert_ARGB8888(b, b, bad, 0, c8, TEMP));
    REFUSES(kvImageInvalidParameter, vImageExtractChannel_ARGB8888(b, b, 4, UNKNOWN));

    // PermuteChannels_RGB888 reports a bad map last
    REFUSES(kvImageInvalidParameter, vImagePermuteChannels_RGB888(b, b, bad + 1, 0));
    REFUSES(kvImageUnknownFlagsBit, vImagePermuteChannels_RGB888(b, b, bad + 1, UNKNOWN));
    REFUSES(kvImageNoError, vImagePermuteChannels_RGB888(b, b, bad + 1, TEMP));
    REFUSES(kvImageNoError, vImagePermuteChannels_RGB888(&empty, &empty, bad + 1, 0));

    // ByteSwap and TableLookUp let an empty destination pass before the flags
    REFUSES(kvImageNoError, vImageByteSwap_Planar16U(b, b, TEMP | UNKNOWN));
    REFUSES(kvImageNoError, vImageByteSwap_Planar16U(&empty, &empty, UNKNOWN));
    REFUSES(kvImageNoError, vImageTableLookUp_Planar8(&empty, &empty, t, UNKNOWN));
    REFUSES(kvImageUnknownFlagsBit, vImageTableLookUp_Planar8(b, b, t, TEMP));
    REFUSES(kvImageUnknownFlagsBit, vImageTableLookUp_ARGB8888(b, b, t, t, t, t, TEMP));

    // the overwrites ignore every flag
    WRITES(vImageOverwriteChannels_ARGBFFFF(b, b, b, 1, UNKNOWN | TEMP));
    WRITES(vImageOverwriteChannelsWithScalar_ARGB8888(9, b, b, 15, UNKNOWN | TEMP));
    WRITES(vImageOverwriteChannelsWithScalar_ARGBFFFF(1.5f, b, b, 15, UNKNOWN | TEMP));
    WRITES(vImageOverwriteChannelsWithPixel_ARGB8888(c8, b, b, 15, UNKNOWN | TEMP));
    WRITES(vImageOverwriteChannelsWithPixel_ARGB16U(c16, b, b, 15, UNKNOWN | TEMP));
    WRITES(vImageOverwriteChannelsWithPixel_ARGBFFFF(cf, b, b, 15, UNKNOWN | TEMP));
    init(&im, W, H, 16, 1);
    Image other; init(&other, W, H, 16, 9);
    CHECK(vImageSelectChannels_ARGBFFFF(&other.b, b, b, 15, UNKNOWN | TEMP) == kvImageNoError);
    CHECK(memcmp(im.store, other.store, W * 16) == 0);

    // copyMask above 0xf
    WRITES(vImageOverwriteChannelsWithScalar_ARGB8888(9, b, b, 0x1f, 0));
    WRITES(vImageOverwriteChannelsWithPixel_ARGB8888(c8, b, b, 0xff, 0));
    REFUSES(kvImageInvalidParameter, vImageOverwriteChannelsWithScalar_ARGB8888(9, &empty, &empty, 16, 0));
    REFUSES(kvImageInvalidParameter, vImageOverwriteChannelsWithPixel_ARGBFFFF(cf, b, b, 0x80, 0));
    REFUSES(kvImageNoError, vImageOverwriteChannelsWithPixel_ARGB16U(c16, b, b, 0x80, 0));
    REFUSES(kvImageInvalidParameter, vImageOverwriteChannels_ARGBFFFF(b, b, b, 0x1f, 0));

    // fills other than BufferFill_ARGB8888 write rows at any rowBytes
    for (int rowBytes = 0; rowBytes <= 4; rowBytes += 4) {
        init(&im, W, H, 8, 1);
        b->rowBytes = rowBytes;
        CHECK(vImageBufferFill_ARGB16U(b, c16, kvImageNoFlags) == kvImageNoError);
        CHECK(memcmp((uint8_t *)im.store + (H - 1) * rowBytes + (W - 1) * 8, c16, 8) == 0);
        CHECK(vImageOverwriteChannelsWithScalar_Planar8(9, b, kvImageNoFlags) == kvImageNoError);
        CHECK(((uint8_t *)im.store)[(H - 1) * rowBytes + W - 1] == 9);
    }
}

// Darling's choice, not Apple's behaviour: its library crashes on most of these.
#define NULL_BUFFERS(CALL) do { \
        REFUSES(kvImageNullPointerArgument, CALL(NULL, b)); \
        REFUSES(kvImageNullPointerArgument, CALL(b, NULL)); \
        REFUSES(kvImageNullPointerArgument, CALL(&noData, b)); \
        REFUSES(kvImageNullPointerArgument, CALL(b, &noData)); \
    } while (0)

static void test_null(void) {
    const Pixel_8888 c8 = COLOR8;
    const Pixel_ARGB_16U c16 = COLOR16;
    const Pixel_8 t[256] = { 0 };
    Image im, was;
    init(&im, W, H, 16, 1);
    vImage_Buffer *b = &im.b, noData = im.b;
    noData.data = NULL;

#define PERMUTE(s, d) vImagePermuteChannels_ARGB8888(s, d, maps[1], 0)
#define PERMUTE3(s, d) vImagePermuteChannels_RGB888(s, d, NULL, 0)
#define INSERT(s, d) vImagePermuteChannelsWithMaskedInsert_ARGB8888(s, d, maps[1], 5, c8, 0)
#define SCALAR(s, d) vImageOverwriteChannelsWithScalar_ARGB8888(9, s, d, 5, 0)
#define PIXEL(s, d) vImageOverwriteChannelsWithPixel_ARGB8888(c8, s, d, 5, 0)
#define EXTRACT(s, d) vImageExtractChannel_ARGB8888(s, d, 1, 0)
#define SWAP(s, d) vImageByteSwap_Planar16U(s, d, 0)
#define LOOKUP(s, d) vImageTableLookUp_Planar8(s, d, t, 0)
#define LOOKUP4(s, d) vImageTableLookUp_ARGB8888(s, d, t, t, t, t, 0)
#define PLANE(s, d) vImageOverwriteChannels_ARGBFFFF(s, b, d, 5, 0)
#define PLANE_ORIG(s, d) vImageOverwriteChannels_ARGBFFFF(b, s, d, 5, 0)
#define SELECT(s, d) vImageSelectChannels_ARGBFFFF(s, b, d, 5, 0)
#define SELECT_ORIG(s, d) vImageSelectChannels_ARGBFFFF(b, s, d, 5, 0)
    NULL_BUFFERS(PERMUTE);
    NULL_BUFFERS(PERMUTE3);
    NULL_BUFFERS(INSERT);
    NULL_BUFFERS(SCALAR);
    NULL_BUFFERS(PIXEL);
    NULL_BUFFERS(EXTRACT);
    NULL_BUFFERS(SWAP);
    NULL_BUFFERS(LOOKUP);
    NULL_BUFFERS(LOOKUP4);
    NULL_BUFFERS(PLANE);
    NULL_BUFFERS(PLANE_ORIG);
    NULL_BUFFERS(SELECT);
    NULL_BUFFERS(SELECT_ORIG);

    REFUSES(kvImageNullPointerArgument, vImagePermuteChannels_ARGB8888(b, b, NULL, 0));
    REFUSES(kvImageNullPointerArgument, vImagePermuteChannelsWithMaskedInsert_ARGB8888(b, b, NULL, 5, c8, 0));
    REFUSES(kvImageNullPointerArgument, vImagePermuteChannelsWithMaskedInsert_ARGB8888(b, b, maps[1], 5, NULL, 0));
    REFUSES(kvImageNullPointerArgument, vImageOverwriteChannelsWithPixel_ARGB8888(NULL, b, b, 5, 0));
    REFUSES(kvImageNullPointerArgument, vImageTableLookUp_Planar8(b, b, NULL, 0));
    REFUSES(kvImageNullPointerArgument, vImageBufferFill_ARGB16U(NULL, c16, 0));
    REFUSES(kvImageNullPointerArgument, vImageBufferFill_ARGB16U(b, NULL, 0));
    REFUSES(kvImageNullPointerArgument, vImageBufferFill_ARGB16U(&noData, c16, 0));
    REFUSES(kvImageNullPointerArgument, vImageOverwriteChannelsWithScalar_Planar8(9, NULL, 0));
    REFUSES(kvImageNullPointerArgument, vImageOverwriteChannelsWithScalar_Planar8(9, &noData, 0));

    // Apple accepts NULL tables: the channel stays as it is
    REFUSES(kvImageNoError, vImageTableLookUp_ARGB8888(b, b, NULL, NULL, NULL, NULL, 0));
}

int main(void) {
    test_permute_and_insert();
    test_rgb888();
    test_byte_swap();
    { TEST_EXTRACT(ARGB8888, 1); }
    { TEST_EXTRACT(ARGB16U, 2); }
    { TEST_EXTRACT(ARGBFFFF, 4); }
    test_replace();
    test_lookup();
    test_fills();
    test_probed();
    test_null();
    printf("vimage_channel_ops_4d2b: %s (%d failures)\n", g_failures ? "FAILED" : "PASS", g_failures);
    return g_failures ? 1 : 0;
}
