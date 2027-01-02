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

// Darling only: the room that a reader may use behind a plane. Apple's CoreVideo has no such call, so it is weak.
extern size_t darling_cv_pixel_buffer_plane_storage(CVPixelBufferRef buffer, size_t plane, Boolean withLaterPlanes)
	__attribute__((weak));

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_calls;
static void* g_refcon;
static const void* g_data;
static size_t g_size, g_count;
static const void* g_planes[4];
static CFTypeRef g_watched;
static CFIndex g_watchedCount;

static void releasePlanes(void* refCon, const void* dataPtr, size_t dataSize, size_t numberOfPlanes, const void* planeAddresses[])
{
	g_calls++;
	g_refcon = refCon;
	g_data = dataPtr;
	g_size = dataSize;
	g_count = numberOfPlanes;
	if (g_watched)
		g_watchedCount = CFGetRetainCount(g_watched);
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

// One create with three planes, no dataPtr, a data size that needs more than 32 bits and a callback: the callback
// runs without a dataPtr, gets the size and all three addresses, and runs before the attachments of the buffer go.
static void test_callback_without_data(void)
{
	uint8_t a[64], b[16], c[16];
	void* bases[3] = { a, b, c };
	size_t widths[3] = { 8, 4, 4 }, heights[3] = { 8, 4, 4 }, rows[3] = { 8, 4, 4 };
	// over 32 bits where size_t has them; with a 32-bit size_t the value only has to be large
	const size_t big = (size_t) (sizeof(size_t) > 4 ? 0x10000000005ULL : 0x10005UL);
	CVPixelBufferRef buffer = NULL;
	g_calls = 0;
	g_data = (void*) 1;
	CHECK(create(kCVPixelFormatType_420YpCbCr8Planar, 8, 8, NULL, big, 3, bases, widths, heights, rows, releasePlanes, &buffer)
		== kCVReturnSuccess);
	CHECK(CVPixelBufferGetDataSize(buffer) == big);
	g_watched = CFDataCreate(NULL, (const UInt8*) "x", 1);
	CVBufferSetAttachment(buffer, CFSTR("planar-bytes-test"), g_watched, kCVAttachmentMode_ShouldNotPropagate);
	CVPixelBufferRelease(buffer);
	CHECK(g_calls == 1);
	CHECK(g_data == NULL && g_size == big && g_count == 3);
	CHECK(g_planes[0] == (void*) a && g_planes[1] == (void*) b && g_planes[2] == (void*) c);
	// the attachments still held the value: ours and theirs
	CHECK(g_watchedCount == 2);
	CHECK(CFGetRetainCount(g_watched) == 1);
	CFRelease(g_watched);
	g_watched = NULL;
}

// The attributes for extended pixels: the buffer reports them and the fill repeats the edge pixels into that margin of
// the caller's planes, with the margin of a subsampled plane cut down by its subsampling; nothing else is written. A
// plane without an image is not a reason to fail. Not compared here, as Apple differs: an attribute below 0 or above
// 0xffffff makes Darling drop all four values where Apple keeps each one, and Darling's fill skips a plane without an
// image where Apple writes into its margin (tests/coremedia/diff_cases.c pins both). (The fill trusts the caller that the margin is in its memory, as
// Apple does: a margin that is not there is a write outside the plane.)
static uint8_t g_lumaBlock[64 * 24], g_chromaBlock[64 * 24];
#define ORIGIN_ROW 6
#define ORIGIN_COL 16

static long floorDiv(long a, long b)
{
	return a >= 0 ? a / b : -((-a + b - 1) / b);
}

static long clampTo(long v, long low, long high)
{
	return v < low ? low : v > high ? high : v;
}

// Every byte of a block: the margin holds the repeated edge, the rest the sentinel.
static int wrongBytes(const uint8_t* block, const uint8_t* image, long widthBytes, long height, long element, long left,
	long right, long top, long bottom)
{
	int wrong = 0;
	long width = widthBytes / element;
	for (long row = 0; row < 24; row++) {
		for (long col = 0; col < 64; col++) {
			long y = row - ORIGIN_ROW, x = col - ORIGIN_COL, sample = floorDiv(x, element);
			Boolean inside = y >= -top && y < height + bottom && sample >= -left && sample < width + right;
			uint8_t expected = inside ? image[clampTo(y, 0, height - 1) * widthBytes + clampTo(sample, 0, width - 1) * element
				+ (x - sample * element)] : 0xEE;
			wrong += block[row * 64 + col] != expected;
		}
	}
	return wrong;
}

static CFDictionaryRef extendedAttributes(int left, int right, int top, int bottom)
{
	const void* keys[4] = { kCVPixelBufferExtendedPixelsLeftKey, kCVPixelBufferExtendedPixelsRightKey,
		kCVPixelBufferExtendedPixelsTopKey, kCVPixelBufferExtendedPixelsBottomKey };
	int values[4] = { left, right, top, bottom };
	CFNumberRef numbers[4];
	for (int i = 0; i < 4; i++)
		numbers[i] = CFNumberCreate(NULL, kCFNumberIntType, &values[i]);
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, (const void**) numbers, 4, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	for (int i = 0; i < 4; i++)
		CFRelease(numbers[i]);
	return attributes;
}

// A 10 x 6 buffer of 420v with the image at ORIGIN_ROW, ORIGIN_COL of each block. withChroma false gives the chroma plane no image.
static void extendedCase(int left, int right, int top, int bottom, Boolean withChroma)
{
	uint8_t lumaImage[6 * 10], chromaImage[3 * 10];
	memset(g_lumaBlock, 0xEE, sizeof g_lumaBlock);
	memset(g_chromaBlock, 0xEE, sizeof g_chromaBlock);
	for (int y = 0; y < 6; y++)
		for (int x = 0; x < 10; x++)
			g_lumaBlock[(ORIGIN_ROW + y) * 64 + ORIGIN_COL + x] = lumaImage[y * 10 + x] = (uint8_t) (1 + y * 10 + x);
	for (int y = 0; y < 3; y++)
		for (int x = 0; x < 10; x++)
			g_chromaBlock[(ORIGIN_ROW + y) * 64 + ORIGIN_COL + x] = chromaImage[y * 10 + x] = (uint8_t) (100 + y * 10 + x);

	void* bases[2] = { g_lumaBlock + ORIGIN_ROW * 64 + ORIGIN_COL, g_chromaBlock + ORIGIN_ROW * 64 + ORIGIN_COL };
	size_t widths[2] = { 10, withChroma ? 5 : 0 }, heights[2] = { 6, withChroma ? 3 : 0 }, rows[2] = { 64, 64 };
	CFDictionaryRef attributes = extendedAttributes(left, right, top, bottom);
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreateWithPlanarBytes(NULL, 10, 6, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, 0, 2, bases,
		widths, heights, rows, NULL, NULL, attributes, &buffer) == kCVReturnSuccess);
	CFRelease(attributes);
	size_t l = 9, r = 9, t = 9, b = 9;
	CVPixelBufferGetExtendedPixels(buffer, &l, &r, &t, &b);
	CHECK(l == (size_t) left && r == (size_t) right && t == (size_t) top && b == (size_t) bottom);
	CHECK(CVPixelBufferFillExtendedPixels(buffer) == kCVReturnSuccess);
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == NULL);
	CHECK(wrongBytes(g_lumaBlock, lumaImage, 10, 6, 1, left, right, top, bottom) == 0);
	if (withChroma)
		CHECK(wrongBytes(g_chromaBlock, chromaImage, 10, 3, 2, left / 2, right / 2, top / 2, bottom / 2) == 0);
	CVPixelBufferRelease(buffer);
}

static void test_extended_pixels(void)
{
	extendedCase(3, 5, 2, 4, true);
	extendedCase(1, 1, 1, 1, true); // nothing is left for the chroma plane
	extendedCase(0, 0, 0, 0, true);
	extendedCase(3, 5, 2, 4, false);

	// a packed format reports the values; the fill is not compared, as Apple's follows the dataPtr
	uint8_t pixels[64];
	void* base[1] = { pixels };
	size_t w = 4, h = 2, row = 16;
	CFDictionaryRef attributes = extendedAttributes(3, 5, 2, 4);
	CVPixelBufferRef buffer = NULL;
	size_t l = 9, r = 9, t = 9, b = 9;
	CHECK(CVPixelBufferCreateWithPlanarBytes(NULL, 4, 2, kCVPixelFormatType_32BGRA, pixels, sizeof pixels, 1, base, &w, &h, &row,
		NULL, NULL, attributes, &buffer) == kCVReturnSuccess);
	CVPixelBufferGetExtendedPixels(buffer, &l, &r, &t, &b);
	CHECK(l == 3 && r == 5 && t == 2 && b == 4);
	CVPixelBufferRelease(buffer);
	CFRelease(attributes);
}

// Formats that a table of formats may lack are taken with their planes as given, and the room behind caller-owned
// planes is zero: no reader may assume the padding or the next plane of a buffer that Darling allocated itself.
static void test_formats_and_storage(void)
{
	static uint8_t a[64 * 16], b[64 * 16], c[64 * 16], whole[512];
	static const struct { OSType format; size_t planes; } formats[] = {
		{ 'f420', 3 }, { 'x420', 2 }, { '444v', 2 }, { kCVPixelFormatType_420YpCbCr8Planar, 3 },
		{ kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, 2 },
	};
	for (size_t i = 0; i < sizeof formats / sizeof formats[0]; i++) {
		void* bases[3] = { a, b, c };
		size_t widths[3] = { 16, 8, 8 }, heights[3] = { 8, 4, 4 }, rows[3] = { 64, 64, 64 };
		CVPixelBufferRef buffer = NULL;
		CHECK(create(formats[i].format, 16, 8, whole, sizeof whole, formats[i].planes, bases, widths, heights, rows, NULL, &buffer)
			== kCVReturnSuccess);
		CHECK(buffer != NULL && CVPixelBufferGetPlaneCount(buffer) == formats[i].planes);
		if (buffer != NULL && darling_cv_pixel_buffer_plane_storage != NULL) {
			for (size_t plane = 0; plane < formats[i].planes; plane++)
				CHECK(darling_cv_pixel_buffer_plane_storage(buffer, plane, true) == 0
					&& darling_cv_pixel_buffer_plane_storage(buffer, plane, false) == 0);
		}
		CVPixelBufferRelease(buffer);
	}
	if (darling_cv_pixel_buffer_plane_storage != NULL) {
		CVPixelBufferRef buffer = NULL;
		CHECK(CVPixelBufferCreateWithBytes(NULL, 16, 8, kCVPixelFormatType_32BGRA, a, 64, NULL, NULL, NULL, &buffer) == kCVReturnSuccess);
		CHECK(darling_cv_pixel_buffer_plane_storage(buffer, 0, true) == 0);
		CVPixelBufferRelease(buffer);
		// a buffer of Darling's own has room
		CHECK(CVPixelBufferCreate(NULL, 16, 8, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &buffer) == kCVReturnSuccess);
		CHECK(darling_cv_pixel_buffer_plane_storage(buffer, 0, true) > 16 * 8);
		CVPixelBufferRelease(buffer);
	}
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
	test_callback_without_data();
	test_extended_pixels();
	test_formats_and_storage();
	test_errors();
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
