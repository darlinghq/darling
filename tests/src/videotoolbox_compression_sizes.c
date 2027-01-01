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

// Encoding pictures of unusual sizes: a session that exists gives a picture for each frame, also when a hardware encoder is
// allowed but does not take the size, and the pictures have the size that the session announces. A session that cannot
// encode fails to be created. Passes on macOS 26.7.3.
// Build: clang -framework VideoToolbox -framework CoreMedia -framework CoreVideo -framework CoreFoundation
// Prints PASS; exit status 77 means SKIP (no encoder).

#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { frameCount = 6 };

static int failures;
static int encoded, encodeErrors, decoded, wrong;
static CMSampleBufferRef samples[frameCount];
static CMVideoDimensions expected;

static void expect(Boolean ok, const char *session, const char *what)
{
	if (!ok) {
		failures++;
		printf("FAIL: %s: %s\n", session, what);
	}
}

static int lumaOfFrame(int frame)
{
	return 40 + 30 * frame;
}

static void didEncode(void *refcon, void *frameRefcon, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef sample)
{
	if (status != noErr || sample == NULL)
		encodeErrors++;
	else if (encoded < frameCount)
		samples[encoded++] = (CMSampleBufferRef)CFRetain(sample);
}

static void didDecode(void *refcon, void *frameRefcon, OSStatus status, VTDecodeInfoFlags flags, CVImageBufferRef image,
	CMTime time, CMTime duration)
{
	if (status != noErr || image == NULL) {
		wrong++;
		return;
	}
	decoded++;
	CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	int luma = *(const uint8_t *)CVPixelBufferGetBaseAddressOfPlane(image, 0);
	CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	if ((int)CVPixelBufferGetWidth(image) != expected.width || (int)CVPixelBufferGetHeight(image) != expected.height
		|| abs(luma - lumaOfFrame((int)time.value)) > 6)
		wrong++;
}

static CVPixelBufferRef createFrame(int width, int height, int frame)
{
	CVPixelBufferRef buffer = NULL;
	CVPixelBufferCreate(NULL, width, height, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &buffer);
	CVPixelBufferLockBaseAddress(buffer, 0);
	for (int plane = 0; plane < 2; plane++)
		memset(CVPixelBufferGetBaseAddressOfPlane(buffer, plane), plane == 0 ? lumaOfFrame(frame) : 128,
			CVPixelBufferGetBytesPerRowOfPlane(buffer, plane) * CVPixelBufferGetHeightOfPlane(buffer, plane));
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	return buffer;
}

static void decode(const char *name)
{
	VTDecompressionOutputCallbackRecord callback = { didDecode, NULL };
	VTDecompressionSessionRef session = NULL;
	OSStatus status = VTDecompressionSessionCreate(NULL, CMSampleBufferGetFormatDescription(samples[0]), NULL, NULL,
		&callback, &session);
	expect(status == noErr, name, "a decoder");
	if (status != noErr)
		return;
	for (int i = 0; i < encoded; i++)
		VTDecompressionSessionDecodeFrame(session, samples[i], 0, NULL, NULL);
	VTDecompressionSessionWaitForAsynchronousFrames(session);
	VTDecompressionSessionInvalidate(session);
	CFRelease(session);
	expect(decoded == frameCount && wrong == 0, name, "the decoded pictures");
}

// key is what the encoder specification turns on, or NULL. Whether the session exists.
static Boolean encode(CMVideoCodecType codec, int width, int height, CFStringRef key, Boolean mayFail)
{
	char name[100];
	snprintf(name, sizeof(name), "%s %dx%d%s", codec == kCMVideoCodecType_H264 ? "H.264" : "HEVC", width, height,
		key == NULL ? "" : mayFail ? ", hardware required" : ", hardware allowed");
	encoded = encodeErrors = decoded = wrong = 0;
	expected = (CMVideoDimensions){ width, height };

	CFDictionaryRef specification = key == NULL ? NULL : CFDictionaryCreate(NULL, (const void **)&key,
		(const void **)&kCFBooleanTrue, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	VTCompressionSessionRef session = NULL;
	OSStatus status = VTCompressionSessionCreate(NULL, width, height, codec, specification, NULL, NULL, didEncode, NULL,
		&session);
	if (specification != NULL)
		CFRelease(specification);
	if (status != noErr) {
		expect(mayFail, name, "a session");
		return false;
	}
	VTSessionSetProperty(session, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanFalse);
	expect(VTCompressionSessionPrepareToEncodeFrames(session) == noErr, name, "the session can encode");
	for (int i = 0; i < frameCount; i++) {
		CVPixelBufferRef frame = createFrame(width, height, i);
		expect(VTCompressionSessionEncodeFrame(session, frame, CMTimeMake(i, 30), kCMTimeInvalid, NULL, NULL, NULL) == noErr,
			name, "a frame is taken");
		CVPixelBufferRelease(frame);
	}
	VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
	VTCompressionSessionInvalidate(session);
	CFRelease(session);

	expect(encoded == frameCount && encodeErrors == 0, name, "a picture for each frame");
	if (encoded > 0) {
		CMVideoDimensions size = CMVideoFormatDescriptionGetDimensions(CMSampleBufferGetFormatDescription(samples[0]));
		expect(size.width == expected.width && size.height == expected.height, name, "the announced size");
		decode(name);
	}
	for (int i = 0; i < encoded; i++)
		CFRelease(samples[i]);
	return true;
}

int main(void)
{
	VTCompressionSessionRef session = NULL;
	if (VTCompressionSessionCreate(NULL, 640, 480, kCMVideoCodecType_H264, NULL, NULL, NULL, didEncode, NULL, &session)
		!= noErr) {
		printf("SKIP: no encoder\n");
		return 77;
	}
	VTCompressionSessionInvalidate(session);
	CFRelease(session);

	static const int sizes[][2] = { { 2, 2 }, { 4, 4 }, { 16, 2 }, { 2, 16 }, { 16, 16 }, { 64, 64 },
		{ 146, 50 }, { 320, 240 } };
	CFStringRef const allowed = kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder;
	CFStringRef const required = kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder;
	for (size_t i = 0; i < sizeof(sizes) / sizeof(*sizes); i++) {
		int width = sizes[i][0], height = sizes[i][1];
		encode(kCMVideoCodecType_H264, width, height, NULL, false);
		encode(kCMVideoCodecType_H264, width, height, allowed, false);
		encode(kCMVideoCodecType_H264, width, height, required, true);
		// Darling fills smaller HEVC pictures up to 16 pixels
		if (width >= 16 && height >= 16) {
			encode(kCMVideoCodecType_HEVC, width, height, allowed, false);
			encode(kCMVideoCodecType_HEVC, width, height, required, true);
		}
	}
	// wider than some encoders can encode
	encode(kCMVideoCodecType_H264, 16386, 16, NULL, true);
	encode(kCMVideoCodecType_H264, 16386, 16, allowed, true);

	printf(failures == 0 ? "PASS\n" : "FAILED: %d\n", failures);
	return failures;
}
