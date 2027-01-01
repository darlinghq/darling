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

// The source image attributes of a compression session and images of another size than the session's: the buffers of the
// session's pool have the size that the attributes ask for, and the encoder scales an image to the size of the session the
// way the pixel transfer properties say. A decompression session does the same with its pictures when the destination
// attributes ask for a size. The expected values were measured on macOS 27.3.
// Build: clang -framework VideoToolbox -framework CoreMedia -framework CoreVideo -framework CoreFoundation
// Prints PASS; exit status 77 means SKIP (no encoder).

#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { sessionWidth = 640, sessionHeight = 360, points = 9 };

static int failures;
static CMSampleBufferRef sample;
static CVPixelBufferRef picture;

static void didEncode(void *refcon, void *frameRefcon, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef buffer)
{
	if (status == noErr && buffer != NULL && sample == NULL)
		sample = (CMSampleBufferRef)CFRetain(buffer);
}

static void didDecode(void *refcon, void *frameRefcon, OSStatus status, VTDecodeInfoFlags flags, CVImageBufferRef image,
	CMTime time, CMTime duration)
{
	if (image != NULL && picture == NULL)
		picture = CVPixelBufferRetain(image);
}

static void setNumber(CFMutableDictionaryRef dictionary, CFStringRef key, int value)
{
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &value);
	CFDictionarySetValue(dictionary, key, number);
	CFRelease(number);
}

// Leaves out a width or height of 0.
static CFDictionaryRef createAttributes(int width, int height)
{
	CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	setNumber(attributes, kCVPixelBufferPixelFormatTypeKey, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);
	if (width)
		setNumber(attributes, kCVPixelBufferWidthKey, width);
	if (height)
		setNumber(attributes, kCVPixelBufferHeightKey, height);
	return attributes;
}

static VTCompressionSessionRef createSession(CFDictionaryRef attributes)
{
	VTCompressionSessionRef session = NULL;
	if (VTCompressionSessionCreate(NULL, sessionWidth, sessionHeight, kCMVideoCodecType_H264, NULL, attributes, NULL, didEncode, NULL, &session) != noErr) {
		printf("SKIP: no H.264 encoder\n");
		exit(77);
	}
	return session;
}

// The brightness grows from 30 to 230, from left to right or from top to bottom.
static void fill(CVPixelBufferRef buffer, Boolean across)
{
	size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer), x, y;
	CVPixelBufferLockBaseAddress(buffer, 0);
	for (y = 0; y < height; y++) {
		unsigned char *row = (unsigned char *)CVPixelBufferGetBaseAddressOfPlane(buffer, 0) + y * CVPixelBufferGetBytesPerRowOfPlane(buffer, 0);
		for (x = 0; x < width; x++)
			row[x] = 30 + (across ? 200 * x / width : 200 * y / height);
	}
	for (y = 0; y < height / 2; y++)
		memset((char *)CVPixelBufferGetBaseAddressOfPlane(buffer, 1) + y * CVPixelBufferGetBytesPerRowOfPlane(buffer, 1), 128, width);
	CVPixelBufferUnlockBaseAddress(buffer, 0);
}

static void testPool(int width, int height, int expectedWidth, int expectedHeight)
{
	CFDictionaryRef attributes = createAttributes(width, height);
	VTCompressionSessionRef session = createSession(attributes);
	CVPixelBufferPoolRef pool = VTCompressionSessionGetPixelBufferPool(session);
	CVPixelBufferRef buffer = NULL;
	if (pool == NULL || CVPixelBufferPoolCreatePixelBuffer(NULL, pool, &buffer) != kCVReturnSuccess) {
		failures++;
		printf("FAIL: attributes %dx%d: no buffer\n", width, height);
	} else {
		int gotWidth = (int)CVPixelBufferGetWidth(buffer), gotHeight = (int)CVPixelBufferGetHeight(buffer);
		if (gotWidth != expectedWidth || gotHeight != expectedHeight) {
			failures++;
			printf("FAIL: attributes %dx%d: the pool gives %dx%d\n", width, height, gotWidth, gotHeight);
		}
		fill(buffer, 1);
		CVPixelBufferRelease(buffer);
	}
	VTCompressionSessionInvalidate(session);
	CFRelease(session);
	CFRelease(attributes);
}

static void setMode(VTSessionRef session, CFStringRef property, CFStringRef mode, const char *name)
{
	const void *key = kVTPixelTransferPropertyKey_ScalingMode, *value = mode;
	if (mode == NULL)
		return;
	CFDictionaryRef properties = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	if (VTSessionSetProperty(session, property, properties) != noErr) {
		failures++;
		printf("FAIL: %s: the scaling mode is refused\n", name);
	}
	CFRelease(properties);
}

// An image of width x height is encoded by a session of 640x360 and decoded to outputWidth x outputHeight, 0 for no wish.
static void testSizes(const char *name, CFStringRef mode, int width, int height, CFStringRef outputMode, int outputWidth,
	int outputHeight, Boolean across, const int *expected)
{
	CFDictionaryRef attributes = createAttributes(width, height);
	VTCompressionSessionRef session = createSession(attributes);
	int wantedWidth = outputWidth ? outputWidth : sessionWidth, wantedHeight = outputHeight ? outputHeight : sessionHeight;
	setMode(session, kVTCompressionPropertyKey_PixelTransferProperties, mode, name);
	CVPixelBufferRef buffer = NULL;
	CVPixelBufferPoolCreatePixelBuffer(NULL, VTCompressionSessionGetPixelBufferPool(session), &buffer);
	if (buffer) {
		fill(buffer, across);
		VTCompressionSessionEncodeFrame(session, buffer, CMTimeMake(0, 30), kCMTimeInvalid, NULL, NULL, NULL);
		VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
		CVPixelBufferRelease(buffer);
	}
	if (sample) {
		CFDictionaryRef wanted = createAttributes(outputWidth, outputHeight);
		VTDecompressionOutputCallbackRecord callback = { didDecode, NULL };
		VTDecompressionSessionRef decoder = NULL;
		if (VTDecompressionSessionCreate(NULL, CMSampleBufferGetFormatDescription(sample), NULL, wanted, &callback, &decoder) == noErr) {
			setMode(decoder, kVTDecompressionPropertyKey_PixelTransferProperties, outputMode, name);
			VTDecompressionSessionDecodeFrame(decoder, sample, 0, NULL, NULL);
			VTDecompressionSessionWaitForAsynchronousFrames(decoder);
			VTDecompressionSessionInvalidate(decoder);
			CFRelease(decoder);
		}
		CFRelease(wanted);
		CFRelease(sample);
		sample = NULL;
	}
	if (picture == NULL || (int)CVPixelBufferGetWidth(picture) != wantedWidth || (int)CVPixelBufferGetHeight(picture) != wantedHeight) {
		failures++;
		printf("FAIL: %s: no picture in the wanted size\n", name);
	} else {
		int got[points], i, bad = 0;
		CVPixelBufferLockBaseAddress(picture, kCVPixelBufferLock_ReadOnly);
		for (i = 0; i < points; i++) {
			int x = across ? (wantedWidth - 1) * i / (points - 1) : wantedWidth / 2;
			int y = across ? wantedHeight / 2 : (wantedHeight - 1) * i / (points - 1);
			got[i] = ((unsigned char *)CVPixelBufferGetBaseAddressOfPlane(picture, 0))[y * CVPixelBufferGetBytesPerRowOfPlane(picture, 0) + x];
			bad += abs(got[i] - expected[i]) > 5;
		}
		CVPixelBufferUnlockBaseAddress(picture, kCVPixelBufferLock_ReadOnly);
		if (bad) {
			failures++;
			printf("FAIL: %s, %dx%d %s:", name, width, height, across ? "across" : "down");
			for (i = 0; i < points; i++)
				printf(" %d/%d", got[i], expected[i]);
			printf("\n");
		}
	}
	if (picture)
		CVPixelBufferRelease(picture);
	picture = NULL;
	VTCompressionSessionInvalidate(session);
	CFRelease(session);
	CFRelease(attributes);
}

static void testScaling(const char *name, CFStringRef mode, int width, int height, Boolean across, const int *expected)
{
	testSizes(name, mode, width, height, NULL, 0, 0, across, expected);
}

static void testDecoding(const char *name, CFStringRef mode, int width, int height, Boolean across, const int *expected)
{
	testSizes(name, NULL, sessionWidth, sessionHeight, mode, width, height, across, expected);
}

typedef struct {
	OSStatus status;
	CMVideoDimensions size;
	int called;
} EncodeResult;

static void didEncodeFormat(void *refcon, void *frameRefcon, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef buffer)
{
	EncodeResult *result = refcon;
	result->called++;
	result->status = status;
	if (buffer)
		result->size = CMVideoFormatDescriptionGetDimensions(CMSampleBufferGetFormatDescription(buffer));
}

// Acceptance and callback status measured by black-box observation on macOS 27.3 (arm64).
static void test_encode_formats_27(void)
{
	static const OSType formats[] = {
		kCVPixelFormatType_32BGRA, kCVPixelFormatType_32ARGB, kCVPixelFormatType_24RGB,
		kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange,
		kCVPixelFormatType_420YpCbCr8Planar, kCVPixelFormatType_420YpCbCr8PlanarFullRange,
		kCVPixelFormatType_422YpCbCr8, kCVPixelFormatType_422YpCbCr8_yuvs,
		kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr10BiPlanarFullRange,
		kCVPixelFormatType_422YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_444YpCbCr8BiPlanarVideoRange,
		kCVPixelFormatType_OneComponent8, kCVPixelFormatType_4444YpCbCrA8,
	};
	const void *key = kCVPixelBufferIOSurfacePropertiesKey;
	const void *empty = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &empty, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(empty);
	for (size_t i = 0; i < sizeof(formats) / sizeof(*formats); i++) {
		CVPixelBufferRef input = NULL;
		if (CVPixelBufferCreate(NULL, 96, 48, formats[i], attributes, &input) != kCVReturnSuccess) {
			printf("FAIL: no buffer for input format %08x\n", (unsigned)formats[i]);
			failures++;
			continue;
		}
		CVPixelBufferLockBaseAddress(input, 0);
		size_t planes = CVPixelBufferGetPlaneCount(input);
		for (size_t p = 0; p < (planes ? planes : 1); p++) {
			void *base = planes ? CVPixelBufferGetBaseAddressOfPlane(input, p) : CVPixelBufferGetBaseAddress(input);
			size_t stride = planes ? CVPixelBufferGetBytesPerRowOfPlane(input, p) : CVPixelBufferGetBytesPerRow(input);
			size_t height = planes ? CVPixelBufferGetHeightOfPlane(input, p) : CVPixelBufferGetHeight(input);
			memset(base, 0x80, stride * height);
		}
		CVPixelBufferUnlockBaseAddress(input, 0);
		EncodeResult result = { 0 };
		VTCompressionSessionRef session = NULL;
		OSStatus status = VTCompressionSessionCreate(NULL, 128, 64, kCMVideoCodecType_H264, NULL, NULL, NULL,
			didEncodeFormat, &result, &session);
		if (status == noErr) {
			status = VTCompressionSessionEncodeFrame(session, input, CMTimeMake(0, 30), kCMTimeInvalid, NULL, NULL, NULL);
			VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
			VTCompressionSessionInvalidate(session);
			CFRelease(session);
		}
		int unsupported = formats[i] == kCVPixelFormatType_4444YpCbCrA8;
		if (status != noErr || result.called != 1 ||
			result.status != (unsupported ? kVTPixelTransferNotSupportedErr : noErr) ||
			result.size.width != (unsupported ? 0 : 128) || result.size.height != (unsupported ? 0 : 64)) {
			printf("FAIL: input format %08x got call %d, %d callbacks, status %d, size %dx%d\n",
				(unsigned)formats[i], (int)status, result.called, (int)result.status, result.size.width, result.size.height);
			failures++;
		}
		CVPixelBufferRelease(input);
	}
	CFRelease(attributes);
}

static CVPixelBufferRef makeColorInput(int width, int height, OSType format, CFStringRef matrix)
{
	const void *key = kCVPixelBufferIOSurfacePropertiesKey;
	const void *empty = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &empty, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(empty);
	CVPixelBufferRef input = NULL;
	CVPixelBufferCreate(NULL, width, height, format, attributes, &input);
	CFRelease(attributes);
	if (!input)
		return NULL;

	CVPixelBufferLockBaseAddress(input, 0);
	if (format == kCVPixelFormatType_32BGRA) {
		uint8_t *base = CVPixelBufferGetBaseAddress(input);
		size_t stride = CVPixelBufferGetBytesPerRow(input);
		for (int y = 0; y < height; y++) {
			uint8_t *p = base + y * stride;
			for (int x = 0; x < width; x++, p += 4) {
				p[0] = 40;
				p[1] = 60;
				p[2] = 200;
				p[3] = 255;
			}
		}
	} else {
		uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(input, 0);
		uint8_t *chroma = CVPixelBufferGetBaseAddressOfPlane(input, 1);
		size_t sy = CVPixelBufferGetBytesPerRowOfPlane(input, 0);
		size_t sc = CVPixelBufferGetBytesPerRowOfPlane(input, 1);
		for (int y = 0; y < height; y++)
			memset(luma + y * sy, 100, width);
		for (int y = 0; y < height / 2; y++) {
			for (int x = 0; x < width; x += 2) {
				chroma[y * sc + x] = 90;
				chroma[y * sc + x + 1] = 180;
			}
		}
	}
	CVPixelBufferUnlockBaseAddress(input, 0);
	if (matrix)
		CVBufferSetAttachment(input, kCVImageBufferYCbCrMatrixKey, matrix, kCVAttachmentMode_ShouldPropagate);
	return input;
}

static VTDecompressionSessionRef colorDecoder(CMSampleBufferRef buffer, OSType format, int width, int height)
{
	VTDecompressionSessionRef decoder = NULL;
	VTDecompressionOutputCallbackRecord callback = { didDecode, NULL };
	CFMutableDictionaryRef wanted = (CFMutableDictionaryRef)createAttributes(width, height);
	setNumber(wanted, kCVPixelBufferPixelFormatTypeKey, format);
	VTDecompressionSessionCreate(NULL, CMSampleBufferGetFormatDescription(buffer), NULL, wanted, &callback, &decoder);
	CFRelease(wanted);
	return decoder;
}

static int readColor(CVPixelBufferRef image, int x, int y, int values[3])
{
	if (!image || CVPixelBufferGetPlaneCount(image) != 2 || CVPixelBufferGetWidth(image) <= (size_t)x ||
		CVPixelBufferGetHeight(image) <= (size_t)y || CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
		return 0;
	const uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(image, 0);
	const uint8_t *chroma = CVPixelBufferGetBaseAddressOfPlane(image, 1);
	size_t sy = CVPixelBufferGetBytesPerRowOfPlane(image, 0);
	size_t sc = CVPixelBufferGetBytesPerRowOfPlane(image, 1);
	values[0] = luma[y * sy + x];
	values[1] = chroma[y / 2 * sc + (x & ~1)];
	values[2] = chroma[y / 2 * sc + (x & ~1) + 1];
	CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	return 1;
}

static void setHighBitRate(VTCompressionSessionRef session)
{
	int rate = 8000000;
	CFNumberRef n = CFNumberCreate(NULL, kCFNumberIntType, &rate);
	VTSessionSetProperty(session, kVTCompressionPropertyKey_AverageBitRate, n);
	VTSessionSetProperty(session, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanFalse);
	VTSessionSetProperty(session, kVTCompressionPropertyKey_RealTime, kCFBooleanTrue);
	CFRelease(n);
}

static int nearColor(const int actual[3], const int expected[3])
{
	for (int i = 0; i < 3; i++)
		if (abs(actual[i] - expected[i]) > 3)
			return 0;
	return 1;
}

static int encodeColorFrame(VTCompressionSessionRef encoder, CVPixelBufferRef input, int index)
{
	return input && VTCompressionSessionEncodeFrame(encoder, input, CMTimeMake(index, 30), CMTimeMake(1, 30),
		NULL, NULL, NULL) == noErr && VTCompressionSessionCompleteFrames(encoder, kCMTimeInvalid) == noErr && sample;
}

// Two frames per case. The tags, extensions and decoded samples were observed on macOS 27.3 (arm64).
static void test_encode_matrix_range_27(void)
{
	enum { video = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, full = kCVPixelFormatType_420YpCbCr8BiPlanarFullRange,
		rgb = kCVPixelFormatType_32BGRA, f601 = 1, f709 = 2 };
	const CFStringRef matrices[] = { NULL, kCVImageBufferYCbCrMatrix_ITU_R_601_4, kCVImageBufferYCbCrMatrix_ITU_R_709_2 };
	static const struct {
		OSType format, attribute;
		int first, second, matrix, range;
		int values[3];
	} cases[] = {
		{ video, 0, 0, 0, 0, -1, { 100, 91, 180 } },
		{ video, 0, f601, f601, 0, -1, { 100, 91, 180 } },
		{ video, 0, f709, f709, 0, -1, { 100, 91, 180 } },
		{ video, 0, f601, f709, 0, -1, { 100, 91, 180 } },
		{ video, 0, 0, f601, 0, -1, { 100, 91, 180 } },
		{ video, 0, f601, f601, f709, 0, { 94, 96, 178 } },
		{ video, 0, 0, 0, f709, 0, { 100, 91, 180 } },
		{ video, 0, 0, 0, f601, 0, { 100, 91, 180 } },
		{ video, 0, f709, f709, f601, 0, { 106, 86, 182 } },
		{ full, 0, 0, 0, 0, 1, { 100, 91, 180 } },
		{ full, 0, f601, f601, 0, 1, { 100, 91, 180 } },
		{ full, video, 0, 0, 0, 1, { 100, 91, 180 } },
		{ full, full, 0, 0, 0, 1, { 100, 91, 180 } },
		{ video, full, 0, 0, 0, -1, { 100, 91, 180 } },
		{ rgb, 0, 0, 0, 0, -1, { 92, 105, 191 } },
		{ rgb, 0, 0, 0, f601, 0, { 92, 105, 191 } },
		{ rgb, full, 0, 0, 0, 1, { 88, 102, 200 } },
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
		CFMutableDictionaryRef attributes = NULL;
		if (cases[i].attribute) {
			attributes = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
			setNumber(attributes, kCVPixelBufferPixelFormatTypeKey, cases[i].attribute);
		}
		VTCompressionSessionRef encoder = NULL;
		OSStatus status = VTCompressionSessionCreate(NULL, 128, 64, kCMVideoCodecType_H264, NULL,
			attributes, NULL, didEncode, NULL, &encoder);
		if (attributes)
			CFRelease(attributes);
		if (status != noErr) {
			printf("FAIL: matrix/range case %zu, encoder status %d\n", i, (int)status);
			failures++;
			continue;
		}
		setHighBitRate(encoder);
		CFStringRef wantedMatrix = matrices[cases[i].matrix];
		if (wantedMatrix)
			VTSessionSetProperty(encoder, kVTCompressionPropertyKey_YCbCrMatrix, wantedMatrix);
		if (cases[i].attribute && VTCompressionSessionPrepareToEncodeFrames(encoder) != noErr) {
			printf("FAIL: matrix/range case %zu, preparing the encoder\n", i);
			failures++;
		}
		VTDecompressionSessionRef decoder = NULL;
		for (int frame = 0; frame < 2; frame++) {
			CFStringRef tag = matrices[frame ? cases[i].second : cases[i].first];
			CVPixelBufferRef input = makeColorInput(128, 64, cases[i].format, tag);
			int ok = encodeColorFrame(encoder, input, frame);
			if (input)
				CVPixelBufferRelease(input);
			int values[3] = { -1, -1, -1 };
			if (ok) {
				CMFormatDescriptionRef fd = CMSampleBufferGetFormatDescription(sample);
				CFTypeRef matrix = CMFormatDescriptionGetExtension(fd, kCVImageBufferYCbCrMatrixKey);
				CFTypeRef range = CMFormatDescriptionGetExtension(fd, kCMFormatDescriptionExtension_FullRangeVideo);
				CFTypeRef wantedRange = cases[i].range < 0 ? NULL : cases[i].range ? kCFBooleanTrue : kCFBooleanFalse;
				ok = (wantedMatrix ? matrix && CFEqual(matrix, wantedMatrix) : !matrix) && range == wantedRange;
				if (!decoder)
					decoder = colorDecoder(sample, cases[i].range == 1 ? full : video, 0, 0);
				int decoded = decoder && VTDecompressionSessionDecodeFrame(decoder, sample, 0, NULL, NULL) == noErr &&
					VTDecompressionSessionWaitForAsynchronousFrames(decoder) == noErr && readColor(picture, 64, 32, values);
				// For RGB with a named matrix, Darling converts with that matrix. The probe on macOS still used BT.709.
				static const int rgb601[] = { 102, 100, 191 };
				ok = ok && decoded && (nearColor(values, cases[i].values) ||
					(cases[i].format == rgb && cases[i].matrix == f601 && nearColor(values, rgb601)));
			}
			if (!ok) {
				printf("FAIL: matrix/range case %zu frame %d, samples %d %d %d\n", i, frame, values[0], values[1], values[2]);
				failures++;
			}
			if (sample)
				CFRelease(sample);
			if (picture)
				CVPixelBufferRelease(picture);
			sample = NULL;
			picture = NULL;
		}
		if (decoder) {
			VTDecompressionSessionInvalidate(decoder);
			CFRelease(decoder);
		}
		VTCompressionSessionInvalidate(encoder);
		CFRelease(encoder);
	}
}

static void test_transfer_properties_change(void)
{
	OSType video = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	VTCompressionSessionRef encoder = NULL;
	if (VTCompressionSessionCreate(NULL, 128, 128, kCMVideoCodecType_H264, NULL, NULL, NULL,
		didEncode, NULL, &encoder) != noErr) {
		failures++;
		return;
	}
	setHighBitRate(encoder);
	CVPixelBufferRef input = makeColorInput(128, 64, video, NULL);
	VTDecompressionSessionRef decoder = NULL;
	for (int i = 0; i < 2; i++) {
		if (i)
			setMode(encoder, kVTCompressionPropertyKey_PixelTransferProperties, kVTScalingMode_Letterbox, "encoder mode change");
		int ok = encodeColorFrame(encoder, input, i);
		if (ok && !decoder)
			decoder = colorDecoder(sample, video, 0, 0);
		int values[3] = { -1, -1, -1 };
		if (!ok || !decoder || VTDecompressionSessionDecodeFrame(decoder, sample, 0, NULL, NULL) != noErr ||
			VTDecompressionSessionWaitForAsynchronousFrames(decoder) != noErr ||
			!readColor(picture, 64, 8, values) || abs(values[0] - (i ? 16 : 100)) > 3) {
			printf("FAIL: encoder mode change frame %d gave luma %d\n", i, values[0]);
			failures++;
		}
		if (sample)
			CFRelease(sample);
		if (picture)
			CVPixelBufferRelease(picture);
		sample = NULL;
		picture = NULL;
	}
	if (decoder) {
		VTDecompressionSessionInvalidate(decoder);
		CFRelease(decoder);
	}
	if (input)
		CVPixelBufferRelease(input);
	VTCompressionSessionInvalidate(encoder);
	CFRelease(encoder);
}

int main(void)
{
	static const int whole[points] = { 30, 55, 79, 104, 129, 154, 179, 204, 229 };
	static const int bars[points] = { 16, 16, 62, 95, 129, 162, 195, 229, 16 };
	static const int barsDown[points] = { 16, 16, 53, 90, 128, 166, 204, 16, 16 };
	static const int cut[points] = { 56, 74, 91, 110, 129, 148, 167, 186, 203 };
	static const int cutAcross[points] = { 63, 79, 96, 113, 128, 146, 162, 179, 196 };

	testPool(0, 0, 640, 360);
	testPool(640, 360, 640, 360);
	testPool(1280, 720, 1280, 720);
	testPool(320, 180, 320, 180);
	testPool(640, 480, 640, 480);
	testPool(1280, 0, 1280, 360);
	testPool(0, 720, 640, 720);
	testPool(641, 361, 641, 361);

	testScaling("no mode", NULL, 640, 480, 0, whole);
	testScaling("no mode", NULL, 640, 480, 1, whole);
	testScaling("no mode", NULL, 1280, 720, 0, whole);
	testScaling("normal", kVTScalingMode_Normal, 640, 480, 0, whole);
	testScaling("letterbox", kVTScalingMode_Letterbox, 640, 480, 0, whole);
	testScaling("letterbox", kVTScalingMode_Letterbox, 640, 480, 1, bars);
	testScaling("letterbox", kVTScalingMode_Letterbox, 1280, 480, 0, barsDown);
	testScaling("trim", kVTScalingMode_Trim, 640, 480, 0, cut);
	testScaling("trim", kVTScalingMode_Trim, 640, 480, 1, whole);
	testScaling("trim", kVTScalingMode_Trim, 1280, 480, 1, cutAcross);
	testScaling("trim", kVTScalingMode_Trim, 1280, 720, 1, whole);
	testScaling("trim", kVTScalingMode_Trim, 320, 240, 0, cut);

	testDecoding("decoder, no mode", NULL, 1280, 720, 0, whole);
	testDecoding("decoder, no mode", NULL, 320, 180, 1, whole);
	testDecoding("decoder, no mode", NULL, 640, 480, 0, whole);
	testDecoding("decoder, no mode", NULL, 320, 0, 0, whole);
	testDecoding("decoder, no mode", NULL, 0, 180, 1, whole);
	testDecoding("decoder, normal", kVTScalingMode_Normal, 640, 480, 0, whole);
	testDecoding("decoder, letterbox", kVTScalingMode_Letterbox, 640, 480, 0, bars);
	testDecoding("decoder, letterbox", kVTScalingMode_Letterbox, 640, 480, 1, whole);
	testDecoding("decoder, trim", kVTScalingMode_Trim, 640, 480, 0, whole);
	testDecoding("decoder, trim", kVTScalingMode_Trim, 640, 480, 1, cut);

	test_encode_formats_27();
	test_encode_matrix_range_27();
	test_transfer_properties_change();

	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
