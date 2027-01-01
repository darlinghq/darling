/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import "DarlingVideoLayerImage.h"
#import <VideoToolbox/VideoToolbox.h>
#include "CVPixelBufferGuard.h"
#include <stdlib.h>
#include <string.h>

/* The 32-bit RGB layouts Core Graphics draws; 0 for the others. */
static CGBitmapInfo bitmapInfoForPixelFormat(OSType format)
{
	switch (format)
	{
		case kCVPixelFormatType_32BGRA: return kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst;
		case kCVPixelFormatType_32ARGB: return kCGBitmapByteOrder32Big | kCGImageAlphaNoneSkipFirst;
		case kCVPixelFormatType_32RGBA: return kCGBitmapByteOrder32Big | kCGImageAlphaNoneSkipLast;
		case kCVPixelFormatType_32ABGR: return kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipLast;
		default: return 0;
	}
}

static CGImageRef createImageFromRGB(CVPixelBufferRef buffer, CGBitmapInfo info)
{
	if (CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
		return NULL;
	size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
	uint8_t* base = NULL;
	size_t stride = 0;
	// A buffer around the caller's memory may have no address or a stride below a row. Rows are copied without the
	// padding, as the last row of the caller's memory need not have any.
	if (!CVPixelBufferGuardPlane(buffer, 0, 4, width, height, &base, &stride))
	{
		CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
		return NULL;
	}
	size_t rowBytes = width * 4;
	uint8_t* pixels = malloc(rowBytes * height);
	if (pixels != NULL)
	{
		for (size_t y = 0; y < height; y++)
			memcpy(pixels + y * rowBytes, base + y * stride, rowBytes);
	}
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	if (pixels == NULL)
		return NULL;
	CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, pixels, rowBytes * height, kCFAllocatorMalloc);
	if (data == NULL)
		free(pixels);
	if (data == NULL)
		return NULL;
	CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
	CFRelease(data);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGImageRef image = CGImageCreate(width, height, 8, 32, rowBytes, space, info, provider, NULL, false,
		kCGRenderingIntentDefault);
	CGColorSpaceRelease(space);
	CGDataProviderRelease(provider);
	return image;
}

CGImageRef DarlingCreateVideoLayerImage(CVPixelBufferRef buffer)
{
	CGBitmapInfo info = bitmapInfoForPixelFormat(CVPixelBufferGetPixelFormatType(buffer));
	if (info != 0)
		return createImageFromRGB(buffer, info);

	/* Cameras and decoders give YCbCr. */
	CVPixelBufferRef converted = NULL;
	VTPixelTransferSessionRef session = NULL;
	CGImageRef image = NULL;
	if (VTPixelTransferSessionCreate(NULL, &session) != noErr)
		return NULL;
	if (CVPixelBufferCreate(NULL, CVPixelBufferGetWidth(buffer), CVPixelBufferGetHeight(buffer),
			kCVPixelFormatType_32BGRA, NULL, &converted) == kCVReturnSuccess)
	{
		if (VTPixelTransferSessionTransferImage(session, buffer, converted) == noErr)
			image = createImageFromRGB(converted, bitmapInfoForPixelFormat(kCVPixelFormatType_32BGRA));
		CVPixelBufferRelease(converted);
	}
	VTPixelTransferSessionInvalidate(session);
	CFRelease(session);
	return image;
}
