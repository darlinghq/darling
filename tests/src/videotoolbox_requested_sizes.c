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

	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
