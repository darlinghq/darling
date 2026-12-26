// CFLAGS: -framework Accelerate -framework CoreGraphics -framework CoreFoundation
// vImage_Buffer and CGImage: an empty format is filled in, and nothing outside the rows of a buffer is touched.
#include <Accelerate/Accelerate.h>
#include <CoreGraphics/CoreGraphics.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

enum { W = 6, H = 4 };
static int failures;
#define CHECK(condition) do { if (!(condition)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #condition); } } while (0)

static CGImageRef image(const uint8_t *pixels, uint32_t bitsPerPixel, CGColorSpaceRef space, CGBitmapInfo info, const CGFloat *decode) {
    size_t rowBytes = W * bitsPerPixel / 8;
    CFDataRef data = CFDataCreate(NULL, pixels, rowBytes * H);
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CGImageRef result = CGImageCreate(W, H, 8, bitsPerPixel, rowBytes, space, info, provider, decode, false, kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);
    CFRelease(data);
    return result;
}

static void test_empty_format(void) {
    uint8_t pixels[H * W * 4];
    for (size_t i = 0; i < sizeof(pixels); i++)
        pixels[i] = (uint8_t)(i * 2);
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gray = CGColorSpaceCreateDeviceGray();
    struct { uint32_t bitsPerPixel; CGColorSpaceRef space; CGBitmapInfo info; } cases[] = {
        { 32, rgb, kCGImageAlphaNoneSkipLast }, { 32, rgb, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little }, { 8, gray, kCGImageAlphaNone },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        CGImageRef source = image(pixels, cases[i].bitsPerPixel, cases[i].space, cases[i].info, NULL);
        vImage_CGImageFormat format = { 0 };
        vImage_Buffer buffer = { 0 };
        CHECK(vImageBuffer_InitWithCGImage(&buffer, &format, NULL, source, kvImageNoFlags) == kvImageNoError);
        CHECK(format.bitsPerComponent == 8 && format.bitsPerPixel == cases[i].bitsPerPixel && format.bitmapInfo == cases[i].info);
        CHECK(format.version == 0 && format.decode == NULL);
        CGImageRelease(source);
        // The caller owns the colour space, so it outlives the image.
        CHECK(format.colorSpace && CFEqual(format.colorSpace, cases[i].space));
        CHECK(buffer.width == W && buffer.height == H);
        size_t used = W * cases[i].bitsPerPixel / 8;
        for (int y = 0; buffer.data && y < H; y++)
            CHECK(!memcmp((uint8_t *)buffer.data + y * buffer.rowBytes, pixels + y * used, used));
        free(buffer.data);
        CGColorSpaceRelease(format.colorSpace);
    }

    // The decode array belongs to the image, so the format has none.
    const CGFloat inverted[] = { 1, 0 };
    CGImageRef source = image(pixels, 8, gray, kCGImageAlphaNone, inverted);
    vImage_CGImageFormat format = { 0 };
    vImage_Buffer buffer = { 0 };
    CHECK(vImageBuffer_InitWithCGImage(&buffer, &format, NULL, source, kvImageNoFlags) == kvImageNoError);
    CHECK(format.decode == NULL && buffer.data);
    free(buffer.data);
    CGColorSpaceRelease(format.colorSpace);
    CGImageRelease(source);

    // On failure the format stays empty.
    memset(&format, 0, sizeof(format));
    source = image(pixels, 8, gray, kCGImageAlphaNone, NULL);
    CHECK(vImageBuffer_InitWithCGImage(&buffer, &format, NULL, source, kvImageHighQualityResampling) == kvImageUnknownFlagsBit);
    CHECK(format.colorSpace == NULL && format.bitsPerPixel == 0);
    CGImageRelease(source);
    CGColorSpaceRelease(rgb);
    CGColorSpaceRelease(gray);
}

// A region of a larger image: its last row ends where the memory ends, although rowBytes goes further.
static void test_region(void) {
    size_t page = (size_t)getpagesize(), rowBytes = 64, used = W * 4;
    uint8_t *memory = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    CHECK(memory != MAP_FAILED && mprotect(memory + page, page, PROT_NONE) == 0);
    vImage_Buffer region = { memory + page - (H - 1) * rowBytes - used, H, W, rowBytes };
    for (int y = 0; y < H; y++)
        for (size_t x = 0; x < used; x++)
            ((uint8_t *)region.data)[y * rowBytes + x] = (uint8_t)(y * 40 + x);
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    vImage_CGImageFormat format = { 8, 32, rgb, kCGImageAlphaNoneSkipLast, 0, NULL, kCGRenderingIntentDefault };
    vImage_Error error = kvImageInternalError;
    CGImageRef result = vImageCreateCGImageFromBuffer(&region, &format, NULL, NULL, kvImageNoFlags, &error);
    CHECK(error == kvImageNoError && result && CGImageGetWidth(result) == W && CGImageGetHeight(result) == H);
    vImage_Buffer back = { 0 };
    CHECK(vImageBuffer_InitWithCGImage(&back, &format, NULL, result, kvImageNoFlags) == kvImageNoError);
    for (int y = 0; back.data && y < H; y++)
        CHECK(!memcmp((uint8_t *)back.data + y * back.rowBytes, (uint8_t *)region.data + y * rowBytes, used));
    free(back.data);
    CGImageRelease(result);
    CGColorSpaceRelease(rgb);
    munmap(memory, 2 * page);
}

// Image data that ends with the last pixel, right before memory that cannot be read.
static void test_short_data(void) {
    size_t page = (size_t)getpagesize(), rowBytes = 64, used = W * 4, length = (H - 1) * rowBytes + used;
    uint8_t *memory = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    CHECK(memory != MAP_FAILED && mprotect(memory + page, page, PROT_NONE) == 0);
    uint8_t *pixels = memory + page - length;
    for (size_t i = 0; i < length; i++)
        pixels[i] = (uint8_t)i;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, pixels, length, kCFAllocatorNull);
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CGImageRef source = CGImageCreate(W, H, 8, 32, rowBytes, rgb, kCGImageAlphaNoneSkipLast, provider, NULL, false, kCGRenderingIntentDefault);
    vImage_CGImageFormat format = { 0 };
    vImage_Buffer buffer = { 0 };
    CHECK(source && vImageBuffer_InitWithCGImage(&buffer, &format, NULL, source, kvImageNoFlags) == kvImageNoError);
    for (int y = 0; buffer.data && y < H; y++)
        CHECK(!memcmp((uint8_t *)buffer.data + y * buffer.rowBytes, pixels + y * rowBytes, used));
    free(buffer.data);
    CGColorSpaceRelease(format.colorSpace);
    CGImageRelease(source);
    CGDataProviderRelease(provider);
    CFRelease(data);
    CGColorSpaceRelease(rgb);
    munmap(memory, 2 * page);
}

static void test_short_rows(void) {
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gray = CGColorSpaceCreateDeviceGray();
    vImage_CGImageFormat from = { 8, 8, gray, kCGImageAlphaNone, 0, NULL, kCGRenderingIntentDefault };
    vImage_CGImageFormat to = { 8, 32, rgb, kCGImageAlphaNoneSkipLast, 0, NULL, kCGRenderingIntentDefault };
    vImage_Error error = kvImageNoError;
    vImageConverterRef converter = vImageConverter_CreateWithCGImageFormat(&from, &to, NULL, kvImageNoFlags, &error);
    CHECK(converter && error == kvImageNoError);
    uint8_t source[H * W] = { 0 }, result[H * W * 4];
    memset(result, 0xEE, sizeof(result));
    vImage_Buffer s = { source, H, W, W }, d = { result, H, W, W * 4 - 1 };
    CHECK(vImageConvert_AnyToAny(converter, &s, &d, NULL, kvImageNoFlags) == kvImageInvalidRowBytes);
    CHECK(result[0] == 0xEE);
    d.rowBytes = W * 4;
    s.rowBytes = W - 1;
    CHECK(vImageConvert_AnyToAny(converter, &s, &d, NULL, kvImageNoFlags) == kvImageInvalidRowBytes);
    s.rowBytes = W;
    CHECK(vImageConvert_AnyToAny(converter, &s, &d, NULL, kvImageNoFlags) == kvImageNoError && result[0] == 0);
    vImageConverter_Release(converter);
    CGColorSpaceRelease(rgb);
    CGColorSpaceRelease(gray);
}

int main(void) {
    test_empty_format();
    test_region();
    test_short_data();
    test_short_rows();
    printf("%s\n", failures ? "FAILED" : "PASS");
    return failures != 0;
}
