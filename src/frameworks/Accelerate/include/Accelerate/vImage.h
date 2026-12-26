/*
 This file is part of Darling.

 Copyright (C) 2017-2026 Lubos Dolezel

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

// The part of the vImage API that Darling implements: image buffers, the buffer and CGImage utilities and the
// vImageConverter / vImageConvert_AnyToAny conversion between CGImage-style pixel formats. The names, values and
// semantics follow the public vImage documentation.

#ifndef _Accelerate_vImage_H_
#define _Accelerate_vImage_H_

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#if defined(__has_include)
#if __has_include(<CoreVideo/CVPixelBuffer.h>) && !defined(vImage_CVUtilities_h)
#include <CoreVideo/CVPixelBuffer.h>
#endif
#endif
#if !defined(CVPIXELBUFFER_H) && !defined(_COREVIDEO_CVBUFFER_H_)
struct __CVBuffer;
typedef struct __CVBuffer *CVPixelBufferRef;
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifndef __has_attribute
#   define __has_attribute(a) 0
#endif

#ifndef VIMAGE_NON_NULL
#if __has_attribute(nonnull)
#   define VIMAGE_NON_NULL(...) __attribute__((nonnull(__VA_ARGS__)))
#else
#   define VIMAGE_NON_NULL(...)
#endif
#endif

#ifndef VIMAGE_PF
#   define VIMAGE_PF __attribute__((visibility("default")))
#endif

typedef unsigned long vImagePixelCount;

typedef struct vImage_Buffer {
    void *data;
    vImagePixelCount height;
    vImagePixelCount width;
    size_t rowBytes;
} vImage_Buffer;

typedef uint32_t vImage_Flags;
typedef ssize_t vImage_Error;

enum {
    kvImageNoError = 0,
    kvImageRoiLargerThanInputBuffer = -21766,
    kvImageInvalidKernelSize = -21767,
    kvImageInvalidEdgeStyle = -21768,
    kvImageInvalidOffset_X = -21769,
    kvImageInvalidOffset_Y = -21770,
    kvImageMemoryAllocationError = -21771,
    kvImageNullPointerArgument = -21772,
    kvImageInvalidParameter = -21773,
    kvImageBufferSizeMismatch = -21774,
    kvImageUnknownFlagsBit = -21775,
    kvImageInternalError = -21776,
    kvImageInvalidRowBytes = -21777,
    kvImageInvalidImageFormat = -21778,
    kvImageColorSyncIsAbsent = -21779,
    kvImageOutOfPlaceOperationRequired = -21780,
    kvImageInvalidImageObject = -21781,
    kvImageInvalidCVImageFormat = -21782,
    kvImageUnsupportedConversion = -21783,
    kvImageCoreVideoIsAbsent = -21784
};

enum {
    kvImageNoFlags = 0,
    kvImageLeaveAlphaUnchanged = 1,
    kvImageCopyInPlace = 2,
    kvImageBackgroundColorFill = 4,
    kvImageEdgeExtend = 8,
    kvImageDoNotTile = 16,
    kvImageHighQualityResampling = 32,
    kvImageTruncateKernel = 64,
    kvImageGetTempBufferSize = 128,
    kvImagePrintDiagnosticsToConsole = 256,
    kvImageNoAllocate = 512,
    kvImageHDRContent = 1024,
    kvImageDoNotClamp = 2048,
    kvImageUseFP16Accumulator = 4096
};

typedef uint8_t Pixel_8;
typedef float Pixel_F;
typedef int16_t Pixel_16Q12;
typedef uint8_t Pixel_8888[4];
typedef uint16_t Pixel_16F;
typedef uint16_t Pixel_ARGB_16U[4];
typedef int16_t Pixel_ARGB_16S[4];
typedef float Pixel_FFFF[4];
typedef uint16_t Pixel_16U;

// A pixel format that CoreGraphics can describe. colorSpace NULL means the device RGB colour space (the sRGB
// primaries and curve); version must be 0; decode is NULL or two values per colour component.
typedef struct vImage_CGImageFormat {
    uint32_t bitsPerComponent;
    uint32_t bitsPerPixel;
    CGColorSpaceRef colorSpace;
    CGBitmapInfo bitmapInfo;
    uint32_t version;
    const CGFloat *decode;
    CGColorRenderingIntent renderingIntent;
} vImage_CGImageFormat;

typedef struct vImageConverter *vImageConverterRef;

// The kind of data in one buffer of a converter's source or destination list. The list ends with kvImageBufferTypeCode_EndOfList.
typedef uint32_t vImageBufferTypeCode;
enum {
    kvImageBufferTypeCode_EndOfList = 0,
    kvImageBufferTypeCode_ColorSpaceChannel1,
    kvImageBufferTypeCode_ColorSpaceChannel2,
    kvImageBufferTypeCode_ColorSpaceChannel3,
    kvImageBufferTypeCode_ColorSpaceChannel4,
    kvImageBufferTypeCode_ColorSpaceChannel5,
    kvImageBufferTypeCode_ColorSpaceChannel6,
    kvImageBufferTypeCode_ColorSpaceChannel7,
    kvImageBufferTypeCode_ColorSpaceChannel8,
    kvImageBufferTypeCode_ColorSpaceChannel9,
    kvImageBufferTypeCode_ColorSpaceChannel10,
    kvImageBufferTypeCode_ColorSpaceChannel11,
    kvImageBufferTypeCode_ColorSpaceChannel12,
    kvImageBufferTypeCode_ColorSpaceChannel13,
    kvImageBufferTypeCode_ColorSpaceChannel14,
    kvImageBufferTypeCode_ColorSpaceChannel15,
    kvImageBufferTypeCode_ColorSpaceChannel16,
    kvImageBufferTypeCode_Alpha,
    kvImageBufferTypeCode_Indexed,
    kvImageBufferTypeCode_CVPixelBuffer_YCbCr,
    kvImageBufferTypeCode_Luminance,
    kvImageBufferTypeCode_Chroma,
    kvImageBufferTypeCode_Cb,
    kvImageBufferTypeCode_Cr,
    kvImageBufferTypeCode_CGFormat,
    kvImageBufferTypeCode_Chunky,
    kvImageBufferTypeCode_UniqueFormatCount,
    kvImageBufferTypeCode_Monochrome = kvImageBufferTypeCode_ColorSpaceChannel1,
    kvImageBufferTypeCode_RGB_Red = kvImageBufferTypeCode_ColorSpaceChannel1,
    kvImageBufferTypeCode_RGB_Green = kvImageBufferTypeCode_ColorSpaceChannel2,
    kvImageBufferTypeCode_RGB_Blue = kvImageBufferTypeCode_ColorSpaceChannel3,
    kvImageBufferTypeCode_CMYK_Cyan = kvImageBufferTypeCode_ColorSpaceChannel1,
    kvImageBufferTypeCode_CMYK_Magenta = kvImageBufferTypeCode_ColorSpaceChannel2,
    kvImageBufferTypeCode_CMYK_Yellow = kvImageBufferTypeCode_ColorSpaceChannel3,
    kvImageBufferTypeCode_CMYK_Black = kvImageBufferTypeCode_ColorSpaceChannel4,
    kvImageBufferTypeCode_XYZ_X = kvImageBufferTypeCode_ColorSpaceChannel1,
    kvImageBufferTypeCode_XYZ_Y = kvImageBufferTypeCode_ColorSpaceChannel2,
    kvImageBufferTypeCode_XYZ_Z = kvImageBufferTypeCode_ColorSpaceChannel3,
    kvImageBufferTypeCode_LAB_L = kvImageBufferTypeCode_ColorSpaceChannel1,
    kvImageBufferTypeCode_LAB_A = kvImageBufferTypeCode_ColorSpaceChannel2,
    kvImageBufferTypeCode_LAB_B = kvImageBufferTypeCode_ColorSpaceChannel3
};

// ---- vImage_Buffer utilities

// Fills in buf's height, width and the preferred rowBytes for pixels of pixelBits bits and allocates the pixels (free() them).
// With kvImageNoAllocate buf->data is NULL and the preferred alignment is returned (a positive value) instead.
vImage_Error vImageBuffer_Init(vImage_Buffer *buf, vImagePixelCount height, vImagePixelCount width, uint32_t pixelBits, vImage_Flags flags);

// The size of the buffer as a CGSize, rounded down where a CGFloat cannot hold it exactly.
CGSize vImageBuffer_GetSize(const vImage_Buffer *buf);

vImage_Error vImageCopyBuffer(const vImage_Buffer *src, const vImage_Buffer *dest, size_t pixelSize, vImage_Flags flags);

// ---- vImage_CGImageFormat utilities

uint32_t vImageCGImageFormat_GetComponentCount(const vImage_CGImageFormat *format);
Boolean vImageCGImageFormat_IsEqual(const vImage_CGImageFormat *f1, const vImage_CGImageFormat *f2);

// ---- vImage_Buffer and CGImage

vImage_Error vImageBuffer_InitWithCGImage(vImage_Buffer *buf, vImage_CGImageFormat *format, const CGFloat *backgroundColor, CGImageRef image, vImage_Flags flags);

CGImageRef vImageCreateCGImageFromBuffer(const vImage_Buffer *buf, const vImage_CGImageFormat *format,
                                         void (*callback)(void *userData, void *buf_data), void *userData,
                                         vImage_Flags flags, vImage_Error *error);

// ---- vImageConverter

void vImageConverter_Retain(vImageConverterRef converter);
void vImageConverter_Release(vImageConverterRef converter);

vImageConverterRef vImageConverter_CreateWithCGImageFormat(const vImage_CGImageFormat *srcFormat, const vImage_CGImageFormat *destFormat,
                                                           const CGFloat *backgroundColor, vImage_Flags flags, vImage_Error *error);

// These two need ColorSync, which Darling does not have: they fail with kvImageColorSyncIsAbsent.
vImageConverterRef vImageConverter_CreateWithColorSyncCodeFragment(CFTypeRef codeFragment, const vImage_CGImageFormat *srcFormat,
                                                                   const vImage_CGImageFormat *destFormat, const CGFloat *backgroundColor,
                                                                   vImage_Flags flags, vImage_Error *error);
vImageConverterRef vImageConverter_CreateWithCGColorConversionInfo(CGColorConversionInfoRef colorConversionInfoRef,
                                                                   const vImage_CGImageFormat *sFormat, const vImage_CGImageFormat *dFormat,
                                                                   const CGFloat *bg, vImage_Flags flags, vImage_Error *error);

// kvImageNoError if the converter can work in place (srcs[i].data == dests[i].data and equal rowBytes); srcs and dests are both NULL or both set.
vImage_Error vImageConverter_MustOperateOutOfPlace(const vImageConverterRef converter, const vImage_Buffer *srcs, const vImage_Buffer *dests, vImage_Flags flags);

unsigned long vImageConverter_GetNumberOfSourceBuffers(const vImageConverterRef converter);
unsigned long vImageConverter_GetNumberOfDestinationBuffers(const vImageConverterRef converter);
const vImageBufferTypeCode *vImageConverter_GetSourceBufferOrder(vImageConverterRef converter);
const vImageBufferTypeCode *vImageConverter_GetDestinationBufferOrder(vImageConverterRef converter);

// Converts the pixels of srcs to the format of dests; the source may be larger than the destination, not smaller.
vImage_Error vImageConvert_AnyToAny(const vImageConverterRef converter, const vImage_Buffer *srcs, const vImage_Buffer *dests,
                                    void *tempBuffer, vImage_Flags flags);

// ---- alpha blending (Alpha.h)
// No VIMAGE_NON_NULL: it would let -O2 drop the runtime NULL argument checks.
VIMAGE_PF vImage_Error vImageAlphaBlend_Planar8(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *srcBottomAlpha, const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAlphaBlend_PlanarF(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *srcBottomAlpha, const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAlphaBlend_ARGB8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAlphaBlend_ARGBFFFF(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlend_Planar8(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlend_PlanarF(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlend_ARGB8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlend_ARGBFFFF(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlend_BGRAFFFF(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedConstAlphaBlend_Planar8(const vImage_Buffer *srcTop, Pixel_8 constAlpha, const vImage_Buffer *srcTopAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedConstAlphaBlend_PlanarF(const vImage_Buffer *srcTop, Pixel_F constAlpha, const vImage_Buffer *srcTopAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedConstAlphaBlend_ARGB8888(const vImage_Buffer *srcTop, Pixel_8 constAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedConstAlphaBlend_ARGBFFFF(const vImage_Buffer *srcTop, Pixel_F constAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAlphaBlend_NonpremultipliedToPremultiplied_Planar8(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAlphaBlend_NonpremultipliedToPremultiplied_PlanarF(const vImage_Buffer *srcTop, const vImage_Buffer *srcTopAlpha, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAlphaBlend_NonpremultipliedToPremultiplied_ARGB8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAlphaBlend_NonpremultipliedToPremultiplied_ARGBFFFF(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlendWithPermute_ARGB8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, const uint8_t permuteMap[4], bool makeDestAlphaOpaque, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlendWithPermute_RGBA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, const uint8_t permuteMap[4], bool makeDestAlphaOpaque, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlendMultiply_RGBA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlendScreen_RGBA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlendDarken_RGBA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultipliedAlphaBlendLighten_RGBA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom, const vImage_Buffer *dest, vImage_Flags flags);
#define vImagePremultipliedAlphaBlend_RGBA8888(srcTop, srcBottom, dest, flags) vImagePremultipliedAlphaBlend_BGRA8888((srcTop), (srcBottom), (dest), (flags))
#define vImagePremultipliedAlphaBlend_RGBAFFFF(srcTop, srcBottom, dest, flags) vImagePremultipliedAlphaBlend_BGRAFFFF((srcTop), (srcBottom), (dest), (flags))
// ---- morphology (Morphology.h)
// No VIMAGE_NON_NULL: it would let -O2 drop the runtime NULL argument checks.
VIMAGE_PF vImage_Error vImageDilate_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const unsigned char *kernel, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageDilate_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernel, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageDilate_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const unsigned char *kernel, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageDilate_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernel, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageErode_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const unsigned char *kernel, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageErode_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernel, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageErode_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const unsigned char *kernel, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageErode_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernel, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMax_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMax_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMax_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMax_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMin_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMin_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMin_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMin_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, vImagePixelCount kernel_height, vImagePixelCount kernel_width, vImage_Flags flags);
// ---- histograms (Histogram.h)
// No VIMAGE_NON_NULL: it would let -O2 drop the runtime NULL argument checks.
VIMAGE_PF vImage_Error vImageHistogramCalculation_Planar8(const vImage_Buffer *src, vImagePixelCount *histogram, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHistogramCalculation_PlanarF(const vImage_Buffer *src, vImagePixelCount *histogram, unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHistogramCalculation_ARGB8888(const vImage_Buffer *src, vImagePixelCount *histogram[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHistogramCalculation_ARGBFFFF(const vImage_Buffer *src, vImagePixelCount *histogram[4], unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageEqualization_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageEqualization_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageEqualization_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageEqualization_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHistogramSpecification_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, const vImagePixelCount *desired_histogram, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHistogramSpecification_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, const vImagePixelCount *desired_histogram, unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHistogramSpecification_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, const vImagePixelCount *desired_histogram[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHistogramSpecification_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, const vImagePixelCount *desired_histogram[4], unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageContrastStretch_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageContrastStretch_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageContrastStretch_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageContrastStretch_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageEndsInContrastStretch_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, unsigned int percent_low, unsigned int percent_high, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageEndsInContrastStretch_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, unsigned int percent_low, unsigned int percent_high, unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageEndsInContrastStretch_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, const unsigned int percent_low[4], const unsigned int percent_high[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageEndsInContrastStretch_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, const unsigned int percent_low[4], const unsigned int percent_high[4], unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags);
// ---- lookup tables (Transform.h)
// No VIMAGE_NON_NULL: it would let -O2 drop the runtime NULL argument checks.
VIMAGE_PF vImage_Error vImageLookupTable_Planar8toPlanar16(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_16U table[256], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageLookupTable_Planar8toPlanar24(const vImage_Buffer *src, const vImage_Buffer *dest, const uint32_t table[256], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageLookupTable_Planar8toPlanar48(const vImage_Buffer *src, const vImage_Buffer *dest, const uint64_t table[256], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageLookupTable_Planar8toPlanar96(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF table[256], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageLookupTable_Planar8toPlanar128(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF table[256], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageLookupTable_Planar8toPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_F table[256], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageLookupTable_PlanarFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8 table[4096], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageLookupTable_8to64U(const vImage_Buffer *src, const vImage_Buffer *dest, const uint64_t LUT[256], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageLookupTable_Planar16(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_16U table[0x10000], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageInterpolatedLookupTable_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_F *table,
                                                             vImagePixelCount tableEntries, float maxFloat, float minFloat, vImage_Flags flags);

// ---- 1, 2 and 4 bit planar (Conversion.h)
VIMAGE_PF vImage_Error vImageConvert_Planar1toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar2toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toPlanar1(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, int dither, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toPlanar2(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, int dither, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toPlanar4(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, int dither, vImage_Flags flags);

// ---- flood fill (Transform.h)
VIMAGE_PF vImage_Error vImageFloodFill_Planar8(const vImage_Buffer *srcDest, void *tempBuffer, vImagePixelCount seedX, vImagePixelCount seedY, Pixel_8 newValue, int connectivity, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFloodFill_Planar16U(const vImage_Buffer *srcDest, void *tempBuffer, vImagePixelCount seedX, vImagePixelCount seedY, Pixel_16U newValue, int connectivity, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFloodFill_ARGB8888(const vImage_Buffer *srcDest, void *tempBuffer, vImagePixelCount seedX, vImagePixelCount seedY, Pixel_8888 newValue, int connectivity, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFloodFill_ARGB16U(const vImage_Buffer *srcDest, void *tempBuffer, vImagePixelCount seedX, vImagePixelCount seedY, Pixel_ARGB_16U newValue, int connectivity, vImage_Flags flags);

// ---- resampling filters and single-axis transforms

typedef void *ResamplingFilter;
typedef void (*vImageResamplingKernel)(const float *positions, float *weights, unsigned long count, void *userData);

size_t vImageGetResamplingFilterSize(float scale, vImageResamplingKernel kernel, float kernelWidth, vImage_Flags flags);
vImage_Error vImageNewResamplingFilterForFunctionUsingBuffer(ResamplingFilter filter, float scale,
                                                            vImageResamplingKernel kernel, float kernelWidth,
                                                            void *userData, vImage_Flags flags);
ResamplingFilter vImageNewResamplingFilter(float scale, vImage_Flags flags);
void vImageDestroyResamplingFilter(ResamplingFilter filter);
vImagePixelCount vImageGetResamplingFilterExtent(ResamplingFilter filter, vImage_Flags flags);

vImage_Error vImageHorizontalShear_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                           vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
                                           float xTranslate, float shearSlope, ResamplingFilter filter,
                                           const Pixel_8888 backColor, vImage_Flags flags);
vImage_Error vImageVerticalShear_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                         vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
                                         float yTranslate, float shearSlope, ResamplingFilter filter,
                                         const Pixel_8888 backColor, vImage_Flags flags);

// ---- pixel format conversion, filtering and scaling of 8-bit ARGB images and planes

vImage_Error vImageSelectChannels_ARGB8888(const vImage_Buffer *newSrc, const vImage_Buffer *origSrc,
                                           const vImage_Buffer *dest, uint8_t copyMask, vImage_Flags flags);
vImage_Error vImagePremultipliedAlphaBlend_BGRA8888(const vImage_Buffer *srcTop, const vImage_Buffer *srcBottom,
                                                    const vImage_Buffer *dest, vImage_Flags flags);

vImage_Error vImageBoxConvolve_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X,
                                        vImagePixelCount srcOffsetToROI_Y, uint32_t kernel_height, uint32_t kernel_width,
                                        const uint8_t *backgroundColor, vImage_Flags flags);
vImage_Error vImageConvolve_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                     vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
                                     const int16_t *kernel, uint32_t kernel_height, uint32_t kernel_width,
                                     int32_t divisor, const Pixel_8888 backgroundColor, vImage_Flags flags);

// Convolution (Convolution.h). No VIMAGE_NON_NULL: it would let -O2 drop the runtime NULL argument checks.
VIMAGE_PF vImage_Error vImageConvolve_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const int16_t *kernel, uint32_t kernel_height, uint32_t kernel_width, int32_t divisor, Pixel_8 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveWithBias_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const int16_t *kernel, uint32_t kernel_height, uint32_t kernel_width, int32_t divisor, int32_t bias, Pixel_8 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveWithBias_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const int16_t *kernel, uint32_t kernel_height, uint32_t kernel_width, int32_t divisor, int32_t bias, const Pixel_8888 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveMultiKernel_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const int16_t *kernels[4], uint32_t kernel_height, uint32_t kernel_width, const int32_t divisors[4],
    const int32_t biases[4], const Pixel_8888 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBoxConvolve_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    uint32_t kernel_height, uint32_t kernel_width, Pixel_8 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageTentConvolve_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    uint32_t kernel_height, uint32_t kernel_width, Pixel_8 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageTentConvolve_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    uint32_t kernel_height, uint32_t kernel_width, const Pixel_8888 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveWithBias_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const float *kernel, uint32_t kernel_height, uint32_t kernel_width, float bias, Pixel_F backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolve_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const float *kernel, uint32_t kernel_height, uint32_t kernel_width, Pixel_16F backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveWithBias_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const float *kernel, uint32_t kernel_height, uint32_t kernel_width, float bias, Pixel_16F backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolve_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const float *kernel, uint32_t kernel_height, uint32_t kernel_width, const Pixel_FFFF backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveWithBias_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const float *kernel, uint32_t kernel_height, uint32_t kernel_width, float bias, const Pixel_FFFF backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveMultiKernel_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const float *kernels[4], uint32_t kernel_height, uint32_t kernel_width, const float biases[4],
    const Pixel_FFFF backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveFloatKernel_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
    const float *kernel, uint32_t kernel_height, uint32_t kernel_width, float bias, const Pixel_8888 backgroundColor, vImage_Flags flags);

// Separable kernels (vImageSepConvolve.c)
VIMAGE_PF vImage_Error vImageSepConvolve_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernelX, uint32_t kernelX_width,
    const float *kernelY, uint32_t kernelY_width, float bias, Pixel_16U backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSepConvolve_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernelX, uint32_t kernelX_width,
    const float *kernelY, uint32_t kernelY_width, float bias, Pixel_F backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSepConvolve_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernelX,
    uint32_t kernelX_width,
    const float *kernelY, uint32_t kernelY_width, float bias, Pixel_16F backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSepConvolve_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernelX,
    uint32_t kernelX_width,
    const float *kernelY, uint32_t kernelY_width, float bias, Pixel_16U backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSepConvolve_Planar8to16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernelX,
    uint32_t kernelX_width,
    const float *kernelY, uint32_t kernelY_width, float scale, float bias, Pixel_8 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSepConvolve_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernelX,
    uint32_t kernelX_width,
    const float *kernelY, uint32_t kernelY_width, float bias, const Pixel_8888 backgroundColor, vImage_Flags flags);

// Matrix multiplication (Transform.h)
VIMAGE_PF vImage_Error vImageMatrixMultiply_Planar16S(const vImage_Buffer *srcs[], const vImage_Buffer *dests[], uint32_t src_planes, uint32_t dest_planes,
    const int16_t matrix[], int32_t divisor,
    const int16_t *pre_bias, const int32_t *post_bias, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMatrixMultiply_Planar8(const vImage_Buffer *srcs[], const vImage_Buffer *dests[], uint32_t src_planes, uint32_t dest_planes,
    const int16_t matrix[], int32_t divisor,
    const int16_t *pre_bias, const int32_t *post_bias, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMatrixMultiply_PlanarF(const vImage_Buffer *srcs[], const vImage_Buffer *dests[], uint32_t src_planes, uint32_t dest_planes,
    const float matrix[], const float *pre_bias, const float *post_bias,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMatrixMultiply_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const int16_t matrix[4 * 4], int32_t divisor,
    const int16_t *pre_bias, const int32_t *post_bias, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMatrixMultiply_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float matrix[4 * 4], const float *pre_bias, const float *post_bias,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMatrixMultiply_ARGB8888ToPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const int16_t matrix[4], int32_t divisor,
    const int16_t pre_bias[4], int32_t post_bias, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMatrixMultiply_ARGBFFFFToPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float matrix[4], const float pre_bias[4], float post_bias,
    vImage_Flags flags);

// Multidimensional lookup tables (Transform.h)
typedef struct vImage_MultidimensionalTableData *vImage_MultidimensionalTable;
typedef enum {
    kvImageMDTableHint_16Q12 = 1,
    kvImageMDTableHint_Float = 2
} vImageMDTableUsageHint;
typedef enum {
    kvImageNoInterpolation = 0,
    kvImageFullInterpolation = 1,
    kvImageHalfInterpolation = 2
} vImage_InterpolationMethod;
VIMAGE_PF vImage_MultidimensionalTable vImageMultidimensionalTable_Create(const uint16_t *tableData, uint32_t numSrcChannels,
    uint32_t numDestChannels, const uint8_t table_entries_per_dimension[], vImageMDTableUsageHint hint, vImage_Flags flags,
    vImage_Error *err);
VIMAGE_PF vImage_Error vImageMultidimensionalTable_Retain(vImage_MultidimensionalTable table);
VIMAGE_PF vImage_Error vImageMultidimensionalTable_Release(vImage_MultidimensionalTable table);
VIMAGE_PF vImage_Error vImageMultiDimensionalInterpolatedLookupTable_PlanarF(const vImage_Buffer srcs[],
    const vImage_Buffer dests[], void *tempBuffer, vImage_MultidimensionalTable table, vImage_InterpolationMethod method,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageMultiDimensionalInterpolatedLookupTable_Planar16Q12(const vImage_Buffer srcs[],
    const vImage_Buffer dests[], void *tempBuffer, vImage_MultidimensionalTable table, vImage_InterpolationMethod method,
    vImage_Flags flags);

// Fills every pixel of dest with color (the four channel bytes in memory order).
vImage_Error vImageBufferFill_ARGB8888(const vImage_Buffer *dest, const Pixel_8888 color, vImage_Flags flags);

// ---- Reflection and rotation by multiples of 90 degrees
typedef uint16_t Pixel_16U;
typedef uint16_t Pixel_16F16F[2];
typedef uint16_t Pixel_ARGB_16F[4];

enum {
    kRotate0DegreesClockwise = 0, kRotate90DegreesClockwise = 3, kRotate180DegreesClockwise = 2, kRotate270DegreesClockwise = 1,
    kRotate0DegreesCounterClockwise = 0, kRotate90DegreesCounterClockwise = 1, kRotate180DegreesCounterClockwise = 2,
    kRotate270DegreesCounterClockwise = 3
};

VIMAGE_PF vImage_Error vImageHorizontalReflect_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalReflect_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalReflect_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              Pixel_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              const Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              const Pixel_16F16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              const Pixel_8888 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              const Pixel_ARGB_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              const Pixel_ARGB_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate90_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t rotationConstant,
                                              const Pixel_FFFF backColor, vImage_Flags flags);

vImage_Error vImageConvert_ARGB1555toARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
vImage_Error vImageConvert_ARGB8888toARGB1555(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
vImage_Error vImageConvert_BGRA8888toRGB565(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
vImage_Error vImageConvert_Planar4toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
vImage_Error vImageConvert_RGB565toARGB8888(uint8_t alpha, const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
vImage_Error vImageConvert_RGB565toBGRA8888(uint8_t alpha, const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
vImage_Error vImageConvert_RGBA8888toRGB565(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
vImage_Error vImageConvert_Planar16FtoPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
vImage_Error vImageConvert_PlanarFtoPlanar16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);

vImage_Error vImagePermuteChannels_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], vImage_Flags flags);

vImage_Error vImageScale_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
// No VIMAGE_NON_NULL on these: it would let -O2 drop the runtime NULL argument checks.
VIMAGE_PF vImage_Error vImageScale_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_CbCr16U(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_Planar16S(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_CbCr8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageScale_XRGB2101010W(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags);
// Affine warps: (x', y') = (a x + c y + tx, b x + d y + ty).
typedef struct vImage_AffineTransform {
    float a, b, c, d;
    float tx, ty;
} vImage_AffineTransform;
VIMAGE_PF vImage_Error vImageAffineWarp_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarp_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, const Pixel_FFFF backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarp_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarp_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, const Pixel_8888 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarp_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarp_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, const Pixel_ARGB_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarp_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarp_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, const Pixel_16F16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarp_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform *transform, const Pixel_ARGB_16F backColor, vImage_Flags flags);
typedef struct vImage_AffineTransform_Double {
    double a, b, c, d;
    double tx, ty;
} vImage_AffineTransform_Double;
// The size of CGAffineTransform
// (developer.apple.com/documentation/accelerate/vimage_cgaffinetransform and .../vimage_affinetransform_double).
#ifdef __LP64__
typedef vImage_AffineTransform_Double vImage_CGAffineTransform;
#else
typedef vImage_AffineTransform vImage_CGAffineTransform;
#endif
VIMAGE_PF vImage_Error vImageAffineWarpD_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpD_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, const Pixel_FFFF backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpD_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpD_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, const Pixel_8888 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpD_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpD_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, const Pixel_ARGB_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpD_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpD_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, const Pixel_16F16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpD_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_AffineTransform_Double *transform, const Pixel_ARGB_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpCG_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_CGAffineTransform *transform, Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpCG_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_CGAffineTransform *transform, const Pixel_FFFF backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpCG_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_CGAffineTransform *transform, Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpCG_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_CGAffineTransform *transform, const Pixel_8888 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpCG_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_CGAffineTransform *transform, const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageAffineWarpCG_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_CGAffineTransform *transform, const Pixel_ARGB_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolve_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                             vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
                                             const float *kernel, uint32_t kernel_height, uint32_t kernel_width,
                                             Pixel_F backgroundColor, vImage_Flags flags) VIMAGE_NON_NULL(1,2);
VIMAGE_PF vImage_Error vImageOverwriteChannels_ARGB8888(const vImage_Buffer *newSrc, const vImage_Buffer *origSrc,
                                                        const vImage_Buffer *dest, uint8_t copyMask,
                                                        vImage_Flags flags) VIMAGE_NON_NULL(1,2,3);

// Premultiply, unpremultiply and clip to alpha (Alpha.h)
// No VIMAGE_NON_NULL: it would let -O2 drop the runtime NULL argument checks.
VIMAGE_PF vImage_Error vImagePremultiplyData_Planar8(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_PlanarF(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_RGBA8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_RGBAFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_RGBA16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_RGBA16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_ARGB16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePremultiplyData_RGBA16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_Planar8(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_PlanarF(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_RGBA8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_RGBAFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_RGBA16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_RGBA16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_ARGB16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageUnpremultiplyData_RGBA16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageClipToAlpha_Planar8(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageClipToAlpha_PlanarF(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageClipToAlpha_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageClipToAlpha_RGBA8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageClipToAlpha_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageClipToAlpha_RGBAFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
#define vImagePremultiplyData_BGRA8888(src, dest, flags) vImagePremultiplyData_RGBA8888((src), (dest), (flags))
#define vImagePremultiplyData_BGRAFFFF(src, dest, flags) vImagePremultiplyData_RGBAFFFF((src), (dest), (flags))
#define vImagePremultiplyData_BGRA16F(src, dest, flags) vImagePremultiplyData_RGBA16F((src), (dest), (flags))
#define vImagePremultiplyData_BGRA16U(src, dest, flags) vImagePremultiplyData_RGBA16U((src), (dest), (flags))
#define vImageUnpremultiplyData_BGRA8888(src, dest, flags) vImageUnpremultiplyData_RGBA8888((src), (dest), (flags))
#define vImageUnpremultiplyData_BGRAFFFF(src, dest, flags) vImageUnpremultiplyData_RGBAFFFF((src), (dest), (flags))
#define vImageUnpremultiplyData_BGRA16F(src, dest, flags) vImageUnpremultiplyData_RGBA16F((src), (dest), (flags))
#define vImageUnpremultiplyData_BGRA16U(src, dest, flags) vImageUnpremultiplyData_RGBA16U((src), (dest), (flags))
#define vImageClipToAlpha_BGRA8888(src, dest, flags) vImageClipToAlpha_RGBA8888((src), (dest), (flags))
#define vImageClipToAlpha_BGRAFFFF(src, dest, flags) vImageClipToAlpha_RGBAFFFF((src), (dest), (flags))

// ---- Richardson-Lucy deconvolution (vImageDeconvolve.c)
VIMAGE_PF vImage_Error vImageRichardsonLucyDeConvolve_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernel,
    const float *kernel2, uint32_t kernel_height, uint32_t kernel_width, uint32_t kernel_height2,
    uint32_t kernel_width2, Pixel_F backgroundColor, uint32_t iterationCount, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRichardsonLucyDeConvolve_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernel,
    const float *kernel2, uint32_t kernel_height, uint32_t kernel_width, uint32_t kernel_height2,
    uint32_t kernel_width2, const Pixel_FFFF backgroundColor, uint32_t iterationCount, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRichardsonLucyDeConvolve_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const int16_t *kernel,
    const int16_t *kernel2, uint32_t kernel_height, uint32_t kernel_width, uint32_t kernel_height2,
    uint32_t kernel_width2, int32_t divisor, int32_t divisor2, Pixel_8 backgroundColor, uint32_t iterationCount,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRichardsonLucyDeConvolve_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const int16_t *kernel,
    const int16_t *kernel2, uint32_t kernel_height, uint32_t kernel_width, uint32_t kernel_height2,
    uint32_t kernel_width2, int32_t divisor, int32_t divisor2, const Pixel_8888 backgroundColor,
    uint32_t iterationCount, vImage_Flags flags);

// ---- Channel permutation, insertion, extraction and table lookup (vImageChannels.c)
typedef uint16_t Pixel_16U;
typedef int16_t  Pixel_16S;
typedef uint8_t  Pixel_88[2];
typedef uint16_t Pixel_16U16U[2];
typedef int16_t  Pixel_16S16S[2];
typedef uint16_t Pixel_ARGB_16F[4];

VIMAGE_PF vImage_Error vImagePermuteChannels_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePermuteChannels_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePermuteChannels_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePermuteChannels_RGB888(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[3], vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePermuteChannelsWithMaskedInsert_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4],
                                                            uint8_t copyMask, const Pixel_8888 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePermuteChannelsWithMaskedInsert_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4],
                                                            uint8_t copyMask, const Pixel_ARGB_16U backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePermuteChannelsWithMaskedInsert_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4],
                                                            uint8_t copyMask, const Pixel_FFFF backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithScalar_ARGB8888(Pixel_8 scalar, const vImage_Buffer *src, const vImage_Buffer *dest,
                                                        uint8_t copyMask, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithScalar_ARGBFFFF(Pixel_F scalar, const vImage_Buffer *src, const vImage_Buffer *dest,
                                                        uint8_t copyMask, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithPixel_ARGB8888(const Pixel_8888 the_pixel, const vImage_Buffer *src, const vImage_Buffer *dest,
                                                       uint8_t copyMask, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithPixel_ARGB16U(const Pixel_ARGB_16U the_pixel, const vImage_Buffer *src, const vImage_Buffer *dest,
                                                       uint8_t copyMask, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithPixel_ARGBFFFF(const Pixel_FFFF the_pixel, const vImage_Buffer *src, const vImage_Buffer *dest,
                                                       uint8_t copyMask, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannels_ARGBFFFF(const vImage_Buffer *newSrc, const vImage_Buffer *origSrc,
                                             const vImage_Buffer *dest, uint8_t copyMask, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSelectChannels_ARGBFFFF(const vImage_Buffer *newSrc, const vImage_Buffer *origSrc,
                                             const vImage_Buffer *dest, uint8_t copyMask, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageExtractChannel_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, long channelIndex, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageExtractChannel_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, long channelIndex, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageExtractChannel_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, long channelIndex, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageByteSwap_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageTableLookUp_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8 table[256], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageTableLookUp_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8 alphaTable[256],
                                                const Pixel_8 redTable[256], const Pixel_8 greenTable[256],
                                                const Pixel_8 blueTable[256], vImage_Flags flags);

VIMAGE_PF vImage_Error vImageBufferFill_ARGB16U(const vImage_Buffer *dest, const Pixel_ARGB_16U color, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBufferFill_ARGB16S(const vImage_Buffer *dest, const Pixel_ARGB_16S color, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBufferFill_ARGB16F(const vImage_Buffer *dest, const Pixel_ARGB_16F color, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBufferFill_ARGBFFFF(const vImage_Buffer *dest, const Pixel_FFFF color, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBufferFill_CbCr8(const vImage_Buffer *dest, const Pixel_88 color, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBufferFill_CbCr16U(const vImage_Buffer *dest, const Pixel_16U16U color, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBufferFill_CbCr16S(const vImage_Buffer *dest, const Pixel_16S16S color, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithScalar_Planar8(Pixel_8 scalar, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithScalar_Planar16U(Pixel_16U scalar, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithScalar_Planar16S(Pixel_16S scalar, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithScalar_Planar16F(Pixel_16F scalar, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageOverwriteChannelsWithScalar_PlanarF(Pixel_F scalar, const vImage_Buffer *dest, vImage_Flags flags);

// ---- YpCbCr conversion

typedef enum {
    kvImageARGB8888  = 0,
    kvImageARGB16U   = 1,
    kvImageARGB16Q12 = 2
} vImageARGBType;

typedef enum {
    kvImage422CbYpCrYp8                  = 0,
    kvImage422YpCbYpCr8                  = 1,
    kvImage422CbYpCrYp8_AA8              = 2,
    kvImage420Yp8_Cb8_Cr8                = 3,
    kvImage420Yp8_CbCr8                  = 4,
    kvImage444AYpCbCr8                   = 5,
    kvImage444CrYpCb8                    = 6,
    kvImage444CbYpCrA8                   = 7,
    kvImage444CrYpCb10                   = 8,
    kvImage422CrYpCbYpCbYpCbYpCrYpCrYp10 = 9,
    kvImage422CbYpCrYp16                 = 13,
    kvImage444AYpCbCr16                  = 14
} vImageYpCbCrType;

typedef struct vImage_YpCbCrToARGBMatrix {
    float Yp;
    float Cr_R;
    float Cr_G;
    float Cb_G;
    float Cb_B;
} vImage_YpCbCrToARGBMatrix;

extern VIMAGE_PF const vImage_YpCbCrToARGBMatrix *kvImage_YpCbCrToARGBMatrix_ITU_R_601_4;
extern VIMAGE_PF const vImage_YpCbCrToARGBMatrix *kvImage_YpCbCrToARGBMatrix_ITU_R_709_2;

typedef struct vImage_YpCbCrToARGB {
    uint8_t __attribute__((__aligned__(16))) opaque[128];
} vImage_YpCbCrToARGB;

typedef struct vImage_ARGBToYpCbCrMatrix {
    float R_Yp;
    float G_Yp;
    float B_Yp;
    float R_Cb;
    float G_Cb;
    float B_Cb_R_Cr;
    float G_Cr;
    float B_Cr;
} vImage_ARGBToYpCbCrMatrix;

extern VIMAGE_PF const vImage_ARGBToYpCbCrMatrix *kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4;
extern VIMAGE_PF const vImage_ARGBToYpCbCrMatrix *kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2;

typedef struct vImage_YpCbCrPixelRange {
    int32_t Yp_bias;
    int32_t CbCr_bias;
    int32_t YpRangeMax;
    int32_t CbCrRangeMax;
    int32_t YpMax;
    int32_t YpMin;
    int32_t CbCrMax;
    int32_t CbCrMin;
} vImage_YpCbCrPixelRange;

typedef struct vImage_ARGBToYpCbCr {
    uint8_t __attribute__((__aligned__(16))) opaque[128];
} vImage_ARGBToYpCbCr;

VIMAGE_PF vImage_Error vImageConvert_ARGBToYpCbCr_GenerateConversion(const vImage_ARGBToYpCbCrMatrix *matrix,
    const vImage_YpCbCrPixelRange *pixelRange, vImage_ARGBToYpCbCr *outInfo, vImageARGBType inARGBType,
    vImageYpCbCrType outYpCbCrType, vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To422CbYpCrYp8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To422YpCbYpCr8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To422CbYpCrYp8_AA8(const vImage_Buffer *src, const vImage_Buffer *dest, const vImage_Buffer *destA,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3, 4);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To444AYpCbCr8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To444CrYpCb8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To444CbYpCrA8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To420Yp8_Cb8_Cr8(const vImage_Buffer *src, const vImage_Buffer *destYp, const vImage_Buffer *destCb, const vImage_Buffer *destCr,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3, 4, 5);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To420Yp8_CbCr8(const vImage_Buffer *src, const vImage_Buffer *destYp, const vImage_Buffer *destCbCr,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3, 4);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To444CrYpCb10(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB16Q12To444CrYpCb10(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To422CrYpCbYpCbYpCbYpCrYpCrYp10(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB16Q12To422CrYpCbYpCbYpCbYpCrYpCrYp10(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To444AYpCbCr16(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UTo444AYpCbCr16(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888To422CbYpCrYp16(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UTo422CbYpCrYp16(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_ARGBToYpCbCr *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);

VIMAGE_PF vImage_Error vImageConvert_YpCbCrToARGB_GenerateConversion(
    const vImage_YpCbCrToARGBMatrix *matrix,
    const vImage_YpCbCrPixelRange *pixelRange,
    vImage_YpCbCrToARGB *outInfo,
    vImageYpCbCrType inYpCbCrType,
    vImageARGBType outARGBType,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);

VIMAGE_PF vImage_Error vImageConvert_422YpCbYpCr8ToARGB8888(
    const vImage_Buffer *src,
    const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info,
    const uint8_t permuteMap[4],
    const uint8_t alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);

VIMAGE_PF vImage_Error vImageConvert_422CbYpCrYp8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_422CbYpCrYp8_AA8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *srcA,
    const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4],
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3, 4);
VIMAGE_PF vImage_Error vImageConvert_444AYpCbCr8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_444CbYpCrA8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_444CrYpCb8ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_420Yp8_Cb8_Cr8ToARGB8888(const vImage_Buffer *srcYp, const vImage_Buffer *srcCb,
    const vImage_Buffer *srcCr, const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4],
    const uint8_t alpha, vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3, 4, 5);
VIMAGE_PF vImage_Error vImageConvert_420Yp8_CbCr8ToARGB8888(const vImage_Buffer *srcYp, const vImage_Buffer *srcCbCr,
    const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3, 4);
VIMAGE_PF vImage_Error vImageConvert_444CrYpCb10ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB8888(const vImage_Buffer *src,
    const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_422CbYpCrYp16ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint8_t alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_444AYpCbCr16ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_444CrYpCb10ToARGB16Q12(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const Pixel_16Q12 alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_422CrYpCbYpCbYpCbYpCrYpCrYp10ToARGB16Q12(const vImage_Buffer *src,
    const vImage_Buffer *dest, const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const Pixel_16Q12 alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_422CbYpCrYp16ToARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], const uint16_t alpha,
    vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
VIMAGE_PF vImage_Error vImageConvert_444AYpCbCr16ToARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    const vImage_YpCbCrToARGB *info, const uint8_t permuteMap[4], vImage_Flags flags) VIMAGE_NON_NULL(1, 2, 3);
// ---- flatten and clip (Conversion.h)
// No VIMAGE_NON_NULL: it would let -O2 drop the runtime NULL argument checks.
VIMAGE_PF vImage_Error vImageFlatten_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8888 backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_RGBA8888(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8888 backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_ARGB_16U backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_RGBA16U(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_ARGB_16U backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_ARGB16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_ARGB_16S backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_RGBA16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_ARGB_16S backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_RGBAFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_ARGB8888ToRGB888(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8888 backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_RGBA8888ToRGB888(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8888 backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_BGRA8888ToRGB888(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_8888 backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_ARGBFFFFToRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_RGBAFFFFToRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageFlatten_BGRAFFFFToRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF backgroundColor, bool isImagePremultiplied, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageClip_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, Pixel_F maxFloat, Pixel_F minFloat, vImage_Flags flags);
#define vImageFlatten_BGRA8888ToBGR888(src, dest, color, premultiplied, flags) vImageFlatten_RGBA8888ToRGB888((src), (dest), (color), (premultiplied), (flags))
#define vImageFlatten_RGBA8888ToBGR888(src, dest, color, premultiplied, flags) vImageFlatten_BGRA8888ToRGB888((src), (dest), (color), (premultiplied), (flags))
#define vImageFlatten_BGRAFFFFToBGRFFF(src, dest, color, premultiplied, flags) vImageFlatten_RGBAFFFFToRGBFFF((src), (dest), (color), (premultiplied), (flags))
#define vImageFlatten_RGBAFFFFToBGRFFF(src, dest, color, premultiplied, flags) vImageFlatten_BGRAFFFFToRGBFFF((src), (dest), (color), (premultiplied), (flags))

// ---- CoreVideo image format and converter utilities

typedef struct vImageCVImageFormat *vImageCVImageFormatRef;
typedef const struct vImageCVImageFormat *vImageConstCVImageFormatRef;

typedef ssize_t vImageCVImageFormatError;
enum {
    kvImageCVImageFormat_NoError = 0,
    kvImageCVImageFormat_ConversionMatrix = -21600,
    kvImageCVImageFormat_ChromaSiting = -21601,
    kvImageCVImageFormat_ColorSpace = -21602,
    kvImageCVImageFormat_VideoChannelDescription = -21603,
    kvImageCVImageFormat_AlphaIsOneHint = -21604
};

typedef struct vImageChannelDescription {
    CGFloat min;
    CGFloat zero;
    CGFloat full;
    CGFloat max;
} vImageChannelDescription;

typedef uint32_t vImageMatrixType;
enum {
    kvImageMatrixType_None = 0,
    kvImageMatrixType_ARGBToYpCbCrMatrix = 1
};

VIMAGE_PF vImageCVImageFormatRef vImageCVImageFormat_CreateWithCVPixelBuffer(CVPixelBufferRef buffer);

VIMAGE_PF vImageCVImageFormatRef vImageCVImageFormat_Create(
    uint32_t imageFormatType,
    const vImage_ARGBToYpCbCrMatrix *matrix,
    CFStringRef cvImageBufferChromaLocation,
    CGColorSpaceRef baseColorspace,
    int alphaIsOneHint);

VIMAGE_PF vImageCVImageFormatRef vImageCVImageFormat_Copy(vImageConstCVImageFormatRef format) VIMAGE_NON_NULL(1);
VIMAGE_PF void vImageCVImageFormat_Retain(vImageCVImageFormatRef fmt);
VIMAGE_PF void vImageCVImageFormat_Release(vImageCVImageFormatRef fmt);

VIMAGE_PF uint32_t vImageCVImageFormat_GetFormatCode(vImageConstCVImageFormatRef format) VIMAGE_NON_NULL(1);
VIMAGE_PF uint32_t vImageCVImageFormat_GetChannelCount(vImageConstCVImageFormatRef format) VIMAGE_NON_NULL(1);
VIMAGE_PF const vImageBufferTypeCode *vImageCVImageFormat_GetChannelNames(vImageConstCVImageFormatRef format) VIMAGE_NON_NULL(1);
VIMAGE_PF CGColorSpaceRef vImageCVImageFormat_GetColorSpace(vImageConstCVImageFormatRef format) VIMAGE_NON_NULL(1);
VIMAGE_PF vImage_Error vImageCVImageFormat_SetColorSpace(vImageCVImageFormatRef format, CGColorSpaceRef colorspace) VIMAGE_NON_NULL(1);
VIMAGE_PF CFStringRef vImageCVImageFormat_GetChromaSiting(vImageConstCVImageFormatRef format) VIMAGE_NON_NULL(1);
VIMAGE_PF vImage_Error vImageCVImageFormat_SetChromaSiting(vImageCVImageFormatRef format, CFStringRef siting) VIMAGE_NON_NULL(1);
VIMAGE_PF const void *vImageCVImageFormat_GetConversionMatrix(vImageConstCVImageFormatRef format, vImageMatrixType *outType) VIMAGE_NON_NULL(1);
VIMAGE_PF vImage_Error vImageCVImageFormat_CopyConversionMatrix(vImageCVImageFormatRef format, const void *matrix, vImageMatrixType inType) VIMAGE_NON_NULL(1, 2);
VIMAGE_PF int vImageCVImageFormat_GetAlphaHint(vImageConstCVImageFormatRef format) VIMAGE_NON_NULL(1);
VIMAGE_PF vImage_Error vImageCVImageFormat_SetAlphaHint(vImageCVImageFormatRef format, int alphaIsOne) VIMAGE_NON_NULL(1);
VIMAGE_PF const vImageChannelDescription *vImageCVImageFormat_GetChannelDescription(vImageConstCVImageFormatRef format, vImageBufferTypeCode type) VIMAGE_NON_NULL(1);
VIMAGE_PF vImage_Error vImageCVImageFormat_CopyChannelDescription(vImageCVImageFormatRef format, const vImageChannelDescription *desc, vImageBufferTypeCode type) VIMAGE_NON_NULL(1, 2);
VIMAGE_PF void *vImageCVImageFormat_GetUserData(vImageConstCVImageFormatRef format) VIMAGE_NON_NULL(1);
VIMAGE_PF vImage_Error vImageCVImageFormat_SetUserData(
    vImageCVImageFormatRef format,
    void *userData,
    void (*userDataReleaseCallback)(vImageCVImageFormatRef callback_fmt, void *callback_userData)) VIMAGE_NON_NULL(1);

VIMAGE_PF vImageConverterRef vImageConverter_CreateForCGToCVImageFormat(
    const vImage_CGImageFormat *srcFormat,
    vImageCVImageFormatRef destFormat,
    const CGFloat *backgroundColor,
    vImage_Flags flags,
    vImage_Error *error) VIMAGE_NON_NULL(1, 2);

VIMAGE_PF vImageConverterRef vImageConverter_CreateForCVToCGImageFormat(
    vImageCVImageFormatRef srcFormat,
    const vImage_CGImageFormat *destFormat,
    const CGFloat *backgroundColor,
    vImage_Flags flags,
    vImage_Error *error) VIMAGE_NON_NULL(1, 2);

// ---- Convolution of 16-bit float ARGB images
VIMAGE_PF vImage_Error vImageConvolve_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernel, uint32_t kernel_height,
    uint32_t kernel_width, const Pixel_ARGB_16F backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvolveWithBias_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, const float *kernel,
    uint32_t kernel_height, uint32_t kernel_width, float bias, const Pixel_ARGB_16F backgroundColor,
    vImage_Flags flags);

// ---- PNG filters
enum { // the filter type numbers of the PNG standard
    kvImage_PNG_FILTER_VALUE_NONE = 0,
    kvImage_PNG_FILTER_VALUE_SUB = 1,
    kvImage_PNG_FILTER_VALUE_UP = 2,
    kvImage_PNG_FILTER_VALUE_AVG = 3,
    kvImage_PNG_FILTER_VALUE_PAETH = 4
};
VIMAGE_PF vImage_Error vImagePNGDecompressionFilter(const vImage_Buffer *buffer, vImagePixelCount startScanline,
    vImagePixelCount scanlineCount, uint32_t bitsPerPixel, uint32_t filterMethodNumber, uint32_t filterType,
    vImage_Flags flags);

// Copies to and from Core Video pixel buffers (vImageCVPixelBuffer.c). The first two point `buffers` at the planes of
// a locked pixel buffer and need kvImageNoAllocate. After an error other than a NULL argument the last one leaves
// buffer->data NULL.
VIMAGE_PF vImage_Error vImageBuffer_InitForCopyFromCVPixelBuffer(vImage_Buffer *buffers,
    const vImageConverterRef converter, const CVPixelBufferRef pixelBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBuffer_InitForCopyToCVPixelBuffer(vImage_Buffer *buffers,
    const vImageConverterRef converter, const CVPixelBufferRef pixelBuffer, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBuffer_CopyToCVPixelBuffer(const vImage_Buffer *buffer,
    const vImage_CGImageFormat *bufferFormat, CVPixelBufferRef cvPixelBuffer, vImageCVImageFormatRef cvImageFormat,
    const CGFloat *backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageBuffer_InitWithCVPixelBuffer(vImage_Buffer *buffer, vImage_CGImageFormat *desiredFormat,
    CVPixelBufferRef cvPixelBuffer, vImageCVImageFormatRef cvImageFormat, const CGFloat *backgroundColor,
    vImage_Flags flags);

// ---- Colour spaces from primaries, a white point and a transfer function (vImageColorSpace.c)
typedef struct vImageRGBPrimaries {
    float red_x, green_x, blue_x, white_x;
    float red_y, green_y, blue_y, white_y;
} vImageRGBPrimaries;
typedef struct vImageWhitePoint {
    float white_x, white_y;
} vImageWhitePoint;
// From linear to nonlinear: R' = c0 * pow(c1 * R + c2, gamma) + c3 for R >= cutoff, c4 * R + c5 below.
typedef struct vImageTransferFunction {
    CGFloat c0, c1, c2, c3, gamma, cutoff, c4, c5;
} vImageTransferFunction;
VIMAGE_PF CGColorSpaceRef vImageCreateRGBColorSpaceWithPrimariesAndTransferFunction(
    const vImageRGBPrimaries *primaries, const vImageTransferFunction *tf, CGColorRenderingIntent intent,
    vImage_Flags flags, vImage_Error *error);
VIMAGE_PF CGColorSpaceRef vImageCreateMonochromeColorSpaceWithWhitePointAndTransferFunction(
    const vImageWhitePoint *whitePoint, const vImageTransferFunction *tf, CGColorRenderingIntent intent,
    vImage_Flags flags, vImage_Error *error);

// ---- Planar, 888 and 8888 reordering (vImagePacked.c)
VIMAGE_PF vImage_Error vImageConvert_ARGB8888toPlanar8(const vImage_Buffer *src, const vImage_Buffer *destA,
    const vImage_Buffer *destR, const vImage_Buffer *destG, const vImage_Buffer *destB, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_BGRX8888ToPlanar8(const vImage_Buffer *src, const vImage_Buffer *blue,
    const vImage_Buffer *green, const vImage_Buffer *red, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_XRGB8888ToPlanar8(const vImage_Buffer *src, const vImage_Buffer *red,
    const vImage_Buffer *green, const vImage_Buffer *blue, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB888toPlanar8(const vImage_Buffer *rgbSrc, const vImage_Buffer *redDest,
    const vImage_Buffer *greenDest, const vImage_Buffer *blueDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toARGB8888(const vImage_Buffer *srcA, const vImage_Buffer *srcR,
    const vImage_Buffer *srcG, const vImage_Buffer *srcB, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toRGB888(const vImage_Buffer *planarRed, const vImage_Buffer *planarGreen,
    const vImage_Buffer *planarBlue, const vImage_Buffer *rgbDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8ToXRGB8888(Pixel_8 alpha, const vImage_Buffer *red,
    const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8ToBGRX8888(const vImage_Buffer *blue, const vImage_Buffer *green,
    const vImage_Buffer *red, Pixel_8 alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB888toARGB8888(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc,
    Pixel_8 alpha, const vImage_Buffer *dest, bool premultiply, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB888toRGBA8888(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc,
    Pixel_8 alpha, const vImage_Buffer *dest, bool premultiply, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB888toBGRA8888(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc,
    Pixel_8 alpha, const vImage_Buffer *dest, bool premultiply, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888toRGB888(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA8888toRGB888(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_BGRA8888toRGB888(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);

// ---- 16-bit packed pixels (host-endian words)

enum {
    kvImageConvert_DitherNone = 0,
    kvImageConvert_DitherOrdered = 1,
    kvImageConvert_DitherOrderedReproducible = 2,
    kvImageConvert_DitherFloydSteinberg = 3,
    kvImageConvert_DitherAtkinson = 4
};

// The shape of an ordered dither's noise, OR-ed with its method. Which dithers a function takes is its own business.
enum {
    kvImageConvert_OrderedGaussianBlue = 0,
    kvImageConvert_OrderedUniformBlue = 1 << 28,
    kvImageConvert_OrderedNoiseShapeMask = 0xfU << 28
};

VIMAGE_PF vImage_Error vImageConvert_ARGB1555toPlanar8(const vImage_Buffer *src, const vImage_Buffer *destA,
    const vImage_Buffer *destR, const vImage_Buffer *destG, const vImage_Buffer *destB, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB565toPlanar8(const vImage_Buffer *src, const vImage_Buffer *destR,
    const vImage_Buffer *destG, const vImage_Buffer *destB, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toARGB1555(const vImage_Buffer *srcA, const vImage_Buffer *srcR,
    const vImage_Buffer *srcG, const vImage_Buffer *srcB, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toRGB565(const vImage_Buffer *srcR, const vImage_Buffer *srcG,
    const vImage_Buffer *srcB, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888toRGB565(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA8888toRGBA5551(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB1555toRGB565(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA5551toRGB565(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB565toRGB888(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA5551toRGBA8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB565toRGBA8888(Pixel_8 alpha, const vImage_Buffer *src,
    const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB565toARGB1555(const vImage_Buffer *src, const vImage_Buffer *dest, int dither,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB565toRGBA5551(const vImage_Buffer *src, const vImage_Buffer *dest, int dither,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888toRGB565_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, int dither, const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA8888toRGB565_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, int dither, const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_BGRA8888toRGB565_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, int dither, const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB888toRGB565_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, int dither, const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888toARGB1555_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, int dither, const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA8888toRGBA5551_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, int dither, const vImage_Flags flags);

// ---- Indexed, chunky and float
VIMAGE_PF vImage_Error vImageConvert_Indexed1toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const Pixel_8 colors[2], const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toIndexed1(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, Pixel_8 colors[2], int dither, const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Indexed2toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const Pixel_8 colors[4], const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toIndexed2(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, Pixel_8 colors[4], int dither, const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Indexed4toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const Pixel_8 colors[16], const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8toIndexed4(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, Pixel_8 colors[16], int dither, const vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ChunkyToPlanar8(const void *srcChannels[],
    const vImage_Buffer *destPlanarBuffers[], unsigned int channelCount, size_t srcStrideBytes,
    vImagePixelCount srcWidth, vImagePixelCount srcHeight, size_t srcRowBytes, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarToChunky8(const vImage_Buffer *srcPlanarBuffers[], void *destChannels[],
    unsigned int channelCount, size_t destStrideBytes, vImagePixelCount destWidth, vImagePixelCount destHeight,
    size_t destRowBytes, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarToChunkyF(const vImage_Buffer *srcPlanarBuffers[], void *destChannels[],
    unsigned int channelCount, size_t destStrideBytes, vImagePixelCount destWidth, vImagePixelCount destHeight,
    size_t destRowBytes, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBFFFtoRGB888_dithered(const vImage_Buffer *src, const vImage_Buffer *dest,
    const Pixel_F maxFloat[3], const Pixel_F minFloat[3], int dither, vImage_Flags flags);
// ---- 10-bit RGB conversions (Conversion.h)
// No VIMAGE_NON_NULL: it would let -O2 drop the runtime NULL argument checks.

VIMAGE_PF vImage_Error vImageConvert_RGBA1010102ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA1010102ToARGB16Q12(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                            int32_t rangeMin, int32_t rangeMax,
                                                            const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA1010102ToARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                          int32_t rangeMin, int32_t rangeMax,
                                                          const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB2101010ToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB2101010ToARGB16Q12(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                            int32_t rangeMin, int32_t rangeMax,
                                                            const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB2101010ToARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                          int32_t rangeMin, int32_t rangeMax,
                                                          const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB2101010ToARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB2101010ToARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                          int32_t rangeMin, int32_t rangeMax,
                                                          const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_XRGB2101010ToARGB8888(const vImage_Buffer *src, Pixel_8 alpha, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_XRGB2101010ToARGB16Q12(const vImage_Buffer *src, int16_t alpha, const vImage_Buffer *dest,
                                                            int32_t rangeMin, int32_t rangeMax,
                                                            const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_XRGB2101010ToARGB16U(const vImage_Buffer *src, uint16_t alpha, const vImage_Buffer *dest,
                                                          int32_t rangeMin, int32_t rangeMax,
                                                          const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_XRGB2101010ToARGBFFFF(const vImage_Buffer *src, Pixel_F alpha, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_XRGB2101010ToARGB16F(const vImage_Buffer *src, Pixel_F alpha, const vImage_Buffer *dest,
                                                          int32_t rangeMin, int32_t rangeMax,
                                                          const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888ToRGBA1010102(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888ToXRGB2101010(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888ToARGB2101010(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UToRGBA1010102(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                          int32_t rangeMin, int32_t rangeMax,
                                                          const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UToXRGB2101010(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                          int32_t rangeMin, int32_t rangeMax,
                                                          const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UToARGB2101010(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                          int32_t rangeMin, int32_t rangeMax,
                                                          const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGBFFFFToXRGB2101010(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGBFFFFToARGB2101010(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                           int32_t rangeMin, int32_t rangeMax,
                                                           const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16Q12ToRGBA1010102(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                            int32_t rangeMin, int32_t rangeMax, int32_t outMin, int32_t outMax,
                                                            const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16Q12ToXRGB2101010(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                            int32_t rangeMin, int32_t rangeMax, int32_t outMin, int32_t outMax,
                                                            const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16Q12ToARGB2101010(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                            int32_t rangeMin, int32_t rangeMax, int32_t outMin, int32_t outMax,
                                                            const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewisePolynomial_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float **coefficients, const float *boundaries, uint32_t order, uint32_t log2segments, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewisePolynomial_Planar8toPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float **coefficients, const float *boundaries, uint32_t order, uint32_t log2segments, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewisePolynomial_PlanarFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float **coefficients, const float *boundaries, uint32_t order, uint32_t log2segments, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSymmetricPiecewisePolynomial_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float **coefficients, const float *boundaries, uint32_t order, uint32_t log2segments, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewiseRational_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float **topCoefficients, const float **bottomCoefficients, const float *boundaries, uint32_t topOrder,
    uint32_t bottomOrder, uint32_t log2segments, vImage_Flags flags);

typedef int16_t Pixel_16S;

VIMAGE_PF vImage_Error vImagePiecewiseGamma_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const Pixel_8 boundary,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewiseGamma_Planar8toPlanar16Q12(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const Pixel_8 boundary,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewiseGamma_Planar16Q12(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const Pixel_16S boundary,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewiseGamma_Planar16Q12toPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const Pixel_16S boundary,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewiseGamma_Planar8toPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const Pixel_8 boundary,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewiseGamma_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const float boundary,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePiecewiseGamma_PlanarFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const float boundary,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSymmetricPiecewiseGamma_Planar16Q12(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const Pixel_16S boundary,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageSymmetricPiecewiseGamma_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    const float exponentialCoeffs[3], const float gamma, const float linearCoeffs[2], const float boundary,
    vImage_Flags flags);

typedef void *GammaFunction;

enum {
    kvImageGamma_UseGammaValue = 0,
    kvImageGamma_UseGammaValue_half_precision = 1,
    kvImageGamma_5_over_9_half_precision = 2,
    kvImageGamma_9_over_5_half_precision = 3,
    kvImageGamma_5_over_11_half_precision = 4,
    kvImageGamma_11_over_5_half_precision = 5,
    kvImageGamma_sRGB_forward_half_precision = 6,
    kvImageGamma_sRGB_reverse_half_precision = 7,
    kvImageGamma_11_over_9_half_precision = 8,
    kvImageGamma_9_over_11_half_precision = 9,
    kvImageGamma_BT709_forward_half_precision = 10,
    kvImageGamma_BT709_reverse_half_precision = 11,
};

VIMAGE_PF GammaFunction vImageCreateGammaFunction(float gamma, int gamma_type, vImage_Flags flags);
VIMAGE_PF void vImageDestroyGammaFunction(GammaFunction f);
VIMAGE_PF vImage_Error vImageGamma_Planar8toPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, const GammaFunction gamma,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageGamma_PlanarFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, const GammaFunction gamma,
    vImage_Flags flags);
VIMAGE_PF vImage_Error vImageGamma_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, const GammaFunction gamma,
    vImage_Flags flags);

// ---- shears

typedef uint32_t Pixel_32U;

VIMAGE_PF vImage_Error vImageHorizontalShear_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_FFFF backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_FFFF backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_16F16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_16F16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_CbCr16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_16U16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_CbCr16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_16U16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_CbCr16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_16S16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_CbCr16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_16S16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_Planar16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_Planar16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_CbCr8(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_88 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_CbCr8(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, const Pixel_88 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShear_XRGB2101010W(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float xTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_32U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShear_XRGB2101010W(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, float yTranslate, float shearSlope,
    ResamplingFilter filter, Pixel_32U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_FFFF backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_FFFF backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_8888 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_8888 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_16F16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_16F16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_CbCr16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_16U16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_CbCr16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_16U16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_CbCr16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_16S16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_CbCr16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_16S16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageHorizontalShearD_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double xTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16S backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageVerticalShearD_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest,
    vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y, double yTranslate, double shearSlope,
    ResamplingFilter filter, const Pixel_ARGB_16S backColor, vImage_Flags flags);

// ---- rotations by any angle, counterclockwise and in radians, about the centres (vImageResampling.c)

VIMAGE_PF vImage_Error vImageRotate_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, Pixel_F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, const Pixel_FFFF backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, const Pixel_8888 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate_CbCr16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, const Pixel_16F16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, const Pixel_ARGB_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, const Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageRotate_ARGB16S(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
    float angleInRadians, const Pixel_ARGB_16S backColor, vImage_Flags flags);

// ---- Depth and layout conversions (vImageDepth.c) ----

typedef uint16_t Pixel_16U;

VIMAGE_PF vImage_Error vImageConvert_ARGBFFFFtoPlanarF(const vImage_Buffer *srcARGB, const vImage_Buffer *destA, const vImage_Buffer *destR, const vImage_Buffer *destG, const vImage_Buffer *destB, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFtoARGBFFFF(const vImage_Buffer *srcA, const vImage_Buffer *srcR, const vImage_Buffer *srcG, const vImage_Buffer *srcB, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_XRGBFFFFToPlanarF(const vImage_Buffer *src, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_BGRXFFFFToPlanarF(const vImage_Buffer *src, const vImage_Buffer *blue, const vImage_Buffer *green, const vImage_Buffer *red, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFToXRGBFFFF(Pixel_F alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFToBGRXFFFF(const vImage_Buffer *blue, const vImage_Buffer *green, const vImage_Buffer *red, Pixel_F alpha, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFtoRGBFFF(const vImage_Buffer *planarRed, const vImage_Buffer *planarGreen, const vImage_Buffer *planarBlue, const vImage_Buffer *rgbDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBFFFtoPlanarF(const vImage_Buffer *rgbSrc, const vImage_Buffer *redDest, const vImage_Buffer *greenDest, const vImage_Buffer *blueDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGBFFFFtoRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBAFFFFtoRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_BGRAFFFFtoRGBFFF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBFFFtoARGBFFFF(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_F alpha, const vImage_Buffer *argbDest, bool premultiply, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBFFFtoRGBAFFFF(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_F alpha, const vImage_Buffer *rgbaDest, bool premultiply, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBFFFtoBGRAFFFF(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_F alpha, const vImage_Buffer *bgraDest, bool premultiply, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ChunkyToPlanarF(const void *srcChannels[], const vImage_Buffer *destPlanarBuffers[], unsigned int channelCount, size_t srcStrideBytes, vImagePixelCount srcWidth, vImagePixelCount srcHeight, size_t srcRowBytes, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UtoPlanar16U(const vImage_Buffer *argbSrc, const vImage_Buffer *aDest, const vImage_Buffer *rDest, const vImage_Buffer *gDest, const vImage_Buffer *bDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar16UtoARGB16U(const vImage_Buffer *aSrc, const vImage_Buffer *rSrc, const vImage_Buffer *gSrc, const vImage_Buffer *bSrc, const vImage_Buffer *argbDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB16UtoPlanar16U(const vImage_Buffer *rgbSrc, const vImage_Buffer *rDest, const vImage_Buffer *gDest, const vImage_Buffer *bDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar16UtoRGB16U(const vImage_Buffer *rSrc, const vImage_Buffer *gSrc, const vImage_Buffer *bSrc, const vImage_Buffer *rgbDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UtoRGB16U(const vImage_Buffer *argbSrc, const vImage_Buffer *rgbDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGBA16UtoRGB16U(const vImage_Buffer *rgbaSrc, const vImage_Buffer *rgbDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_BGRA16UtoRGB16U(const vImage_Buffer *bgraSrc, const vImage_Buffer *rgbDest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB16UtoARGB16U(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_16U alpha, const vImage_Buffer *argbDest, bool premultiply, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB16UtoRGBA16U(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_16U alpha, const vImage_Buffer *rgbaDest, bool premultiply, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB16UtoBGRA16U(const vImage_Buffer *rgbSrc, const vImage_Buffer *aSrc, Pixel_16U alpha, const vImage_Buffer *bgraDest, bool premultiply, vImage_Flags flags);

VIMAGE_PF vImage_Error vImageConvert_Planar8toPlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, Pixel_F maxFloat, Pixel_F minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, Pixel_F maxFloat, Pixel_F minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFtoPlanar8_dithered(const vImage_Buffer *src, const vImage_Buffer *dest, Pixel_F maxFloat, Pixel_F minFloat, int dither, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGBFFFFtoARGB8888_dithered(const vImage_Buffer *src, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, int dither, const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888toPlanarF(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGBFFFFtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8ToARGBFFFF(const vImage_Buffer *alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8ToXRGBFFFF(Pixel_F alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8ToBGRXFFFF(const vImage_Buffer *blue, const vImage_Buffer *green, const vImage_Buffer *red, Pixel_F alpha, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFToARGB8888(const vImage_Buffer *alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFToXRGB8888(Pixel_8 alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_PlanarFToBGRX8888(const vImage_Buffer *blue, const vImage_Buffer *green, const vImage_Buffer *red, Pixel_8 alpha, const vImage_Buffer *dest, const Pixel_FFFF maxFloat, const Pixel_FFFF minFloat, vImage_Flags flags);

VIMAGE_PF vImage_Error vImageConvert_16UToF(const vImage_Buffer *src, const vImage_Buffer *dest, float offset, float scale, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16SToF(const vImage_Buffer *src, const vImage_Buffer *dest, float offset, float scale, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_FTo16U(const vImage_Buffer *src, const vImage_Buffer *dest, float offset, float scale, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_FTo16S(const vImage_Buffer *src, const vImage_Buffer *dest, float offset, float scale, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar8To16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16UToPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar16UtoPlanar8_dithered(const vImage_Buffer *src, const vImage_Buffer *dest, int dither, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB16UtoRGB888_dithered(const vImage_Buffer *src, const vImage_Buffer *dest, int dither, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], uint8_t copyMask, const Pixel_8888 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB16UToARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], uint8_t copyMask, const Pixel_8888 backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888ToARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], uint8_t copyMask, const Pixel_ARGB_16U backgroundColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888ToRGB16U(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[3], uint8_t copyMask, const Pixel_16U backgroundColor[3], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB16UtoARGB8888_dithered(const vImage_Buffer *src, const vImage_Buffer *dest, int dither, const uint8_t permuteMap[4], vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_12UTo16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16UTo12U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);

VIMAGE_PF vImage_Error vImageConvert_Planar8toPlanar16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar16FtoPlanar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16Uto16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16Fto16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16Fto16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_8to16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16Q12to8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16Q12to16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16Uto16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16Q12toF(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Fto16Q12(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_16Q12to16F(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_RGB888toPlanar16Q12(const vImage_Buffer *src, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_ARGB8888toPlanar16Q12(const vImage_Buffer *src, const vImage_Buffer *alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar16Q12toRGB888(const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar16Q12toRGB16F(const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar16Q12toARGB8888(const vImage_Buffer *alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags);
VIMAGE_PF vImage_Error vImageConvert_Planar16Q12toARGB16F(const vImage_Buffer *alpha, const vImage_Buffer *red, const vImage_Buffer *green, const vImage_Buffer *blue, const vImage_Buffer *dest, vImage_Flags flags);

// ---- Perspective warps: (x', y') = ((a x + c y + tx) / w, (b x + d y + ty) / w), w = vx x + vy y + v.
// The spelling of the type is Apple's (developer.apple.com/documentation/accelerate/vimage_perpsectivetransform).
typedef struct vImage_PerpsectiveTransform {
    float a, b, c, d, tx, ty, vx, vy, v;
} vImage_PerpsectiveTransform;
typedef int32_t vImage_WarpInterpolation;
enum { kvImageInterpolationNearest = 0, kvImageInterpolationLinear = 1 };

// The points are the corners in order around the quadrilateral.
VIMAGE_PF vImage_Error vImageGetPerspectiveWarp(const float srcPoints[4][2], const float destPoints[4][2],
    vImage_PerpsectiveTransform *transform, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePerspectiveWarp_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_PerpsectiveTransform *transform, vImage_WarpInterpolation interpolation,
    Pixel_8 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePerspectiveWarp_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_PerpsectiveTransform *transform, vImage_WarpInterpolation interpolation,
    Pixel_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePerspectiveWarp_Planar16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_PerpsectiveTransform *transform, vImage_WarpInterpolation interpolation,
    Pixel_16F backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePerspectiveWarp_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_PerpsectiveTransform *transform, vImage_WarpInterpolation interpolation,
    Pixel_8888 backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePerspectiveWarp_ARGB16U(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_PerpsectiveTransform *transform, vImage_WarpInterpolation interpolation,
    Pixel_ARGB_16U backColor, vImage_Flags flags);
VIMAGE_PF vImage_Error vImagePerspectiveWarp_ARGB16F(const vImage_Buffer *src, const vImage_Buffer *dest,
    void *tempBuffer, const vImage_PerpsectiveTransform *transform, vImage_WarpInterpolation interpolation,
    Pixel_ARGB_16F backColor, vImage_Flags flags);

#ifdef __cplusplus
}
#endif

#endif
