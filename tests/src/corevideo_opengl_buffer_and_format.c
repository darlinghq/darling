// CFLAGS: -framework CoreFoundation -framework CoreVideo
//
// Clean-room regression test for CVOpenGLBufferGetTypeID, CVOpenGLBufferGetAttributes,
// and CVImageBufferGetPixelFormatType.
// Observed via black-box probe (07r / in6-probe2-20261226 / p-corevideo) on macOS 26.1 arm64:
// - CVOpenGLBufferGetTypeID() is stable, nonzero, distinct from CVPixelBuffer and CVOpenGLTexture,
//   and has type ID description "CVOpenGLBuffer".
// - CVImageBufferGetPixelFormatType matches CVPixelBufferGetPixelFormatType for BGRA/2vuy/420v
//   and returns 0 for NULL.
// - CVOpenGLBufferGetAttributes returns NULL for NULL and for a non-OpenGL CVPixelBuffer.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void check_pixel_format(OSType fmt)
{
	CVPixelBufferRef pb = NULL;
	CVReturn rc = CVPixelBufferCreate(kCFAllocatorDefault, 16, 16, fmt, NULL, &pb);
	CHECK(rc == kCVReturnSuccess && pb != NULL);
	if (rc != kCVReturnSuccess || !pb)
		return;
	CHECK(CVPixelBufferGetPixelFormatType(pb) == fmt);
	CHECK(CVImageBufferGetPixelFormatType(pb) == fmt);
	CHECK(CVOpenGLBufferGetAttributes(pb) == NULL);
	CFRelease(pb);
}

int main(void)
{
	CFTypeID glType1 = CVOpenGLBufferGetTypeID();
	CFTypeID glType2 = CVOpenGLBufferGetTypeID();
	CFTypeID pbType = CVPixelBufferGetTypeID();
	CFTypeID texType = CVOpenGLTextureGetTypeID();
	CHECK(glType1 != 0);
	CHECK(glType1 == glType2);
	CHECK(glType1 != pbType);
	CHECK(glType1 != texType);

	CFStringRef desc = CFCopyTypeIDDescription(glType1);
	CHECK(desc != NULL && CFEqual(desc, CFSTR("CVOpenGLBuffer")));
	if (desc)
		CFRelease(desc);

	CHECK(CVOpenGLBufferGetAttributes(NULL) == NULL);
	CHECK(CVImageBufferGetPixelFormatType(NULL) == 0);

	// Use a heap CFData object with nonzero payload so a dropped CFGetTypeID check hits nonzero
	// bytes rather than zero-padding past a trailing CFSTR literal.
	static const UInt8 nonBufferBytes[64] = {
		'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
		'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
		'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
		'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
	};
	CFDataRef notABuffer = CFDataCreate(kCFAllocatorDefault, nonBufferBytes, sizeof(nonBufferBytes));
	CHECK(notABuffer != NULL);
	if (notABuffer) {
		CHECK(CVImageBufferGetPixelFormatType((CVImageBufferRef) notABuffer) == 0);
		CHECK(CVOpenGLBufferGetAttributes((CVOpenGLBufferRef) notABuffer) == NULL);
		CFRelease(notABuffer);
	}

	check_pixel_format(kCVPixelFormatType_32BGRA);
	check_pixel_format(kCVPixelFormatType_422YpCbCr8);
	check_pixel_format(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
