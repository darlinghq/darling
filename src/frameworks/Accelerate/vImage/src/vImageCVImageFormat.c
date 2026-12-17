/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include <CoreVideo/CoreVideo.h>
#include "vImageCVImageFormatInternal.h"
#include <dispatch/dispatch.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const vImage_ARGBToYpCbCrMatrix s_argb_to_ypcbcr_601 = {
    .R_Yp = 0.299f, .G_Yp = 0.587f, .B_Yp = 0.114f,
    .R_Cb = -0.16873589f, .G_Cb = -0.33126411f, .B_Cb_R_Cr = 0.5f,
    .G_Cr = -0.41868759f, .B_Cr = -0.08131241f,
};

static const vImage_ARGBToYpCbCrMatrix s_argb_to_ypcbcr_709 = {
    .R_Yp = 0.2126f, .G_Yp = 0.7152f, .B_Yp = 0.0722f,
    .R_Cb = -0.11457211f, .G_Cb = -0.38542789f, .B_Cb_R_Cr = 0.5f,
    .G_Cr = -0.45415291f, .B_Cr = -0.04584709f,
};

static const vImage_ARGBToYpCbCrMatrix s_argb_to_ypcbcr_2020 = {
    .R_Yp = 0.2627f, .G_Yp = 0.6780f, .B_Yp = 0.0593f,
    .R_Cb = -0.13963006f, .G_Cb = -0.36036994f, .B_Cb_R_Cr = 0.5f,
    .G_Cr = -0.45978570f, .B_Cr = -0.04021430f,
};

static const vImage_ARGBToYpCbCrMatrix s_argb_to_ypcbcr_240m = {
    .R_Yp = 0.212f, .G_Yp = 0.701f, .B_Yp = 0.087f,
    .R_Cb = -0.11610077f, .G_Cb = -0.38389923f, .B_Cb_R_Cr = 0.5f,
    .G_Cr = -0.44479695f, .B_Cr = -0.05520305f,
};

const vImage_ARGBToYpCbCrMatrix *kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4 = &s_argb_to_ypcbcr_601;
const vImage_ARGBToYpCbCrMatrix *kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2 = &s_argb_to_ypcbcr_709;

#define CH_RGB { kvImageBufferTypeCode_RGB_Red, kvImageBufferTypeCode_RGB_Green, kvImageBufferTypeCode_RGB_Blue, kvImageBufferTypeCode_EndOfList }
#define CH_RGBA { kvImageBufferTypeCode_RGB_Red, kvImageBufferTypeCode_RGB_Green, kvImageBufferTypeCode_RGB_Blue, kvImageBufferTypeCode_Alpha, kvImageBufferTypeCode_EndOfList }
#define CH_GRAY { kvImageBufferTypeCode_Monochrome, kvImageBufferTypeCode_EndOfList }
#define CH_GRAYA { kvImageBufferTypeCode_Monochrome, kvImageBufferTypeCode_Alpha, kvImageBufferTypeCode_EndOfList }
#define CH_YUV { kvImageBufferTypeCode_Luminance, kvImageBufferTypeCode_Cb, kvImageBufferTypeCode_Cr, kvImageBufferTypeCode_EndOfList }
#define CH_YUVA { kvImageBufferTypeCode_Luminance, kvImageBufferTypeCode_Cb, kvImageBufferTypeCode_Cr, kvImageBufferTypeCode_Alpha, kvImageBufferTypeCode_EndOfList }
#define CH_IDX { kvImageBufferTypeCode_Indexed, kvImageBufferTypeCode_EndOfList }
#define CH_2C { kvImageBufferTypeCode_ColorSpaceChannel1, kvImageBufferTypeCode_ColorSpaceChannel2, kvImageBufferTypeCode_EndOfList }

#define ORD_CHUNKY { kvImageBufferTypeCode_Chunky, kvImageBufferTypeCode_EndOfList }
#define ORD_YUV { kvImageBufferTypeCode_CVPixelBuffer_YCbCr, kvImageBufferTypeCode_EndOfList }
#define ORD_BI { kvImageBufferTypeCode_Luminance, kvImageBufferTypeCode_Chroma, kvImageBufferTypeCode_EndOfList }
#define ORD_TRI { kvImageBufferTypeCode_Luminance, kvImageBufferTypeCode_Cb, kvImageBufferTypeCode_Cr, kvImageBufferTypeCode_EndOfList }

static const VICVFormatDesc kCVFormatTable[] = {
    { kCVPixelFormatType_32ARGB, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeU8Full, VIPackingVIFormat, 1, CH_RGBA, ORD_CHUNKY, 8, 32, VIAlphaFirst, VIOrderDefault, false },
    { kCVPixelFormatType_32BGRA, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeU8Full, VIPackingVIFormat, 1, CH_RGBA, ORD_CHUNKY, 8, 32, VIAlphaFirst, VIOrder32Little, false },
    { kCVPixelFormatType_32RGBA, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeU8Full, VIPackingVIFormat, 1, CH_RGBA, ORD_CHUNKY, 8, 32, VIAlphaLast, VIOrderDefault, false },
    { kCVPixelFormatType_32ABGR, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeU8Full, VIPackingVIFormat, 1, CH_RGBA, ORD_CHUNKY, 8, 32, VIAlphaLast, VIOrder32Little, false },
    { kCVPixelFormatType_24RGB, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU8Full, VIPackingVIFormat, 1, CH_RGB, ORD_CHUNKY, 8, 24, VIAlphaNone, VIOrderDefault, false },
    { kCVPixelFormatType_24BGR, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU8Full, VIPacking24BGR, 1, CH_RGB, ORD_CHUNKY, 8, 24, VIAlphaNone, VIOrderDefault, false },
    { kCVPixelFormatType_48RGB, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU16Full, VIPackingVIFormat, 1, CH_RGB, ORD_CHUNKY, 16, 48, VIAlphaNone, VIOrder16Big, false },
    { kCVPixelFormatType_64ARGB, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeU16Full, VIPackingVIFormat, 1, CH_RGBA, ORD_CHUNKY, 16, 64, VIAlphaFirst, VIOrder16Big, false },
    { kCVPixelFormatType_64RGBAHalf, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeFloat, VIPackingVIFormat, 1, CH_RGBA, ORD_CHUNKY, 16, 64, VIAlphaLast, VIOrder16Little, true },
    { kCVPixelFormatType_128RGBAFloat, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeFloat, VIPackingVIFormat, 1, CH_RGBA, ORD_CHUNKY, 32, 128, VIAlphaLast, VIOrder32Little, true },
    { kCVPixelFormatType_16BE555, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU5, VIPackingVIFormat, 1, CH_RGB, ORD_CHUNKY, 5, 16, VIAlphaNoneSkipFirst, VIOrder16Big, false },
    { kCVPixelFormatType_16LE555, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU5, VIPackingVIFormat, 1, CH_RGB, ORD_CHUNKY, 5, 16, VIAlphaNoneSkipFirst, VIOrder16Little, false },
    { kCVPixelFormatType_16LE5551, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeU5, VIPackingVIFormat, 1, CH_RGBA, ORD_CHUNKY, 5, 16, VIAlphaLast, VIOrder16Little, false },
    { kCVPixelFormatType_16BE565, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU5, VIPackingVIFormat, 1, CH_RGB, ORD_CHUNKY, 5, 16, VIAlphaNone, VIOrder16Big, false },
    { kCVPixelFormatType_16LE565, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU5, VIPackingVIFormat, 1, CH_RGB, ORD_CHUNKY, 5, 16, VIAlphaNone, VIOrder16Little, false },
    { kCVPixelFormatType_30RGB, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU10Full, VIPackingNone, 1, CH_RGB, ORD_CHUNKY, 10, 32, 0, 0, false },
    { kCVPixelFormatType_30RGBLEPackedWideGamut, kCGColorSpaceModelRGB, 3, false, false, false, VIRangeU10Full, VIPackingNone, 1, CH_RGB, ORD_CHUNKY, 10, 32, 0, 0, false },
    { kCVPixelFormatType_ARGB2101010LEPacked, kCGColorSpaceModelRGB, 4, true, false, false, VIRangeU10Full, VIPackingNone, 1, CH_RGBA, ORD_CHUNKY, 10, 32, 0, 0, false },
    { kCVPixelFormatType_1Monochrome, kCGColorSpaceModelMonochrome, 1, false, false, false, VIRangeU1, VIPackingVIFormat, 1, CH_GRAY, ORD_CHUNKY, 1, 1, VIAlphaNone, VIOrderDefault, false },
    { kCVPixelFormatType_OneComponent8, kCGColorSpaceModelMonochrome, 1, false, false, false, VIRangeU8Full, VIPackingVIFormat, 1, CH_GRAY, ORD_CHUNKY, 8, 8, VIAlphaNone, VIOrderDefault, false },
    { kCVPixelFormatType_OneComponent16, kCGColorSpaceModelMonochrome, 1, false, false, false, VIRangeU16Full, VIPackingVIFormat, 1, CH_GRAY, ORD_CHUNKY, 16, 16, VIAlphaNone, VIOrder16Little, false },
    { kCVPixelFormatType_16Gray, kCGColorSpaceModelMonochrome, 1, false, false, false, VIRangeU16Full, VIPackingVIFormat, 1, CH_GRAY, ORD_CHUNKY, 16, 16, VIAlphaNone, VIOrder16Big, false },
    { kCVPixelFormatType_32AlphaGray, kCGColorSpaceModelMonochrome, 2, true, false, false, VIRangeU16Full, VIPackingVIFormat, 1, CH_GRAYA, ORD_CHUNKY, 16, 32, VIAlphaFirst, VIOrder16Big, false },
    { kCVPixelFormatType_OneComponent16Half, kCGColorSpaceModelMonochrome, 1, false, false, false, VIRangeFloat, VIPackingVIFormat, 1, CH_GRAY, ORD_CHUNKY, 16, 16, VIAlphaNone, VIOrder16Little, true },
    { kCVPixelFormatType_OneComponent32Float, kCGColorSpaceModelMonochrome, 1, false, false, false, VIRangeFloat, VIPackingVIFormat, 1, CH_GRAY, ORD_CHUNKY, 32, 32, VIAlphaNone, VIOrder32Little, true },
    { kCVPixelFormatType_8Indexed, kCGColorSpaceModelIndexed, 1, false, false, false, VIRangeU8Full, VIPackingNone, 1, CH_IDX, ORD_CHUNKY, 8, 8, 0, 0, false },
    { kCVPixelFormatType_TwoComponent8, kCGColorSpaceModelUnknown, 2, false, false, false, VIRangeU8Full, VIPackingNone, 1, CH_2C, ORD_CHUNKY, 8, 16, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr8, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Video, VIPacking2vuy, 1, CH_YUV, ORD_YUV, 8, 16, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr8_yuvs, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Video, VIPackingYuvs, 1, CH_YUV, ORD_YUV, 8, 16, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr8FullRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Full, VIPackingYuvf, 1, CH_YUV, ORD_YUV, 8, 16, 0, 0, false },
    { kCVPixelFormatType_444YpCbCr8, kCGColorSpaceModelRGB, 3, false, true, false, VIRangeYCbCr8Video, VIPackingV308, 1, CH_YUV, ORD_YUV, 8, 24, 0, 0, false },
    { kCVPixelFormatType_4444YpCbCrA8, kCGColorSpaceModelRGB, 4, true, true, false, VIRangeYCbCr8Video, VIPackingV408, 1, CH_YUVA, ORD_YUV, 8, 32, 0, 0, false },
    { kCVPixelFormatType_4444YpCbCrA8R, kCGColorSpaceModelRGB, 4, true, true, false, VIRangeYCbCr8Video, VIPackingR408, 1, CH_YUVA, ORD_YUV, 8, 32, 0, 0, false },
    { kCVPixelFormatType_4444AYpCbCr8, kCGColorSpaceModelRGB, 4, true, true, false, VIRangeYCbCr8Video, VIPackingY408, 1, CH_YUVA, ORD_YUV, 8, 32, 0, 0, false },
    { kCVPixelFormatType_4444AYpCbCr16, kCGColorSpaceModelRGB, 4, true, true, false, VIRangeYCbCr16Video, VIPackingY416, 1, CH_YUVA, ORD_YUV, 16, 64, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr16, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr16Video, VIPackingV216, 1, CH_YUV, ORD_YUV, 16, 32, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr10, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr10Video, VIPackingNone, 1, CH_YUV, ORD_YUV, 10, 0, 0, 0, false },
    { kCVPixelFormatType_444YpCbCr10, kCGColorSpaceModelRGB, 3, false, true, false, VIRangeYCbCr10Video, VIPackingNone, 1, CH_YUV, ORD_YUV, 10, 32, 0, 0, false },
    { kCVPixelFormatType_420YpCbCr8Planar, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Video, VIPackingTri420, 3, CH_YUV, ORD_TRI, 8, 8, 0, 0, false },
    { kCVPixelFormatType_420YpCbCr8PlanarFullRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Full, VIPackingTri420, 3, CH_YUV, ORD_TRI, 8, 8, 0, 0, false },
    { kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Video, VIPackingBi420, 2, CH_YUV, ORD_BI, 8, 8, 0, 0, false },
    { kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Full, VIPackingBi420, 2, CH_YUV, ORD_BI, 8, 8, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr8BiPlanarVideoRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Video, VIPackingBi422, 2, CH_YUV, ORD_BI, 8, 8, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr8BiPlanarFullRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr8Full, VIPackingBi422, 2, CH_YUV, ORD_BI, 8, 8, 0, 0, false },
    { kCVPixelFormatType_444YpCbCr8BiPlanarVideoRange, kCGColorSpaceModelRGB, 3, false, true, false, VIRangeYCbCr8Video, VIPackingBi444, 2, CH_YUV, ORD_BI, 8, 8, 0, 0, false },
    { kCVPixelFormatType_444YpCbCr8BiPlanarFullRange, kCGColorSpaceModelRGB, 3, false, true, false, VIRangeYCbCr8Full, VIPackingBi444, 2, CH_YUV, ORD_BI, 8, 8, 0, 0, false },
    { kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr10Video, VIPackingNone, 2, CH_YUV, ORD_BI, 10, 16, 0, 0, false },
    { kCVPixelFormatType_420YpCbCr10BiPlanarFullRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr10Full, VIPackingNone, 2, CH_YUV, ORD_BI, 10, 16, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr10BiPlanarVideoRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr10Video, VIPackingNone, 2, CH_YUV, ORD_BI, 10, 16, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr10BiPlanarFullRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr10Full, VIPackingNone, 2, CH_YUV, ORD_BI, 10, 16, 0, 0, false },
    { kCVPixelFormatType_444YpCbCr10BiPlanarVideoRange, kCGColorSpaceModelRGB, 3, false, true, false, VIRangeYCbCr10Video, VIPackingNone, 2, CH_YUV, ORD_BI, 10, 16, 0, 0, false },
    { kCVPixelFormatType_444YpCbCr10BiPlanarFullRange, kCGColorSpaceModelRGB, 3, false, true, false, VIRangeYCbCr10Full, VIPackingNone, 2, CH_YUV, ORD_BI, 10, 16, 0, 0, false },
    { kCVPixelFormatType_422YpCbCr16BiPlanarVideoRange, kCGColorSpaceModelRGB, 3, false, true, true, VIRangeYCbCr16Video, VIPackingNone, 2, CH_YUV, ORD_BI, 16, 16, 0, 0, false },
    { kCVPixelFormatType_444YpCbCr16BiPlanarVideoRange, kCGColorSpaceModelRGB, 3, false, true, false, VIRangeYCbCr16Video, VIPackingNone, 2, CH_YUV, ORD_BI, 16, 16, 0, 0, false },
};

static const VICVFormatDesc *findFormatDesc(uint32_t code) {
    for (size_t i = 0; i < sizeof(kCVFormatTable) / sizeof(kCVFormatTable[0]); i++) {
        if (kCVFormatTable[i].formatCode == code)
            return &kCVFormatTable[i];
    }
    return NULL;
}

static bool colorSpaceMatchesModel(CGColorSpaceRef cs, CGColorSpaceModel expected) {
    if (!cs)
        return true;
    CGColorSpaceModel m = CGColorSpaceGetModel(cs);
    return (expected == kCGColorSpaceModelUnknown) ? (m == kCGColorSpaceModelRGB || m == kCGColorSpaceModelMonochrome) : (m == expected);
}

static bool isValidChromaSiting(CFStringRef s) {
    if (!s || CFGetTypeID(s) != CFStringGetTypeID())
        return false;
    return CFEqual(s, kCVImageBufferChromaLocation_Left) || CFEqual(s, kCVImageBufferChromaLocation_Bottom) ||
           CFEqual(s, kCVImageBufferChromaLocation_BottomLeft) || CFEqual(s, kCVImageBufferChromaLocation_Center) ||
           CFEqual(s, kCVImageBufferChromaLocation_DV420) || CFEqual(s, kCVImageBufferChromaLocation_Top) ||
           CFEqual(s, kCVImageBufferChromaLocation_TopLeft);
}

static bool matrixInvertible(const vImage_ARGBToYpCbCrMatrix *m) {
    double a[9] = { m->R_Yp, m->G_Yp, m->B_Yp, m->R_Cb, m->G_Cb, m->B_Cb_R_Cr, m->B_Cb_R_Cr, m->G_Cr, m->B_Cr };
    for (int i = 0; i < 9; i++)
        if (!isfinite(a[i]))
            return false;
    double det = a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) + a[2] * (a[3] * a[7] - a[4] * a[6]);
    return fabs(det) > 1e-7;
}

static void initDefaultChannelDescs(const VICVFormatDesc *desc, vImageChannelDescription out[4]) {
    vImageChannelDescription stdFull = { 0, 0, 255, 255 };
    switch (desc->rangeKind) {
    case VIRangeU1: stdFull = (vImageChannelDescription){ 0, 0, 1, 1 }; break;
    case VIRangeU5: stdFull = (vImageChannelDescription){ 0, 0, 31, 31 }; break;
    case VIRangeU10Full: stdFull = (vImageChannelDescription){ 0, 0, 1023, 1023 }; break;
    case VIRangeU16Full: stdFull = (vImageChannelDescription){ 0, 0, 65535, 65535 }; break;
    case VIRangeFloat: stdFull = (vImageChannelDescription){ -INFINITY, 0, 1, INFINITY }; break;
    case VIRangeYCbCr8Video:
        out[0] = (vImageChannelDescription){ 16, 16, 235, 235 };
        out[1] = out[2] = (vImageChannelDescription){ 16, 128, 240, 240 };
        out[3] = stdFull;
        return;
    case VIRangeYCbCr8Full:
        out[0] = stdFull;
        out[1] = out[2] = (vImageChannelDescription){ 0, 128, 255, 255 };
        out[3] = stdFull;
        return;
    case VIRangeYCbCr10Video:
        out[0] = (vImageChannelDescription){ 64, 64, 940, 940 };
        out[1] = out[2] = (vImageChannelDescription){ 64, 512, 960, 960 };
        out[3] = (vImageChannelDescription){ 0, 0, 1023, 1023 };
        return;
    case VIRangeYCbCr10Full:
        out[0] = (vImageChannelDescription){ 0, 0, 1023, 1023 };
        out[1] = out[2] = (vImageChannelDescription){ 0, 512, 1023, 1023 };
        out[3] = (vImageChannelDescription){ 0, 0, 1023, 1023 };
        return;
    case VIRangeYCbCr16Video:
        out[0] = (vImageChannelDescription){ 4096, 4096, 60160, 60160 };
        out[1] = out[2] = (vImageChannelDescription){ 4096, 32768, 61440, 61440 };
        out[3] = (vImageChannelDescription){ 0, 0, 65535, 65535 };
        return;
    default: break;
    }
    for (int i = 0; i < 4; i++)
        out[i] = stdFull;
}

static void cvImageFormatFinalize(CFTypeRef cf) {
    struct vImageCVImageFormat *fmt = (struct vImageCVImageFormat *)cf;
    if (fmt->userDataReleaseCallback)
        fmt->userDataReleaseCallback(fmt, fmt->userData);
    if (fmt->colorSpace)
        CGColorSpaceRelease(fmt->colorSpace);
    if (fmt->chromaSiting)
        CFRelease(fmt->chromaSiting);
}

static Boolean cvImageFormatEqual(CFTypeRef a, CFTypeRef b) {
    const struct vImageCVImageFormat *fa = (const struct vImageCVImageFormat *)a;
    const struct vImageCVImageFormat *fb = (const struct vImageCVImageFormat *)b;
    if (fa == fb)
        return true;
    if (fa->desc != fb->desc || fa->alphaIsOneHint != fb->alphaIsOneHint || fa->hasMatrix != fb->hasMatrix)
        return false;
    if ((fa->colorSpace == NULL) != (fb->colorSpace == NULL) || (fa->colorSpace && !CFEqual(fa->colorSpace, fb->colorSpace)))
        return false;
    if ((fa->chromaSiting == NULL) != (fb->chromaSiting == NULL) || (fa->chromaSiting && !CFEqual(fa->chromaSiting, fb->chromaSiting)))
        return false;
    if (fa->hasMatrix && memcmp(&fa->matrix, &fb->matrix, sizeof(fa->matrix)) != 0)
        return false;
    return memcmp(fa->channelDescriptions, fb->channelDescriptions, sizeof(vImageChannelDescription) * fa->desc->channelCount) == 0;
}

static CFHashCode fnv1aMix(CFHashCode h, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0; i < len; i++) {
        h ^= p[i];
        h *= (CFHashCode)16777619u;
    }
    return h;
}

static CFHashCode cvImageFormatHash(CFTypeRef cf) {
    const struct vImageCVImageFormat *f = (const struct vImageCVImageFormat *)cf;
    CFHashCode h = (CFHashCode)2166136261u;
    h = fnv1aMix(h, &f->desc->formatCode, sizeof(f->desc->formatCode));
    h = fnv1aMix(h, &f->alphaIsOneHint, sizeof(f->alphaIsOneHint));
    h = fnv1aMix(h, &f->hasMatrix, sizeof(f->hasMatrix));
    if (f->hasMatrix)
        h = fnv1aMix(h, &f->matrix, sizeof(f->matrix));
    h = fnv1aMix(h, f->channelDescriptions, sizeof(vImageChannelDescription) * f->desc->channelCount);
    if (f->colorSpace) {
        CFHashCode csHash = CFHash(f->colorSpace);
        h = fnv1aMix(h, &csHash, sizeof(csHash));
    }
    if (f->chromaSiting) {
        CFHashCode sHash = CFHash(f->chromaSiting);
        h = fnv1aMix(h, &sHash, sizeof(sHash));
    }
    return h;
}

static CFTypeID cvImageFormatTypeID(void) {
    static CFTypeID typeID;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        static const CFRuntimeClass cls = { .version = 0, .className = "vImageCVImageFormat", .finalize = cvImageFormatFinalize, .equal = cvImageFormatEqual, .hash = cvImageFormatHash };
        typeID = _CFRuntimeRegisterClass(&cls);
    });
    return typeID;
}

vImageCVImageFormatRef vImageCVImageFormat_Create(uint32_t imageFormatType, const vImage_ARGBToYpCbCrMatrix *matrix,
                                                  CFStringRef cvImageBufferChromaLocation, CGColorSpaceRef baseColorspace, int alphaIsOneHint) {
    const VICVFormatDesc *desc = findFormatDesc(imageFormatType);
    if (!desc || !colorSpaceMatchesModel(baseColorspace, desc->colorModel))
        return NULL;
    if (cvImageBufferChromaLocation != NULL && !isValidChromaSiting(cvImageBufferChromaLocation))
        return NULL;
    if (desc->isYpCbCr && matrix != NULL && !matrixInvertible(matrix))
        return NULL;

    struct vImageCVImageFormat *fmt = (struct vImageCVImageFormat *)_CFRuntimeCreateInstance(NULL, cvImageFormatTypeID(), sizeof(struct vImageCVImageFormat) - sizeof(CFRuntimeBase), NULL);
    if (!fmt)
        return NULL;
    memset((char *)fmt + sizeof(CFRuntimeBase), 0, sizeof(struct vImageCVImageFormat) - sizeof(CFRuntimeBase));
    fmt->desc = desc;
    fmt->colorSpace = baseColorspace ? CGColorSpaceRetain(baseColorspace) : NULL;
    if (desc->needsChromaSiting && cvImageBufferChromaLocation)
        fmt->chromaSiting = (CFStringRef)CFRetain(cvImageBufferChromaLocation);
    if (desc->isYpCbCr && matrix) {
        fmt->hasMatrix = true;
        fmt->matrixType = kvImageMatrixType_ARGBToYpCbCrMatrix;
        fmt->matrix = *matrix;
        if (matrix == kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4 || matrix == kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2)
            fmt->predefinedMatrix = matrix;
    }
    fmt->alphaIsOneHint = desc->hasAlpha ? (alphaIsOneHint != 0) : 1;
    initDefaultChannelDescs(desc, fmt->channelDescriptions);
    return fmt;
}

vImageCVImageFormatRef vImageCVImageFormat_Copy(vImageConstCVImageFormatRef format) {
    if (!format)
        return NULL;
    struct vImageCVImageFormat *copy = (struct vImageCVImageFormat *)_CFRuntimeCreateInstance(NULL, cvImageFormatTypeID(), sizeof(struct vImageCVImageFormat) - sizeof(CFRuntimeBase), NULL);
    if (!copy)
        return NULL;
    memset((char *)copy + sizeof(CFRuntimeBase), 0, sizeof(struct vImageCVImageFormat) - sizeof(CFRuntimeBase));
    copy->desc = format->desc;
    copy->colorSpace = format->colorSpace ? CGColorSpaceRetain(format->colorSpace) : NULL;
    copy->chromaSiting = format->chromaSiting ? (CFStringRef)CFRetain(format->chromaSiting) : NULL;
    copy->hasMatrix = format->hasMatrix;
    copy->matrixType = format->matrixType;
    copy->matrix = format->matrix;
    copy->predefinedMatrix = format->predefinedMatrix;
    copy->alphaIsOneHint = format->alphaIsOneHint;
    memcpy(copy->channelDescriptions, format->channelDescriptions, sizeof(copy->channelDescriptions));
    return copy;
}

void vImageCVImageFormat_Retain(vImageCVImageFormatRef fmt) { if (fmt) CFRetain(fmt); }
void vImageCVImageFormat_Release(vImageCVImageFormatRef fmt) { if (fmt) CFRelease(fmt); }

vImageCVImageFormatRef vImageCVImageFormat_CreateWithCVPixelBuffer(CVPixelBufferRef buffer) {
    if (!buffer)
        return NULL;
    const VICVFormatDesc *desc = findFormatDesc(CVPixelBufferGetPixelFormatType(buffer));
    if (!desc)
        return NULL;

    CGColorSpaceRef cs = NULL;
    bool releaseCS = false;
    CFTypeRef csAtt = CVBufferGetAttachment(buffer, kCVImageBufferCGColorSpaceKey, NULL);
    if (csAtt && CFGetTypeID(csAtt) == CGColorSpaceGetTypeID()) {
        cs = (CGColorSpaceRef)csAtt;
    } else {
        CFTypeRef prim = CVBufferGetAttachment(buffer, kCVImageBufferColorPrimariesKey, NULL);
        CFTypeRef tf = CVBufferGetAttachment(buffer, kCVImageBufferTransferFunctionKey, NULL);
        bool isLinear = (tf && CFGetTypeID(tf) == CFStringGetTypeID() && CFEqual(tf, kCVImageBufferTransferFunction_Linear));
        if (prim && CFGetTypeID(prim) == CFStringGetTypeID()) {
            CFStringRef name = NULL;
            if (CFEqual(prim, kCVImageBufferColorPrimaries_ITU_R_709_2))
                name = isLinear ? kCGColorSpaceLinearSRGB : kCGColorSpaceITUR_709;
            else if (CFEqual(prim, kCVImageBufferColorPrimaries_ITU_R_2020))
                name = kCGColorSpaceITUR_2020;
            else if (CFEqual(prim, kCVImageBufferColorPrimaries_P3_D65))
                name = isLinear ? kCGColorSpaceLinearDisplayP3 : kCGColorSpaceDisplayP3;
            else if (CFEqual(prim, kCVImageBufferColorPrimaries_SMPTE_C) || CFEqual(prim, kCVImageBufferColorPrimaries_EBU_3213))
                name = isLinear ? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB;
            if (name) {
                cs = CGColorSpaceCreateWithName(name);
                releaseCS = (cs != NULL);
            }
        }
    }
    if (cs && !colorSpaceMatchesModel(cs, desc->colorModel)) {
        if (releaseCS)
            CGColorSpaceRelease(cs);
        cs = NULL;
        releaseCS = false;
    }

    const vImage_ARGBToYpCbCrMatrix *mat = NULL;
    if (desc->isYpCbCr) {
        CFTypeRef mAtt = CVBufferGetAttachment(buffer, kCVImageBufferYCbCrMatrixKey, NULL);
        if (mAtt && CFGetTypeID(mAtt) == CFStringGetTypeID()) {
            if (CFEqual(mAtt, kCVImageBufferYCbCrMatrix_ITU_R_601_4)) mat = kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4;
            else if (CFEqual(mAtt, kCVImageBufferYCbCrMatrix_ITU_R_709_2)) mat = kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2;
            else if (CFEqual(mAtt, kCVImageBufferYCbCrMatrix_ITU_R_2020)) mat = &s_argb_to_ypcbcr_2020;
            else if (CFEqual(mAtt, kCVImageBufferYCbCrMatrix_SMPTE_240M_1995)) mat = &s_argb_to_ypcbcr_240m;
        }
    }

    CFStringRef siting = NULL;
    if (desc->needsChromaSiting) {
        CFTypeRef sAtt = CVBufferGetAttachment(buffer, kCVImageBufferChromaLocationTopFieldKey, NULL);
        if (!sAtt)
            sAtt = CVBufferGetAttachment(buffer, CFSTR("CVImageBufferChromaLocationBottomField"), NULL);
        if (sAtt && isValidChromaSiting((CFStringRef)sAtt))
            siting = (CFStringRef)sAtt;
    }

    CFTypeRef opaqueAtt = CVBufferGetAttachment(buffer, CFSTR("AlphaChannelIsOpaque"), NULL);
    vImageCVImageFormatRef fmt = vImageCVImageFormat_Create(desc->formatCode, mat, siting, cs, opaqueAtt == kCFBooleanTrue ? 1 : 0);
    if (releaseCS)
        CGColorSpaceRelease(cs);
    return fmt;
}

uint32_t vImageCVImageFormat_GetFormatCode(vImageConstCVImageFormatRef format) { return format ? format->desc->formatCode : 0; }
uint32_t vImageCVImageFormat_GetChannelCount(vImageConstCVImageFormatRef format) { return format ? format->desc->channelCount : 0; }
const vImageBufferTypeCode *vImageCVImageFormat_GetChannelNames(vImageConstCVImageFormatRef format) { return format ? format->desc->channelNames : NULL; }
CGColorSpaceRef vImageCVImageFormat_GetColorSpace(vImageConstCVImageFormatRef format) { return format ? format->colorSpace : NULL; }
CFStringRef vImageCVImageFormat_GetChromaSiting(vImageConstCVImageFormatRef format) { return format ? format->chromaSiting : NULL; }
void *vImageCVImageFormat_GetUserData(vImageConstCVImageFormatRef format) { return format ? format->userData : NULL; }

vImage_Error vImageCVImageFormat_SetColorSpace(vImageCVImageFormatRef format, CGColorSpaceRef colorspace) {
    if (!format)
        return kvImageInvalidImageFormat;
    if (!colorSpaceMatchesModel(colorspace, format->desc->colorModel))
        return kvImageInvalidParameter;
    CGColorSpaceRef retained = colorspace ? CGColorSpaceRetain(colorspace) : NULL;
    if (format->colorSpace)
        CGColorSpaceRelease(format->colorSpace);
    format->colorSpace = retained;
    return kvImageNoError;
}

vImage_Error vImageCVImageFormat_SetChromaSiting(vImageCVImageFormatRef format, CFStringRef siting) {
    if (!format)
        return kvImageInvalidImageFormat;
    if (siting != NULL && !isValidChromaSiting(siting))
        return kvImageInvalidParameter;
    if (!format->desc->needsChromaSiting)
        return kvImageNoError;
    CFStringRef retained = siting ? (CFStringRef)CFRetain(siting) : NULL;
    if (format->chromaSiting)
        CFRelease(format->chromaSiting);
    format->chromaSiting = retained;
    return kvImageNoError;
}

const void *vImageCVImageFormat_GetConversionMatrix(vImageConstCVImageFormatRef format, vImageMatrixType *outType) {
    if (!format || !format->desc->isYpCbCr || !format->hasMatrix) {
        if (outType) *outType = kvImageMatrixType_None;
        return NULL;
    }
    if (outType) *outType = format->matrixType;
    return format->predefinedMatrix ? format->predefinedMatrix : &format->matrix;
}

vImage_Error vImageCVImageFormat_CopyConversionMatrix(vImageCVImageFormatRef format, const void *matrix, vImageMatrixType inType) {
    if (!format || !matrix)
        return kvImageNullPointerArgument;
    if (!format->desc->isYpCbCr)
        return (inType == kvImageMatrixType_None || inType == kvImageMatrixType_ARGBToYpCbCrMatrix) ? kvImageNoError : kvImageInvalidParameter;
    if (inType != kvImageMatrixType_ARGBToYpCbCrMatrix)
        return kvImageInvalidParameter;
    const vImage_ARGBToYpCbCrMatrix *m = (const vImage_ARGBToYpCbCrMatrix *)matrix;
    if (!matrixInvertible(m))
        return kvImageInvalidParameter;
    format->hasMatrix = true;
    format->matrixType = inType;
    format->matrix = *m;
    format->predefinedMatrix = (m == kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4 || m == kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2) ? m : NULL;
    return kvImageNoError;
}

int vImageCVImageFormat_GetAlphaHint(vImageConstCVImageFormatRef format) { return !format ? 0 : (format->desc->hasAlpha ? format->alphaIsOneHint : 1); }

vImage_Error vImageCVImageFormat_SetAlphaHint(vImageCVImageFormatRef format, int alphaIsOne) {
    if (!format)
        return kvImageInvalidParameter;
    if (format->desc->hasAlpha)
        format->alphaIsOneHint = (alphaIsOne != 0);
    return kvImageNoError;
}

const vImageChannelDescription *vImageCVImageFormat_GetChannelDescription(vImageConstCVImageFormatRef format, vImageBufferTypeCode type) {
    if (!format || type == kvImageBufferTypeCode_EndOfList)
        return NULL;
    for (uint8_t i = 0; i < format->desc->channelCount; i++) {
        if (format->desc->channelNames[i] == type)
            return &format->channelDescriptions[i];
    }
    return NULL;
}

vImage_Error vImageCVImageFormat_CopyChannelDescription(vImageCVImageFormatRef format, const vImageChannelDescription *desc, vImageBufferTypeCode type) {
    if (!format || !desc)
        return kvImageNullPointerArgument;
    if (type == kvImageBufferTypeCode_EndOfList || isnan(desc->min) || isnan(desc->max) || !isfinite(desc->zero) || !isfinite(desc->full) || desc->min > desc->max)
        return kvImageInvalidParameter;
    for (uint8_t i = 0; i < format->desc->channelCount; i++) {
        if (format->desc->channelNames[i] == type) {
            format->channelDescriptions[i] = *desc;
            return kvImageNoError;
        }
    }
    return kvImageInvalidParameter;
}

vImage_Error vImageCVImageFormat_SetUserData(vImageCVImageFormatRef format, void *userData, void (*userDataReleaseCallback)(vImageCVImageFormatRef, void *)) {
    if (!format)
        return kvImageInvalidImageFormat;
    if (format->userDataReleaseCallback)
        format->userDataReleaseCallback(format, format->userData);
    format->userData = userData;
    format->userDataReleaseCallback = userDataReleaseCallback;
    return kvImageNoError;
}

