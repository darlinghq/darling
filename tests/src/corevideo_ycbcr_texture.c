// CFLAGS: -framework CoreFoundation -framework CoreVideo -framework OpenGL
//
// CVOpenGLTextureCache textures of packed 4:2:2 pixel buffers, '2vuy' (Cb Y'0 Cr Y'1) and 'yuvs'
// (Y'0 Cb Y'1 Cr). The colour values are those of Darling's BT.601 studio-range conversion, not
// measured on a Mac, and this was not run on macOS. The first part tests the row conversion and
// needs no display; the second needs an offscreen OpenGL context (a host EGL driver on Darling).
#define GL_GLEXT_PROTOTYPES 1
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CoreVideo.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "../../src/include/darling-ycbcr.h"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Three pixels, white, black and red. Red is in the second pair, which it only half uses.
static const uint8_t yuvs[8] = { 235, 128, 16, 128, 81, 90, 81, 240 };
static const uint8_t uyvy[8] = { 128, 235, 128, 16, 90, 81, 240, 81 };
static const uint8_t bgra[12] = { 255, 255, 255, 255, 0, 0, 0, 255, 0, 0, 255, 255 };

static void testRows(void)
{
	uint8_t out[16];
	memset(out, 0x77, sizeof(out));
	ycbcr422RowToBgra(yuvs, out, 3, 1);
	CHECK(memcmp(out, bgra, sizeof(bgra)) == 0);
	CHECK(out[12] == 0x77); // nothing past the width

	memset(out, 0x77, sizeof(out));
	ycbcr422RowToBgra(uyvy, out, 3, 0);
	CHECK(memcmp(out, bgra, sizeof(bgra)) == 0);
}

// Makes a texture of the buffer and compares its two rows of three pixels.
static void expectTexture(CVOpenGLTextureCacheRef cache, CVPixelBufferRef buffer, const uint8_t* first,
	const uint8_t* second)
{
	CVOpenGLTextureRef texture = NULL;
	CHECK(CVOpenGLTextureCacheCreateTextureFromImage(NULL, cache, buffer, NULL, &texture) == kCVReturnSuccess);
	if (!texture)
		return;

	GLuint framebuffer = 0;
	glGenFramebuffersEXT(1, &framebuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, CVOpenGLTextureGetTarget(texture),
		CVOpenGLTextureGetName(texture), 0);
	CHECK(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT);
	uint8_t pixels[24];
	memset(pixels, 0x77, sizeof(pixels));
	glReadPixels(0, 0, 3, 2, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
	glDeleteFramebuffersEXT(1, &framebuffer);

	CHECK(memcmp(pixels, first, 12) == 0);
	CHECK(memcmp(pixels + 12, second, 12) == 0);
	CVOpenGLTextureRelease(texture);
}

// Writes the same three pixels into both rows.
static void fill(CVPixelBufferRef buffer, const uint8_t* row)
{
	CHECK(CVPixelBufferLockBaseAddress(buffer, 0) == kCVReturnSuccess);
	uint8_t* base = CVPixelBufferGetBaseAddress(buffer);
	for (int y = 0; base && y < 2; y++)
		memcpy(base + y * CVPixelBufferGetBytesPerRow(buffer), row, 8);
	CHECK(CVPixelBufferUnlockBaseAddress(buffer, 0) == kCVReturnSuccess);
}

static void testTextures(CVOpenGLTextureCacheRef cache)
{
	// 'yuvs' around the test's own bytes, as a video player hands over its frames.
	static uint8_t memory[16];
	memcpy(memory, yuvs, 8);
	memcpy(memory + 8, yuvs, 8);
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreateWithBytes(NULL, 3, 2, kCVPixelFormatType_422YpCbCr8_yuvs, memory, 8, NULL, NULL, NULL,
		&buffer) == kCVReturnSuccess);
	if (buffer) {
		expectTexture(cache, buffer, bgra, bgra);
		// A new frame in the same buffer is converted again: the second row turns black.
		static const uint8_t black[8] = { 16, 128, 16, 128, 16, 128, 16, 128 };
		static const uint8_t blackPixels[12] = { 0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255 };
		memcpy(memory + 8, black, 8);
		expectTexture(cache, buffer, bgra, blackPixels);
		CVPixelBufferRelease(buffer);
	}

	// '2vuy' in an IOSurface.
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFStringRef key = kCVPixelBufferIOSurfacePropertiesKey;
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, (const void**) &key, (const void**) &empty, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CVPixelBufferRef surface = NULL;
	CHECK(CVPixelBufferCreate(NULL, 3, 2, kCVPixelFormatType_422YpCbCr8, attributes, &surface) == kCVReturnSuccess);
	if (surface) {
		CHECK(CVPixelBufferGetIOSurface(surface) != NULL);
		fill(surface, uyvy);
		expectTexture(cache, surface, bgra, bgra);
		CVPixelBufferRelease(surface);
	}
	CFRelease(attributes);
	CFRelease(empty);

	// Rows without room for the second half of the last pair are refused.
	CVPixelBufferRef shortRows = NULL;
	CHECK(CVPixelBufferCreateWithBytes(NULL, 3, 2, kCVPixelFormatType_422YpCbCr8_yuvs, memory, 6, NULL, NULL, NULL,
		&shortRows) == kCVReturnSuccess);
	CVOpenGLTextureRef texture = (CVOpenGLTextureRef) 1;
	CHECK(shortRows && CVOpenGLTextureCacheCreateTextureFromImage(NULL, cache, shortRows, NULL, &texture)
		== kCVReturnPixelBufferNotOpenGLCompatible);
	CHECK(texture == NULL);
	CVPixelBufferRelease(shortRows);
}

int main(void)
{
	alarm(60);
	testRows();

	CGLPixelFormatAttribute formatAttributes[] = { 0 };
	CGLPixelFormatObj pixelFormat = NULL;
	GLint screens = 0;
	CGLContextObj context = NULL;
	if (CGLChoosePixelFormat(formatAttributes, &pixelFormat, &screens) != kCGLNoError
		|| CGLCreateContext(pixelFormat, NULL, &context) != kCGLNoError
		|| CGLSetCurrentContext(context) != kCGLNoError) {
		printf("FAIL: no offscreen OpenGL context\n");
		return 1;
	}
	CVOpenGLTextureCacheRef cache = NULL;
	CHECK(CVOpenGLTextureCacheCreate(NULL, NULL, context, pixelFormat, NULL, &cache) == kCVReturnSuccess);
	if (cache) {
		testTextures(cache);
		CVOpenGLTextureCacheRelease(cache);
	}
	CGLSetCurrentContext(NULL);
	CGLReleasePixelFormat(pixelFormat);
	CGLDestroyContext(context);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
