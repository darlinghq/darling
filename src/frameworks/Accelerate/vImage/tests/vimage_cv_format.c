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
    CHECK(vImageCVImageFormat_Create(kCVPixelFormatType_32BGRA, NULL, CFSTR("bad"), srgb, 0) == NULL);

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
    CHECK(CFHash(bgra) == CFHash(copy));
    CFMutableSetRef set = CFSetCreateMutable(kCFAllocatorDefault, 0, &kCFTypeSetCallBacks);
    CFSetAddValue(set, bgra);
    CHECK(CFSetContainsValue(set, copy));
    CFRelease(set);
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

    // CG -> 420v (biplanar) -> CG round-trip on 4 distinct 2x2 colored quadrants
    vImageConverterRef cgTo420 = vImageConverter_CreateForCGToCVImageFormat(&cgFmt, missing, NULL, kvImageHighQualityResampling, &err);
    vImageConverterRef yuvToCg = vImageConverter_CreateForCVToCGImageFormat(missing, &cgFmt, NULL, kvImageHighQualityResampling, &err);
    CHECK(cgTo420 != NULL && yuvToCg != NULL);
    CHECK(vImageConverter_GetNumberOfDestinationBuffers(cgTo420) == 2);
    CHECK(vImageConverter_GetDestinationBufferOrder(cgTo420)[0] == kvImageBufferTypeCode_Luminance);
    CHECK(vImageConverter_GetDestinationBufferOrder(cgTo420)[1] == kvImageBufferTypeCode_Chroma);

    uint8_t quadIn[4 * 4 * 4], quadOut[4 * 4 * 4], yPlane[4 * 4], uvPlane[2 * 2 * 2];
    const uint8_t qColors[4][4] = {
        { 220, 40, 40, 255 }, { 40, 200, 50, 255 },
        { 40, 60, 220, 255 }, { 230, 230, 230, 255 },
    };
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            int qi = (y / 2) * 2 + (x / 2);
            memcpy(quadIn + (y * 4 + x) * 4, qColors[qi], 4);
        }
    }
    vImage_Buffer cgIn = { quadIn, 4, 4, 16 }, cgOut = { quadOut, 4, 4, 16 };
    vImage_Buffer cvPlanes[2] = { { yPlane, 4, 4, 4 }, { uvPlane, 2, 2, 4 } };
    CHECK(vImageConvert_AnyToAny(cgTo420, &cgIn, cvPlanes, NULL, kvImageHighQualityResampling) == kvImageNoError);
    CHECK(vImageConvert_AnyToAny(yuvToCg, cvPlanes, &cgOut, NULL, kvImageHighQualityResampling) == kvImageNoError);
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            int qi = (y / 2) * 2 + (x / 2);
            const uint8_t *p = quadOut + (y * 4 + x) * 4;
            CHECK(abs((int)p[0] - (int)qColors[qi][0]) <= 5);
            CHECK(abs((int)p[1] - (int)qColors[qi][1]) <= 5);
            CHECK(abs((int)p[2] - (int)qColors[qi][2]) <= 5);
            CHECK(p[3] == 255);
        }
    }
    vImageConverter_Release(cgTo420);
    vImageConverter_Release(yuvToCg);

    // CG -> 2vuy (packed 422) -> CG on non-uniform 2x2 quadrants
    vImageCVImageFormatRef fmt2vuy = vImageCVImageFormat_Create(
        kCVPixelFormatType_422YpCbCr8, kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4, kCVImageBufferChromaLocation_Center, srgb, 0);
    vImageConverterRef cgTo2vuy = vImageConverter_CreateForCGToCVImageFormat(&cgFmt, fmt2vuy, NULL, kvImageNoFlags, &err);
    vImageConverterRef vuyToCg = vImageConverter_CreateForCVToCGImageFormat(fmt2vuy, &cgFmt, NULL, kvImageNoFlags, &err);
    CHECK(cgTo2vuy != NULL && vuyToCg != NULL);
    uint8_t buf2vuy[4 * 8];
    vImage_Buffer cv2vuy = { buf2vuy, 4, 4, 8 };
    memset(quadOut, 0, sizeof(quadOut));
    CHECK(vImageConvert_AnyToAny(cgTo2vuy, &cgIn, &cv2vuy, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(vImageConvert_AnyToAny(vuyToCg, &cv2vuy, &cgOut, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(abs((int)quadOut[0] - 220) <= 5 && abs((int)quadOut[8] - 40) <= 5 && abs((int)quadOut[32] - 40) <= 5 && abs((int)quadOut[40] - 230) <= 5);
    vImageConverter_Release(cgTo2vuy);
    vImageConverter_Release(vuyToCg);

    // Extreme channel description clamping without UB
    vImageChannelDescription extreme = { -50.0, -10.0, 300.0, 500.0 };
    CHECK(vImageCVImageFormat_CopyChannelDescription(fmt2vuy, &extreme, kvImageBufferTypeCode_Luminance) == kvImageNoError);
    cgTo2vuy = vImageConverter_CreateForCGToCVImageFormat(&cgFmt, fmt2vuy, NULL, kvImageNoFlags, &err);
    CHECK(cgTo2vuy != NULL && vImageConvert_AnyToAny(cgTo2vuy, &cgIn, &cv2vuy, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(buf2vuy[1] > 0 && buf2vuy[1] < 255 && buf2vuy[3 * 8 + 5] == 255);
    vImageConverter_Release(cgTo2vuy);
    vImageCVImageFormat_Release(fmt2vuy);

    // CG (32bpp) <-> CV 24BGR (24bpp) rowBytes & pixel checks
    vImageCVImageFormatRef bgr24 = vImageCVImageFormat_Create(kCVPixelFormatType_24BGR, NULL, NULL, srgb, 0);
    vImageConverterRef cgToBgr = vImageConverter_CreateForCGToCVImageFormat(&cgFmt, bgr24, NULL, kvImageNoFlags, &err);
    vImageConverterRef bgrToCg = vImageConverter_CreateForCVToCGImageFormat(bgr24, &cgFmt, NULL, kvImageNoFlags, &err);
    CHECK(cgToBgr != NULL && bgrToCg != NULL);
    uint8_t buf24[2 * 6], rt32[2 * 8];
    vImage_Buffer b24 = { buf24, 2, 2, 6 }, b24Bad = { buf24, 2, 2, 5 }, b32Bad = { rt32, 2, 2, 7 }, b32Ok = { rt32, 2, 2, 8 };
    CHECK(vImageConvert_AnyToAny(cgToBgr, &bSrc, &b24Bad, NULL, kvImageNoFlags) == kvImageInvalidRowBytes);
    CHECK(vImageConvert_AnyToAny(cgToBgr, &b32Bad, &b24, NULL, kvImageNoFlags) == kvImageInvalidRowBytes);
    CHECK(vImageConvert_AnyToAny(cgToBgr, &bSrc, &b24, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(buf24[0] == 50 && buf24[1] == 100 && buf24[2] == 200);
    CHECK(vImageConvert_AnyToAny(bgrToCg, &b24, &b32Ok, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(rt32[0] == 200 && rt32[1] == 100 && rt32[2] == 50 && rt32[3] == 255);
    vImageConverter_Release(cgToBgr);
    vImageConverter_Release(bgrToCg);
    vImageCVImageFormat_Release(bgr24);

    // CG -> Monochrome CV with 1-element bgColor
    CGColorSpaceRef gray = CGColorSpaceCreateWithName(kCGColorSpaceGenericGrayGamma2_2);
    vImageCVImageFormatRef monoFmt = vImageCVImageFormat_Create(kCVPixelFormatType_OneComponent8, NULL, NULL, gray, 0);
    CGFloat bgMono[1] = { 0.5 };
    vImageConverterRef cgToMono = vImageConverter_CreateForCGToCVImageFormat(&cgFmt, monoFmt, bgMono, kvImageNoFlags, &err);
    CHECK(cgToMono != NULL && err == kvImageNoError);
    uint8_t monoIn[4] = { 0, 0, 0, 0 }, monoOut[1] = { 0 };
    vImage_Buffer mSrc = { monoIn, 1, 1, 4 }, mDst = { monoOut, 1, 1, 1 };
    CHECK(vImageConvert_AnyToAny(cgToMono, &mSrc, &mDst, NULL, kvImageNoFlags) == kvImageNoError);
    CHECK(abs((int)monoOut[0] - 128) <= 2);
    vImageConverter_Release(cgToMono);
    vImageCVImageFormat_Release(monoFmt);
    CGColorSpaceRelease(gray);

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
