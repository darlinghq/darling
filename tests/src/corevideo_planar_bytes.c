// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// CVPixelBufferCreateWithPlanarBytes wraps planes that the caller owns. The arguments are stored as given, with no
// check against the pixel format, so the buffer reports exactly the sizes and strides passed in. After the lock the
// plane queries give the caller's addresses, nothing is copied, and the release callback runs once, when the last
// reference is released. Behaviour of Apple's CoreVideo observed on macOS 26.1.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include <CoreVideo/CoreVideo.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_calls;
static void* g_refcon;
static const void* g_data;
static size_t g_size, g_count;
static const void* g_planes[4];

static void releasePlanes(void* refCon, const void* dataPtr, size_t dataSize, size_t numberOfPlanes, const void* planeAddresses[])
{
	g_calls++;
	g_refcon = refCon;
	g_data = dataPtr;
	g_size = dataSize;
	g_count = numberOfPlanes;
	for (size_t i = 0; i < numberOfPlanes && i < 4; i++)
		g_planes[i] = planeAddresses[i];
}

static uint8_t g_luma[16 * 8], g_chroma[16 * 4], g_whole[512];

#define SENTINEL ((CVPixelBufferRef) 0x10)

static CVReturn create(OSType format, size_t width, size_t height, void* data, size_t dataSize, size_t planes,
	void* bases[], size_t widths[], size_t heights[], size_t rows[], CVPixelBufferReleasePlanarBytesCallback callback,
	CVPixelBufferRef* out)
{
	return CVPixelBufferCreateWithPlanarBytes(NULL, width, height, format, data, dataSize, planes, bases, widths, heights,
		rows, callback, (void*) 0x1234, NULL, out);
}

static void test_two_planes(void)
{
	void* bases[2] = { g_luma, g_chroma };
	size_t widths[2] = { 16, 8 }, heights[2] = { 8, 4 }, rows[2] = { 16, 16 };
	CVPixelBufferRef buffer = SENTINEL;
	g_calls = 0;
	CHECK(create(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, 16, 8, g_whole, sizeof g_whole, 2, bases, widths,
		heights, rows, releasePlanes, &buffer) == kCVReturnSuccess);
	CHECK(buffer != NULL && buffer != SENTINEL);
	CHECK(CFGetTypeID(buffer) == CVPixelBufferGetTypeID());
	CHECK(CVPixelBufferIsPlanar(buffer) && CVPixelBufferGetPlaneCount(buffer) == 2);
	CHECK(CVPixelBufferGetWidth(buffer) == 16 && CVPixelBufferGetHeight(buffer) == 8);
	CHECK(CVPixelBufferGetPixelFormatType(buffer) == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);
	CHECK(CVPixelBufferGetWidthOfPlane(buffer, 0) == 16 && CVPixelBufferGetHeightOfPlane(buffer, 0) == 8);
	CHECK(CVPixelBufferGetWidthOfPlane(buffer, 1) == 8 && CVPixelBufferGetHeightOfPlane(buffer, 1) == 4);
	CHECK(CVPixelBufferGetBytesPerRowOfPlane(buffer, 0) == 16 && CVPixelBufferGetBytesPerRowOfPlane(buffer, 1) == 16);
	CHECK(CVPixelBufferGetWidthOfPlane(buffer, 2) == 0 && CVPixelBufferGetBytesPerRowOfPlane(buffer, 2) == 0);
	CHECK(CVPixelBufferGetDataSize(buffer) == sizeof g_whole);
	CHECK(CVPixelBufferGetIOSurface(buffer) == NULL);

	// The addresses are only available while the buffer is locked.
	CHECK(CVPixelBufferGetBaseAddress(buffer) == NULL);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == NULL && CVPixelBufferGetBaseAddressOfPlane(buffer, 1) == NULL);
	CHECK(CVPixelBufferLockBaseAddress(buffer, 0) == kCVReturnSuccess);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == (void*) g_luma);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 1) == (void*) g_chroma);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 2) == NULL);
	CHECK(CVPixelBufferGetBaseAddress(buffer) == (void*) g_whole);
	// The planes are the caller's memory, not a copy.
	memset(CVPixelBufferGetBaseAddressOfPlane(buffer, 1), 0x5a, 16);
	CHECK(g_chroma[0] == 0x5a && g_chroma[15] == 0x5a && g_chroma[16] == 0);
	CHECK(CVPixelBufferUnlockBaseAddress(buffer, 0) == kCVReturnSuccess);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == NULL);

	// The arrays are copied: changing them afterwards changes nothing.
	bases[0] = g_whole;
	widths[0] = 99;
	rows[0] = 98;
	CHECK(CVPixelBufferGetWidthOfPlane(buffer, 0) == 16 && CVPixelBufferGetBytesPerRowOfPlane(buffer, 0) == 16);
	CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == (void*) g_luma);
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);

	// The release callback runs once, when the last reference goes.
	CFRetain(buffer);
	CVPixelBufferRelease(buffer);
	CHECK(g_calls == 0);
	CVPixelBufferRelease(buffer);
	CHECK(g_calls == 1);
	CHECK(g_refcon == (void*) 0x1234 && g_data == (void*) g_whole && g_size == sizeof g_whole && g_count == 2);
	CHECK(g_planes[0] == (void*) g_luma && g_planes[1] == (void*) g_chroma);
}

static void test_three_planes_and_packed(void)
{
	uint8_t a[64], b[16], c[16];
	void* bases[3] = { a, b, c };
	size_t widths[3] = { 8, 4, 4 }, heights[3] = { 8, 4, 4 }, rows[3] = { 8, 4, 4 };
	CVPixelBufferRef buffer = NULL;
	CHECK(create(kCVPixelFormatType_420YpCbCr8Planar, 8, 8, NULL, 0, 3, bases, widths, heights, rows, NULL, &buffer) == kCVReturnSuccess);
	CHECK(CVPixelBufferGetPlaneCount(buffer) == 3);
	CVPixelBufferLockBaseAddress(buffer, 0);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == (void*) a && CVPixelBufferGetBaseAddressOfPlane(buffer, 1) == (void*) b
		&& CVPixelBufferGetBaseAddressOfPlane(buffer, 2) == (void*) c);
	// without a dataPtr there is no address for the whole buffer
	CHECK(CVPixelBufferGetBaseAddress(buffer) == NULL);
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	CVPixelBufferRelease(buffer);

	// One plane of a packed format is a buffer with one plane.
	size_t row = 32;
	void* one[1] = { a };
	size_t w = 8, h = 8;
	CHECK(create(kCVPixelFormatType_32BGRA, 8, 8, NULL, 0, 1, one, &w, &h, &row, NULL, &buffer) == kCVReturnSuccess);
	CHECK(CVPixelBufferIsPlanar(buffer) && CVPixelBufferGetPlaneCount(buffer) == 1);
	CHECK(CVPixelBufferGetBytesPerRowOfPlane(buffer, 0) == 32 && CVPixelBufferGetBytesPerRowOfPlane(buffer, 1) == 0);
	CVPixelBufferRelease(buffer);
}

// The values are stored as given, whatever the format would have: nothing is checked against it, so nothing
// is computed from it either.
static void test_values_as_given(void)
{
	void* bases[2] = { NULL, g_chroma };
	size_t widths[2] = { 0, 1000 }, heights[2] = { 5, 0 }, rows[2] = { 1, SIZE_MAX / 2 + 1 };
	CVPixelBufferRef buffer = NULL;
	CHECK(create(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, 16, 8, NULL, 12345, 2, bases, widths, heights, rows, NULL, &buffer) == kCVReturnSuccess);
	CHECK(CVPixelBufferGetWidthOfPlane(buffer, 0) == 0 && CVPixelBufferGetHeightOfPlane(buffer, 0) == 5);
	CHECK(CVPixelBufferGetWidthOfPlane(buffer, 1) == 1000 && CVPixelBufferGetHeightOfPlane(buffer, 1) == 0);
	CHECK(CVPixelBufferGetBytesPerRowOfPlane(buffer, 0) == 1 && CVPixelBufferGetBytesPerRowOfPlane(buffer, 1) == (SIZE_MAX / 2 + 1));
	// the data size is the one given, with or without a dataPtr
	CHECK(CVPixelBufferGetDataSize(buffer) == 12345);
	CVPixelBufferLockBaseAddress(buffer, 0);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == NULL && CVPixelBufferGetBaseAddressOfPlane(buffer, 1) == (void*) g_chroma);
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	CVPixelBufferRelease(buffer);

	// QUIRK (see CVPixelBufferGetBytesPerRow): the bytes per row of the buffer are dataSize / height.
	// Test: this block.
	void* planes[2] = { g_luma, g_chroma };
	size_t w2[2] = { 8, 4 }, h2[2] = { 8, 4 }, r2[2] = { 8, 8 };
	static const size_t sizes[] = { 0, 7, 8, 9, 100, 4096 };
	static const size_t heights3[] = { 8, 3 };
	for (int j = 0; j < 2; j++) {
		for (int i = 0; i < 6; i++) {
			CHECK(create(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, 8, heights3[j], sizes[i] ? g_whole : NULL, sizes[i], 2,
				planes, w2, h2, r2, NULL, &buffer) == kCVReturnSuccess);
			CHECK(CVPixelBufferGetBytesPerRow(buffer) == sizes[i] / heights3[j]);
			CVPixelBufferRelease(buffer);
		}
	}

	// the IOSurface attribute does not matter: an IOSurface is never made
	const void* key = kCVPixelBufferIOSurfacePropertiesKey;
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, (const void**) &empty, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CHECK(CVPixelBufferCreateWithPlanarBytes(NULL, 16, 8, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, 0, 2, planes, w2, h2, r2,
		NULL, NULL, attributes, &buffer) == kCVReturnSuccess);
	CHECK(CVPixelBufferGetIOSurface(buffer) == NULL);
	CVPixelBufferRelease(buffer);
	CFRelease(attributes);
	CFRelease(empty);
}

// Only the arguments are checked, before the format; a failure leaves the output alone (except for the format, which
// sets it to NULL) and never runs the release callback.
static void test_errors(void)
{
	void* bases[2] = { g_luma, g_chroma };
	size_t widths[2] = { 16, 8 }, heights[2] = { 8, 4 }, rows[2] = { 16, 16 };
	OSType nv12 = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	CVPixelBufferRef buffer;
	g_calls = 0;

#define EXPECT(status, expected, ...) do { buffer = SENTINEL; CHECK(create(__VA_ARGS__, releasePlanes, &buffer) == (status)); \
	CHECK(buffer == (expected)); } while (0)
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 0, 8, NULL, 0, 2, bases, widths, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 16, 0, NULL, 0, 2, bases, widths, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 16, 8, NULL, 0, 0, bases, widths, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 16, 8, NULL, 0, 17, bases, widths, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 16, 8, NULL, 0, 100, bases, widths, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 16, 8, NULL, 0, 2, NULL, widths, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 16, 8, NULL, 0, 2, bases, NULL, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 16, 8, NULL, 0, 2, bases, widths, NULL, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, nv12, 16, 8, NULL, 0, 2, bases, widths, heights, NULL);
	// the arguments come before the format
	EXPECT(kCVReturnInvalidArgument, SENTINEL, 'zzzz', 0, 8, NULL, 0, 2, bases, widths, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, 'zzzz', 16, 8, NULL, 0, 0, bases, widths, heights, rows);
	EXPECT(kCVReturnInvalidArgument, SENTINEL, 'zzzz', 16, 8, NULL, 0, 2, NULL, widths, heights, rows);
	EXPECT(kCVReturnInvalidPixelFormat, NULL, 'zzzz', 16, 8, NULL, 0, 2, bases, widths, heights, rows);
	CHECK(CVPixelBufferCreateWithPlanarBytes(NULL, 16, 8, nv12, NULL, 0, 2, bases, widths, heights, rows, releasePlanes, NULL, NULL,
		NULL) == kCVReturnInvalidArgument);
	CHECK(g_calls == 0);
}

int main(void)
{
	test_two_planes();
	test_three_planes_and_packed();
	test_values_as_given();
	test_errors();
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
