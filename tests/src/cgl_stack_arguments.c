// Copyright (C) 2026 Lubos Dolezel
//
// OpenGL functions with more than eight integer arguments, whose later arguments go on the stack: glBlitFramebufferEXT
// (mask and filter) and glTexSubImage3D (format, type and the pixels), called as exported functions and through the
// context's dispatch table (CGLMacro.h). Each call must do what its arguments say and set no error: a blit copies
// the source's pixels with either filter, and a 3D upload lands in the box it names. On ARM64 the Apple convention
// packs 4-byte stack arguments, which the host library sees in its own layout on an ARM64 host and through mldr's
// bridge on an x86_64 one; a mismatch shows as GL_INVALID_ENUM or as pixels in the wrong place. Needs an offscreen
// OpenGL context (a host EGL driver). Prints FAIL lines and PASS or FAIL at the end.
// CFLAGS: -framework OpenGL
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/CGLContext.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { SIDE = 4 };

static GLuint framebuffer_with_color(void)
{
	GLuint framebuffer = 0, renderbuffer = 0;
	glGenFramebuffersEXT(1, &framebuffer);
	glGenRenderbuffersEXT(1, &renderbuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, renderbuffer);
	glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, SIDE, SIDE);
	glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, renderbuffer);
	CHECK(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT);
	return framebuffer;
}

static void fill(GLuint framebuffer, float r, float g, float b)
{
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glClearColor(r, g, b, 1);
	glClear(GL_COLOR_BUFFER_BIT);
}

static unsigned pixel(GLuint framebuffer, int x, int y)
{
	GLubyte rgba[4] = { 0 };
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	return (unsigned) rgba[0] << 16 | (unsigned) rgba[1] << 8 | rgba[2];
}

static void bind_for_blit(GLuint from, GLuint to)
{
	glBindFramebufferEXT(GL_READ_FRAMEBUFFER_EXT, from);
	glBindFramebufferEXT(GL_DRAW_FRAMEBUFFER_EXT, to);
}

static void blit_exported(GLuint from, GLuint to, GLenum filter)
{
	bind_for_blit(from, to);
	glBlitFramebufferEXT(0, 0, SIDE, SIDE, 0, 0, SIDE, SIDE, GL_COLOR_BUFFER_BIT, filter);
}

static void blit_dispatched(CGLContextObj cgl_ctx, GLuint from, GLuint to, GLenum filter)
{
	bind_for_blit(from, to);
	cgl_ctx->disp.blit_framebuffer_EXT(cgl_ctx->rend, 0, 0, SIDE, SIDE, 0, 0, SIDE, SIDE, GL_COLOR_BUFFER_BIT, filter);
}

// A 2 x 2 x 2 texture of zeros; a 1 x 2 x 1 box at (1, 0, 1) gets two coloured texels.
static void check_upload(CGLContextObj cgl_ctx, int dispatched)
{
	static const GLubyte zeros[2 * 2 * 2 * 4];
	static const GLubyte box[2 * 4] = { 10, 20, 30, 40, 50, 60, 70, 80 };
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_3D, texture);
	glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, 2, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, zeros);
	if (dispatched)
		cgl_ctx->disp.tex_sub_image3D(cgl_ctx->rend, GL_TEXTURE_3D, 0, 1, 0, 1, 1, 2, 1, GL_RGBA, GL_UNSIGNED_BYTE, box);
	else
		glTexSubImage3D(GL_TEXTURE_3D, 0, 1, 0, 1, 1, 2, 1, GL_RGBA, GL_UNSIGNED_BYTE, box);
	CHECK(glGetError() == GL_NO_ERROR);
	GLubyte back[2 * 2 * 2 * 4];
	memset(back, 0xff, sizeof back);
	glGetTexImage(GL_TEXTURE_3D, 0, GL_RGBA, GL_UNSIGNED_BYTE, back);
	// texel (x, y, z) is at ((z * 2 + y) * 2 + x) * 4
	GLubyte expected[sizeof back];
	memset(expected, 0, sizeof expected);
	memcpy(expected + ((1 * 2 + 0) * 2 + 1) * 4, box, 4);
	memcpy(expected + ((1 * 2 + 1) * 2 + 1) * 4, box + 4, 4);
	CHECK(memcmp(back, expected, sizeof back) == 0);
	glDeleteTextures(1, &texture);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	CGLPixelFormatAttribute attrs[] = { 0 };
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	CGLContextObj context = NULL;
	CHECK(CGLChoosePixelFormat(attrs, &format, &screens) == kCGLNoError);
	CHECK(format && CGLCreateContext(format, NULL, &context) == kCGLNoError);
	if (!context || CGLSetCurrentContext(context) != kCGLNoError) {
		printf("FAIL: no context\n");
		return 1;
	}
	while (glGetError() != GL_NO_ERROR)
		;

	GLuint source = framebuffer_with_color(), destination = framebuffer_with_color();
	const GLenum filters[] = { GL_NEAREST, GL_LINEAR };
	for (int dispatched = 0; dispatched < 2; dispatched++) {
		for (int f = 0; f < 2; f++) {
			fill(source, 1, 0, 0);
			fill(destination, 0, 0, 1);
			if (dispatched)
				blit_dispatched(context, source, destination, filters[f]);
			else
				blit_exported(source, destination, filters[f]);
			GLenum error = glGetError();
			if (error != GL_NO_ERROR)
				printf("FAIL: %s blit with filter %#x: error %#x\n", dispatched ? "dispatched" : "exported",
				       filters[f], error);
			g_failures += error != GL_NO_ERROR;
			CHECK(pixel(destination, 0, 0) == 0xff0000);
			CHECK(pixel(destination, SIDE - 1, SIDE - 1) == 0xff0000);
		}
	}
	check_upload(context, 0);
	check_upload(context, 1);

	CGLSetCurrentContext(NULL);
	CGLDestroyContext(context);
	CGLReleasePixelFormat(format);
	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures ? 1 : 0;
}
