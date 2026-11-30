// Copyright (C) 2026 Cristian Magherusan-Stanciu
//
// OpenGL functions with more than eight integer arguments: the arguments after the eighth are passed on the stack. The
// host library that the framework calls reads each stack argument from an 8-byte slot, while code built for the Apple
// arm64 ABI packs 4-byte arguments into 4 bytes, so a call that is not repacked loses its arguments: the call sets an
// OpenGL error or changes nothing. glBlitFramebufferEXT has 10 arguments (its mask and filter are on the stack) and
// is blitted here; glTexSubImage3D has 11 and is uploaded as well, to check that a function whose stack arguments
// wrapgen repacks still works. Needs an offscreen OpenGL context; builds and runs on macOS too.
// Prints PASS, or one FAIL line per failed check; the exit code is the number of failures.
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { N = 4 };

static const unsigned char *pixel(const unsigned char *image, int x, int y)
{
	return image + ((size_t) y * N + x) * 4;
}

static GLuint makeTexture(const unsigned char *pixels)
{
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	return texture;
}

static void testBlit(void)
{
	unsigned char source[N * N * 4], zeros[N * N * 4], result[N * N * 4];
	for (int i = 0; i < N * N * 4; ++i)
		source[i] = (unsigned char) (i + 1);
	memset(zeros, 0, sizeof(zeros));
	GLuint src = makeTexture(source), dst = makeTexture(zeros);
	GLuint readBuffer = 0, drawBuffer = 0;
	glGenFramebuffersEXT(1, &readBuffer);
	glGenFramebuffersEXT(1, &drawBuffer);
	glBindFramebufferEXT(GL_READ_FRAMEBUFFER_EXT, readBuffer);
	glFramebufferTexture2DEXT(GL_READ_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, src, 0);
	glBindFramebufferEXT(GL_DRAW_FRAMEBUFFER_EXT, drawBuffer);
	glFramebufferTexture2DEXT(GL_DRAW_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, dst, 0);
	CHECK(glCheckFramebufferStatusEXT(GL_READ_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT);
	CHECK(glCheckFramebufferStatusEXT(GL_DRAW_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT);
	while (glGetError() != GL_NO_ERROR) { }

	// the 2x2 block at the origin of the source goes to the 2x2 block at (2,2) of the destination
	glBlitFramebufferEXT(0, 0, 2, 2, 2, 2, 4, 4, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	CHECK(glGetError() == GL_NO_ERROR);

	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
	glBindTexture(GL_TEXTURE_2D, dst);
	memset(result, 0xEE, sizeof(result));
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, result);
	CHECK(memcmp(pixel(result, 2, 2), pixel(source, 0, 0), 4) == 0);
	CHECK(memcmp(pixel(result, 3, 2), pixel(source, 1, 0), 4) == 0);
	CHECK(memcmp(pixel(result, 2, 3), pixel(source, 0, 1), 4) == 0);
	CHECK(memcmp(pixel(result, 3, 3), pixel(source, 1, 1), 4) == 0);
	CHECK(memcmp(pixel(result, 0, 0), zeros, 4) == 0);
	CHECK(memcmp(pixel(result, 1, 3), zeros, 4) == 0);

	glDeleteFramebuffersEXT(1, &readBuffer);
	glDeleteFramebuffersEXT(1, &drawBuffer);
	glDeleteTextures(1, &src);
	glDeleteTextures(1, &dst);
}

static void testTexSubImage3D(void)
{
	enum { D = 2 };
	unsigned char zeros[N * N * D * 4], texels[N * N * D * 4];
	memset(zeros, 0, sizeof(zeros));
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_3D, texture);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, N, N, D, 0, GL_RGBA, GL_UNSIGNED_BYTE, zeros);
	while (glGetError() != GL_NO_ERROR) { }
	unsigned char block[2 * 2 * 4] = {
		0x11, 0x12, 0x13, 0x14,  0x21, 0x22, 0x23, 0x24,
		0x31, 0x32, 0x33, 0x34,  0x41, 0x42, 0x43, 0x44,
	};
	glTexSubImage3D(GL_TEXTURE_3D, 0, 1, 1, 1, 2, 2, 1, GL_RGBA, GL_UNSIGNED_BYTE, block);
	CHECK(glGetError() == GL_NO_ERROR);
	memset(texels, 0xEE, sizeof(texels));
	glGetTexImage(GL_TEXTURE_3D, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels);
	const unsigned char *layer1 = texels + N * N * 4;
	CHECK(memcmp(pixel(layer1, 1, 1), block + 0, 4) == 0);
	CHECK(memcmp(pixel(layer1, 2, 1), block + 4, 4) == 0);
	CHECK(memcmp(pixel(layer1, 1, 2), block + 8, 4) == 0);
	CHECK(memcmp(pixel(layer1, 2, 2), block + 12, 4) == 0);
	CHECK(memcmp(pixel(texels, 1, 1), zeros, 4) == 0);
	glDeleteTextures(1, &texture);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	CGLPixelFormatAttribute attributes[] = { kCGLPFAColorSize, 24, kCGLPFADepthSize, 16, 0 };
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	CGLContextObj context = NULL;
	if (CGLChoosePixelFormat(attributes, &format, &screens) != kCGLNoError || !format ||
	    CGLCreateContext(format, NULL, &context) != kCGLNoError || !context) {
		printf("FAIL: no OpenGL context\n");
		return 1;
	}
	CGLSetCurrentContext(context);
	while (glGetError() != GL_NO_ERROR) { }

	testBlit();
	testTexSubImage3D();

	CGLSetCurrentContext(NULL);
	CGLDestroyContext(context);
	CGLDestroyPixelFormat(format);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures;
}
