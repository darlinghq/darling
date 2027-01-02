/*
 This file is part of Darling.

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

// CVPixelBuffer: packed and planar pixel buffers, in memory or in an IOSurface.
// A buffer is backed by an IOSurface when its attributes contain
// kCVPixelBufferIOSurfacePropertiesKey (also with an empty dictionary) or when it is created
// with CVPixelBufferCreateWithIOSurface; the surface then holds the pixels, which are shared
// with other processes and with OpenGL through the surface. All other buffers are in memory.
// Rows start on 64-byte boundaries (or the kCVPixelBufferBytesPerRowAlignmentKey value), the
// base address is only available while the buffer is locked, and the lock of an
// IOSurface-backed buffer locks its surface.
// Pixel buffers are CF objects, so CFRetain, CFRelease and CFGetTypeID work on them.

#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFRuntime.h>
#include <CoreVideo/CoreVideo.h>
#include <CoreGraphics/CGColorSpace.h>
#if !defined(__ppc__)
#include <IOSurface/IOSurfaceRef.h>
#include <mach/kern_return.h>
#include <dispatch/dispatch.h>
#endif
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "CVInternal.h"
#include "CVPixelBufferStorage.h"

// Room behind the last plane for clients that operate on complete vector blocks. There is none between the planes: like
// macOS at the common video sizes, they follow each other without a gap, and programs rely on that.
#define PLANE_PADDING 64

static void poolBufferFinalized(CVPixelBufferPoolRef pool);

static void pixelBufferFinalize(CFTypeRef cf)
{
	CVPixelBufferRef buffer = (CVPixelBufferRef) cf;
#if !defined(__ppc__)
	if (buffer->surface) {
		if (buffer->lockCount > 0) {
			// Released while still locked: give the surface's lock back.
			IOSurfaceUnlock(buffer->surface, (buffer->lockFlags & kCVPixelBufferLock_ReadOnly) ? kIOSurfaceLockReadOnly : 0, NULL);
		}
		CFRelease(buffer->surface);
		buffer->surface = NULL;
	} else
#endif
	if (buffer->ownsMemory) {
		free(buffer->memory);
	} else if (buffer->planarReleaseCallback) {
		const void* planeAddresses[kMaxPlanes] = { NULL };
		for (size_t i = 0; i < buffer->planeCount && i < kMaxPlanes; i++)
			planeAddresses[i] = buffer->planes[i].address;
		buffer->planarReleaseCallback(buffer->releaseRefCon, buffer->memory, buffer->dataSize, buffer->planeCount,
			planeAddresses);
	} else if (buffer->releaseCallback) {
		buffer->releaseCallback(buffer->releaseRefCon, buffer->memory);
	}
	buffer->memory = NULL;
	pthread_mutex_destroy(&buffer->lockMutex);
	if (buffer->propagatingAttachments) {
		CFRelease(buffer->propagatingAttachments);
		buffer->propagatingAttachments = NULL;
	}
	if (buffer->localAttachments) {
		CFRelease(buffer->localAttachments);
		buffer->localAttachments = NULL;
	}
	if (buffer->pool) {
		CVPixelBufferPoolRef pool = buffer->pool;
		buffer->pool = NULL;
		poolBufferFinalized(pool);
	}
}

static const CFRuntimeClass pixelBufferClass = {
	.version = 0,
	.className = "CVPixelBuffer",
	.finalize = pixelBufferFinalize,
};

static CFTypeID pixelBufferTypeID = _kCFRuntimeNotATypeID;
#if defined(__ppc__)
static pthread_once_t pixelBufferTypeOnce = PTHREAD_ONCE_INIT;

static void registerPixelBufferType(void)
{
	pixelBufferTypeID = _CFRuntimeRegisterClass(&pixelBufferClass);
}
#endif

CFTypeID CVPixelBufferGetTypeID(void)
{
#if defined(__ppc__)
	pthread_once(&pixelBufferTypeOnce, registerPixelBufferType);
#else
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		pixelBufferTypeID = _CFRuntimeRegisterClass(&pixelBufferClass);
	});
#endif
	return pixelBufferTypeID;
}

static CVPixelBufferRef pixelBufferAllocate(CFAllocatorRef allocator, size_t width, size_t height, OSType pixelFormatType)
{
	CVPixelBufferRef buffer = (CVPixelBufferRef) _CFRuntimeCreateInstance(allocator, CVPixelBufferGetTypeID(),
		sizeof(struct __CVBuffer) - sizeof(CFRuntimeBase), NULL);
	if (buffer == NULL)
		return NULL;
	memset((char*) buffer + sizeof(CFRuntimeBase), 0, sizeof(struct __CVBuffer) - sizeof(CFRuntimeBase));
	buffer->width = width;
	buffer->height = height;
	buffer->pixelFormat = pixelFormatType;
	pthread_mutex_init(&buffer->lockMutex, NULL);
	return buffer;
}

// The layout of the pixel formats that can be created: planes, and for each the bytes per
// element (a pixel, or for a chroma plane a Cb/Cr pair) and the subsampling.
struct __CVFormat {
	OSType type;
	size_t planeCount; // 0 for a single plane that does not make the buffer planar
	size_t bytesPerElement[kMaxPlanes];
	size_t horizontalSubsampling[kMaxPlanes];
	size_t verticalSubsampling[kMaxPlanes];
};

static const struct __CVFormat formats[] = {
	{ 0x00000020, 0, { 4 }, { 1 }, { 1 } }, // kCVPixelFormatType_32ARGB
	{ 'BGRA', 0, { 4 }, { 1 }, { 1 } },
	{ 'RGBA', 0, { 4 }, { 1 }, { 1 } },
	{ 'ABGR', 0, { 4 }, { 1 }, { 1 } },
	{ 'l10r', 0, { 4 }, { 1 }, { 1 } }, // kCVPixelFormatType_ARGB2101010LEPacked
	{ 0x00000018, 0, { 3 }, { 1 }, { 1 } }, // kCVPixelFormatType_24RGB
	{ '24BG', 0, { 3 }, { 1 }, { 1 } },
	{ 'L008', 0, { 1 }, { 1 }, { 1 } },
	{ 'L00h', 0, { 2 }, { 1 }, { 1 } },
	{ 'L00f', 0, { 4 }, { 1 }, { 1 } },
	{ 0x00000008, 0, { 1 }, { 1 }, { 1 } }, // kCVPixelFormatType_8Indexed
	{ 'RGhA', 0, { 8 }, { 1 }, { 1 } },
	{ '2vuy', 0, { 2 }, { 1 }, { 1 } },
	{ 'yuvs', 0, { 2 }, { 1 }, { 1 } },
	{ '420v', 2, { 1, 2 }, { 1, 2 }, { 1, 2 } },
	{ '420f', 2, { 1, 2 }, { 1, 2 }, { 1, 2 } },
	{ '422v', 2, { 1, 2 }, { 1, 2 }, { 1, 1 } },
	{ '422f', 2, { 1, 2 }, { 1, 2 }, { 1, 1 } },
	{ 'y420', 3, { 1, 1, 1 }, { 1, 2, 2 }, { 1, 2, 2 } },
	{ 'f420', 3, { 1, 1, 1 }, { 1, 2, 2 }, { 1, 2, 2 } },
	{ 'x420', 2, { 2, 4 }, { 1, 2 }, { 1, 2 } },
	{ 'xf20', 2, { 2, 4 }, { 1, 2 }, { 1, 2 } },
	{ '444v', 2, { 1, 2 }, { 1, 1 }, { 1, 1 } },
	{ 'v408', 0, { 4 }, { 1 }, { 1 } },
};

static const struct __CVFormat* formatForType(OSType type)
{
	for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
		if (formats[i].type == type)
			return &formats[i];
	}
	return NULL;
}

static size_t alignUp(size_t value, size_t alignment)
{
	return (value + alignment - 1) / alignment * alignment;
}

// Packed 4:2:2 has a four-byte block even at the last pixel of an odd-width row.
static Boolean hasTwoPixelBlocks(OSType type)
{
	return type == kCVPixelFormatType_422YpCbCr8 || type == kCVPixelFormatType_422YpCbCr8_yuvs;
}

static Boolean numberFromAttributes(CFDictionaryRef attributes, CFStringRef key, size_t* value)
{
	CFTypeRef number = attributes ? CFDictionaryGetValue(attributes, key) : NULL;
	int64_t read;
	if (number == NULL || CFGetTypeID(number) != CFNumberGetTypeID() || !CFNumberGetValue(number, kCFNumberSInt64Type, &read) || read <= 0)
		return false;
	*value = (size_t) read;
	return true;
}

// The attributes that ask for extra pixels around the image. A value that is not a number is
// ignored and a fraction is cut off; a negative one, or one so large that no buffer of that size
// could be allocated, makes the creation fail (black-box, macOS 26.7.3).
static Boolean extendedPixelsFromAttributes(CFDictionaryRef attributes, size_t extended[4])
{
	const CFStringRef keys[4] = { kCVPixelBufferExtendedPixelsLeftKey, kCVPixelBufferExtendedPixelsRightKey,
		kCVPixelBufferExtendedPixelsTopKey, kCVPixelBufferExtendedPixelsBottomKey };
	for (int i = 0; i < 4; i++) {
		CFTypeRef number = attributes ? CFDictionaryGetValue(attributes, keys[i]) : NULL;
		int64_t value = 0;
		extended[i] = 0;
		if (number == NULL || CFGetTypeID(number) != CFNumberGetTypeID())
			continue;
		CFNumberGetValue(number, kCFNumberSInt64Type, &value);
		if (value < 0 || value > 0xffffff)
			return false;
		extended[i] = (size_t) value;
	}
	return true;
}

#if !defined(__ppc__)
// The properties an IOSurface needs for the buffer: its size, format and the layout of its
// planes, plus whatever the caller put under kCVPixelBufferIOSurfacePropertiesKey.
static CFDictionaryRef createSurfaceProperties(CFDictionaryRef userProperties, const struct __CVBuffer* buffer,
	const struct __CVFormat* format)
{
	CFMutableDictionaryRef properties = userProperties
		? CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, userProperties)
		: CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (properties == NULL)
		return NULL;

	int64_t width = (int64_t) buffer->width, height = (int64_t) buffer->height, pixelFormat = buffer->pixelFormat;
	CFNumberRef widthNumber = CFNumberCreate(NULL, kCFNumberSInt64Type, &width);
	CFNumberRef heightNumber = CFNumberCreate(NULL, kCFNumberSInt64Type, &height);
	CFNumberRef formatNumber = CFNumberCreate(NULL, kCFNumberSInt64Type, &pixelFormat);
	CFDictionarySetValue(properties, kIOSurfaceWidth, widthNumber);
	CFDictionarySetValue(properties, kIOSurfaceHeight, heightNumber);
	CFDictionarySetValue(properties, kIOSurfacePixelFormat, formatNumber);
	CFRelease(widthNumber);
	CFRelease(heightNumber);
	CFRelease(formatNumber);

	size_t requestedSize;
	int64_t allocSize = (int64_t)buffer->dataSize + PLANE_PADDING;
	if (numberFromAttributes(properties, kIOSurfaceAllocSize, &requestedSize) && requestedSize > (size_t)allocSize)
		allocSize = (int64_t)requestedSize;
	CFNumberRef sizeNumber = CFNumberCreate(NULL, kCFNumberSInt64Type, &allocSize);
	CFDictionarySetValue(properties, kIOSurfaceAllocSize, sizeNumber);
	CFRelease(sizeNumber);
	if (format->planeCount == 0 && buffer->planes[0].offset) {
		int64_t offset = (int64_t)buffer->planes[0].offset;
		CFNumberRef offsetNumber = CFNumberCreate(NULL, kCFNumberSInt64Type, &offset);
		CFDictionarySetValue(properties, kIOSurfaceOffset, offsetNumber);
		CFRelease(offsetNumber);
	}

	if (format->planeCount == 0) {
		int64_t bytesPerElement = (int64_t) format->bytesPerElement[0], bytesPerRow = (int64_t) buffer->planes[0].bytesPerRow;
		CFNumberRef elementNumber = CFNumberCreate(NULL, kCFNumberSInt64Type, &bytesPerElement);
		CFNumberRef rowNumber = CFNumberCreate(NULL, kCFNumberSInt64Type, &bytesPerRow);
		CFDictionarySetValue(properties, kIOSurfaceBytesPerElement, elementNumber);
		CFDictionarySetValue(properties, kIOSurfaceBytesPerRow, rowNumber);
		CFRelease(elementNumber);
		CFRelease(rowNumber);
	} else {
		CFMutableArrayRef planeInfo = CFArrayCreateMutable(kCFAllocatorDefault, (CFIndex) format->planeCount, &kCFTypeArrayCallBacks);
		for (size_t i = 0; i < format->planeCount; i++) {
			int64_t values[4] = { (int64_t) buffer->planes[i].width, (int64_t) buffer->planes[i].height,
				(int64_t) format->bytesPerElement[i], (int64_t) buffer->planes[i].bytesPerRow };
			CFStringRef keys[4] = { kIOSurfacePlaneWidth, kIOSurfacePlaneHeight, kIOSurfacePlaneBytesPerElement, kIOSurfacePlaneBytesPerRow };
			CFNumberRef numbers[4];
			for (int k = 0; k < 4; k++)
				numbers[k] = CFNumberCreate(NULL, kCFNumberSInt64Type, &values[k]);
			CFMutableDictionaryRef plane = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
				&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
			for (int k = 0; k < 4; k++)
				CFDictionarySetValue(plane, keys[k], numbers[k]);
			int64_t offset = (int64_t)buffer->planes[i].offset;
			CFNumberRef offsetNumber = CFNumberCreate(NULL, kCFNumberSInt64Type, &offset);
			CFDictionarySetValue(plane, kIOSurfacePlaneOffset, offsetNumber);
			CFRelease(offsetNumber);
			for (int k = 0; k < 4; k++)
				CFRelease(numbers[k]);
			CFArrayAppendValue(planeInfo, plane);
			CFRelease(plane);
		}
		CFDictionarySetValue(properties, kIOSurfacePlaneInfo, planeInfo);
		CFRelease(planeInfo);
	}
	return properties;
}

// Takes the layout of the planes from the surface, which decides where they are.
static void layoutFromSurface(struct __CVBuffer* buffer, const struct __CVFormat* format)
{
	size_t planeCount = IOSurfaceGetPlaneCount(buffer->surface);
	buffer->planeCount = planeCount;
	if (planeCount == 0) {
		buffer->planes[0].width = IOSurfaceGetWidth(buffer->surface);
		buffer->planes[0].height = IOSurfaceGetHeight(buffer->surface);
		buffer->planes[0].bytesPerRow = IOSurfaceGetBytesPerRow(buffer->surface);
		buffer->planes[0].offset = 0;
		return;
	}
	uint8_t* base = IOSurfaceGetBaseAddress(buffer->surface);
	for (size_t i = 0; i < planeCount && i < kMaxPlanes; i++) {
		buffer->planes[i].width = IOSurfaceGetWidthOfPlane(buffer->surface, i);
		buffer->planes[i].height = IOSurfaceGetHeightOfPlane(buffer->surface, i);
		buffer->planes[i].bytesPerRow = IOSurfaceGetBytesPerRowOfPlane(buffer->surface, i);
		buffer->planes[i].offset = base ? (size_t) ((uint8_t*) IOSurfaceGetBaseAddressOfPlane(buffer->surface, i) - base) : 0;
	}
}
#endif

// Darling has no hardware that stores compressed pixel formats, so none is available.
// macOS 26.7.3 on x86_64 answers the same way (test corevideo-compressed-pixel-format.c).
Boolean CVIsCompressedPixelFormatAvailable(OSType pixelFormatType)
{
	(void) pixelFormatType;
	return false;
}

CVReturn CVPixelBufferCreate(CFAllocatorRef allocator, size_t width, size_t height, OSType pixelFormatType,
	CFDictionaryRef pixelBufferAttributes, CVPixelBufferRef* pixelBufferOut)
{
	if (pixelBufferOut == NULL || width == 0 || height == 0)
		return kCVReturnInvalidArgument;
	*pixelBufferOut = NULL;

	const struct __CVFormat* format = formatForType(pixelFormatType);
	if (format == NULL)
		return kCVReturnInvalidPixelFormat;

	size_t alignment = 64;
	numberFromAttributes(pixelBufferAttributes, kCVPixelBufferBytesPerRowAlignmentKey, &alignment);

	size_t extended[4]; // left, right, top, bottom
	if (!extendedPixelsFromAttributes(pixelBufferAttributes, extended))
		return kCVReturnAllocationFailed;

	// Lay out the planes one after the other, each starting on a 64-byte boundary. A plane's
	// offset is where its image starts, after the extended rows above it and pixels left of it.
	size_t planeCount = format->planeCount ? format->planeCount : 1;
	size_t total = 0;
	struct __CVPlane planes[kMaxPlanes] = {{ 0 }};
	for (size_t i = 0; i < planeCount; i++) {
		size_t horizontal = format->horizontalSubsampling[i], vertical = format->verticalSubsampling[i];
		size_t bytesPerElement = format->bytesPerElement[i];
		if (width > SIZE_MAX / 2 || height > SIZE_MAX / 2)
			return kCVReturnAllocationFailed;
		size_t planeWidth = (width + horizontal - 1) / horizontal;
		size_t planeHeight = (height + vertical - 1) / vertical;
		size_t left = (extended[0] + horizontal - 1) / horizontal, right = (extended[1] + horizontal - 1) / horizontal;
		size_t top = (extended[2] + vertical - 1) / vertical, bottom = (extended[3] + vertical - 1) / vertical;
		size_t rowElements = planeWidth + left + right;
		if (hasTwoPixelBlocks(pixelFormatType))
			rowElements = alignUp(rowElements, 2);
		if (rowElements > (SIZE_MAX - alignment) / bytesPerElement)
			return kCVReturnAllocationFailed;
		size_t bytesPerRow = alignUp(rowElements * bytesPerElement, alignment);
		size_t rows = planeHeight + top + bottom;
		if (total > SIZE_MAX - 64 || rows > (SIZE_MAX - total - 64) / bytesPerRow)
			return kCVReturnAllocationFailed;
		size_t start = alignUp(total, 64);
		planes[i] = (struct __CVPlane) { planeWidth, planeHeight, bytesPerRow,
			start + top * bytesPerRow + left * bytesPerElement, bytesPerElement, left, right, top, bottom };
		total = planes[i].offset + bytesPerRow * (planeHeight + bottom);
		if (total > SIZE_MAX - PLANE_PADDING)
			return kCVReturnAllocationFailed;
	}
	if (total > INT64_MAX - PLANE_PADDING)
		return kCVReturnAllocationFailed;

	CVPixelBufferRef buffer = pixelBufferAllocate(allocator, width, height, pixelFormatType);
	if (buffer == NULL)
		return kCVReturnAllocationFailed;
	buffer->planeCount = format->planeCount;
	memcpy(buffer->planes, planes, sizeof(planes));
	buffer->dataSize = total;
	buffer->extendedLeft = extended[0];
	buffer->extendedRight = extended[1];
	buffer->extendedTop = extended[2];
	buffer->extendedBottom = extended[3];

#if !defined(__ppc__)
	CFTypeRef surfaceProperties = pixelBufferAttributes ? CFDictionaryGetValue(pixelBufferAttributes, kCVPixelBufferIOSurfacePropertiesKey) : NULL;
	if (pixelBufferAttributes && CFDictionaryContainsKey(pixelBufferAttributes, kCVPixelBufferIOSurfacePropertiesKey)) {
		// The key makes the buffer IOSurface-backed, also with an empty dictionary.
		CFDictionaryRef properties = createSurfaceProperties(
			(surfaceProperties && CFGetTypeID(surfaceProperties) == CFDictionaryGetTypeID()) ? (CFDictionaryRef) surfaceProperties : NULL,
			buffer, format);
		buffer->surface = properties ? IOSurfaceCreate(properties) : NULL;
		if (properties)
			CFRelease(properties);
		if (buffer->surface == NULL) {
			CFRelease(buffer);
			return kCVReturnAllocationFailed;
		}
		layoutFromSurface(buffer, format);
	} else
#endif
	{
		if (posix_memalign((void**) &buffer->memory, 64, total + PLANE_PADDING) != 0 || buffer->memory == NULL) {
			buffer->memory = NULL;
			CFRelease(buffer);
			return kCVReturnAllocationFailed;
		}
		memset(buffer->memory, 0, total + PLANE_PADDING);
		buffer->ownsMemory = true;
	}

	*pixelBufferOut = buffer;
	return kCVReturnSuccess;
}

#if !defined(__ppc__)
CVReturn CVPixelBufferCreateWithIOSurface(CFAllocatorRef allocator, IOSurfaceRef surface,
	CFDictionaryRef pixelBufferAttributes, CVPixelBufferRef* pixelBufferOut)
{
	if (pixelBufferOut == NULL || surface == NULL)
		return kCVReturnInvalidArgument;
	*pixelBufferOut = NULL;

	// The surface decides the size and the format; the attributes do not change them.
	OSType pixelFormat = IOSurfaceGetPixelFormat(surface);
	if (pixelFormat == 0)
		return kCVReturnInvalidPixelFormat;
	size_t planeCount = IOSurfaceGetPlaneCount(surface);
	if (planeCount > kMaxPlanes)
		return kCVReturnInvalidPixelFormat;

	CVPixelBufferRef buffer = pixelBufferAllocate(allocator, IOSurfaceGetWidth(surface), IOSurfaceGetHeight(surface), pixelFormat);
	if (buffer == NULL)
		return kCVReturnAllocationFailed;
	buffer->surface = (IOSurfaceRef) CFRetain(surface);
	layoutFromSurface(buffer, NULL);
	buffer->dataSize = IOSurfaceGetAllocSize(surface);

	*pixelBufferOut = buffer;
	return kCVReturnSuccess;
}

IOSurfaceRef CVPixelBufferGetIOSurface(CVPixelBufferRef buffer)
{
	return buffer ? buffer->surface : NULL;
}
#endif

CVReturn CVPixelBufferCreateWithBytes(CFAllocatorRef allocator, size_t width, size_t height, OSType pixelFormatType,
	void* baseAddress, size_t bytesPerRow, CVPixelBufferReleaseBytesCallback releaseCallback, void* releaseRefCon,
	CFDictionaryRef pixelBufferAttributes, CVPixelBufferRef* pixelBufferOut)
{
	if (pixelBufferOut == NULL || baseAddress == NULL || width == 0 || height == 0 || bytesPerRow == 0)
		return kCVReturnInvalidArgument;
	*pixelBufferOut = NULL;
	if (height > SIZE_MAX / bytesPerRow)
		return kCVReturnInvalidArgument;

	// A buffer around the caller's bytes is never IOSurface-backed, whatever the attributes say.
	const struct __CVFormat* format = formatForType(pixelFormatType);
	if (format == NULL || format->planeCount != 0)
		return kCVReturnInvalidPixelFormat;
	if (width > bytesPerRow / format->bytesPerElement[0])
		return kCVReturnInvalidArgument;

	CVPixelBufferRef buffer = pixelBufferAllocate(allocator, width, height, pixelFormatType);
	if (buffer == NULL)
		return kCVReturnAllocationFailed;
	buffer->planes[0] = (struct __CVPlane) { width, height, bytesPerRow, 0, format->bytesPerElement[0] };
	// The caller's memory is used as it is; the attributes say what surrounds the image in it
	// (black-box, macOS 26.7.3).
	size_t extended[4];
	if (extendedPixelsFromAttributes(pixelBufferAttributes, extended)) {
		buffer->extendedLeft = extended[0];
		buffer->extendedRight = extended[1];
		buffer->extendedTop = extended[2];
		buffer->extendedBottom = extended[3];
		buffer->planes[0].extendedLeft = extended[0];
		buffer->planes[0].extendedRight = extended[1];
		buffer->planes[0].extendedTop = extended[2];
		buffer->planes[0].extendedBottom = extended[3];
	}
	buffer->dataSize = bytesPerRow * height;
	buffer->memory = baseAddress;
	buffer->releaseCallback = releaseCallback;
	buffer->releaseRefCon = releaseRefCon;

	*pixelBufferOut = buffer;
	return kCVReturnSuccess;
}

// QUIRK: the planes, their sizes and strides, dataPtr and dataSize are taken as given, with no check against the pixel
// format: any plane count from 1 to 16 is accepted whatever the format has (a packed format with one plane is then
// planar), a plane may have a NULL address or any size and stride, and GetDataSize gives dataSize even without a
// dataPtr. Only the arguments are checked, in this order and before the format: pixelBufferOut, width and height not
// 0, a plane count from 1 up, the four plane arrays not NULL, all kCVReturnInvalidArgument with the output untouched,
// then an unknown format, kCVReturnInvalidPixelFormat with the output set to NULL. The planes are not copied: after
// the lock the plane queries give the caller's addresses, and GetBaseAddress gives dataPtr. The arrays are copied
// (changing them afterwards changes nothing), and the release callback runs once when the last reference is gone,
// with refcon, dataPtr, dataSize, the plane count and an array of the plane addresses; it does not run when the
// creation fails. The attributes for extended pixels are read as CVPixelBufferCreateWithBytes reads them:
// CVPixelBufferGetExtendedPixels gives them, and CVPixelBufferFillExtendedPixels repeats the edge pixels into that
// margin of the caller's planes, with the values of a chroma plane cut down by its subsampling. Evidence: black-box
// observation of Apple's CoreVideo on macOS 26.1, arm64 and x86_64 (tier 2).
// Differences that remain, both because of what this file has: at most kMaxPlanes planes (3; Apple accepts up to
// 16), and a pixel format without an entry in the format table is refused with kCVReturnInvalidPixelFormat (Apple
// also accepts v0a8). The values are the caller's and are not checked here, so code that reads
// or writes the pixels behind them must check them itself. The fill needs the element size of the format, so only
// a planar format whose plane count is the number of planes given has it: for others the values are reported and
// nothing is written (Apple also fills a packed format given as one plane, and a planar one with another count,
// in ways that follow its dataPtr and are not reproduced). Two more differences: an attribute for extended pixels
// that is below 0 or above 0xffffff makes Darling drop all four values (they are reported and filled as 0), where
// Apple keeps each value by itself, those above 0xffffff included; and the fill of Darling skips a plane without
// width or height or without an address, where Apple writes into the margin of an empty plane and does not come
// back from a plane without an address.
// Test: the planar bytes checks of tests/src/corevideo_planar_bytes.c.
CVReturn CVPixelBufferCreateWithPlanarBytes(CFAllocatorRef allocator, size_t width, size_t height,
	OSType pixelFormatType, void* dataPtr, size_t dataSize, size_t numberOfPlanes, void* planeBaseAddress[],
	size_t planeWidth[], size_t planeHeight[], size_t planeBytesPerRow[],
	CVPixelBufferReleasePlanarBytesCallback releaseCallback, void* releaseRefCon,
	CFDictionaryRef pixelBufferAttributes, CVPixelBufferRef* pixelBufferOut)
{
	if (pixelBufferOut == NULL || width == 0 || height == 0 || numberOfPlanes == 0 || numberOfPlanes > kMaxPlanes
		|| planeBaseAddress == NULL || planeWidth == NULL || planeHeight == NULL || planeBytesPerRow == NULL)
		return kCVReturnInvalidArgument;
	*pixelBufferOut = NULL;
	if (formatForType(pixelFormatType) == NULL)
		return kCVReturnInvalidPixelFormat;

	CVPixelBufferRef buffer = pixelBufferAllocate(allocator, width, height, pixelFormatType);
	if (buffer == NULL)
		return kCVReturnAllocationFailed;
	buffer->planeCount = numberOfPlanes;
	size_t extended[4];
	if (!extendedPixelsFromAttributes(pixelBufferAttributes, extended))
		memset(extended, 0, sizeof(extended));
	buffer->extendedLeft = extended[0];
	buffer->extendedRight = extended[1];
	buffer->extendedTop = extended[2];
	buffer->extendedBottom = extended[3];
	const struct __CVFormat* format = formatForType(pixelFormatType);
	Boolean known = format->planeCount == numberOfPlanes;
	for (size_t i = 0; i < numberOfPlanes; i++) {
		buffer->planes[i] = (struct __CVPlane) { .width = planeWidth[i], .height = planeHeight[i],
			.bytesPerRow = planeBytesPerRow[i], .address = planeBaseAddress[i] };
		if (!known)
			continue;
		// What the fill needs: the element size, and the margin of a subsampled plane cut down to it.
		size_t horizontal = format->horizontalSubsampling[i], vertical = format->verticalSubsampling[i];
		buffer->planes[i].bytesPerElement = format->bytesPerElement[i];
		buffer->planes[i].extendedLeft = extended[0] / horizontal;
		buffer->planes[i].extendedRight = extended[1] / horizontal;
		buffer->planes[i].extendedTop = extended[2] / vertical;
		buffer->planes[i].extendedBottom = extended[3] / vertical;
	}
	buffer->externalPlanes = true;
	buffer->dataSize = dataSize;
	buffer->memory = dataPtr;
	buffer->planarReleaseCallback = releaseCallback;
	buffer->releaseRefCon = releaseRefCon;

	*pixelBufferOut = buffer;
	return kCVReturnSuccess;
}

void CVPixelBufferGetExtendedPixels(CVPixelBufferRef buffer, size_t* extraColumnsOnLeft, size_t* extraColumnsOnRight,
	size_t* extraRowsOnTop, size_t* extraRowsOnBottom)
{
	if (extraColumnsOnLeft)
		*extraColumnsOnLeft = buffer ? buffer->extendedLeft : 0;
	if (extraColumnsOnRight)
		*extraColumnsOnRight = buffer ? buffer->extendedRight : 0;
	if (extraRowsOnTop)
		*extraRowsOnTop = buffer ? buffer->extendedTop : 0;
	if (extraRowsOnBottom)
		*extraRowsOnBottom = buffer ? buffer->extendedBottom : 0;
}

// Repeats the pixels at the edges of one plane into its extended pixels.
// It trusts the margin to be in the memory, as the caller of CVPixelBufferCreateWithBytes or
// CVPixelBufferCreateWithPlanarBytes promised when it asked for it, and so does Apple's fill. Unlike Apple's, this one
// leaves a plane without an image (no width or height) alone, as there is nothing to repeat and the last row would be
// the one before the first.
static void fillExtendedPlane(uint8_t* origin, const struct __CVPlane* plane)
{
	if (plane->width == 0 || plane->height == 0)
		return;
	size_t element = plane->bytesPerElement;
	size_t left = plane->extendedLeft * element, right = plane->extendedRight * element;
	size_t image = plane->width * element;
	for (size_t y = 0; y < plane->height; y++) {
		uint8_t* row = origin + y * plane->bytesPerRow;
		for (size_t x = 0; x < plane->extendedLeft; x++)
			memcpy(row - left + x * element, row, element);
		for (size_t x = 0; x < plane->extendedRight; x++)
			memcpy(row + image + x * element, row + image - element, element);
	}
	// Whole rows, so that the corners get the corner pixels.
	uint8_t* first = origin - left;
	uint8_t* last = first + (plane->height - 1) * plane->bytesPerRow;
	for (size_t y = 1; y <= plane->extendedTop; y++)
		memcpy(first - y * plane->bytesPerRow, first, left + image + right);
	for (size_t y = 1; y <= plane->extendedBottom; y++)
		memcpy(last + y * plane->bytesPerRow, last, left + image + right);
}

CVReturn CVPixelBufferFillExtendedPixels(CVPixelBufferRef buffer)
{
	if (buffer == NULL)
		return kCVReturnInvalidArgument;
	if (!buffer->extendedLeft && !buffer->extendedRight && !buffer->extendedTop && !buffer->extendedBottom)
		return kCVReturnSuccess;
	CVReturn result = CVPixelBufferLockBaseAddress(buffer, 0);
	if (result != kCVReturnSuccess)
		return result;
	size_t planeCount = buffer->planeCount ? buffer->planeCount : 1;
	for (size_t i = 0; i < planeCount; i++) {
		uint8_t* origin = buffer->planeCount ? CVPixelBufferGetBaseAddressOfPlane(buffer, i) : CVPixelBufferGetBaseAddress(buffer);
		if (origin != NULL && buffer->planes[i].bytesPerElement != 0)
			fillExtendedPlane(origin, &buffer->planes[i]);
	}
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	return kCVReturnSuccess;
}

// Every image buffer here keeps its first row at the top, the orientation macOS calls flipped.
Boolean CVImageBufferIsFlipped(CVImageBufferRef imageBuffer)
{
	return imageBuffer != NULL;
}

CVPixelBufferRef CVPixelBufferRetain(CVPixelBufferRef buffer)
{
	if (buffer)
		CFRetain(buffer);
	return buffer;
}

void CVPixelBufferRelease(CVPixelBufferRef buffer)
{
	if (buffer)
		CFRelease(buffer);
}

CVBufferRef CVBufferRetain(CVBufferRef buffer)
{
	if (buffer)
		CFRetain(buffer);
	return buffer;
}

void CVBufferRelease(CVBufferRef buffer)
{
	if (buffer)
		CFRelease(buffer);
}

size_t CVPixelBufferGetWidth(CVPixelBufferRef buffer)
{
	return buffer ? buffer->width : 0;
}

size_t CVPixelBufferGetHeight(CVPixelBufferRef buffer)
{
	return buffer ? buffer->height : 0;
}

// QUIRK: for a buffer made by CVPixelBufferCreateWithPlanarBytes the bytes per row are dataSize / height, not the
// stride of a plane. Evidence: black-box observation on macOS 26.1, arm64 and x86_64 (tier 2), with heights 3 and 8 and
// data sizes from 0 to 4096. Apple's CVPixelBufferCreate gives the same for its planar buffers; here those still give
// the stride of plane 0.
// Test: the planar bytes checks of tests/src/corevideo_planar_bytes.c.
size_t CVPixelBufferGetBytesPerRow(CVPixelBufferRef buffer)
{
	if (buffer && buffer->externalPlanes)
		return buffer->dataSize / buffer->height;
	return buffer ? buffer->planes[0].bytesPerRow : 0;
}

OSType CVPixelBufferGetPixelFormatType(CVPixelBufferRef buffer)
{
	return buffer ? buffer->pixelFormat : 0;
}

// CVOpenGLTexture and CVOpenGLESTexture embed struct __CVBuffer at offset 0 in Darling;
// the 07r macOS probe directly checked CVPixelBuffer (BGRA/2vuy/420v) and NULL.
OSType CVImageBufferGetPixelFormatType(CVImageBufferRef imageBuffer)
{
	if (!imageBuffer)
		return 0;
	CFTypeID typeID = CFGetTypeID(imageBuffer);
	if (typeID == CVPixelBufferGetTypeID()
		|| typeID == CVOpenGLTextureGetTypeID()
#if !defined(__ppc__)
		|| typeID == CVOpenGLESTextureGetTypeID())
#else
		)
#endif
		return imageBuffer->pixelFormat;
	return 0;
}

size_t CVPixelBufferGetDataSize(CVPixelBufferRef buffer)
{
	return buffer ? buffer->dataSize : 0;
}

// The first byte of the buffer's pixels, or NULL when it is not locked.
static uint8_t* lockedBase(CVPixelBufferRef buffer)
{
	uint8_t* base = NULL;
	pthread_mutex_lock(&buffer->lockMutex);
	if (buffer->lockCount > 0)
#if !defined(__ppc__)
		base = buffer->surface ? IOSurfaceGetBaseAddress(buffer->surface) : buffer->memory;
#else
		base = buffer->memory;
#endif
	pthread_mutex_unlock(&buffer->lockMutex);
	return base;
}

void* CVPixelBufferGetBaseAddress(CVPixelBufferRef buffer)
{
	if (!buffer)
		return NULL;
	uint8_t* base = lockedBase(buffer);
	return base ? base + buffer->planes[0].offset : NULL;
}

size_t CVPixelBufferGetPlaneCount(CVPixelBufferRef buffer)
{
	return buffer ? buffer->planeCount : 0;
}

Boolean CVPixelBufferIsPlanar(CVPixelBufferRef buffer)
{
	return buffer && buffer->planeCount > 0;
}

// QUIRK: for a buffer without planes, plane index 0 is the whole buffer (width, height, bytes per row and base address
// of the buffer) and index 1 and up give 0 or NULL. The public header says the plane queries give zero for a buffer
// without planes. Evidence: black-box observation on macOS 10.14.4, 26.7.3 and 27.0.1 (tier 2), a BGRA buffer with and
// without an IOSurface. Test: the plane queries of tests/src/corevideo_pixel_buffer.c.
static size_t planeLimit(CVPixelBufferRef buffer)
{
	return buffer->planeCount > 0 ? buffer->planeCount : 1;
}

size_t darling_cv_pixel_buffer_plane_storage(CVPixelBufferRef buffer, size_t plane, Boolean withLaterPlanes)
{
	if (!buffer || plane >= planeLimit(buffer))
		return 0;
	size_t end = 0;
#if !defined(__ppc__)
	if (buffer->surface)
		end = IOSurfaceGetAllocSize(buffer->surface);
	else
#endif
	if (buffer->ownsMemory)
		end = buffer->dataSize + PLANE_PADDING;

	size_t start = buffer->planes[plane].offset, count = planeLimit(buffer);
	for (size_t i = 0; i < count; i++) {
		size_t next = buffer->planes[i].offset;
		if (!withLaterPlanes && i != plane && next >= start && next < end)
			end = next;
	}
	return end > start ? end - start : 0;
}

void* CVPixelBufferGetBaseAddressOfPlane(CVPixelBufferRef buffer, size_t planeIndex)
{
	if (!buffer || planeIndex >= planeLimit(buffer))
		return NULL;
	if (buffer->externalPlanes) {
		pthread_mutex_lock(&buffer->lockMutex);
		uint8_t* address = buffer->lockCount > 0 ? buffer->planes[planeIndex].address : NULL;
		pthread_mutex_unlock(&buffer->lockMutex);
		return address;
	}
	uint8_t* base = lockedBase(buffer);
	return base ? base + buffer->planes[planeIndex].offset : NULL;
}

size_t CVPixelBufferGetBytesPerRowOfPlane(CVPixelBufferRef buffer, size_t planeIndex)
{
	if (!buffer || planeIndex >= planeLimit(buffer))
		return 0;
	return buffer->planes[planeIndex].bytesPerRow;
}

size_t CVPixelBufferGetWidthOfPlane(CVPixelBufferRef buffer, size_t planeIndex)
{
	if (!buffer || planeIndex >= planeLimit(buffer))
		return 0;
	return buffer->planes[planeIndex].width;
}

size_t CVPixelBufferGetHeightOfPlane(CVPixelBufferRef buffer, size_t planeIndex)
{
	if (!buffer || planeIndex >= planeLimit(buffer))
		return 0;
	return buffer->planes[planeIndex].height;
}

CGSize CVImageBufferGetEncodedSize(CVImageBufferRef imageBuffer)
{
	if (!imageBuffer)
		return (CGSize){0, 0};
	return (CGSize){(CGFloat)imageBuffer->width, (CGFloat)imageBuffer->height};
}

static bool dictionaryNumber(CFDictionaryRef dictionary, CFStringRef key, double* out)
{
	CFTypeRef value = CFDictionaryGetValue(dictionary, key);
	return value && CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue(value, kCFNumberDoubleType, out);
}

// The clean rectangle is the encoded rectangle without a clean aperture attachment, or when the
// attachment lacks any of its four values. Otherwise the aperture is centered in the encoded
// rectangle and moved by the horizontal offset to the right and the vertical offset up.
CGRect CVImageBufferGetCleanRect(CVImageBufferRef imageBuffer)
{
	if (!imageBuffer)
		return CGRectZero;

	CGSize encoded = CVImageBufferGetEncodedSize(imageBuffer);
	CGRect full = {{0, 0}, encoded};
	CFTypeRef attachment = CVBufferGetAttachment(imageBuffer, kCVImageBufferCleanApertureKey, NULL);
	if (!attachment || CFGetTypeID(attachment) != CFDictionaryGetTypeID())
		return full;

	double width, height, horizontalOffset, verticalOffset;
	if (!dictionaryNumber(attachment, kCVImageBufferCleanApertureWidthKey, &width) ||
		!dictionaryNumber(attachment, kCVImageBufferCleanApertureHeightKey, &height) ||
		!dictionaryNumber(attachment, kCVImageBufferCleanApertureHorizontalOffsetKey, &horizontalOffset) ||
		!dictionaryNumber(attachment, kCVImageBufferCleanApertureVerticalOffsetKey, &verticalOffset))
		return full;

	return CGRectMake((encoded.width - width) / 2 + horizontalOffset,
		(encoded.height - height) / 2 - verticalOffset, width, height);
}

// The display size is the clean rectangle's size in square pixels: its width is scaled by the
// horizontal over the vertical spacing of the pixel aspect ratio attachment. An attachment without
// both spacings, or with a zero spacing, leaves the width alone. Observed on macOS 26.7.3.
CGSize CVImageBufferGetDisplaySize(CVImageBufferRef imageBuffer)
{
	if (!imageBuffer)
		return (CGSize){0, 0};

	CGSize size = CVImageBufferGetCleanRect(imageBuffer).size;
	CFTypeRef attachment = CVBufferGetAttachment(imageBuffer, kCVImageBufferPixelAspectRatioKey, NULL);
	if (!attachment || CFGetTypeID(attachment) != CFDictionaryGetTypeID())
		return size;

	double horizontal, vertical;
	if (dictionaryNumber(attachment, kCVImageBufferPixelAspectRatioHorizontalSpacingKey, &horizontal) &&
		dictionaryNumber(attachment, kCVImageBufferPixelAspectRatioVerticalSpacingKey, &vertical) &&
		horizontal > 0 && vertical > 0)
		size.width = size.width * horizontal / vertical;
	return size;
}

// The first lock locks the IOSurface of an IOSurface-backed buffer, with the flags of that lock:
// read-only access leaves the surface's seed alone, any other lock marks the contents as
// modified when it ends. Nested locks only count, and the last unlock ends the surface lock
// with the flags of the first lock. Without a surface the locks only count.
CVReturn CVPixelBufferLockBaseAddress(CVPixelBufferRef buffer, CVPixelBufferLockFlags flags)
{
	if (!buffer)
		return kCVReturnInvalidArgument;

	CVReturn result = kCVReturnSuccess;
	pthread_mutex_lock(&buffer->lockMutex);
	if (buffer->lockCount == 0) {
#if !defined(__ppc__)
		if (buffer->surface) {
			IOSurfaceLockOptions options = (flags & kCVPixelBufferLock_ReadOnly) ? kIOSurfaceLockReadOnly : 0;
			if (IOSurfaceLock(buffer->surface, options, NULL) != KERN_SUCCESS)
				result = kCVReturnError;
		}
#endif
		if (result == kCVReturnSuccess)
			buffer->lockFlags = flags;
	}
	if (result == kCVReturnSuccess)
		buffer->lockCount++;
	pthread_mutex_unlock(&buffer->lockMutex);
	return result;
}

CVReturn CVPixelBufferUnlockBaseAddress(CVPixelBufferRef buffer, CVPixelBufferLockFlags flags)
{
	if (!buffer)
		return kCVReturnInvalidArgument;

	CVReturn result = kCVReturnSuccess;
	pthread_mutex_lock(&buffer->lockMutex);
	if (buffer->lockCount == 0) {
		result = kCVReturnError;
	} else
#if !defined(__ppc__)
	if (--buffer->lockCount == 0 && buffer->surface) {
		Boolean lockedReadOnly = (buffer->lockFlags & kCVPixelBufferLock_ReadOnly) != 0;
		if (IOSurfaceUnlock(buffer->surface, lockedReadOnly ? kIOSurfaceLockReadOnly : 0, NULL) != KERN_SUCCESS)
			result = kCVReturnError;
		// QUIRK: ending a lock with a read-only flag different from the one that took the first
		// reference fails with kCVReturnError, in both directions (the surface is unlocked all
		// the same). Not documented. Evidence: black-box observation on macOS 27.0.1 (tier 2),
		// probe vd-upstream/mac-probes/v376-cvpixelbuffer-iosurface.m and the lock/unlock flag
		// matrix recorded in MAC-EVIDENCE.md. Only buffers backed by an IOSurface do this.
		// Test: tests/src/corevideo_iosurface_pixel_buffer.c (testLocking, "QUIRK test").
		else if (lockedReadOnly != ((flags & kCVPixelBufferLock_ReadOnly) != 0))
			result = kCVReturnError;
	}
#else
		--buffer->lockCount;
#endif
	pthread_mutex_unlock(&buffer->lockMutex);
	return result;
}

// ── CVBuffer Attachment Management ──

// Attachments are kept in two dictionaries, by propagation mode. One lock covers every
// buffer's attachments; they are touched rarely and briefly.
static pthread_mutex_t attachmentLock = PTHREAD_MUTEX_INITIALIZER;

static CFMutableDictionaryRef attachmentDictionary(CVBufferRef buffer, CVAttachmentMode mode, bool create)
{
	CFMutableDictionaryRef* slot = (mode == kCVAttachmentMode_ShouldPropagate)
		? &buffer->propagatingAttachments : &buffer->localAttachments;
	if (*slot == NULL && create) {
		*slot = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	}
	return *slot;
}

// The last release of an attachment value can run arbitrary code (a finalizer may call attachment functions
// again), and the lock is not recursive. A value that leaves a dictionary is therefore kept alive in a
// "graveyard" array and released only after the lock is dropped.
static CFMutableArrayRef graveyardCreate(void)
{
	return CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
}

static void graveyardBury(CFMutableArrayRef graveyard, CFTypeRef value)
{
	if (graveyard && value)
		CFArrayAppendValue(graveyard, value);
}

static void graveyardEmpty(CFMutableArrayRef graveyard)
{
	if (graveyard)
		CFRelease(graveyard);
}

static void removeValueLocked(CFMutableDictionaryRef dictionary, CFStringRef key, CFMutableArrayRef graveyard)
{
	if (!dictionary)
		return;
	graveyardBury(graveyard, CFDictionaryGetValue(dictionary, key));
	CFDictionaryRemoveValue(dictionary, key);
}

static void setAttachmentLocked(CVBufferRef buffer, CFStringRef key, CFTypeRef value, CVAttachmentMode mode,
	CFMutableArrayRef graveyard)
{
	CVAttachmentMode other = (mode == kCVAttachmentMode_ShouldPropagate)
		? kCVAttachmentMode_ShouldNotPropagate : kCVAttachmentMode_ShouldPropagate;

	// The new value goes in first, so that a value the caller does not own (one returned by
	// CVBufferGetAttachment, passed back in with the other mode) is retained before the old entry for the
	// key is dropped.
	CFMutableDictionaryRef dictionary = attachmentDictionary(buffer, mode, value != NULL);
	if (dictionary) {
		if (value) {
			graveyardBury(graveyard, CFDictionaryGetValue(dictionary, key));
			CFDictionarySetValue(dictionary, key, value);
		} else {
			removeValueLocked(dictionary, key, graveyard);
		}
	}
	removeValueLocked(attachmentDictionary(buffer, other, false), key, graveyard);
}

void CVBufferSetAttachment(CVBufferRef buffer, CFStringRef key, CFTypeRef value, CVAttachmentMode attachmentMode)
{
	if (!buffer || !key)
		return;
	CFMutableArrayRef graveyard = graveyardCreate();
	pthread_mutex_lock(&attachmentLock);
	setAttachmentLocked(buffer, key, value, attachmentMode, graveyard);
	pthread_mutex_unlock(&attachmentLock);
	graveyardEmpty(graveyard);
}

static CFTypeRef findAttachmentLocked(CVBufferRef buffer, CFStringRef key, CVAttachmentMode* attachmentMode)
{
	CFTypeRef value = NULL;
	if (buffer->propagatingAttachments && (value = CFDictionaryGetValue(buffer->propagatingAttachments, key))) {
		if (attachmentMode)
			*attachmentMode = kCVAttachmentMode_ShouldPropagate;
	} else if (buffer->localAttachments && (value = CFDictionaryGetValue(buffer->localAttachments, key))) {
		if (attachmentMode)
			*attachmentMode = kCVAttachmentMode_ShouldNotPropagate;
	}
	return value;
}

CFTypeRef CVBufferGetAttachment(CVBufferRef buffer, CFStringRef key, CVAttachmentMode* attachmentMode)
{
	if (!buffer || !key)
		return NULL;
	pthread_mutex_lock(&attachmentLock);
	CFTypeRef value = findAttachmentLocked(buffer, key, attachmentMode);
	pthread_mutex_unlock(&attachmentLock);
	return value;
}

Boolean CVBufferHasAttachment(CVBufferRef buffer, CFStringRef key)
{
	if (!buffer || !key)
		return false;
	pthread_mutex_lock(&attachmentLock);
	Boolean found = findAttachmentLocked(buffer, key, NULL) != NULL;
	pthread_mutex_unlock(&attachmentLock);
	return found;
}

CFTypeRef CVBufferCopyAttachment(CVBufferRef buffer, CFStringRef key, CVAttachmentMode* attachmentMode)
{
	if (!buffer || !key)
		return NULL;
	pthread_mutex_lock(&attachmentLock);
	CFTypeRef value = findAttachmentLocked(buffer, key, attachmentMode);
	if (value)
		CFRetain(value);
	pthread_mutex_unlock(&attachmentLock);
	return value;
}

void CVBufferRemoveAttachment(CVBufferRef buffer, CFStringRef key)
{
	if (!buffer || !key)
		return;
	CFMutableArrayRef graveyard = graveyardCreate();
	pthread_mutex_lock(&attachmentLock);
	removeValueLocked(buffer->propagatingAttachments, key, graveyard);
	removeValueLocked(buffer->localAttachments, key, graveyard);
	pthread_mutex_unlock(&attachmentLock);
	graveyardEmpty(graveyard);
}

void CVBufferRemoveAllAttachments(CVBufferRef buffer)
{
	if (!buffer)
		return;
	CFMutableArrayRef graveyard = graveyardCreate();
	pthread_mutex_lock(&attachmentLock);
	CFMutableDictionaryRef dictionaries[2] = { buffer->propagatingAttachments, buffer->localAttachments };
	for (int i = 0; i < 2; i++) {
		if (!dictionaries[i])
			continue;
		CFIndex count = CFDictionaryGetCount(dictionaries[i]);
		if (count > 0) {
			const void** values = malloc((size_t) count * sizeof(*values));
			if (values) {
				CFDictionaryGetKeysAndValues(dictionaries[i], NULL, values);
				for (CFIndex k = 0; k < count; k++)
					graveyardBury(graveyard, values[k]);
				free(values);
			}
		}
		CFDictionaryRemoveAllValues(dictionaries[i]);
	}
	pthread_mutex_unlock(&attachmentLock);
	graveyardEmpty(graveyard);
}

CFDictionaryRef CVBufferGetAttachments(CVBufferRef buffer, CVAttachmentMode attachmentMode)
{
	if (!buffer)
		return NULL;
	pthread_mutex_lock(&attachmentLock);
	CFDictionaryRef dictionary = attachmentDictionary(buffer, attachmentMode, false);
	pthread_mutex_unlock(&attachmentLock);
	return dictionary;
}

CFDictionaryRef CVBufferCopyAttachments(CVBufferRef buffer, CVAttachmentMode attachmentMode)
{
	if (!buffer)
		return NULL;
	pthread_mutex_lock(&attachmentLock);
	CFDictionaryRef dictionary = attachmentDictionary(buffer, attachmentMode, false);
	CFDictionaryRef copy;
	if (dictionary)
		copy = CFDictionaryCreateCopy(kCFAllocatorDefault, dictionary);
	else
		copy = CFDictionaryCreate(kCFAllocatorDefault, NULL, NULL, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	pthread_mutex_unlock(&attachmentLock);
	return copy;
}

static void setAttachmentFromDictionary(const void* key, const void* value, void* context)
{
	void** args = (void**) context;
	setAttachmentLocked((CVBufferRef) args[0], (CFStringRef) key, (CFTypeRef) value, *(CVAttachmentMode*) args[1],
		(CFMutableArrayRef) args[2]);
}

void CVBufferSetAttachments(CVBufferRef buffer, CFDictionaryRef theAttachments, CVAttachmentMode attachmentMode)
{
	if (!buffer || !theAttachments)
		return;
	CFMutableArrayRef graveyard = graveyardCreate();
	void* args[3] = { buffer, &attachmentMode, graveyard };
	pthread_mutex_lock(&attachmentLock);
	CFDictionaryApplyFunction(theAttachments, setAttachmentFromDictionary, args);
	pthread_mutex_unlock(&attachmentLock);
	graveyardEmpty(graveyard);
}

void CVBufferPropagateAttachments(CVBufferRef sourceBuffer, CVBufferRef destinationBuffer)
{
	if (!sourceBuffer || !destinationBuffer || sourceBuffer == destinationBuffer)
		return;
	CFDictionaryRef propagating = CVBufferCopyAttachments(sourceBuffer, kCVAttachmentMode_ShouldPropagate);
	CVBufferSetAttachments(destinationBuffer, propagating, kCVAttachmentMode_ShouldPropagate);
	CFRelease(propagating);
}

// ── Color space ──

CGColorSpaceRef CVImageBufferCreateColorSpaceFromAttachments(CFDictionaryRef attachments)
{
	if (!attachments)
		return NULL;

	CGColorSpaceRef cs = (CGColorSpaceRef) CFDictionaryGetValue(attachments, kCVImageBufferCGColorSpaceKey);
	if (cs) {
		CGColorSpaceRetain(cs);
		return cs;
	}

	CFStringRef primaries = (CFStringRef) CFDictionaryGetValue(attachments, kCVImageBufferColorPrimariesKey);
	if (primaries) {
		if (CFEqual(primaries, kCVImageBufferColorPrimaries_ITU_R_709_2))
			return CGColorSpaceCreateWithName(kCGColorSpaceITUR_709);
		if (CFEqual(primaries, kCVImageBufferColorPrimaries_ITU_R_2020))
			return CGColorSpaceCreateWithName(kCGColorSpaceITUR_2020);
	}

	return CGColorSpaceCreateDeviceRGB();
}

// ── Code point lookups ──
//
// The integer code points are those of ITU-T H.273. The string for a code point that has
// no named constant is synthesised, see synthesizedString().

// QUIRK: a code point with no named constant (other than 0 and 2) maps to a string made
// of a kind prefix and the number, such as "ColorPrimaries#3", rather than to NULL.
// Undocumented. Evidence: black-box observation on macOS 27 (tier 2), probe
// vd-upstream/mac-probes/cvcodepoints.c. Test: tests/src/corevideo_code_points.c
// (quirk_unnamed_code_point_gets_synthesized_string).
// The strings live for the life of the process, as the lookup functions follow the Get rule.
static CFStringRef synthesizedString(const char* prefix, int32_t codePoint)
{
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	static CFMutableDictionaryRef cache;
	CFStringRef result = NULL;

	pthread_mutex_lock(&lock);
	if (cache == NULL)
		cache = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
	CFStringRef name = cache ? CFStringCreateWithFormat(kCFAllocatorDefault, NULL, CFSTR("%s#%d"), prefix, (int) codePoint) : NULL;
	if (name) {
		result = CFDictionaryGetValue(cache, name);
		if (result == NULL) {
			CFDictionarySetValue(cache, name, name);
			result = name;
		}
		CFRelease(name);
	}
	pthread_mutex_unlock(&lock);
	return result;
}

CFStringRef CVColorPrimariesGetStringForIntegerCodePoint(int32_t codePoint)
{
	switch (codePoint) {
		case 0:
		case 2:
			return NULL;
		case 1:
			return kCVImageBufferColorPrimaries_ITU_R_709_2;
		case 5:
			return kCVImageBufferColorPrimaries_EBU_3213;
		case 6:
			return kCVImageBufferColorPrimaries_SMPTE_C;
		case 9:
			return kCVImageBufferColorPrimaries_ITU_R_2020;
		case 11:
			return kCVImageBufferColorPrimaries_DCI_P3;
		case 12:
			return kCVImageBufferColorPrimaries_P3_D65;
		case 22:
			return kCVImageBufferColorPrimaries_P22;
		default:
			return synthesizedString("ColorPrimaries", codePoint);
	}
}

// QUIRK: a missing or unrecognised string maps to code point 2 (unspecified).
// Undocumented. Evidence: black-box observation on macOS 27 (tier 2), probe
// vd-upstream/mac-probes/cvcodepoints.c. Test: tests/src/corevideo_code_points.c.
int32_t CVColorPrimariesGetIntegerCodePointForString(CFStringRef colorPrimariesString)
{
	if (!colorPrimariesString) return 2;
	if (CFEqual(colorPrimariesString, kCVImageBufferColorPrimaries_ITU_R_709_2)) return 1;
	if (CFEqual(colorPrimariesString, kCVImageBufferColorPrimaries_EBU_3213)) return 5;
	if (CFEqual(colorPrimariesString, kCVImageBufferColorPrimaries_SMPTE_C)) return 6;
	if (CFEqual(colorPrimariesString, kCVImageBufferColorPrimaries_ITU_R_2020)) return 9;
	if (CFEqual(colorPrimariesString, kCVImageBufferColorPrimaries_DCI_P3)) return 11;
	if (CFEqual(colorPrimariesString, kCVImageBufferColorPrimaries_P3_D65)) return 12;
	if (CFEqual(colorPrimariesString, kCVImageBufferColorPrimaries_P22)) return 22;
	return 2;
}

CFStringRef CVTransferFunctionGetStringForIntegerCodePoint(int32_t codePoint)
{
	switch (codePoint) {
		case 0:
		case 2:
			return NULL;
		case 1:
		case 6:
		case 14:
		case 15:
			return kCVImageBufferTransferFunction_ITU_R_709_2;
		case 7:
			return kCVImageBufferTransferFunction_SMPTE_240M_1995;
		case 8:
			return kCVImageBufferTransferFunction_Linear;
		case 13:
			return kCVImageBufferTransferFunction_sRGB;
		case 16:
			return kCVImageBufferTransferFunction_SMPTE_ST_2084_PQ;
		case 17:
			return kCVImageBufferTransferFunction_SMPTE_ST_428_1;
		case 18:
			return kCVImageBufferTransferFunction_ITU_R_2100_HLG;
		default:
			return synthesizedString("TransferFunction", codePoint);
	}
}

// QUIRK: the ITU_R_2020 transfer function string maps back to code point 1, the same as
// ITU_R_709_2, and an unrecognised string maps to 2. Undocumented. Evidence: black-box
// observation on macOS 27 (tier 2), probe vd-upstream/mac-probes/cvcodepoints.c.
// Test: tests/src/corevideo_code_points.c.
int32_t CVTransferFunctionGetIntegerCodePointForString(CFStringRef transferFunctionString)
{
	if (!transferFunctionString) return 2;
	if (CFEqual(transferFunctionString, kCVImageBufferTransferFunction_ITU_R_709_2)) return 1;
	if (CFEqual(transferFunctionString, kCVImageBufferTransferFunction_ITU_R_2020)) return 1;
	if (CFEqual(transferFunctionString, kCVImageBufferTransferFunction_SMPTE_240M_1995)) return 7;
	if (CFEqual(transferFunctionString, kCVImageBufferTransferFunction_Linear)) return 8;
	if (CFEqual(transferFunctionString, kCVImageBufferTransferFunction_sRGB)) return 13;
	if (CFEqual(transferFunctionString, kCVImageBufferTransferFunction_SMPTE_ST_2084_PQ)) return 16;
	if (CFEqual(transferFunctionString, kCVImageBufferTransferFunction_SMPTE_ST_428_1)) return 17;
	if (CFEqual(transferFunctionString, kCVImageBufferTransferFunction_ITU_R_2100_HLG)) return 18;
	return 2;
}

CFStringRef CVYCbCrMatrixGetStringForIntegerCodePoint(int32_t codePoint)
{
	switch (codePoint) {
		case 0:
		case 2:
			return NULL;
		case 1:
			return kCVImageBufferYCbCrMatrix_ITU_R_709_2;
		case 6:
			return kCVImageBufferYCbCrMatrix_ITU_R_601_4;
		case 7:
			return kCVImageBufferYCbCrMatrix_SMPTE_240M_1995;
		case 9:
			return kCVImageBufferYCbCrMatrix_ITU_R_2020;
		case 14:
			return CFSTR("ITU_R_2100_ICtCp");
		case 15:
			return CFSTR("IPT_C2");
		default:
			return synthesizedString("YCbCrMatrix", codePoint);
	}
}

int32_t CVYCbCrMatrixGetIntegerCodePointForString(CFStringRef yCbCrMatrixString)
{
	if (!yCbCrMatrixString) return 2;
	if (CFEqual(yCbCrMatrixString, kCVImageBufferYCbCrMatrix_ITU_R_709_2)) return 1;
	if (CFEqual(yCbCrMatrixString, kCVImageBufferYCbCrMatrix_ITU_R_601_4)) return 6;
	if (CFEqual(yCbCrMatrixString, kCVImageBufferYCbCrMatrix_SMPTE_240M_1995)) return 7;
	if (CFEqual(yCbCrMatrixString, kCVImageBufferYCbCrMatrix_ITU_R_2020)) return 9;
	if (CFEqual(yCbCrMatrixString, CFSTR("ITU_R_2100_ICtCp"))) return 14;
	if (CFEqual(yCbCrMatrixString, CFSTR("IPT_C2"))) return 15;
	return 2;
}

// ── CVPixelBufferPool ──

struct __CVPixelBufferPool {
	CFRuntimeBase runtimeBase;
	CFDictionaryRef poolAttributes;
	CFDictionaryRef pixelBufferAttributes;
	// The number of buffers handed out that are still alive.
	size_t outstanding;
	pthread_mutex_t mutex;
};

static void pixelBufferPoolFinalize(CFTypeRef cf)
{
	CVPixelBufferPoolRef pool = (CVPixelBufferPoolRef) cf;
	if (pool->poolAttributes)
		CFRelease(pool->poolAttributes);
	if (pool->pixelBufferAttributes)
		CFRelease(pool->pixelBufferAttributes);
	pool->poolAttributes = NULL;
	pool->pixelBufferAttributes = NULL;
	pthread_mutex_destroy(&pool->mutex);
}

static const CFRuntimeClass pixelBufferPoolClass = {
	.version = 0,
	.className = "CVPixelBufferPool",
	.finalize = pixelBufferPoolFinalize,
};

static CFTypeID pixelBufferPoolTypeID = _kCFRuntimeNotATypeID;
#if defined(__ppc__)
static pthread_once_t pixelBufferPoolTypeOnce = PTHREAD_ONCE_INIT;

static void registerPixelBufferPoolType(void)
{
	pixelBufferPoolTypeID = _CFRuntimeRegisterClass(&pixelBufferPoolClass);
}
#endif

CFTypeID CVPixelBufferPoolGetTypeID(void)
{
#if defined(__ppc__)
	pthread_once(&pixelBufferPoolTypeOnce, registerPixelBufferPoolType);
#else
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		pixelBufferPoolTypeID = _CFRuntimeRegisterClass(&pixelBufferPoolClass);
	});
#endif
	return pixelBufferPoolTypeID;
}

// A buffer of the pool was released: it no longer counts, and no longer keeps the pool alive.
static void poolBufferFinalized(CVPixelBufferPoolRef pool)
{
	pthread_mutex_lock(&pool->mutex);
	if (pool->outstanding > 0)
		pool->outstanding--;
	pthread_mutex_unlock(&pool->mutex);
	CFRelease(pool);
}

CVPixelBufferPoolRef CVPixelBufferPoolRetain(CVPixelBufferPoolRef pixelBufferPool)
{
	if (pixelBufferPool)
		CFRetain(pixelBufferPool);
	return pixelBufferPool;
}

void CVPixelBufferPoolRelease(CVPixelBufferPoolRef pixelBufferPool)
{
	if (pixelBufferPool)
		CFRelease(pixelBufferPool);
}

CFDictionaryRef CVPixelBufferPoolGetAttributes(CVPixelBufferPoolRef pool)
{
	return pool ? pool->poolAttributes : NULL;
}

CFDictionaryRef CVPixelBufferPoolGetPixelBufferAttributes(CVPixelBufferPoolRef pool)
{
	return pool ? pool->pixelBufferAttributes : NULL;
}

// The pool does not keep released buffers: a buffer is freed when its last reference goes, so there
// is never an unused buffer to give back.
void CVPixelBufferPoolFlush(CVPixelBufferPoolRef pool, CVPixelBufferPoolFlushFlags options)
{
	(void) pool;
	(void) options;
}

CVReturn CVPixelBufferPoolCreate(
	CFAllocatorRef allocator,
	CFDictionaryRef poolAttributes,
	CFDictionaryRef pixelBufferAttributes,
	CVPixelBufferPoolRef *poolOut)
{
	if (!poolOut) return kCVReturnInvalidArgument;
	*poolOut = NULL;

	CVPixelBufferPoolRef pool = (CVPixelBufferPoolRef) _CFRuntimeCreateInstance(allocator, CVPixelBufferPoolGetTypeID(),
		sizeof(struct __CVPixelBufferPool) - sizeof(CFRuntimeBase), NULL);
	if (!pool) return kCVReturnAllocationFailed;

	pool->poolAttributes = poolAttributes ? CFDictionaryCreateCopy(allocator, poolAttributes) : NULL;
	pool->pixelBufferAttributes = pixelBufferAttributes ? CFDictionaryCreateCopy(allocator, pixelBufferAttributes) : NULL;
	pool->outstanding = 0;
	pthread_mutex_init(&pool->mutex, NULL);

	*poolOut = pool;
	return kCVReturnSuccess;
}

CVReturn CVPixelBufferPoolCreatePixelBuffer(
	CFAllocatorRef allocator,
	CVPixelBufferPoolRef pixelBufferPool,
	CVPixelBufferRef *pixelBufferOut)
{
	return CVPixelBufferPoolCreatePixelBufferWithAuxAttributes(allocator, pixelBufferPool, NULL, pixelBufferOut);
}

CVReturn CVPixelBufferPoolCreatePixelBufferWithAuxAttributes(
	CFAllocatorRef allocator,
	CVPixelBufferPoolRef pixelBufferPool,
	CFDictionaryRef auxAttributes,
	CVPixelBufferRef *pixelBufferOut)
{
	// Buffers are allocated on demand and are not recycled. The pool counts the buffers it has
	// handed out that are still alive, which is what an allocation threshold in the auxiliary
	// attributes limits.
	if (!pixelBufferPool || !pixelBufferOut) return kCVReturnInvalidArgument;
	*pixelBufferOut = NULL;

	size_t threshold = 0;
	Boolean hasThreshold = numberFromAttributes(auxAttributes, kCVPixelBufferPoolAllocationThresholdKey, &threshold);

	size_t width = 0, height = 0;
	OSType format = 0;

	if (pixelBufferPool->pixelBufferAttributes) {
		CFNumberRef numWidth = (CFNumberRef) CFDictionaryGetValue(pixelBufferPool->pixelBufferAttributes, kCVPixelBufferWidthKey);
		if (numWidth) CFNumberGetValue(numWidth, kCFNumberSInt64Type, &width);
		CFNumberRef numHeight = (CFNumberRef) CFDictionaryGetValue(pixelBufferPool->pixelBufferAttributes, kCVPixelBufferHeightKey);
		if (numHeight) CFNumberGetValue(numHeight, kCFNumberSInt64Type, &height);
		CFNumberRef numFormat = (CFNumberRef) CFDictionaryGetValue(pixelBufferPool->pixelBufferAttributes, kCVPixelBufferPixelFormatTypeKey);
		if (numFormat) CFNumberGetValue(numFormat, kCFNumberSInt32Type, &format);
	}

	if (width == 0 || height == 0 || format == 0)
		return kCVReturnInvalidPixelBufferAttributes;

	pthread_mutex_lock(&pixelBufferPool->mutex);
	if (hasThreshold && pixelBufferPool->outstanding >= threshold) {
		pthread_mutex_unlock(&pixelBufferPool->mutex);
		return kCVReturnWouldExceedAllocationThreshold;
	}
	pixelBufferPool->outstanding++;
	pthread_mutex_unlock(&pixelBufferPool->mutex);

	CVReturn result = CVPixelBufferCreate(allocator, width, height, format, pixelBufferPool->pixelBufferAttributes, pixelBufferOut);
	if (result != kCVReturnSuccess) {
		pthread_mutex_lock(&pixelBufferPool->mutex);
		pixelBufferPool->outstanding--;
		pthread_mutex_unlock(&pixelBufferPool->mutex);
		return result;
	}
	(*pixelBufferOut)->pool = (CVPixelBufferPoolRef) CFRetain(pixelBufferPool);
	return kCVReturnSuccess;
}

CGColorSpaceRef CVImageBufferGetColorSpace(CVImageBufferRef imageBuffer) {
	return (CGColorSpaceRef) CVBufferGetAttachment(imageBuffer, kCVImageBufferCGColorSpaceKey, NULL);
}
