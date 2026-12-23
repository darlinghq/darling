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

#include <VideoToolbox/VideoToolbox.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The rows of a locked buffer without their padding. */
static CFDataRef copy_rows(const uint8_t *src, size_t stride, size_t rowBytes, size_t height)
{
	uint8_t *pixels = malloc(rowBytes * height);
	if (pixels == NULL)
		return NULL;
	for (size_t y = 0; y < height; y++)
		memcpy(pixels + y * rowBytes, src + y * stride, rowBytes);
	CFDataRef data = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, pixels, rowBytes * height, kCFAllocatorMalloc);
	if (data == NULL)
		free(pixels);
	return data;
}

OSStatus VTCreateCGImageFromCVPixelBuffer(CVPixelBufferRef pixelBuffer, CFDictionaryRef options, CGImageRef *imageOut)
{
	/* imageOut is written only on success, as macOS 26.7.3 leaves it on an error. */
	if (imageOut == NULL)
		return kVTParameterErr;
	if (pixelBuffer == NULL || CFGetTypeID(pixelBuffer) != CVPixelBufferGetTypeID())
		return kVTParameterErr;

	/* The byte order of the 32-bit word that has alpha first: B, G, R, A or A, R, G, B in memory. */
	CGBitmapInfo bitmapInfo;
	switch (CVPixelBufferGetPixelFormatType(pixelBuffer)) {
	case kCVPixelFormatType_32BGRA:
		bitmapInfo = kCGBitmapByteOrder32Little;
		break;
	case kCVPixelFormatType_32ARGB:
		bitmapInfo = kCGBitmapByteOrder32Big;
		break;
	case kCVPixelFormatType_24RGB:
		/* The status of macOS 26.7.3. */
		return kVTParameterErr;
	default:
		/* GUESS: the status for another format that is not converted. */
		return kVTPixelTransferNotSupportedErr;
	}
	/* The alpha of a buffer that does not say is premultiplied, as on macOS 26.7.3. */
	CFTypeRef alphaMode = CVBufferGetAttachment(pixelBuffer, kCVImageBufferAlphaChannelModeKey, NULL);
	bool straight = alphaMode != NULL && CFEqual(alphaMode, kCVImageBufferAlphaChannelMode_StraightAlpha);
	bitmapInfo |= straight ? kCGImageAlphaFirst : kCGImageAlphaPremultipliedFirst;

	size_t width = CVPixelBufferGetWidth(pixelBuffer), height = CVPixelBufferGetHeight(pixelBuffer);
	/* The size of the copy must fit a CFIndex. */
	if (width == 0 || height == 0 || width > LONG_MAX / 4 || height > LONG_MAX / (width * 4))
		return kVTParameterErr;
	size_t rowBytes = width * 4;

	/* The attached colour space, which the buffer owns. macOS 26.7.3 makes no image for gray or CMYK. */
	CGColorSpaceRef attached = CVImageBufferGetColorSpace(pixelBuffer);
	if (attached != NULL && CGColorSpaceGetNumberOfComponents(attached) != 3)
		return kVTAllocationFailedErr;

	if (CVPixelBufferLockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
		return kVTParameterErr;
	const uint8_t *src = CVPixelBufferGetBaseAddress(pixelBuffer);
	size_t stride = CVPixelBufferGetBytesPerRow(pixelBuffer);
	bool readable = src != NULL && stride >= rowBytes;
	CFDataRef pixels = readable ? copy_rows(src, stride, rowBytes, height) : NULL;
	CVPixelBufferUnlockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly);
	if (!readable)
		return kVTParameterErr;
	if (pixels == NULL)
		return kVTAllocationFailedErr;

	CGDataProviderRef provider = CGDataProviderCreateWithCFData(pixels);
	/* GUESS: which RGB space, when none is attached; macOS 26.7.3 gives one with three components. The other colour
	   attachments are not read. */
	CGColorSpaceRef colorSpace = attached != NULL ? CGColorSpaceRetain(attached) : CGColorSpaceCreateDeviceRGB();
	CGImageRef image = NULL;
	if (provider != NULL && colorSpace != NULL)
		image = CGImageCreate(width, height, 8, 32, rowBytes, colorSpace, bitmapInfo, provider, NULL, false,
			kCGRenderingIntentDefault);
	CGColorSpaceRelease(colorSpace);
	CGDataProviderRelease(provider);
	CFRelease(pixels);
	if (image == NULL)
		return kVTAllocationFailedErr;
	*imageOut = image;
	return noErr;
}
