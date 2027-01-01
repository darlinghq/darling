/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

// VTPixelTransferSession: conversion between BGRA and 4:2:0 in both ranges, scaling, the scaling modes, the properties and
// the attachments of the destination. The rules are those of Apple's documentation of the functions and of the
// kVTPixelTransferPropertyKey and kVTScalingMode constants; what is marked QUIRK was only observed. All checks pass on
// macOS 26.7.3 (arm64).
// Build: clang -framework VideoToolbox -framework CoreVideo -framework CoreMedia -framework CoreFoundation

#include <VideoToolbox/VideoToolbox.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BGRA kCVPixelFormatType_32BGRA
#define FULL kCVPixelFormatType_420YpCbCr8BiPlanarFullRange
#define VIDEO kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange
#define TOLERANCE 3

static int failures, checks;

static void expect(int ok, const char *what)
{
	checks++;
	failures += !ok;
	if (!ok)
		printf("FAIL: %s\n", what);
}

static const char *name(OSType format)
{
	return format == BGRA ? "BGRA" : format == FULL ? "420f" : "420v";
}

static CVPixelBufferRef create(size_t width, size_t height, OSType format)
{
	CVPixelBufferRef buffer = NULL;
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const void *key = kCVPixelBufferIOSurfacePropertiesKey, *value = empty;
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (CVPixelBufferCreate(NULL, width, height, format, attributes, &buffer) != kCVReturnSuccess) {
		printf("FAIL: no pixel buffer\n");
		exit(1);
	}
	CFRelease(attributes);
	CFRelease(empty);
	return buffer;
}

static VTPixelTransferSessionRef session(CFStringRef key, CFTypeRef value)
{
	VTPixelTransferSessionRef session = NULL;
	if (VTPixelTransferSessionCreate(NULL, &session) != noErr || session == NULL) {
		printf("FAIL: no session\n");
		exit(1);
	}
	if (key)
		expect(VTSessionSetProperty(session, key, value) == noErr, "a property is set");
	return session;
}

static void fill(CVPixelBufferRef buffer, int a, int b, int c)
{
	CVPixelBufferLockBaseAddress(buffer, 0);
	if (CVPixelBufferGetPlaneCount(buffer) == 0) {
		for (size_t y = 0; y < CVPixelBufferGetHeight(buffer); y++) {
			uint8_t *row = (uint8_t *)CVPixelBufferGetBaseAddress(buffer) + y * CVPixelBufferGetBytesPerRow(buffer);
			for (size_t x = 0; x < CVPixelBufferGetWidth(buffer); x++, row += 4) {
				row[0] = a;
				row[1] = b;
				row[2] = c;
				row[3] = 255;
			}
		}
	} else {
		for (size_t y = 0; y < CVPixelBufferGetHeight(buffer); y++)
			memset((uint8_t *)CVPixelBufferGetBaseAddressOfPlane(buffer, 0) + y * CVPixelBufferGetBytesPerRowOfPlane(buffer, 0), a, CVPixelBufferGetWidth(buffer));
		for (size_t y = 0; y < CVPixelBufferGetHeightOfPlane(buffer, 1); y++) {
			uint8_t *row = (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(buffer, 1) + y * CVPixelBufferGetBytesPerRowOfPlane(buffer, 1);
			for (size_t x = 0; x < CVPixelBufferGetWidthOfPlane(buffer, 1); x++, row += 2) {
				row[0] = b;
				row[1] = c;
			}
		}
	}
	CVPixelBufferUnlockBaseAddress(buffer, 0);
}

static void pixel(CVPixelBufferRef buffer, size_t x, size_t y, int out[4])
{
	CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	if (CVPixelBufferGetPlaneCount(buffer) == 0) {
		uint8_t *p = (uint8_t *)CVPixelBufferGetBaseAddress(buffer) + y * CVPixelBufferGetBytesPerRow(buffer) + x * 4;
		for (int i = 0; i < 4; i++)
			out[i] = p[i];
	} else {
		uint8_t *p = (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(buffer, 1) + y / 2 * CVPixelBufferGetBytesPerRowOfPlane(buffer, 1) + x / 2 * 2;
		out[0] = ((uint8_t *)CVPixelBufferGetBaseAddressOfPlane(buffer, 0))[y * CVPixelBufferGetBytesPerRowOfPlane(buffer, 0) + x];
		out[1] = p[0];
		out[2] = p[1];
		out[3] = 255;
	}
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
}

static int is(CVPixelBufferRef buffer, size_t x, size_t y, const int *want, int count)
{
	int got[4], ok = 1;
	pixel(buffer, x, y, got);
	for (int i = 0; i < count; i++)
		ok &= abs(got[i] - want[i]) <= TOLERANCE;
	if (!ok)
		printf("  at %zu, %zu: %d %d %d %d, expected %d %d %d\n", x, y, got[0], got[1], got[2], got[3], want[0], want[1], want[2]);
	return ok;
}

// macOS does not write the last column and row of a 4:2:0 destination with an odd size, so they are not looked at.
static int everywhere(CVPixelBufferRef buffer, const int want[3])
{
	size_t even = CVPixelBufferGetPlaneCount(buffer) ? ~(size_t)1 : ~(size_t)0;
	size_t right = (CVPixelBufferGetWidth(buffer) & even) - 1, bottom = (CVPixelBufferGetHeight(buffer) & even) - 1;
	return is(buffer, 0, 0, want, 3) && is(buffer, right, 0, want, 3) && is(buffer, 0, bottom, want, 3) &&
		is(buffer, right, bottom, want, 3) && is(buffer, right / 2, bottom / 2, want, 3);
}

static void attach(CVPixelBufferRef buffer, CFStringRef key, CFTypeRef value)
{
	CVBufferSetAttachment(buffer, key, value, kCVAttachmentMode_ShouldPropagate);
}

static int has(CVPixelBufferRef buffer, CFStringRef key, CFTypeRef want)
{
	CVAttachmentMode mode = kCVAttachmentMode_ShouldPropagate;
	CFTypeRef value = CVBufferCopyAttachment(buffer, key, &mode);
	int ok = want == NULL ? value == NULL : value != NULL && CFEqual(value, want) && mode == kCVAttachmentMode_ShouldPropagate;
	if (value)
		CFRelease(value);
	return ok;
}

static CFDictionaryRef dictionary(int count, const CFStringRef *keys, const int *values)
{
	CFNumberRef numbers[4];
	for (int i = 0; i < count; i++)
		numbers[i] = CFNumberCreate(NULL, kCFNumberIntType, &values[i]);
	CFDictionaryRef result = CFDictionaryCreate(NULL, (const void **)keys, (const void **)numbers, count, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	for (int i = 0; i < count; i++)
		CFRelease(numbers[i]);
	return result;
}

static CFDictionaryRef aperture(int width, int height, int right, int down)
{
	const CFStringRef keys[] = { kCVImageBufferCleanApertureWidthKey, kCVImageBufferCleanApertureHeightKey,
		kCVImageBufferCleanApertureHorizontalOffsetKey, kCVImageBufferCleanApertureVerticalOffsetKey };
	return dictionary(4, keys, (int[]) { width, height, right, down });
}

static CFDictionaryRef aspect(int horizontal, int vertical)
{
	const CFStringRef keys[] = { kCVImageBufferPixelAspectRatioHorizontalSpacingKey, kCVImageBufferPixelAspectRatioVerticalSpacingKey };
	return dictionary(2, keys, (int[]) { horizontal, vertical });
}

// The same colour in the formats, YCbCr with the BT.709 matrix
static const int *color(OSType format)
{
	static const int bgra[] = { 40, 90, 200 }, full[] = { 109, 91, 185 }, video[] = { 110, 96, 178 };
	return format == BGRA ? bgra : format == FULL ? full : video;
}

static void test_session(void)
{
	VTPixelTransferSessionRef s = NULL, other = session(NULL, NULL);
	CVPixelBufferRef a = create(16, 16, BGRA), b = create(16, 16, BGRA);
	CFTypeRef value = NULL;
	CFDictionaryRef supported = NULL;

	expect(VTPixelTransferSessionCreate(NULL, NULL) == kVTParameterErr, "create without a result pointer");
	expect(VTPixelTransferSessionCreate(NULL, &s) == noErr && s != NULL, "create");
	if (s == NULL)
		exit(1);
	expect(VTPixelTransferSessionGetTypeID() != 0 && CFGetTypeID(s) == VTPixelTransferSessionGetTypeID(), "type of the session");
	expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr, "transfer");
	expect(VTPixelTransferSessionTransferImage(other, a, a) == noErr, "transfer to itself");
	VTPixelTransferSessionInvalidate(s);
	VTPixelTransferSessionInvalidate(s);
	VTPixelTransferSessionInvalidate(NULL);
	expect(VTPixelTransferSessionTransferImage(s, a, b) == kVTInvalidSessionErr, "transfer after invalidation");
	expect(VTSessionSetProperty(s, kVTPixelTransferPropertyKey_ScalingMode, kVTScalingMode_Trim) == kVTInvalidSessionErr, "set after invalidation");
	expect(VTSessionCopyProperty(s, kVTPixelTransferPropertyKey_ScalingMode, NULL, &value) == kVTInvalidSessionErr, "copy after invalidation");
	expect(VTSessionCopySupportedPropertyDictionary(s, &supported) == kVTInvalidSessionErr, "supported properties after invalidation");
	CFRelease(s);
	CFRelease(other);
	CVPixelBufferRelease(a);
	CVPixelBufferRelease(b);
}

static void test_properties(void)
{
	const CFStringRef keys[] = { kVTPixelTransferPropertyKey_ScalingMode, kVTPixelTransferPropertyKey_DownsamplingMode,
		kVTPixelTransferPropertyKey_DestinationColorPrimaries, kVTPixelTransferPropertyKey_DestinationTransferFunction,
		kVTPixelTransferPropertyKey_DestinationYCbCrMatrix, kVTPixelTransferPropertyKey_DestinationCleanAperture,
		kVTPixelTransferPropertyKey_DestinationPixelAspectRatio, kVTPixelTransferPropertyKey_RealTime };
	CFDictionaryRef clean = aperture(8, 8, 0, 0), square = aspect(1, 1), supported = NULL;
	const CFTypeRef values[] = { kVTScalingMode_Letterbox, kVTDownsamplingMode_Average, kCVImageBufferColorPrimaries_ITU_R_709_2,
		kCVImageBufferTransferFunction_ITU_R_709_2, kCVImageBufferYCbCrMatrix_ITU_R_601_4, clean, square, kCFBooleanTrue };
	VTPixelTransferSessionRef s = session(NULL, NULL);
	CFTypeRef value;
	char what[100];

	expect(VTSessionCopySupportedPropertyDictionary(s, &supported) == noErr && supported != NULL, "supported properties");
	for (int i = 0; i < 8; i++) {
		snprintf(what, sizeof(what), "property %d", i);
		value = kCFBooleanFalse;
		expect(VTSessionCopyProperty(s, keys[i], NULL, &value) == noErr && value == NULL, what); // not set
		expect(VTSessionSetProperty(s, keys[i], values[i]) == noErr, what);
		expect(VTSessionCopyProperty(s, keys[i], NULL, &value) == noErr && value && CFEqual(value, values[i]), what);
		if (value)
			CFRelease(value);
		expect(VTSessionSetProperty(s, keys[i], NULL) == noErr, what);
		expect(VTSessionCopyProperty(s, keys[i], NULL, &value) == noErr && value == NULL, what);
		if (i < 7) // QUIRK: RealTime can be set, but macOS does not list it.
			expect(supported && CFDictionaryContainsKey(supported, keys[i]), what);
	}
	expect(VTSessionSetProperty(s, kVTPixelTransferPropertyKey_DestinationYCbCrMatrix, kCFBooleanTrue) == kVTParameterErr, "a matrix that is no string");
	expect(VTSessionSetProperty(s, kVTPixelTransferPropertyKey_RealTime, CFSTR("yes")) == kVTParameterErr, "RealTime that is no boolean");
	expect(VTSessionSetProperty(s, CFSTR("Nonsense"), kCFBooleanTrue) == kVTPropertyNotSupportedErr, "set an unknown property");
	expect(VTSessionCopyProperty(s, CFSTR("Nonsense"), NULL, &value) == kVTPropertyNotSupportedErr, "copy an unknown property");
	expect(VTSessionSetProperty(s, kVTCompressionPropertyKey_AverageBitRate, square) == kVTPropertyNotSupportedErr, "a property of other sessions");
	expect(VTSessionSetProperty(s, NULL, kCFBooleanTrue) == kVTParameterErr, "set without a key");
	expect(VTSessionCopyProperty(s, kVTPixelTransferPropertyKey_ScalingMode, NULL, NULL) == kVTParameterErr, "copy without a result pointer");
	expect(VTSessionSetProperties(s, NULL) == kVTParameterErr, "set properties without a dictionary");

	const void *mixedKeys[] = { CFSTR("Nonsense"), kVTPixelTransferPropertyKey_ScalingMode }, *mixedValues[] = { kCFBooleanTrue, kVTScalingMode_Trim };
	CFDictionaryRef mixed = CFDictionaryCreate(NULL, mixedKeys, mixedValues, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	expect(VTSessionSetProperties(s, mixed) == kVTPropertyNotSupportedErr, "properties with an unknown one");
	expect(VTSessionCopyProperty(s, kVTPixelTransferPropertyKey_ScalingMode, NULL, &value) == noErr && value && CFEqual(value, kVTScalingMode_Trim), "the known one is set");
	if (value)
		CFRelease(value);
	CFRelease(mixed);
	if (supported)
		CFRelease(supported);
	CFRelease(clean);
	CFRelease(square);
	CFRelease(s);
}

static void test_formats(void)
{
	static const OSType formats[] = { BGRA, FULL, VIDEO };
	static const int sizes[][4] = { { 64, 48, 64, 48 }, { 64, 48, 32, 32 }, { 32, 32, 100, 70 }, { 33, 17, 21, 35 }, { 17, 9, 5, 7 },
		{ 200, 4, 7, 40 }, { 1920, 1080, 944, 532 }, { 640, 480, 640, 480 } };
	char what[100];

	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			VTPixelTransferSessionRef s = session(NULL, NULL); // one session for all sizes
			for (size_t k = 0; k < sizeof(sizes) / sizeof(*sizes); k++) {
				CVPixelBufferRef a = create(sizes[k][0], sizes[k][1], formats[i]), b = create(sizes[k][2], sizes[k][3], formats[j]);
				fill(a, color(formats[i])[0], color(formats[i])[1], color(formats[i])[2]);
				if (i)
					attach(a, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2);
				snprintf(what, sizeof(what), "%dx%d %s to %dx%d %s", sizes[k][0], sizes[k][1], name(formats[i]), sizes[k][2], sizes[k][3], name(formats[j]));
				expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr, what);
				expect(everywhere(b, color(formats[j])), what);
				if (j == 0) {
					int got[4];
					pixel(b, 1, 1, got);
					expect(got[3] == 255, "opaque");
				}
				CVPixelBufferRelease(a);
				CVPixelBufferRelease(b);
			}
			CFRelease(s);
		}
	}

	// Another format is converted or refused, but there is no success without a picture.
	CVPixelBufferRef a = create(32, 32, BGRA), b = NULL;
	fill(a, 40, 90, 200);
	if (CVPixelBufferCreate(NULL, 32, 32, kCVPixelFormatType_24RGB, NULL, &b) == kCVReturnSuccess) {
		VTPixelTransferSessionRef s = session(NULL, NULL);
		OSStatus status = VTPixelTransferSessionTransferImage(s, a, b);
		CVPixelBufferLockBaseAddress(b, kCVPixelBufferLock_ReadOnly);
		const uint8_t *p = CVPixelBufferGetBaseAddress(b);
		expect(status == noErr ? abs(p[0] - 200) <= TOLERANCE && abs(p[2] - 40) <= TOLERANCE : status == kVTPixelTransferNotSupportedErr, "24RGB");
		CVPixelBufferUnlockBaseAddress(b, kCVPixelBufferLock_ReadOnly);
		CVPixelBufferRelease(b);
		CFRelease(s);
	}
	CVPixelBufferRelease(a);
}

// Memory of the caller without room behind the rows: nothing behind them is written.
static void test_tight_memory(void)
{
	enum { width = 34, height = 18, guard = 256 };
	VTPixelTransferSessionRef s = session(NULL, NULL);
	size_t luma = width * height, chroma = (width + 1) / 2 * 2 * ((height + 1) / 2), bytes = width * height * 4;
	uint8_t *rgb = malloc(bytes + guard), *yuv = malloc(luma + guard + chroma + guard);
	CVPixelBufferRef a = create(40, 30, BGRA), b = NULL, c = NULL;
	void *planes[] = { yuv, yuv + luma + guard };
	size_t widths[] = { width, (width + 1) / 2 }, heights[] = { height, (height + 1) / 2 }, rows[] = { width, (width + 1) / 2 * 2 };

	fill(a, 40, 90, 200);
	memset(rgb, 0xa5, bytes + guard);
	memset(yuv, 0xa5, luma + guard + chroma + guard);
	expect(CVPixelBufferCreateWithBytes(NULL, width, height, BGRA, rgb, width * 4, NULL, NULL, NULL, &b) == kCVReturnSuccess, "BGRA memory");
	expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr && everywhere(b, color(BGRA)), "to BGRA memory");
	// Darling cannot make such a buffer yet.
	if (CVPixelBufferCreateWithPlanarBytes(NULL, width, height, FULL, NULL, 0, 2, planes, widths, heights, rows, NULL, NULL, NULL, &c) == kCVReturnSuccess) {
		expect(VTPixelTransferSessionTransferImage(s, b, c) == noErr && everywhere(c, color(FULL)), "BGRA memory to 4:2:0 memory");
		fill(a, 0, 0, 0);
		expect(VTPixelTransferSessionTransferImage(s, c, a) == noErr && everywhere(a, color(BGRA)), "from 4:2:0 memory");
	} else {
		printf("SKIP: 4:2:0 memory of the caller\n");
	}
	int clean = 1;
	for (int i = 0; i < guard; i++)
		clean &= rgb[bytes + i] == 0xa5 && yuv[luma + i] == 0xa5 && yuv[luma + guard + chroma + i] == 0xa5;
	expect(clean, "nothing is written behind the planes");
	CVPixelBufferRelease(a);
	CVPixelBufferRelease(b);
	CVPixelBufferRelease(c);
	free(rgb);
	free(yuv);
	CFRelease(s);
}

static void test_matrix(void)
{
	const CFStringRef matrices[] = { kCVImageBufferYCbCrMatrix_ITU_R_601_4, kCVImageBufferYCbCrMatrix_ITU_R_709_2, kCVImageBufferYCbCrMatrix_ITU_R_2020 };
	static const int full[][3] = { { 117, 85, 187 }, { 109, 91, 185 }, { 115, 88, 185 } }, bgra[] = { 40, 90, 200 };
	static const int black[] = { 0, 128, 128 }, white[] = { 255, 128, 128 }, videoBlack[] = { 16, 128, 128 }, videoWhite[] = { 235, 128, 128 };
	CVPixelBufferRef rgb = create(64, 64, BGRA), a = create(64, 64, FULL), b = create(32, 32, FULL), same = create(64, 64, FULL), video = create(64, 64, VIDEO), out = create(32, 32, BGRA);

	fill(rgb, 40, 90, 200);
	for (int i = 0; i < 3; i++) {
		VTPixelTransferSessionRef s = session(kVTPixelTransferPropertyKey_DestinationYCbCrMatrix, matrices[i]);
		CVBufferRemoveAllAttachments(a);
		expect(VTPixelTransferSessionTransferImage(s, rgb, a) == noErr && everywhere(a, full[i]), "BGRA to a matrix");
		expect(has(a, kCVImageBufferYCbCrMatrixKey, matrices[i]), "the matrix is attached");
		expect(VTPixelTransferSessionTransferImage(s, a, out) == noErr && everywhere(out, bgra), "from that matrix back to BGRA");
		expect(has(out, kCVImageBufferYCbCrMatrixKey, matrices[i]), "the matrix of the source stays attached");
		for (int j = 0; j < 3; j++) {
			VTPixelTransferSessionRef t = session(kVTPixelTransferPropertyKey_DestinationYCbCrMatrix, matrices[j]);
			expect(VTPixelTransferSessionTransferImage(t, a, b) == noErr && everywhere(b, full[j]), "from one matrix to another");
			expect(has(b, kCVImageBufferYCbCrMatrixKey, matrices[j]), "the other matrix is attached");
			expect(VTPixelTransferSessionTransferImage(t, a, same) == noErr && everywhere(same, full[j]), "from one matrix to another in the same size");
			CFRelease(t);
		}
		CFRelease(s);
	}

	// QUIRK: without a matrix, RGB is converted with BT.709, and YCbCr is read as BT.601.
	VTPixelTransferSessionRef s = session(NULL, NULL);
	CVBufferRemoveAllAttachments(a);
	expect(VTPixelTransferSessionTransferImage(s, rgb, a) == noErr && everywhere(a, full[1]), "the default is BT.709");
	expect(has(a, kCVImageBufferYCbCrMatrixKey, matrices[1]), "BT.709 is attached");
	CVBufferRemoveAllAttachments(a);
	fill(a, full[0][0], full[0][1], full[0][2]);
	expect(VTPixelTransferSessionTransferImage(s, a, out) == noErr && everywhere(out, bgra), "4:2:0 without a matrix");
	CFRelease(s);
	// A wanted matrix is only attached then.
	s = session(kVTPixelTransferPropertyKey_DestinationYCbCrMatrix, matrices[1]);
	CVBufferRemoveAllAttachments(b);
	expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr && everywhere(b, full[0]) && has(b, kCVImageBufferYCbCrMatrixKey, matrices[1]), "4:2:0 without a matrix to a matrix");
	CFRelease(s);

	s = session(NULL, NULL);
	fill(a, 0, 128, 128);
	expect(VTPixelTransferSessionTransferImage(s, a, video) == noErr && everywhere(video, videoBlack), "black to video range");
	expect(VTPixelTransferSessionTransferImage(s, video, b) == noErr && everywhere(b, black), "black to full range");
	fill(a, 255, 128, 128);
	expect(VTPixelTransferSessionTransferImage(s, a, video) == noErr && everywhere(video, videoWhite), "white to video range");
	expect(VTPixelTransferSessionTransferImage(s, video, b) == noErr && everywhere(b, white), "white to full range");
	CFRelease(s);
	CVPixelBufferRelease(rgb);
	CVPixelBufferRelease(a);
	CVPixelBufferRelease(b);
	CVPixelBufferRelease(same);
	CVPixelBufferRelease(video);
	CVPixelBufferRelease(out);
}

// Every second column is white: half the size is gray, not a choice of columns. Alpha is scaled as well.
static void test_filter(void)
{
	VTPixelTransferSessionRef s = session(NULL, NULL);
	CVPixelBufferRef a = create(128, 64, BGRA), b = create(64, 64, BGRA);
	int got[4];

	CVPixelBufferLockBaseAddress(a, 0);
	for (int y = 0; y < 64; y++) {
		uint32_t *row = (uint32_t *)((char *)CVPixelBufferGetBaseAddress(a) + y * CVPixelBufferGetBytesPerRow(a));
		for (int x = 0; x < 128; x++)
			row[x] = x & 1 ? 0xffffffff : 0;
	}
	CVPixelBufferUnlockBaseAddress(a, 0);
	expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr, "stripes");
	pixel(b, 32, 32, got);
	expect(abs(got[0] - 128) < 8 && abs(got[2] - 128) < 8 && abs(got[3] - 128) < 8, "stripes are averaged");
	CVPixelBufferRelease(a);
	CVPixelBufferRelease(b);
	CFRelease(s);
}

// The source has 64 x 48 pixels, a red border of 8 pixels and a white field. Finds the white and the coloured part along
// the row and the column in the middle of the destination.
static void look(CVPixelBufferRef buffer, int vertical, int out[4])
{
	int size = (int)(vertical ? CVPixelBufferGetHeight(buffer) : CVPixelBufferGetWidth(buffer)), other = (int)(vertical ? CVPixelBufferGetWidth(buffer) : CVPixelBufferGetHeight(buffer));
	int isRGB = CVPixelBufferGetPlaneCount(buffer) == 0;
	out[0] = out[1] = out[2] = out[3] = -1;
	for (int i = 0; i < size; i++) {
		int p[4];
		pixel(buffer, vertical ? other / 2 : i, vertical ? i : other / 2, p);
		int white = isRGB ? p[0] > 128 && p[2] > 128 : p[0] > 160, colored = isRGB ? p[2] > 128 : p[0] > 40;
		if (white && out[0] < 0)
			out[0] = i;
		if (white)
			out[1] = i + 1;
		if (colored && out[2] < 0)
			out[2] = i;
		if (colored)
			out[3] = i + 1;
	}
}

typedef struct {
	const char *what;
	CFStringRef mode;
	int width, height;
	CFDictionaryRef sourceAperture, sourceAspect, aperture, aspect;
	int row[4], column[4]; // white from, to, picture from, to
	CFDictionaryRef wantAperture, wantAspect;
} Geometry;

static void test_scaling_modes(void)
{
	static const OSType formats[] = { BGRA, FULL, VIDEO };
	CFStringRef crop = kVTScalingMode_CropSourceToCleanAperture, letterbox = kVTScalingMode_Letterbox, trim = kVTScalingMode_Trim, normal = kVTScalingMode_Normal;
	CFDictionaryRef field = aperture(48, 32, 0, 0), square = aspect(1, 1), wide = aspect(2, 1), tall = aspect(1, 2), up = aperture(64, 64, 8, -8), centre = aperture(64, 64, 0, 0);
	CFDictionaryRef moved = aperture(48, 32, 8, 4), scaledField = aperture(72, 64, 0, 0), scaledMoved = aperture(72, 64, 12, 8), scaledWide = aspect(8, 3);
	const Geometry cases[] = {
		{ "default", NULL, 64, 96, NULL, NULL, NULL, NULL, { 8, 56, 0, 64 }, { 16, 80, 0, 96 }, NULL, NULL },
		{ "Letterbox", letterbox, 64, 96, NULL, NULL, NULL, NULL, { 8, 56, 0, 64 }, { 32, 64, 24, 72 }, NULL, NULL },
		{ "Trim", trim, 64, 96, NULL, NULL, NULL, NULL, { 0, 64, 0, 64 }, { 16, 80, 0, 96 }, NULL, NULL },
		{ "Crop", crop, 64, 96, NULL, NULL, NULL, NULL, { 8, 56, 0, 64 }, { 16, 80, 0, 96 }, NULL, NULL },
		{ "Normal, source aperture", normal, 96, 96, field, NULL, NULL, NULL, { 12, 84, 0, 96 }, { 16, 80, 0, 96 }, scaledField, NULL },
		{ "Normal, moved source aperture", normal, 96, 96, moved, NULL, NULL, NULL, { 12, 84, 0, 96 }, { 16, 80, 0, 96 }, scaledMoved, NULL },
		{ "Crop, source aperture", crop, 96, 96, field, NULL, NULL, NULL, { 0, 96, 0, 96 }, { 0, 96, 0, 96 }, NULL, NULL },
		{ "Crop, moved source aperture", crop, 96, 96, moved, NULL, NULL, NULL, { 0, 80, 0, 96 }, { 0, 84, 0, 96 }, NULL, NULL },
		{ "Letterbox, source aperture", letterbox, 96, 96, field, NULL, NULL, NULL, { 0, 96, 0, 96 }, { 16, 80, 16, 80 }, NULL, NULL },
		{ "Normal, destination aperture", normal, 96, 96, NULL, NULL, up, NULL, { 12, 84, 0, 96 }, { 16, 80, 0, 96 }, NULL, NULL },
		{ "Crop, destination aperture", crop, 96, 96, NULL, NULL, up, NULL, { 32, 80, 24, 88 }, { 19, 61, 8, 72 }, up, NULL },
		{ "Letterbox, destination aperture", letterbox, 96, 96, NULL, NULL, centre, NULL, { 24, 72, 16, 80 }, { 32, 64, 24, 72 }, centre, NULL },
		{ "Normal, source aspect", normal, 96, 96, NULL, wide, NULL, NULL, { 12, 84, 0, 96 }, { 16, 80, 0, 96 }, NULL, scaledWide },
		{ "Letterbox, source aspect", letterbox, 128, 96, NULL, wide, NULL, NULL, { 16, 112, 0, 128 }, { 16, 80, 0, 96 }, NULL, wide },
		{ "Letterbox, both aspects", letterbox, 128, 96, NULL, wide, NULL, square, { 16, 112, 0, 128 }, { 32, 64, 24, 72 }, NULL, square },
		{ "Letterbox, destination aspect", letterbox, 96, 96, NULL, NULL, NULL, tall, { 12, 84, 0, 96 }, { 36, 60, 30, 66 }, NULL, tall },
		{ "Trim, both aspects", trim, 128, 96, NULL, wide, NULL, square, { 0, 128, 0, 128 }, { 16, 80, 0, 96 }, NULL, square },
		{ "Crop, source aspect", crop, 128, 96, NULL, wide, NULL, NULL, { 16, 112, 0, 128 }, { 16, 80, 0, 96 }, NULL, NULL },
		{ "Crop, destination aspect", crop, 128, 96, NULL, wide, NULL, tall, { 16, 112, 0, 128 }, { 16, 80, 0, 96 }, NULL, tall },
	};
	char what[160];

	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
		for (int j = 0; j < 3; j++) {
			const Geometry *g = &cases[i];
			VTPixelTransferSessionRef s = session(NULL, NULL);
			CVPixelBufferRef a = create(64, 48, BGRA), b = create(g->width, g->height, formats[j]);
			CVPixelBufferLockBaseAddress(a, 0);
			for (int y = 0; y < 48; y++) {
				uint32_t *row = (uint32_t *)((char *)CVPixelBufferGetBaseAddress(a) + y * CVPixelBufferGetBytesPerRow(a));
				for (int x = 0; x < 64; x++)
					row[x] = x >= 8 && x < 56 && y >= 8 && y < 40 ? 0xffffffff : 0xffff0000;
			}
			CVPixelBufferUnlockBaseAddress(a, 0);
			fill(b, 200, 200, 200); // all of it is written
			if (g->sourceAperture)
				attach(a, kCVImageBufferCleanApertureKey, g->sourceAperture);
			if (g->sourceAspect)
				attach(a, kCVImageBufferPixelAspectRatioKey, g->sourceAspect);
			VTSessionSetProperty(s, kVTPixelTransferPropertyKey_ScalingMode, g->mode);
			VTSessionSetProperty(s, kVTPixelTransferPropertyKey_DestinationCleanAperture, g->aperture);
			VTSessionSetProperty(s, kVTPixelTransferPropertyKey_DestinationPixelAspectRatio, g->aspect);
			snprintf(what, sizeof(what), "%s, %s", g->what, name(formats[j]));
			expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr, what);
			int row[4], column[4], ok = 1;
			look(b, 0, row);
			look(b, 1, column);
			for (int k = 0; k < 4; k++)
				ok &= abs(row[k] - g->row[k]) <= 1 && abs(column[k] - g->column[k]) <= 1;
			if (!ok)
				printf("  row %d %d %d %d column %d %d %d %d\n", row[0], row[1], row[2], row[3], column[0], column[1], column[2], column[3]);
			expect(ok, what);
			if (g->column[2] > 0) {
				static const int black[] = { 0, 0, 0 }, full[] = { 0, 128, 128 }, video[] = { 16, 128, 128 };
				expect(is(b, 0, 0, j == 0 ? black : j == 1 ? full : video, 3), "black around the picture");
			}
			expect(has(b, kCVImageBufferCleanApertureKey, g->wantAperture), "clean aperture of the destination");
			expect(has(b, kCVImageBufferPixelAspectRatioKey, g->wantAspect), "pixel aspect ratio of the destination");
			CVPixelBufferRelease(a);
			CVPixelBufferRelease(b);
			CFRelease(s);
		}
	}
	const CFTypeRef all[] = { field, square, wide, tall, up, centre, moved, scaledField, scaledMoved, scaledWide };
	for (size_t i = 0; i < sizeof(all) / sizeof(*all); i++)
		CFRelease(all[i]);
}

static void test_attachments(void)
{
	VTPixelTransferSessionRef s = session(NULL, NULL);
	CVPixelBufferRef a = create(32, 32, FULL), b = create(32, 32, VIDEO), c = create(32, 32, BGRA);

	attach(a, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2);
	attach(a, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_P3_D65);
	CVBufferSetAttachment(a, kCVImageBufferTransferFunctionKey, kCVImageBufferTransferFunction_ITU_R_709_2, kCVAttachmentMode_ShouldNotPropagate);
	attach(a, CFSTR("Mine"), CFSTR("yes"));
	CVBufferSetAttachment(a, CFSTR("Private"), CFSTR("yes"), kCVAttachmentMode_ShouldNotPropagate);
	attach(b, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_601_4);
	attach(b, CFSTR("Old"), CFSTR("old"));
	expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr && VTPixelTransferSessionTransferImage(s, a, c) == noErr, "transfer");
	expect(has(b, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2), "the matrix describes the new image");
	expect(has(b, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_P3_D65), "primaries");
	expect(has(b, kCVImageBufferTransferFunctionKey, kCVImageBufferTransferFunction_ITU_R_709_2), "transfer function");
	expect(has(b, CFSTR("Mine"), CFSTR("yes")), "an unknown attachment is propagated");
	expect(has(b, CFSTR("Private"), NULL), "one that should not propagate is not");
	expect(has(b, CFSTR("Old"), CFSTR("old")), "QUIRK: an old attachment of the destination stays");
	expect(has(b, kCVImageBufferAlphaChannelIsOpaque, NULL) && has(c, kCVImageBufferAlphaChannelIsOpaque, kCFBooleanTrue), "BGRA made of 4:2:0 is marked opaque");
	expect(has(c, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2), "BGRA keeps the name of the matrix");
	CVPixelBufferRelease(a);
	CVPixelBufferRelease(b);
	CVPixelBufferRelease(c);
	CFRelease(s);
}

// The primaries alone, or a source that does not say what it has, change nothing. When both are wanted and differ, the
// colours are converted, or the transfer fails; a success with the old colours under the new names is wrong.
static void test_color_properties(void)
{
	CVPixelBufferRef a = create(32, 32, BGRA), b = create(32, 32, BGRA);
	VTPixelTransferSessionRef s = session(kVTPixelTransferPropertyKey_DestinationColorPrimaries, kCVImageBufferColorPrimaries_P3_D65);
	static const int same[] = { 40, 90, 200 };

	fill(a, 40, 90, 200);
	expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr && everywhere(b, same) && has(b, kCVImageBufferColorPrimariesKey, NULL), "a source without primaries");
	attach(a, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2);
	attach(a, kCVImageBufferTransferFunctionKey, kCVImageBufferTransferFunction_ITU_R_709_2);
	expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr && everywhere(b, same) && has(b, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2), "QUIRK: primaries alone");
	expect(VTSessionSetProperty(s, kVTPixelTransferPropertyKey_DestinationTransferFunction, kCVImageBufferTransferFunction_ITU_R_709_2) == noErr, "set the transfer function");
	OSStatus status = VTPixelTransferSessionTransferImage(s, a, b);
	int got[4];
	pixel(b, 5, 5, got);
	expect(status == noErr ? abs(got[2] - 185) <= TOLERANCE && has(b, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_P3_D65) :
		status == kVTPixelTransferNotSupportedErr, "both, other primaries");
	expect(VTSessionSetProperty(s, kVTPixelTransferPropertyKey_DestinationColorPrimaries, kCVImageBufferColorPrimaries_ITU_R_709_2) == noErr, "set the primaries");
	expect(VTPixelTransferSessionTransferImage(s, a, b) == noErr && everywhere(b, same), "both, those of the source");
	CVPixelBufferRelease(a);
	CVPixelBufferRelease(b);
	CFRelease(s);
}

int main(void)
{
	test_session();
	test_properties();
	test_formats();
	test_tight_memory();
	test_matrix();
	test_filter();
	test_scaling_modes();
	test_attachments();
	test_color_properties();
	printf("%s: %d of %d checks failed\n", failures ? "FAIL" : "PASS", failures, checks);
	return failures != 0;
}
