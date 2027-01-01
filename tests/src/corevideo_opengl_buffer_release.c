// CFLAGS: -framework CoreFoundation -framework CoreVideo
//
// CVOpenGLBufferRetain and CVOpenGLBufferRelease are documented as CFRetain and CFRelease that
// accept NULL. Darling creates no OpenGL buffers, so this uses a pixel buffer around the test's
// own bytes, whose release callback says when the object went away. Not run on macOS.
#include <CoreVideo/CoreVideo.h>
#include <stdint.h>
#include <stdio.h>

static int g_failures = 0;
static int g_released = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void released(void* refCon, const void* baseAddress)
{
	(void) refCon;
	(void) baseAddress;
	g_released++;
}

int main(void)
{
	CHECK(CVOpenGLBufferRetain(NULL) == NULL);
	CVOpenGLBufferRelease(NULL);

	static uint8_t pixels[4 * 4 * 4];
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreateWithBytes(NULL, 4, 4, kCVPixelFormatType_32BGRA, pixels, 4 * 4, released, NULL, NULL,
		&buffer) == kCVReturnSuccess);
	if (!buffer)
		return 1;

	CHECK(CVOpenGLBufferRetain(buffer) == buffer);
	CVOpenGLBufferRelease(buffer);
	CHECK(g_released == 0);
	CVOpenGLBufferRelease(buffer);
	CHECK(g_released == 1);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
