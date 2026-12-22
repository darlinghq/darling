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
    kvImageDoNotClamp = 2048
};

typedef uint8_t Pixel_8;
typedef float Pixel_F;
typedef uint8_t Pixel_8888[4];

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
typedef enum {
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
} vImageBufferTypeCode;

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

// ---- resampling filters and single-axis transforms

typedef struct vImageResamplingFilter *ResamplingFilter;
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

// Fills every pixel of dest with color (the four channel bytes in memory order).
vImage_Error vImageBufferFill_ARGB8888(const vImage_Buffer *dest, const Pixel_8888 color, vImage_Flags flags);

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
VIMAGE_PF vImage_Error vImageScale_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer, vImage_Flags flags) VIMAGE_NON_NULL(1,2);
VIMAGE_PF vImage_Error vImageConvolve_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                             vImagePixelCount srcOffsetToROI_X, vImagePixelCount srcOffsetToROI_Y,
                                             const float *kernel, uint32_t kernel_height, uint32_t kernel_width,
                                             Pixel_F backgroundColor, vImage_Flags flags) VIMAGE_NON_NULL(1,2);
VIMAGE_PF vImage_Error vImageOverwriteChannels_ARGB8888(const vImage_Buffer *newSrc, const vImage_Buffer *origSrc,
                                                        const vImage_Buffer *dest, uint8_t copyMask,
                                                        vImage_Flags flags) VIMAGE_NON_NULL(1,2,3);

vImage_Error vImageUnpremultiplyData_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags);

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

typedef float Pixel_FFFF[4];

enum {
    kvImageConvert_DitherNone = 0,
    kvImageConvert_DitherOrdered = 1,
    kvImageConvert_DitherOrderedReproducible = 2,
    kvImageConvert_DitherFloydSteinberg = 3,
    kvImageConvert_DitherAtkinson = 4
};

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

typedef uint16_t Pixel_ARGB_16U[4];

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

#ifdef __cplusplus
}
#endif

#endif
