// CFLAGS: -framework CoreFoundation -framework CoreVideo
//
// CVBufferHasAttachment: true when the key is in either attachment dictionary, false for an absent key,
// after removal, and for a NULL buffer or key.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { \
	if (cond) printf("PASS: %s\n", #cond); \
	else { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } \
} while (0)

int main(void)
{
	CVPixelBufferRef pixels = NULL;
	if (CVPixelBufferCreate(kCFAllocatorDefault, 16, 16, kCVPixelFormatType_32BGRA, NULL, &pixels) != kCVReturnSuccess) {
		printf("FAIL: CVPixelBufferCreate\n");
		return 1;
	}
	CFStringRef propagated = CFSTR("has.attachment.propagated");
	CFStringRef local = CFSTR("has.attachment.local");

	CHECK(!CVBufferHasAttachment(pixels, propagated));
	CVBufferSetAttachment(pixels, propagated, CFSTR("v"), kCVAttachmentMode_ShouldPropagate);
	CHECK(CVBufferHasAttachment(pixels, propagated));
	CHECK(!CVBufferHasAttachment(pixels, local));
	CVBufferSetAttachment(pixels, local, CFSTR("v"), kCVAttachmentMode_ShouldNotPropagate);
	CHECK(CVBufferHasAttachment(pixels, local));
	CHECK(CVBufferHasAttachment(pixels, propagated));
	CVBufferRemoveAttachment(pixels, propagated);
	CHECK(!CVBufferHasAttachment(pixels, propagated));
	CHECK(CVBufferHasAttachment(pixels, local));
	CVBufferRemoveAttachment(pixels, local);
	CHECK(!CVBufferHasAttachment(pixels, local));

	CVBufferSetAttachment(pixels, local, CFSTR("v"), kCVAttachmentMode_ShouldNotPropagate);
	CHECK(!CVBufferHasAttachment(pixels, NULL));
	CHECK(!CVBufferHasAttachment(NULL, local));
	CHECK(!CVBufferHasAttachment(NULL, NULL));

	CFRelease(pixels);
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures ? 1 : 0;
}
