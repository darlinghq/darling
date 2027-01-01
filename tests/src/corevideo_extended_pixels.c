/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * CVPixelBufferGetExtendedPixels, CVPixelBufferFillExtendedPixels and CVImageBufferIsFlipped. The
 * values are those of the creation attributes, as on macOS 26.7.3.
 */

#include <CoreVideo/CoreVideo.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(int condition, const char *what)
{
	if (!condition)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static CFDictionaryRef attributes(int left, int right, int top, int bottom, int surface)
{
	CFMutableDictionaryRef result = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFStringRef keys[4] = { kCVPixelBufferExtendedPixelsLeftKey, kCVPixelBufferExtendedPixelsRightKey,
		kCVPixelBufferExtendedPixelsTopKey, kCVPixelBufferExtendedPixelsBottomKey };
	int values[4] = { left, right, top, bottom };
	for (int i = 0; i < 4; i++)
	{
		CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &values[i]);
		CFDictionarySetValue(result, keys[i], number);
		CFRelease(number);
	}
	if (surface)
	{
		CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFDictionarySetValue(result, kCVPixelBufferIOSurfacePropertiesKey, empty);
		CFRelease(empty);
	}
	return result;
}

static int extendedIs(CVPixelBufferRef buffer, size_t left, size_t right, size_t top, size_t bottom)
{
	size_t l = 99, r = 99, t = 99, b = 99;
	CVPixelBufferGetExtendedPixels(buffer, &l, &r, &t, &b);
	return l == left && r == right && t == top && b == bottom;
}

// Writes the image, fills the extended pixels and reads the corners of one plane.
static void checkFill(CVPixelBufferRef buffer, size_t plane, size_t element, int left, int right, int top, int bottom,
	const char *what)
{
	CVPixelBufferLockBaseAddress(buffer, 0);
	int planar = CVPixelBufferIsPlanar(buffer);
	uint8_t *base = planar ? CVPixelBufferGetBaseAddressOfPlane(buffer, plane) : CVPixelBufferGetBaseAddress(buffer);
	size_t stride = planar ? CVPixelBufferGetBytesPerRowOfPlane(buffer, plane) : CVPixelBufferGetBytesPerRow(buffer);
	size_t width = planar ? CVPixelBufferGetWidthOfPlane(buffer, plane) : CVPixelBufferGetWidth(buffer);
	size_t height = planar ? CVPixelBufferGetHeightOfPlane(buffer, plane) : CVPixelBufferGetHeight(buffer);
	for (size_t y = 0; y < height; y++)
		for (size_t x = 0; x < width * element; x++)
			base[y * stride + x] = (uint8_t) (x + 3 * y + 1);
	check(CVPixelBufferFillExtendedPixels(buffer) == kCVReturnSuccess, what);
	uint8_t *last = base + (height - 1) * stride;
	ptrdiff_t leftBytes = left * element;
	check(memcmp(base - top * (ptrdiff_t) stride - leftBytes, base, element) == 0, what);
	check(memcmp(base - top * (ptrdiff_t) stride + (width + right - 1) * element, base + (width - 1) * element, element) == 0, what);
	check(memcmp(last + bottom * stride - leftBytes, last, element) == 0, what);
	check(memcmp(last + bottom * stride + (width + right - 1) * element, last + (width - 1) * element, element) == 0, what);
	CVPixelBufferUnlockBaseAddress(buffer, 0);
}

static CVPixelBufferRef create(OSType format, CFDictionaryRef attrs, CVReturn *result)
{
	CVPixelBufferRef buffer = NULL;
	CVReturn r = CVPixelBufferCreate(NULL, 100, 50, format, attrs, &buffer);
	if (result)
		*result = r;
	if (attrs)
		CFRelease(attrs);
	return buffer;
}

int main(void)
{
	CVPixelBufferRef buffer = create(kCVPixelFormatType_32BGRA, NULL, NULL);
	check(extendedIs(buffer, 0, 0, 0, 0), "a plain buffer has no extended pixels");
	check(CVImageBufferIsFlipped(buffer), "a pixel buffer is flipped");
	check(CVPixelBufferFillExtendedPixels(buffer) == kCVReturnSuccess, "nothing to fill");
	CVPixelBufferRelease(buffer);

	for (int surface = 0; surface < 2; surface++)
	{
		buffer = create(kCVPixelFormatType_32BGRA, attributes(3, 5, 2, 7, surface), NULL);
		check(buffer != NULL && extendedIs(buffer, 3, 5, 2, 7), "the extended pixels of the attributes");
		check(CVPixelBufferGetWidth(buffer) == 100 && CVPixelBufferGetHeight(buffer) == 50, "the image keeps its size");
		check(CVPixelBufferGetBytesPerRow(buffer) >= 108 * 4, "the rows hold the extended pixels");
		if (surface)
			check(CVPixelBufferGetIOSurface(buffer) != NULL, "backed by a surface");
		checkFill(buffer, 0, 4, 3, 5, 2, 7, "fill BGRA");
		size_t bottom = 99;
		CVPixelBufferGetExtendedPixels(buffer, NULL, NULL, NULL, &bottom);
		check(bottom == 7, "NULL pointers are skipped");
		CVPixelBufferRelease(buffer);

		buffer = create(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, attributes(4, 6, 2, 8, surface), NULL);
		check(buffer != NULL && extendedIs(buffer, 4, 6, 2, 8), "extended pixels of a biplanar buffer");
		checkFill(buffer, 0, 1, 4, 6, 2, 8, "fill luma");
		checkFill(buffer, 1, 2, 2, 3, 1, 4, "fill chroma");
		CVPixelBufferRelease(buffer);
	}

	CVReturn result = kCVReturnSuccess;
	buffer = create(kCVPixelFormatType_32BGRA, attributes(0, -3, 0, 0, 0), &result);
	check(buffer == NULL && result == kCVReturnAllocationFailed, "a negative value fails the creation");

	const void *keys[] = { kCVPixelBufferExtendedPixelsBottomKey };
	int nine = 9;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &nine);
	const void *values[] = { number };
	CFDictionaryRef bottomOnly = CFDictionaryCreate(NULL, keys, values, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CVPixelBufferPoolRef pool = NULL;
	int width = 64, height = 32, format = kCVPixelFormatType_32BGRA;
	CFMutableDictionaryRef poolAttributes = CFDictionaryCreateMutableCopy(NULL, 0, bottomOnly);
	CFNumberRef w = CFNumberCreate(NULL, kCFNumberIntType, &width);
	CFNumberRef h = CFNumberCreate(NULL, kCFNumberIntType, &height);
	CFNumberRef f = CFNumberCreate(NULL, kCFNumberIntType, &format);
	CFDictionarySetValue(poolAttributes, kCVPixelBufferWidthKey, w);
	CFDictionarySetValue(poolAttributes, kCVPixelBufferHeightKey, h);
	CFDictionarySetValue(poolAttributes, kCVPixelBufferPixelFormatTypeKey, f);
	check(CVPixelBufferPoolCreate(NULL, NULL, poolAttributes, &pool) == kCVReturnSuccess, "pool");
	buffer = NULL;
	check(CVPixelBufferPoolCreatePixelBuffer(NULL, pool, &buffer) == kCVReturnSuccess, "pool buffer");
	check(extendedIs(buffer, 0, 0, 0, 9), "a pool passes the attributes on");
	CVPixelBufferRelease(buffer);
	CVPixelBufferPoolRelease(pool);

	static uint8_t memory[100 * 50 * 4];
	int four = 4;
	CFNumberRef leftNumber = CFNumberCreate(NULL, kCFNumberIntType, &four);
	const void *leftKey[] = { kCVPixelBufferExtendedPixelsLeftKey };
	const void *leftValue[] = { leftNumber };
	CFDictionaryRef leftOnly = CFDictionaryCreate(NULL, leftKey, leftValue, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	buffer = NULL;
	check(CVPixelBufferCreateWithBytes(NULL, 100, 50, kCVPixelFormatType_32BGRA, memory, 400, NULL, NULL,
		leftOnly, &buffer) == kCVReturnSuccess, "buffer around the caller's bytes");
	check(extendedIs(buffer, 4, 0, 0, 0), "the caller's extended pixels are reported");
	CVPixelBufferRelease(buffer);

	printf("%s\n", failures == 0 ? "PASS" : "FAILED");
	return failures != 0;
}
