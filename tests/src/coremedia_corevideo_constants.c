// CFLAGS: -framework CoreFoundation -framework CoreMedia -framework CoreVideo
/*
 * CoreVideo and CoreMedia constants that apps import as dictionary keys and values: the component range key and its
 * three values, the P22 colour primaries, and the trim-at-start sample buffer attachment key. A missing export is
 * bound to NULL (or an unmapped address) by dyld at run time, so each is checked for being a CFString that differs
 * from its siblings.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreMedia/CMMetadata.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>

static int failures;

static void checkConstant(const char *name, CFStringRef value, CFStringRef sibling1, CFStringRef sibling2)
{
	if (value == NULL || CFGetTypeID(value) != CFStringGetTypeID() || CFStringGetLength(value) == 0) {
		printf("FAIL %s is not a non-empty CFString\n", name);
		failures++;
		return;
	}
	if ((sibling1 && CFEqual(value, sibling1)) || (sibling2 && CFEqual(value, sibling2))) {
		printf("FAIL %s equals a sibling constant\n", name);
		failures++;
	}
}

int main(void)
{
	checkConstant("kCVPixelFormatComponentRange", kCVPixelFormatComponentRange, kCVPixelFormatComponentRange_VideoRange,
		kCVPixelFormatComponentRange_FullRange);
	checkConstant("kCVPixelFormatComponentRange_WideRange", kCVPixelFormatComponentRange_WideRange,
		kCVPixelFormatComponentRange_VideoRange, kCVPixelFormatComponentRange_FullRange);
	checkConstant("kCMFormatDescriptionColorPrimaries_P22", kCMFormatDescriptionColorPrimaries_P22,
		kCMFormatDescriptionColorPrimaries_P3_D65, kCMFormatDescriptionColorPrimaries_SMPTE_C);
	checkConstant("kCMSampleBufferAttachmentKey_TrimDurationAtStart", kCMSampleBufferAttachmentKey_TrimDurationAtStart,
		kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding, NULL);
	if (kCMMetadataBaseDataType_UTF8 == NULL ||
	    CFGetTypeID(kCMMetadataBaseDataType_UTF8) != CFStringGetTypeID() ||
	    !CFEqual(kCMMetadataBaseDataType_UTF8, CFSTR("com.apple.metadata.datatype.UTF-8"))) {
		puts("FAIL kCMMetadataBaseDataType_UTF8 has the wrong type or value");
		failures++;
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
