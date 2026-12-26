// CFLAGS: -framework Accelerate -framework CoreVideo -framework CoreGraphics -framework CoreFoundation
// The vImage functions that copy to and from Core Video pixel buffers
#include <Accelerate/Accelerate.h>
#include <CoreVideo/CoreVideo.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 6, H = 4 };
static int failures;
#define CHECK(condition) do { if (!(condition)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #condition); } } while (0)

static CVPixelBufferRef pixels(OSType type, CGColorSpaceRef space) {
    CVPixelBufferRef p = NULL;
    CHECK(CVPixelBufferCreate(NULL, W, H, type, NULL, &p) == kCVReturnSuccess);
    if (space)
        CVBufferSetAttachment(p, kCVImageBufferCGColorSpaceKey, space, kCVAttachmentMode_ShouldPropagate);
    return p;
}

static void test_bgra(vImage_CGImageFormat *format, CGColorSpaceRef space) {
    uint8_t rgba[H][W * 4], back[H][W * 4];
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W * 4; x++)
            rgba[y][x] = x % 4 == 3 ? 255 : (uint8_t)(y * 50 + x * 7);
    vImage_Buffer source = { rgba, H, W, W * 4 }, result = { NULL, 0, 0, 0 }, own = { back, 0, 0, W * 4 };
    CVPixelBufferRef p = pixels(kCVPixelFormatType_32BGRA, space);
    CHECK(vImageBuffer_CopyToCVPixelBuffer(&source, format, p, NULL, NULL, kvImageNoFlags) == kvImageNoError);
    CVPixelBufferLockBaseAddress(p, kCVPixelBufferLock_ReadOnly);
    int wrong = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const uint8_t *q = (uint8_t *)CVPixelBufferGetBaseAddress(p) + y * CVPixelBufferGetBytesPerRow(p) + x * 4;
            const uint8_t *s = &rgba[y][x * 4];
            wrong += q[0] != s[2] || q[1] != s[1] || q[2] != s[0] || q[3] != s[3];
        }
    CHECK(!wrong);
    CVPixelBufferUnlockBaseAddress(p, kCVPixelBufferLock_ReadOnly);

    CHECK(vImageBuffer_InitWithCVPixelBuffer(&result, format, p, NULL, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(result.data && result.width == W && result.height == H);
    for (int y = 0; result.data && y < H; y++)
        CHECK(!memcmp((uint8_t *)result.data + y * result.rowBytes, rgba[y], W * 4));
    free(result.data);
    CHECK(vImageBuffer_InitWithCVPixelBuffer(&own, format, p, NULL, NULL, kvImageNoAllocate) == kvImageNoError);
    CHECK(own.data == back && own.width == W && own.height == H && !memcmp(back, rgba, sizeof(rgba)));

    CHECK(vImageBuffer_InitWithCVPixelBuffer(&result, format, NULL, NULL, NULL, 0) == kvImageNullPointerArgument);
    CHECK(vImageBuffer_CopyToCVPixelBuffer(NULL, format, p, NULL, NULL, 0) == kvImageNullPointerArgument);
    CHECK(vImageBuffer_CopyToCVPixelBuffer(&source, format, p, NULL, NULL, 0x10000) == kvImageUnknownFlagsBit);
    CVPixelBufferRelease(p);
}

// 4:2:0 in two planes: white and black, and the planes that the InitForCopy functions hand out
static void test_planes(vImage_CGImageFormat *format, CGColorSpaceRef space) {
    uint8_t rgba[H][W * 4];
    vImage_Buffer source = { rgba, H, W, W * 4 }, result = { NULL, 0, 0, 0 }, plane[2];
    CVPixelBufferRef p = pixels(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL);
    memset(rgba, 255, sizeof(rgba));
    CHECK(vImageBuffer_CopyToCVPixelBuffer(&source, format, p, NULL, NULL, 0) == kvImageCVImageFormat_ColorSpace);
    CHECK(vImageBuffer_InitWithCVPixelBuffer(&result, format, p, NULL, NULL, 0) == kvImageCVImageFormat_ColorSpace);
    CHECK(!result.data);

    vImageCVImageFormatRef cv = vImageCVImageFormat_Create(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
        kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4, kCVImageBufferChromaLocation_Left, space, 0);
    CHECK(vImageBuffer_CopyToCVPixelBuffer(&source, format, p, cv, NULL, kvImageNoFlags) == kvImageNoError);
    vImage_Error error = kvImageNoError;
    vImageConverterRef to = vImageConverter_CreateForCGToCVImageFormat(format, cv, NULL, kvImageNoFlags, &error);
    vImageConverterRef from = vImageConverter_CreateForCVToCGImageFormat(cv, format, NULL, kvImageNoFlags, &error);
    CHECK(to && from);
    CHECK(vImageBuffer_InitForCopyToCVPixelBuffer(plane, to, p, kvImageNoAllocate) == kvImageInvalidParameter);
    CVPixelBufferLockBaseAddress(p, 0);
    CHECK(vImageBuffer_InitForCopyToCVPixelBuffer(plane, to, p, kvImageNoFlags) == kvImageInvalidParameter);
    CHECK(vImageBuffer_InitForCopyToCVPixelBuffer(plane, to, p, kvImageNoAllocate) == kvImageNoError);
    CHECK(vImageBuffer_InitForCopyFromCVPixelBuffer(plane, from, p, kvImageNoAllocate) == kvImageNoError);
    for (int i = 0; i < 2; i++) {
        CHECK(plane[i].data == CVPixelBufferGetBaseAddressOfPlane(p, i));
        CHECK(plane[i].width == (i ? W / 2 : W) && plane[i].height == (i ? H / 2 : H));
        CHECK(plane[i].rowBytes == CVPixelBufferGetBytesPerRowOfPlane(p, i));
    }
    CHECK(*(uint8_t *)plane[0].data == 235 && *(uint8_t *)plane[1].data == 128);
    CHECK(vImageBuffer_InitForCopyFromCVPixelBuffer(NULL, from, p, kvImageNoAllocate) == kvImageNullPointerArgument);
    CHECK(vImageBuffer_InitForCopyFromCVPixelBuffer(plane, to, p, kvImageNoAllocate) == kvImageInvalidCVImageFormat);
    CVPixelBufferUnlockBaseAddress(p, 0);
    CHECK(vImageBuffer_InitWithCVPixelBuffer(&result, format, p, cv, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(result.data && !memcmp(result.data, rgba[0], W * 4));
    free(result.data);
    vImageConverter_Release(to);
    vImageConverter_Release(from);
    vImageCVImageFormat_Release(cv);
    CVPixelBufferRelease(p);
}

int main(void) {
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    vImage_CGImageFormat format = { .bitsPerComponent = 8, .bitsPerPixel = 32, .colorSpace = space,
        .bitmapInfo = (CGBitmapInfo)kCGImageAlphaLast | kCGBitmapByteOrderDefault };
    test_bgra(&format, space);
    test_planes(&format, space);
    CGColorSpaceRelease(space);
    printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures != 0;
}
