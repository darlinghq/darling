// CFLAGS: -framework VideoToolbox -framework CoreMedia -framework CoreFoundation
// Copyright (C) 2026 Darling developers
//
// VTCopySupportedPropertyDictionaryForEncoder: without requirements it returns an encoder ID and a dictionary of
// supported properties, and both outputs are optional. On an error both outputs are left as they were. A required
// hardware encoder is either served or refused (Darling has none, so it is refused there).
// Prints OK, or the failures with a non-zero exit status. Exit status 77 means SKIP (no H.264 encoder).
#include <VideoToolbox/VideoToolbox.h>
#include <CoreMedia/CoreMedia.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		failures++; \
		printf("FAIL line %d: %s\n", __LINE__, #cond); \
	} \
} while (0)

#define SENTINEL ((void *)1)

static OSStatus copy(CMVideoCodecType codec, CFDictionaryRef spec, CFStringRef *encoderID, CFDictionaryRef *properties)
{
	*encoderID = (CFStringRef)SENTINEL;
	*properties = (CFDictionaryRef)SENTINEL;
	OSStatus status = VTCopySupportedPropertyDictionaryForEncoder(1280, 720, codec, spec, encoderID, properties);
	if (status == noErr) {
		CHECK(*encoderID != NULL && *encoderID != (CFStringRef)SENTINEL);
		CHECK(*properties != NULL && *properties != (CFDictionaryRef)SENTINEL);
	} else {
		CHECK(*encoderID == (CFStringRef)SENTINEL);
		CHECK(*properties == (CFDictionaryRef)SENTINEL);
	}
	return status;
}

static void discard(OSStatus status, CFStringRef encoderID, CFDictionaryRef properties)
{
	if (status != noErr || encoderID == (CFStringRef)SENTINEL || properties == (CFDictionaryRef)SENTINEL)
		return;
	if (encoderID != NULL)
		CFRelease(encoderID);
	if (properties != NULL)
		CFRelease(properties);
}

int main(void)
{
	CFStringRef encoderID;
	CFDictionaryRef properties;

	/* A required hardware encoder is refused without an encoder of the host, so this comes before the skip. */
	const void *keys[] = { kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder };
	const void *values[] = { kCFBooleanTrue };
	CFDictionaryRef spec = CFDictionaryCreate(NULL, keys, values, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	OSStatus status = copy(kCMVideoCodecType_H264, spec, &encoderID, &properties);
	discard(status, encoderID, properties);
	CFRelease(spec);

	status = copy('zzzz', NULL, &encoderID, &properties);
	CHECK(status == kVTCouldNotFindVideoEncoderErr);
	discard(status, encoderID, properties);

	status = copy(kCMVideoCodecType_H264, NULL, &encoderID, &properties);
	if (status == kVTCouldNotFindVideoEncoderErr && failures == 0) {
		printf("SKIP: no H.264 encoder\n");
		return 77;
	}
	CHECK(status == noErr);
	if (status == noErr && properties != NULL)
		CHECK(CFDictionaryContainsKey(properties, kVTCompressionPropertyKey_ProfileLevel));
	discard(status, encoderID, properties);

	CHECK(VTCopySupportedPropertyDictionaryForEncoder(1280, 720, kCMVideoCodecType_H264, NULL, NULL, NULL) == noErr);

	if (failures == 0)
		printf("OK\n");
	return failures ? 1 : 0;
}
