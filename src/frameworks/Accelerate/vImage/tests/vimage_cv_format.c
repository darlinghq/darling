// Copyright (C) 2026 Darling developers
//
// Unit tests for vImageCVImageFormat and CG<->CV vImageConverter APIs.
#include <Accelerate/Accelerate.h>
#include <CoreVideo/CoreVideo.h>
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

static int g_release_calls = 0;
static void *g_last_released_ptr = NULL;
static void test_user_data_release(vImageCVImageFormatRef fmt, void *userData) {
    (void)fmt;
    g_release_calls++;
    g_last_released_ptr = userData;
}

static vImageCVImageFormatRef null_cvfmt(void) {
    vImageCVImageFormatRef volatile p = NULL;
    return p;
}

static void test_create_and_accessors(void) {
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGColorSpaceRef gray = CGColorSpaceCreateWithName(kCGColorSpaceGenericGrayGamma2_2);

    CHECK(vImageCVImageFormat_Create(0xdeadbeefu, NULL, NULL, srgb, 0) == NULL);
    CHECK(vImageCVImageFormat_Create(kCVPixelFormatType_32BGRA, NULL, NULL, gray, 0) == NULL);
    CHECK(vImageCVImageFormat_Create(kCVPixelFormatType_OneComponent8, NULL, NULL, srgb, 0) == NULL);
    CHECK(vImageCVImageFormat_Create(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, CFSTR("bad"), srgb, 0) == NULL);

    vImage_ARGBToYpCbCrMatrix singular = { 1, 1, 1, 0, 0, 0, 0, 0 };
    CHECK(vImageCVImageFormat_Create(kCVPixelFormatType_422YpCbCr8, &singular, kCVImageBufferChromaLocation_Center, srgb, 0) == NULL);

    vImageCVImageFormatRef bgra = vImageCVImageFormat_Create(kCVPixelFormatType_32BGRA, NULL, NULL, srgb, 0);
    CHECK(bgra != NULL);
    CHECK(vImageCVImageFormat_GetFormatCode(bgra) == kCVPixelFormatType_32BGRA);
    CHECK(vImageCVImageFormat_GetChannelCount(bgra) == 4);
    const vImageBufferTypeCode *names = vImageCVImageFormat_GetChannelNames(bgra);
    CHECK(names != NULL && names[0] == kvImageBufferTypeCode_RGB_Red && names[3] == kvImageBufferTypeCode_Alpha && names[4] == kvImageBufferTypeCode_EndOfList);
    CHECK(vImageCVImageFormat_GetColorSpace(bgra) == srgb);
    CHECK(vImageCVImageFormat_GetAlphaHint(bgra) == 0);
    CHECK(vImageCVImageFormat_SetAlphaHint(bgra, 1) == kvImageNoError);
    CHECK(vImageCVImageFormat_GetAlphaHint(bgra) == 1);
    CHECK(vImageCVImageFormat_SetAlphaHint(null_cvfmt(), 0) == kvImageInvalidParameter);

    CHECK(vImageCVImageFormat_SetColorSpace(bgra, gray) == kvImageInvalidParameter);
    CHECK(vImageCVImageFormat_GetColorSpace(bgra) == srgb);
    CHECK(vImageCVImageFormat_SetColorSpace(bgra, NULL) == kvImageNoError);
    CHECK(vImageCVImageFormat_GetColorSpace(bgra) == NULL);
    CHECK(vImageCVImageFormat_SetColorSpace(bgra, srgb) == kvImageNoError);

    vImageCVImageFormatRef rgb24 = vImageCVImageFormat_Create(kCVPixelFormatType_24RGB, NULL, NULL, srgb, 0);
    CHECK(rgb24 != NULL);
    CHECK(vImageCVImageFormat_GetAlphaHint(rgb24) != 0);
    CHECK(vImageCVImageFormat_SetChromaSiting(rgb24, kCVImageBufferChromaLocation_Center) == kvImageNoError);
    CHECK(vImageCVImageFormat_GetChromaSiting(rgb24) == NULL);
    CHECK(vImageCVImageFormat_SetChromaSiting(rgb24, CFSTR("bogus")) == kvImageInvalidParameter);
    vImageCVImageFormat_Release(rgb24);

    int tag1 = 1, tag2 = 2;
    g_release_calls = 0;
    CHECK(vImageCVImageFormat_SetUserData(null_cvfmt(), &tag1, test_user_data_release) == kvImageInvalidImageFormat);
    CHECK(vImageCVImageFormat_SetUserData(bgra, &tag1, test_user_data_release) == kvImageNoError);
    CHECK(vImageCVImageFormat_GetUserData(bgra) == &tag1);
    CHECK(vImageCVImageFormat_SetUserData(bgra, &tag2, test_user_data_release) == kvImageNoError);
    CHECK(g_release_calls == 1 && g_last_released_ptr == &tag1);

    vImageCVImageFormatRef copy = vImageCVImageFormat_Copy(bgra);
    CHECK(copy != NULL);
    CHECK(vImageCVImageFormat_GetUserData(copy) == NULL);
    CHECK(CFEqual(bgra, copy));
    vImageCVImageFormat_Retain(copy);
    vImageCVImageFormat_Release(copy);
    vImageCVImageFormat_Release(copy);
    vImageCVImageFormat_Release(bgra);
    CHECK(g_release_calls == 2 && g_last_released_ptr == &tag2);

    vImageCVImageFormat_Retain(NULL);
    vImageCVImageFormat_Release(NULL);
    CGColorSpaceRelease(srgb);
    CGColorSpaceRelease(gray);
}

static void test_yuv_metadata_and_pixel_buffer(void) {
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    vImageCVImageFormatRef yuv = vImageCVImageFormat_Create(
        kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
        kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4,
        kCVImageBufferChromaLocation_Center,
        srgb, 0);
    CHECK(yuv != NULL);
    vImageMatrixType mtype = kvImageMatrixType_None;
    CHECK(vImageCVImageFormat_GetConversionMatrix(yuv, &mtype) == kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4);
    CHECK(mtype == kvImageMatrixType_ARGBToYpCbCrMatrix);
    CHECK(vImageCVImageFormat_CopyConversionMatrix(yuv, kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2, kvImageMatrixType_ARGBToYpCbCrMatrix) == kvImageNoError);
    CHECK(vImageCVImageFormat_GetConversionMatrix(yuv, &mtype) == kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2);
    CHECK(vImageCVImageFormat_CopyConversionMatrix(yuv, kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2, kvImageMatrixType_None) == kvImageInvalidParameter);

    const vImageChannelDescription *yd = vImageCVImageFormat_GetChannelDescription(yuv, kvImageBufferTypeCode_Luminance);
    const vImageChannelDescription *cbd = vImageCVImageFormat_GetChannelDescription(yuv, kvImageBufferTypeCode_Cb);
    CHECK(yd != NULL && yd->min == 16 && yd->zero == 16 && yd->full == 235 && yd->max == 235);
    CHECK(cbd != NULL && cbd->min == 16 && cbd->zero == 128 && cbd->full == 240 && cbd->max == 240);
    CHECK(vImageCVImageFormat_GetChannelDescription(yuv, kvImageBufferTypeCode_Alpha) == NULL);

    vImageChannelDescription custom = { 0, 0, 255, 255 };
    CHECK(vImageCVImageFormat_CopyChannelDescription(yuv, &custom, kvImageBufferTypeCode_Luminance) == kvImageNoError);
    CHECK(vImageCVImageFormat_CopyChannelDescription(yuv, &custom, kvImageBufferTypeCode_Alpha) == kvImageInvalidParameter);
    vImageChannelDescription bad = { 200, 100, 200, 100 };
    CHECK(vImageCVImageFormat_CopyChannelDescription(yuv, &bad, kvImageBufferTypeCode_Luminance) == kvImageInvalidParameter);
    vImageCVImageFormat_Release(yuv);

    CVPixelBufferRef pb = NULL;
    CHECK(CVPixelBufferCreate(kCFAllocatorDefault, 4, 4, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &pb) == kCVReturnSuccess);
    vImageCVImageFormatRef incomplete = vImageCVImageFormat_CreateWithCVPixelBuffer(pb);
    CHECK(incomplete != NULL);
    CHECK(vImageCVImageFormat_GetColorSpace(incomplete) == NULL);
    CHECK(vImageCVImageFormat_GetConversionMatrix(incomplete, &mtype) == NULL && mtype == kvImageMatrixType_None);
    CHECK(vImageCVImageFormat_GetChromaSiting(incomplete) == NULL);
    vImageCVImageFormat_Release(incomplete);

    CVBufferSetAttachment(pb, kCVImageBufferCGColorSpaceKey, srgb, kCVAttachmentMode_ShouldPropagate);
    CVBufferSetAttachment(pb, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_601_4, kCVAttachmentMode_ShouldPropagate);
    CVBufferSetAttachment(pb, kCVImageBufferChromaLocationTopFieldKey, kCVImageBufferChromaLocation_Left, kCVAttachmentMode_ShouldPropagate);
    vImageCVImageFormatRef complete = vImageCVImageFormat_CreateWithCVPixelBuffer(pb);
    CHECK(complete != NULL);
    CHECK(vImageCVImageFormat_GetColorSpace(complete) == srgb);
    CHECK(vImageCVImageFormat_GetConversionMatrix(complete, &mtype) == kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4);
    CHECK(CFEqual(vImageCVImageFormat_GetChromaSiting(complete), kCVImageBufferChromaLocation_Left));
    vImageCVImageFormat_Release(complete);
    CVPixelBufferRelease(pb);
    CGColorSpaceRelease(srgb);
}

static void test_converters(void) {
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    vImage_CGImageFormat cgFmt = {
        .bitsPerComponent = 8, .bitsPerPixel = 32, .colorSpace = srgb,
        .bitmapInfo = kCGImageAlphaLast | kCGBitmapByteOrderDefault,
    };

    vImageCVImageFormatRef missing = vImageCVImageFormat_Create(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, NULL, NULL, 0);
    vImage_Error err = kvImageNoError;
    CHECK(vImageConverter_CreateForCGToCVImageFormat(&cgFmt, missing, NULL, kvImageNoFlags, &err) == NULL && err == kvImageCVImageFormat_ColorSpace);
    CHECK(vImageCVImageFormat_SetColorSpace(missing, srgb) == kvImageNoError);
    CHECK(vImageConverter_CreateForCGToCVImageFormat(&cgFmt, missing, NULL, kvImageNoFlags, &err) == NULL && err == kvImageCVImageFormat_ConversionMatrix);
    CHECK(vImageCVImageFormat_CopyConversionMatrix(missing, kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4, kvImageMatrixType_ARGBToYpCbCrMatrix) == kvImageNoError);
    CHECK(vImageConverter_CreateForCGToCVImageFormat(&cgFmt, missing, NULL, kvImageNoFlags, &err) == NULL && err == kvImageCVImageFormat_ChromaSiting);
    CHECK(vImageCVImageFormat_SetChromaSiting(missing, kCVImageBufferChromaLocation_Center) == kvImageNoError);

    // CG -> 32BGRA -> CG
    vImageCVImageFormatRef bgraFmt = vImageCVImageFormat_Create(kCVPixelFormatType_32BGRA, NULL, NULL, srgb, 0);
    vImageConverterRef cgToBgra = vImageConverter_CreateForCGToCVImageFormat(&cgFmt, bgraFmt, NULL, kvImageNoFlags, &err);
    CHECK(cgToBgra != NULL && err == kvImageNoError);
    CHECK(vImageConverter_GetNumberOfSourceBuffers(cgToBgra) == 1 && vImageConverter_GetNumberOfDestinationBuffers(cgToBgra) == 1);
    CHECK(vImageConverter_GetSourceBufferOrder(cgToBgra)[0] == kvImageBufferTypeCode_CGFormat);
    CHECK(vImageConverter_GetDestinationBufferOrder(cgToBgra)[0] == kvImageBufferTypeCode_Chunky);

    uint8_t srcRgba[4 * 4] = { 200, 100, 50, 255,  10, 20, 30, 128,  0, 255, 0, 255,  255, 0, 255, 255 };
    uint8_t dstBgra[4 * 4] = {0};
    vImage_Buffer bSrc = { srcRgba, 2, 2, 8 }, bDst = { dstBgra, 2, 2, 8 };
    CHECK(vImageConvert_AnyToAny(cgToBgra, &bSrc, &bDst, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(dstBgra[0] == 50 && dstBgra[1] == 100 && dstBgra[2] == 200 && dstBgra[3] == 255);
    vImageConverter_Release(cgToBgra);
    vImageCVImageFormat_Release(bgraFmt);

    // CG -> 420v (biplanar) -> CG round-trip on uniform color
    vImageConverterRef cgTo420 = vImageConverter_CreateForCGToCVImageFormat(&cgFmt, missing, NULL, kvImageNoFlags, &err);
    vImageConverterRef yuvToCg = vImageConverter_CreateForCVToCGImageFormat(missing, &cgFmt, NULL, kvImageNoFlags, &err);
    CHECK(cgTo420 != NULL && yuvToCg != NULL);
    CHECK(vImageConverter_GetNumberOfDestinationBuffers(cgTo420) == 2);
    CHECK(vImageConverter_GetDestinationBufferOrder(cgTo420)[0] == kvImageBufferTypeCode_Luminance);
    CHECK(vImageConverter_GetDestinationBufferOrder(cgTo420)[1] == kvImageBufferTypeCode_Chroma);

    uint8_t solidIn[4 * 4 * 4], solidOut[4 * 4 * 4], yPlane[4 * 4], uvPlane[2 * 2 * 2];
    for (int i = 0; i < 16; i++) { solidIn[i * 4] = 200; solidIn[i * 4 + 1] = 80; solidIn[i * 4 + 2] = 40; solidIn[i * 4 + 3] = 255; }
    vImage_Buffer cgIn = { solidIn, 4, 4, 16 }, cgOut = { solidOut, 4, 4, 16 };
    vImage_Buffer cvPlanes[2] = { { yPlane, 4, 4, 4 }, { uvPlane, 2, 2, 4 } };
    CHECK(vImageConvert_AnyToAny(cgTo420, &cgIn, cvPlanes, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(vImageConvert_AnyToAny(yuvToCg, cvPlanes, &cgOut, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(abs((int)solidOut[0] - 200) <= 3 && abs((int)solidOut[1] - 80) <= 3 && abs((int)solidOut[2] - 40) <= 3 && solidOut[3] == 255);

    vImageConverter_Release(cgTo420);
    vImageConverter_Release(yuvToCg);

    // CG -> 2vuy (packed 422) -> CG
    vImageCVImageFormatRef fmt2vuy = vImageCVImageFormat_Create(
        kCVPixelFormatType_422YpCbCr8, kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4, kCVImageBufferChromaLocation_Center, srgb, 0);
    vImageConverterRef cgTo2vuy = vImageConverter_CreateForCGToCVImageFormat(&cgFmt, fmt2vuy, NULL, kvImageNoFlags, &err);
    vImageConverterRef vuyToCg = vImageConverter_CreateForCVToCGImageFormat(fmt2vuy, &cgFmt, NULL, kvImageNoFlags, &err);
    CHECK(cgTo2vuy != NULL && vuyToCg != NULL);
    uint8_t buf2vuy[4 * 8];
    vImage_Buffer cv2vuy = { buf2vuy, 4, 4, 8 };
    memset(solidOut, 0, sizeof(solidOut));
    CHECK(vImageConvert_AnyToAny(cgTo2vuy, &cgIn, &cv2vuy, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(vImageConvert_AnyToAny(vuyToCg, &cv2vuy, &cgOut, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(abs((int)solidOut[0] - 200) <= 3 && abs((int)solidOut[1] - 80) <= 3 && abs((int)solidOut[2] - 40) <= 3);

    vImageConverter_Release(cgTo2vuy);
    vImageConverter_Release(vuyToCg);
    vImageCVImageFormat_Release(fmt2vuy);
    vImageCVImageFormat_Release(missing);
    CGColorSpaceRelease(srgb);
}

int main(void) {
    test_create_and_accessors();
    test_yuv_metadata_and_pixel_buffer();
    test_converters();
    if (g_failures == 0)
        printf("ALL vimage_cv_format TESTS PASSED\n");
    return g_failures ? 1 : 0;
}
