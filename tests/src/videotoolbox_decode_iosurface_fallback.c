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

// A decompression session delivers its frames when only the IOSurface backing of the decoded
// CVPixelBuffer fails. The buffers are IOSurface-backed normally. When creating the surface or
// locking it fails, the frame is delivered in a buffer in plain memory (no IOSurface, so Metal
// consumers refuse it later) instead of being dropped, for decoded frames and for
// VTDecompressionSessionCopyBlackPixelBuffer.
//
// Real IOSurface failures are not reproducible on a healthy Darling: the surface is allocated in
// the process and falls back to private memory by itself, and a lock only fails for a surface whose
// memory another process owns. The failures are therefore injected: the companion library
// interposes IOSurfaceCreate and IOSurfaceLock (the public functions CVPixelBuffer.c calls) and
// makes them fail, with the documented failure results (NULL, and a kern_return_t error). What
// the test pins is the session's reaction to those results, not that a given condition causes them.
//
// Usage: videotoolbox_decode_iosurface_fallback <companion dylib>
// The companion is this file built with -DIOSURFACE_FAULT_COMPANION -dynamiclib. The program starts
// itself three times with DYLD_INSERT_LIBRARIES naming the companion and the fault to inject
// (none, create, lock); each run does the checks and the exit code is the number of failed checks.
// Prints SKIP, and exits 77 instead of 0, when the host has no libavcodec (sessions are refused then).
//
// Build (flags of the other guest tests): the test as an executable, and the companion as a dynamic
// library, both linked with VideoToolbox, CoreVideo, CoreMedia, IOSurface and CoreFoundation.
// The sample slice and its avcC record are the ones of videotoolbox_ffmpeg_decode.c: a 64x64
// H.264 IDR picture that libavcodec decodes into one frame.

#include <IOSurface/IOSurfaceRef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FAULT_ENV "VT_TEST_IOSURFACE_FAULT"

#ifdef IOSURFACE_FAULT_COMPANION

struct interpose_tuple {
	const void *replacement;
	const void *replacee;
};

static IOSurfaceRef faulty_create(CFDictionaryRef properties)
{
	const char *fault = getenv(FAULT_ENV);
	if (fault && strcmp(fault, "create") == 0)
		return NULL;
	return IOSurfaceCreate(properties);
}

static kern_return_t faulty_lock(IOSurfaceRef surface, IOSurfaceLockOptions options, uint32_t *seed)
{
	const char *fault = getenv(FAULT_ENV);
	if (fault && strcmp(fault, "lock") == 0)
		return KERN_FAILURE;
	return IOSurfaceLock(surface, options, seed);
}

__attribute__((used)) static const struct interpose_tuple interposers[] __attribute__((section("__DATA,__interpose"))) = {
	{ (const void *)faulty_create, (const void *)IOSurfaceCreate },
	{ (const void *)faulty_lock, (const void *)IOSurfaceLock },
};

#else

#include <VideoToolbox/VideoToolbox.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;

#define SKIPPED 77

#define CHECK(cond) do { \
	if (!(cond)) { \
		failures++; \
		printf("FAIL line %d: %s\n", __LINE__, #cond); \
	} \
} while (0)

static const uint8_t avcc_header[] = {
	0x01, 0x42, 0xc0, 0x0a, 0xff, 0xe1,
	0x00, 0x17, // SPS len 23
	0x67, 0x42, 0xc0, 0x0a, 0xd9, 0x04, 0x26, 0xc0, 0x44, 0x00, 0x00, 0x03,
	0x00, 0x04, 0x00, 0x00, 0x03, 0x00, 0xc8, 0x3c, 0x48, 0x99, 0x20,
	0x01, // 1 PPS
	0x00, 0x05, // PPS len 5
	0x68, 0xcb, 0x83, 0xcb, 0x20
};

static const uint8_t sample_h264_slice[] = {
	0x00, 0x00, 0x00, 0x1f, // 31 bytes length prefix
	0x65, 0x88, 0x84, 0x0a, 0xf1, 0x18, 0xa0, 0x00, 0x27, 0xa7, 0x1c, 0x00,
	0x04, 0xbe, 0x23, 0x80, 0x00, 0x82, 0xec, 0x9c, 0x9c, 0x9d, 0x75, 0xd7,
	0x5d, 0x75, 0xd7, 0x5d, 0x75, 0xd7, 0x5e
};

typedef struct {
	int count;
	OSStatus status;
	CVPixelBufferRef image;
} Delivered;

static void outputCallback(void *refCon, void *frameRefCon, OSStatus status, VTDecodeInfoFlags flags,
	CVImageBufferRef image, CMTime pts, CMTime duration)
{
	Delivered *delivered = refCon;
	delivered->count++;
	delivered->status = status;
	if (image && !delivered->image)
		delivered->image = (CVPixelBufferRef)CFRetain(image);
}

static CFDictionaryRef iosurfaceAttributes(void)
{
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const void *keys[] = { kCVPixelBufferIOSurfacePropertiesKey };
	const void *values[] = { empty };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(empty);
	return attributes;
}

// The buffer is usable by the CPU, as a decoder's consumer needs it, with or without an IOSurface.
static void checkBlackFrame(CVPixelBufferRef buffer, int wantSurface)
{
	CHECK(CVPixelBufferGetWidth(buffer) == 64 && CVPixelBufferGetHeight(buffer) == 64);
	CHECK(CVPixelBufferGetPixelFormatType(buffer) == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);
	CHECK((CVPixelBufferGetIOSurface(buffer) != NULL) == wantSurface);
	CHECK(CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess);
	const uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(buffer, 0);
	const uint8_t *chroma = CVPixelBufferGetBaseAddressOfPlane(buffer, 1);
	CHECK(luma != NULL && luma[0] == 16);
	CHECK(chroma != NULL && chroma[0] == 0x80);
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
}

// Runs in the started copy; fault is "none", "create" or "lock".
static int runChecks(const char *fault)
{
	int wantSurface = strcmp(fault, "none") == 0;

	// Negative control: the injected fault is in effect for CoreVideo's own calls.
	CFDictionaryRef attributes = iosurfaceAttributes();
	CVPixelBufferRef control = NULL;
	CVReturn created = CVPixelBufferCreate(NULL, 64, 64, kCVPixelFormatType_32BGRA, attributes, &control);
	CFRelease(attributes);
	if (strcmp(fault, "create") == 0) {
		CHECK(created != kCVReturnSuccess && control == NULL);
	} else {
		CHECK(created == kCVReturnSuccess && control != NULL);
		if (control) {
			CHECK((CVPixelBufferLockBaseAddress(control, 0) == kCVReturnSuccess) == wantSurface);
			CVPixelBufferUnlockBaseAddress(control, 0);
		}
	}
	if (control)
		CFRelease(control);

	CFDataRef avcc = CFDataCreate(NULL, avcc_header, sizeof(avcc_header));
	const void *atomKeys[] = { CFSTR("avcC") };
	const void *atomValues[] = { avcc };
	CFDictionaryRef atoms = CFDictionaryCreate(NULL, atomKeys, atomValues, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const void *extensionKeys[] = { kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms };
	const void *extensionValues[] = { atoms };
	CFDictionaryRef extensions = CFDictionaryCreate(NULL, extensionKeys, extensionValues, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CMVideoFormatDescriptionRef format = NULL;
	CHECK(CMVideoFormatDescriptionCreate(NULL, kCMVideoCodecType_H264, 64, 64, extensions, &format) == noErr);
	CFRelease(extensions);
	CFRelease(atoms);
	CFRelease(avcc);

	Delivered delivered = { 0 };
	VTDecompressionOutputCallbackRecord record = { outputCallback, &delivered };
	VTDecompressionSessionRef session = NULL;
	OSStatus status = VTDecompressionSessionCreate(NULL, format, NULL, NULL, &record, &session);
	if (status == kVTCouldNotFindVideoDecoderErr) {
		printf("SKIP: no host libavcodec, sessions are refused with kVTCouldNotFindVideoDecoderErr\n");
		CFRelease(format);
		return SKIPPED;
	}
	CHECK(status == noErr && session != NULL);
	if (!session) {
		CFRelease(format);
		return failures ? failures : 1;
	}

	CVPixelBufferRef black = NULL;
	CHECK(VTDecompressionSessionCopyBlackPixelBuffer(session, &black) == noErr);
	CHECK(black != NULL);
	if (black) {
		checkBlackFrame(black, wantSurface);
		CFRelease(black);
	}

	CMBlockBufferRef block = NULL;
	CHECK(CMBlockBufferCreateWithMemoryBlock(NULL, (void *)sample_h264_slice, sizeof(sample_h264_slice),
		kCFAllocatorNull, NULL, 0, sizeof(sample_h264_slice), 0, &block) == noErr);
	CMSampleTimingInfo timing = { CMTimeMake(1, 25), CMTimeMake(10, 25), CMTimeMake(10, 25) };
	CMSampleBufferRef sample = NULL;
	size_t sampleSize = sizeof(sample_h264_slice);
	CHECK(CMSampleBufferCreate(NULL, block, true, NULL, NULL, format, 1, 1, &timing, 1, &sampleSize, &sample) == noErr);
	CFRelease(block);

	VTDecodeInfoFlags info = 0;
	CHECK(VTDecompressionSessionDecodeFrame(session, sample, 0, NULL, &info) == noErr);
	CHECK(VTDecompressionSessionFinishDelayedFrames(session) == noErr);
	CHECK(delivered.count == 1);
	CHECK(delivered.status == noErr);
	CHECK(delivered.image != NULL);
	if (delivered.image) {
		CHECK(CVPixelBufferGetWidth(delivered.image) == 64 && CVPixelBufferGetHeight(delivered.image) == 64);
		CHECK((CVPixelBufferGetIOSurface(delivered.image) != NULL) == wantSurface);
		CHECK(CVPixelBufferLockBaseAddress(delivered.image, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess);
		CHECK(CVPixelBufferGetBaseAddressOfPlane(delivered.image, 0) != NULL);
		CVPixelBufferUnlockBaseAddress(delivered.image, kCVPixelBufferLock_ReadOnly);
		CFRelease(delivered.image);
	}

	CFRelease(sample);
	VTDecompressionSessionInvalidate(session);
	CFRelease(session);
	CFRelease(format);
	return failures;
}

// Starts this program with the companion inserted and the fault selected; returns its exit status.
static int runCopy(const char *self, const char *companion, const char *fault)
{
	char insert[1100], faultVariable[64];
	snprintf(insert, sizeof(insert), "DYLD_INSERT_LIBRARIES=%s", companion);
	snprintf(faultVariable, sizeof(faultVariable), FAULT_ENV "=%s", fault);
	char *argv[] = { (char *)self, "child", (char *)fault, NULL };
	char *envp[] = { insert, faultVariable, NULL };

	pid_t pid;
	if (posix_spawn(&pid, self, NULL, NULL, argv, envp) != 0)
		return -1;
	int wait_status = 0;
	if (waitpid(pid, &wait_status, 0) != pid || !WIFEXITED(wait_status))
		return -1;
	return WEXITSTATUS(wait_status);
}

int main(int argc, char **argv)
{
	setbuf(stdout, NULL);
	if (argc == 3 && strcmp(argv[1], "child") == 0)
		return runChecks(argv[2]);
	if (argc != 2) {
		printf("usage: %s <companion dylib>\n", argv[0]);
		return 2;
	}

	char self[1024];
	uint32_t size = sizeof(self);
	if (_NSGetExecutablePath(self, &size) != 0) {
		printf("FAIL: cannot find this program's path\n");
		return 1;
	}

	const char *faults[] = { "none", "create", "lock" };
	int skipped = 0;
	for (int i = 0; i < 3; i++) {
		int result = runCopy(self, argv[1], faults[i]);
		printf("fault %s: %s\n", faults[i], result == 0 ? "ok" : result == SKIPPED ? "skipped" : "FAILED");
		if (result == SKIPPED)
			skipped++;
		else if (result != 0)
			failures++;
	}
	if (failures == 0 && skipped == 0)
		printf("PASS\n");
	return failures ? failures : skipped ? SKIPPED : 0;
}

#endif
