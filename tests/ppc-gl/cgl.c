// Copyright (C) 2026 Lubos Dolezel
// A program for 32-bit PowerPC (Mac OS X 10.5) that renders with CGL and OpenGL through the ppc slice of
// OpenGL.framework: into an off-screen buffer of the program's memory (CGLSetOffScreen, which renders in software on
// Mac OS X 10.4 and 10.5 as well), then reads pixels and a texture back. The calls go to the host's OpenGL through the
// host-library bridge, which converts their byte order: each check compares bytes in memory.
//
// Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <program>` prints a line for each check and "PASS".
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

// cond is evaluated once
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

enum { W = 64, H = 32 };

// The 32-bit pixel of an off-screen buffer at (x, y) from its top row, as the bytes alpha, red, green, blue.
static const unsigned char* offscreenPixel(const unsigned char* base, int x, int y)
{
	return base + (size_t) y * W * 4 + (size_t) x * 4;
}

int main(void)
{
	GLint major = 0, minor = 0;
	CGLGetVersion(&major, &minor);
	CHECK(major >= 1, "CGLGetVersion (%d.%d)", (int) major, (int) minor);

	CGLPixelFormatAttribute attributes[] = {
		kCGLPFAOffScreen, kCGLPFAColorSize, (CGLPixelFormatAttribute) 32, (CGLPixelFormatAttribute) 0
	};
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	CGLError error = CGLChoosePixelFormat(attributes, &format, &screens);
	CHECK(error == kCGLNoError && format != NULL, "CGLChoosePixelFormat off-screen (error %d, %d screens)", (int) error,
	      (int) screens);
	if (format == NULL)
		return 1;
	GLint value = 0;
	error = CGLDescribePixelFormat(format, 0, kCGLPFAOffScreen, &value);
	CHECK(error == kCGLNoError && value != 0, "CGLDescribePixelFormat kCGLPFAOffScreen (%d)", (int) value);
	value = 0;
	CGLDescribePixelFormat(format, 0, kCGLPFAColorSize, &value);
	CHECK(value >= 24, "CGLDescribePixelFormat kCGLPFAColorSize (%d)", (int) value);

	CGLContextObj context = NULL;
	error = CGLCreateContext(format, NULL, &context);
	CHECK(error == kCGLNoError && context != NULL, "CGLCreateContext (error %d)", (int) error);
	CGLDestroyPixelFormat(format);
	if (context == NULL)
		return 1;

	unsigned char* buffer = calloc(W * H, 4);
	error = CGLSetOffScreen(context, W, H, W * 4, buffer);
	CHECK(error == kCGLNoError, "CGLSetOffScreen %dx%d (error %d)", W, H, (int) error);
	GLsizei width = 0, height = 0;
	GLint rowbytes = 0;
	void* base = NULL;
	CGLGetOffScreen(context, &width, &height, &rowbytes, &base);
	CHECK(width == W && height == H && rowbytes == W * 4 && base == buffer, "CGLGetOffScreen (%dx%d, %d, %s)",
	      (int) width, (int) height, (int) rowbytes, base == buffer ? "the buffer" : "another address");
	error = CGLSetCurrentContext(context);
	CHECK(error == kCGLNoError && CGLGetCurrentContext() == context, "CGLSetCurrentContext");

	const GLubyte* version = glGetString(GL_VERSION);
	const GLubyte* renderer = glGetString(GL_RENDERER);
	CHECK(version != NULL && renderer != NULL, "glGetString (%s, %s)", version ? (const char*) version : "NULL",
	      renderer ? (const char*) renderer : "NULL");
	CHECK(glGetError() == GL_NO_ERROR, "no error after glGetString");
	GLint viewport[4] = { -1, -1, -1, -1 };
	glGetIntegerv(GL_VIEWPORT, viewport);
	CHECK(viewport[0] == 0 && viewport[1] == 0 && viewport[2] == W && viewport[3] == H,
	      "glGetIntegerv GL_VIEWPORT (%d %d %d %d)", (int) viewport[0], (int) viewport[1], (int) viewport[2],
	      (int) viewport[3]);

	// The background, then a quad over the lower half (the rows of the buffer's bottom: its first row is the top)
	glClearColor(0.0f, 0.0f, 1.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, W, 0, H, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glColor3ub(255, 128, 0);
	glBegin(GL_QUADS);
	glVertex2i(0, 0);
	glVertex2i(W, 0);
	glVertex2i(W, H / 2);
	glVertex2i(0, H / 2);
	glEnd();
	// Vertex arrays from the program's memory: a green triangle strip over the right quarter of the upper half
	static const GLfloat strip[] = { 48, 16, 64, 16, 48, 32, 64, 32 };
	glEnableClientState(GL_VERTEX_ARRAY);
	glVertexPointer(2, GL_FLOAT, 0, strip);
	glColor3ub(0, 255, 0);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	glDisableClientState(GL_VERTEX_ARRAY);
	CHECK(glGetError() == GL_NO_ERROR, "no error after drawing");
	error = CGLFlushDrawable(context);
	CHECK(error == kCGLNoError, "CGLFlushDrawable (error %d)", (int) error);

	const unsigned char* top = offscreenPixel(buffer, 8, 4);
	const unsigned char* bottom = offscreenPixel(buffer, 8, H - 4);
	const unsigned char* corner = offscreenPixel(buffer, W - 4, 4);
	CHECK(top[1] == 0 && top[2] == 0 && top[3] == 255, "off-screen buffer, upper half blue (ARGB %u %u %u %u)",
	      top[0], top[1], top[2], top[3]);
	CHECK(bottom[1] == 255 && bottom[2] >= 126 && bottom[2] <= 130 && bottom[3] == 0,
	      "off-screen buffer, lower half orange (ARGB %u %u %u %u)", bottom[0], bottom[1], bottom[2], bottom[3]);
	CHECK(corner[1] == 0 && corner[2] == 255 && corner[3] == 0,
	      "off-screen buffer, upper right green (ARGB %u %u %u %u)", corner[0], corner[1], corner[2], corner[3]);

	// glReadPixels, rows from the bottom, in the byte order of each format
	unsigned char rgba[4] = { 0 }, bgra[4] = { 0 };
	GLuint packed = 0;
	glReadPixels(8, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	CHECK(rgba[0] == 255 && rgba[2] == 0 && rgba[3] == 255, "glReadPixels GL_RGBA (%u %u %u %u)", rgba[0], rgba[1],
	      rgba[2], rgba[3]);
	glReadPixels(8, 4, 1, 1, GL_BGRA, GL_UNSIGNED_BYTE, bgra);
	CHECK(bgra[0] == 0 && bgra[2] == 255 && bgra[3] == 255, "glReadPixels GL_BGRA (%u %u %u %u)", bgra[0], bgra[1],
	      bgra[2], bgra[3]);
	glReadPixels(8, 4, 1, 1, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, &packed);
	CHECK((packed & 0xff000000u) == 0xff000000u && ((packed >> 16) & 0xff) == 255 && (packed & 0xff) == 0,
	      "glReadPixels GL_UNSIGNED_INT_8_8_8_8_REV (0x%08x)", (unsigned) packed);

	// A texture: specified from the program's memory, read back
	static const unsigned char texels[2 * 2 * 4] = {
		1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
	};
	unsigned char readback[sizeof(texels)] = { 0 };
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, readback);
	CHECK(texture != 0 && memcmp(texels, readback, sizeof(texels)) == 0, "glTexImage2D and glGetTexImage (texture %u)",
	      (unsigned) texture);
	GLint texWidth = 0;
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &texWidth);
	CHECK(texWidth == 2, "glGetTexLevelParameteriv GL_TEXTURE_WIDTH (%d)", (int) texWidth);
	glDeleteTextures(1, &texture);
	CHECK(!glIsTexture(texture), "glDeleteTextures");
	CHECK(glGetError() == GL_NO_ERROR, "no error after the texture");

	CGLSetCurrentContext(NULL);
	CHECK(CGLGetCurrentContext() == NULL, "no current context");
	error = CGLDestroyContext(context);
	CHECK(error == kCGLNoError, "CGLDestroyContext (error %d)", (int) error);
	free(buffer);

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
