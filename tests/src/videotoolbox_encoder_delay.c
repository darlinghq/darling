// Copyright (C) 2026 Darling Developers
//
// How many frames a compression session holds back when the client asks for nothing (no RealTime): a hardware encoder
// holds at most 3 while it reorders frames, and at most 1 without frame reordering. How many is not documented; macOS
// 26.7.3 (Apple silicon) holds 3 and 0, for H.264 and HEVC. With RealTime and without reordering none is held. A software
// encoder may hold more without RealTime and is not checked.
// kVTCompressionPropertyKey_MaxFrameDelayCount cannot be set: the encoders of macOS refuse it, and Darling's do not
// follow such a limit. VTCompressionSessionCompleteFrames delivers all frames.
// Exit status 77 means SKIP (no H.264 encoder).
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define FRAMES 40

static int failures;
static atomic_int delivered;

#define CHECK(cond) do { \
	if (!(cond)) { \
		failures++; \
		printf("FAIL: %s, line %d: %s\n", name, __LINE__, #cond); \
	} \
} while (0)

static void encoded(void *refCon, void *frameRefCon, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef sample)
{
	if (status == noErr && sample)
		atomic_fetch_add(&delivered, 1);
}

// Returns 0 if there is no encoder.
static int run(const char *name, CMVideoCodecType codec, Boolean reorder, Boolean realTime, int limit)
{
	const void *key = kVTVideoEncoderSpecification_EnableHardwareAcceleratedVideoEncoder, *yes = kCFBooleanTrue;
	CFDictionaryRef specification = CFDictionaryCreate(NULL, &key, &yes, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	VTCompressionSessionRef session = NULL;
	OSStatus status = VTCompressionSessionCreate(NULL, 640, 360, codec, specification, NULL, NULL, encoded, NULL, &session);
	CFRelease(specification);
	if (status != noErr)
		return 0;
	if (!reorder)
		CHECK(VTSessionSetProperty(session, kVTCompressionPropertyKey_AllowFrameReordering, kCFBooleanFalse) == noErr);
	if (realTime)
		CHECK(VTSessionSetProperty(session, kVTCompressionPropertyKey_RealTime, kCFBooleanTrue) == noErr);
	int one = 1;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &one);
	CHECK(VTSessionSetProperty(session, kVTCompressionPropertyKey_MaxFrameDelayCount, number) == kVTPropertyNotSupportedErr);
	CFRelease(number);

	atomic_store(&delivered, 0);
	for (int i = 0; i < FRAMES; i++) {
		CVPixelBufferRef buffer = NULL;
		CVPixelBufferCreate(NULL, 640, 360, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &buffer);
		CVPixelBufferLockBaseAddress(buffer, 0);
		for (int plane = 0; plane < 2; plane++) {
			uint8_t *row = CVPixelBufferGetBaseAddressOfPlane(buffer, plane);
			for (size_t y = 0; y < CVPixelBufferGetHeightOfPlane(buffer, plane); y++, row += CVPixelBufferGetBytesPerRowOfPlane(buffer, plane))
				for (int x = 0; x < 640; x++)
					row[x] = plane ? 128 : 60 + ((x + 3 * i) >> 4 & 7) * 10 + (y >> 5) * 4;
		}
		CVPixelBufferUnlockBaseAddress(buffer, 0);
		CHECK(VTCompressionSessionEncodeFrame(session, buffer, CMTimeMake(i, 30), CMTimeMake(1, 30), NULL, NULL, NULL) == noErr);
		CVPixelBufferRelease(buffer);
	}
	CFTypeRef hardware = NULL;
	VTSessionCopyProperty(session, kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder, NULL, &hardware);
	if (hardware == kCFBooleanTrue) {
		for (int wait = 0; wait < 300 && FRAMES - atomic_load(&delivered) > limit; wait++)
			usleep(10000);
		int held = FRAMES - atomic_load(&delivered);
		printf("%s: %d frames held back\n", name, held);
		CHECK(held <= limit);
	} else {
		printf("%s: no hardware encoder, delay not checked\n", name);
	}
	if (hardware)
		CFRelease(hardware);
	CHECK(VTCompressionSessionCompleteFrames(session, kCMTimeInvalid) == noErr);
	CHECK(atomic_load(&delivered) == FRAMES);
	VTCompressionSessionInvalidate(session);
	CFRelease(session);
	return 1;
}

int main(void)
{
	alarm(60);
	if (!run("H.264", kCMVideoCodecType_H264, true, false, 3)) {
		printf("SKIP: no H.264 encoder\n");
		return 77;
	}
	run("H.264 without reordering", kCMVideoCodecType_H264, false, false, 1);
	run("H.264 without reordering, real time", kCMVideoCodecType_H264, false, true, 0);
	run("HEVC", kCMVideoCodecType_HEVC, true, false, 3);
	run("HEVC without reordering", kCMVideoCodecType_HEVC, false, false, 1);
	run("HEVC without reordering, real time", kCMVideoCodecType_HEVC, false, true, 0);
	printf(failures ? "%d failures\n" : "PASS\n", failures);
	return failures != 0;
}
