// CFLAGS: -framework VideoToolbox -framework CoreMedia -framework CoreFoundation
// Copyright (C) 2026 Darling developers
//
// An encoder specification selects the encoder by kVTVideoEncoderSpecification_EncoderID: the ID of the
// default H.264 encoder creates a session, an unknown one gives kVTCouldNotFindVideoEncoderErr.
// Prints OK, or the failures with a non-zero exit status. Exit status 77 means SKIP (no host encoder).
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

static OSStatus create(CFStringRef encoderID, VTCompressionSessionRef *session)
{
	const void *keys[] = { kVTVideoEncoderSpecification_EncoderID };
	const void *values[] = { encoderID };
	CFDictionaryRef spec = CFDictionaryCreate(NULL, keys, values, encoderID ? 1 : 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	OSStatus status = VTCompressionSessionCreate(NULL, 320, 240, kCMVideoCodecType_H264, spec, NULL, NULL,
		NULL, NULL, session);
	CFRelease(spec);
	return status;
}

static void discard(VTCompressionSessionRef *session)
{
	if (*session) {
		VTCompressionSessionInvalidate(*session);
		CFRelease(*session);
		*session = NULL;
	}
}

int main(void)
{
	VTCompressionSessionRef session = NULL;
	OSStatus status = create(NULL, &session);
	if (status == kVTCouldNotFindVideoEncoderErr) {
		printf("SKIP: no host encoder\n");
		return 77;
	}
	CHECK(status == noErr);

	CFStringRef encoderID = NULL;
	if (session != NULL)
		CHECK(VTSessionCopyProperty(session, kVTCompressionPropertyKey_EncoderID, NULL, &encoderID) == noErr);
	CHECK(encoderID != NULL);
	discard(&session);

	if (encoderID != NULL) {
		CHECK(create(encoderID, &session) == noErr);
		CHECK(session != NULL);
		discard(&session);
		CFRelease(encoderID);
	}
	CHECK(create(CFSTR("org.darlinghq.no-such-encoder"), &session) == kVTCouldNotFindVideoEncoderErr);
	CHECK(session == NULL);
	discard(&session);

	if (failures == 0)
		printf("OK\n");
	return failures ? 1 : 0;
}
