// CFLAGS: -framework CoreFoundation -framework CoreVideo
/*
 * kCVPixelBufferPlaneAlignmentKey, declared in CVPixelBuffer.h since macOS 10.6: the pixel buffer attribute that
 * names the alignment of the planes of a planar buffer. Binaries import it as a dictionary key, and a missing export
 * stops them from loading. It must be a CFString that differs from its sibling keys, and a pixel buffer is created
 * when it is given in the attributes.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
	CFStringRef key = kCVPixelBufferPlaneAlignmentKey;
	CHECK(key != NULL && CFGetTypeID(key) == CFStringGetTypeID() && CFStringGetLength(key) > 0);
	CHECK(!CFEqual(key, kCVPixelBufferBytesPerRowAlignmentKey));
	CHECK(!CFEqual(key, kCVPixelBufferWidthKey));

	int alignment = 64, width = 32, height = 32;
	int format = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	CFNumberRef a = CFNumberCreate(NULL, kCFNumberIntType, &alignment);
	CFNumberRef w = CFNumberCreate(NULL, kCFNumberIntType, &width);
	CFNumberRef h = CFNumberCreate(NULL, kCFNumberIntType, &height);
	CFNumberRef f = CFNumberCreate(NULL, kCFNumberIntType, &format);
	const void *keys[] = {kCVPixelBufferPlaneAlignmentKey, kCVPixelBufferWidthKey, kCVPixelBufferHeightKey,
		kCVPixelBufferPixelFormatTypeKey};
	const void *values[] = {a, w, h, f};
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 4, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreate(NULL, width, height, format, attributes, &buffer) == kCVReturnSuccess);
	CHECK(buffer != NULL);
	CHECK(buffer == NULL || CVPixelBufferGetPlaneCount(buffer) == 2);
	if (buffer)
		CFRelease(buffer);
	CFRelease(attributes);
	CFRelease(a);
	CFRelease(w);
	CFRelease(h);
	CFRelease(f);
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
