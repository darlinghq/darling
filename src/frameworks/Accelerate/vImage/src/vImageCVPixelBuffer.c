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


// Copies between vImage buffers and Core Video pixel buffers.
// Our choice, as the public documentation does not say: vImageBuffer_InitForCopy... return kvImageInvalidParameter
// without kvImageNoAllocate or for a pixel buffer that is not locked, and kvImageInvalidCVImageFormat for one whose
// planes the converter does not expect. The other two return kvImageInvalidCVImageFormat for a pixel type vImage does
// not know and kvImageInternalError if the pixel buffer cannot be locked.

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include <CoreVideo/CoreVideo.h>
#include <stdlib.h>

#define COPY_FLAGS (kvImagePrintDiagnosticsToConsole | kvImageDoNotTile | kvImageHighQualityResampling)

// The converters list the planes in the order of Core Video.
static vImage_Error planes(vImage_Buffer *buffers, unsigned long count, CVPixelBufferRef pixels) {
    const bool planar = CVPixelBufferIsPlanar(pixels);
    if (count != (planar ? CVPixelBufferGetPlaneCount(pixels) : 1))
        return kvImageInvalidCVImageFormat;
    for (unsigned long i = 0; i < count; i++) {
        buffers[i] = planar ?
            (vImage_Buffer){ CVPixelBufferGetBaseAddressOfPlane(pixels, i), CVPixelBufferGetHeightOfPlane(pixels, i),
                             CVPixelBufferGetWidthOfPlane(pixels, i), CVPixelBufferGetBytesPerRowOfPlane(pixels, i) } :
            (vImage_Buffer){ CVPixelBufferGetBaseAddress(pixels), CVPixelBufferGetHeight(pixels),
                             CVPixelBufferGetWidth(pixels), CVPixelBufferGetBytesPerRow(pixels) };
        if (!buffers[i].data)
            return kvImageInvalidParameter;
    }
    return kvImageNoError;
}

static vImage_Error locked_planes(vImage_Buffer *buffers, vImageConverterRef converter, bool source,
                                  CVPixelBufferRef pixels, vImage_Flags flags) {
    if (!buffers || !converter || !pixels)
        return kvImageNullPointerArgument;
    if (flags & ~(vImage_Flags)(kvImageNoAllocate | kvImagePrintDiagnosticsToConsole))
        return kvImageUnknownFlagsBit;
    if (!(flags & kvImageNoAllocate))
        return kvImageInvalidParameter;
    return planes(buffers, source ? vImageConverter_GetNumberOfSourceBuffers(converter)
                                  : vImageConverter_GetNumberOfDestinationBuffers(converter), pixels);
}

vImage_Error vImageBuffer_InitForCopyFromCVPixelBuffer(vImage_Buffer *buffers, const vImageConverterRef converter,
                                                       const CVPixelBufferRef pixelBuffer, vImage_Flags flags) {
    return locked_planes(buffers, converter, true, pixelBuffer, flags);
}

vImage_Error vImageBuffer_InitForCopyToCVPixelBuffer(vImage_Buffer *buffers, const vImageConverterRef converter,
                                                     const CVPixelBufferRef pixelBuffer, vImage_Flags flags) {
    return locked_planes(buffers, converter, false, pixelBuffer, flags);
}

// Converts between `buffer` and the pixel buffer, in the direction given.
static vImage_Error copy(const vImage_Buffer *buffer, const vImage_CGImageFormat *format, CVPixelBufferRef pixels,
                         vImageCVImageFormatRef cvFormat, const CGFloat *background, vImage_Flags flags,
                         bool toPixels) {
    vImageCVImageFormatRef own = cvFormat ? NULL : vImageCVImageFormat_CreateWithCVPixelBuffer(pixels);
    if (!cvFormat && !own)
        return kvImageInvalidCVImageFormat;
    vImage_Error error = kvImageNoError;
    vImageConverterRef converter = toPixels ?
        vImageConverter_CreateForCGToCVImageFormat(format, cvFormat ? cvFormat : own, background, flags, &error) :
        vImageConverter_CreateForCVToCGImageFormat(cvFormat ? cvFormat : own, format, background, flags, &error);
    if (own)
        vImageCVImageFormat_Release(own);
    if (!converter)
        return error;

    const CVPixelBufferLockFlags lock = toPixels ? 0 : kCVPixelBufferLock_ReadOnly;
    if (CVPixelBufferLockBaseAddress(pixels, lock) != kCVReturnSuccess) {
        error = kvImageInternalError;
    } else {
        vImage_Buffer plane[4]; // no converter has more
        error = planes(plane, toPixels ? vImageConverter_GetNumberOfDestinationBuffers(converter)
                                       : vImageConverter_GetNumberOfSourceBuffers(converter), pixels);
        if (error == kvImageNoError)
            error = vImageConvert_AnyToAny(converter, toPixels ? buffer : plane, toPixels ? plane : buffer, NULL,
                                           flags);
        CVPixelBufferUnlockBaseAddress(pixels, lock);
    }
    vImageConverter_Release(converter);
    return error;
}

vImage_Error vImageBuffer_CopyToCVPixelBuffer(const vImage_Buffer *buffer, const vImage_CGImageFormat *bufferFormat,
        CVPixelBufferRef cvPixelBuffer, vImageCVImageFormatRef cvImageFormat, const CGFloat *backgroundColor,
        vImage_Flags flags) {
    if (!buffer || !bufferFormat || !cvPixelBuffer)
        return kvImageNullPointerArgument;
    if (flags & ~(vImage_Flags)COPY_FLAGS)
        return kvImageUnknownFlagsBit;
    return copy(buffer, bufferFormat, cvPixelBuffer, cvImageFormat, backgroundColor, flags, true);
}

// As vImageBuffer_InitWithCGImage: with kvImageNoAllocate the caller's data and rowBytes are used as they are, and
// after an error the data pointer is NULL.
vImage_Error vImageBuffer_InitWithCVPixelBuffer(vImage_Buffer *buffer, vImage_CGImageFormat *desiredFormat,
        CVPixelBufferRef cvPixelBuffer, vImageCVImageFormatRef cvImageFormat, const CGFloat *backgroundColor,
        vImage_Flags flags) {
    if (!buffer || !desiredFormat || !cvPixelBuffer)
        return kvImageNullPointerArgument;
    const bool allocate = !(flags & kvImageNoAllocate);
    const size_t width = CVPixelBufferGetWidth(cvPixelBuffer), height = CVPixelBufferGetHeight(cvPixelBuffer);
    vImage_Error error = kvImageNoError;
    if (flags & ~(vImage_Flags)(COPY_FLAGS | kvImageNoAllocate))
        error = kvImageUnknownFlagsBit;
    if (error == kvImageNoError && allocate) {
        error = vImageBuffer_Init(buffer, height, width, desiredFormat->bitsPerPixel, kvImageNoFlags);
    } else {
        buffer->width = width;
        buffer->height = height;
    }
    if (error == kvImageNoError) {
        error = copy(buffer, desiredFormat, cvPixelBuffer, cvImageFormat, backgroundColor,
                     flags & ~(vImage_Flags)kvImageNoAllocate, false);
        if (error != kvImageNoError && allocate)
            free(buffer->data);
    }
    if (error != kvImageNoError)
        buffer->data = NULL;
    return error;
}
