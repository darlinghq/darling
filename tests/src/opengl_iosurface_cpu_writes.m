// Copyright (C) 2026 Lubos Dolezel
//
// An IOSurface is the storage of the texture that CGLTexImageIOSurface2D
// binds to it, so what is written into the surface later is in the texture:
// at the latest when the texture is bound again, without another
// CGLTexImageIOSurface2D. The writer may be this process or another one that
// has the surface (a program whose renderer draws into surfaces with the CPU,
// for a GPU process to composite, depends on that). Also checked: a write
// that is still going on when the texture is bound, a context that shares the
// texture, that the application's pixel store state is kept, and that
// rendering into the texture isn't replaced by older contents of the surface.
//
// Passes on macOS 26.7.3 (Apple Software Renderer, which takes rectangle
// textures only). Needs an offscreen OpenGL context.
#define GL_SILENCE_DEPRECATION 1
#define GL_GLEXT_PROTOTYPES 1
#include <CoreFoundation/CoreFoundation.h>
#include <IOSurface/IOSurface.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <OpenGL/CGLIOSurface.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define W 64
#define H 48

static int g_failures;
static const char *g_target;

static void check(const char *what, uint32_t got, uint32_t wanted)
{
	printf("%s: %s, %s: %08x", got == wanted ? "ok" : "FAIL", g_target, what, got);
	if (got != wanted) {
		printf(", wanted %08x", wanted);
		g_failures++;
	}
	printf("\n");
}

static void fill_rows(IOSurfaceRef surface, int from, int to, uint32_t color)
{
	char *base = IOSurfaceGetBaseAddress(surface);
	size_t stride = IOSurfaceGetBytesPerRow(surface);
	for (int y = from; y < to; y++)
		for (int x = 0; x < W; x++)
			((uint32_t *) (base + y * stride))[x] = color;
}

static void fill(IOSurfaceRef surface, uint32_t color)
{
	IOSurfaceLock(surface, 0, NULL);
	fill_rows(surface, 0, H, color);
	IOSurfaceUnlock(surface, 0, NULL);
}

static IOSurfaceRef make_surface(void)
{
	int values[] = { W, H, 4, 'BGRA' };
	const void *keys[] = { kIOSurfaceWidth, kIOSurfaceHeight, kIOSurfaceBytesPerElement, kIOSurfacePixelFormat,
		kIOSurfaceIsGlobal };
	const void *objects[5];
	for (int i = 0; i < 4; i++)
		objects[i] = CFNumberCreate(NULL, kCFNumberIntType, &values[i]);
	objects[4] = kCFBooleanTrue;	// the other process looks it up by its ID
	CFDictionaryRef properties = CFDictionaryCreate(NULL, keys, objects, 5, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	return IOSurfaceCreate(properties);
}

// Makes a framebuffer of its own the target of the current context.
static GLuint make_framebuffer(void)
{
	GLuint framebuffer, buffer;
	glGenFramebuffersEXT(1, &framebuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glGenRenderbuffersEXT(1, &buffer);
	glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, buffer);
	glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, W, H);
	glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, buffer);
	glViewport(0, 0, W, H);
	return framebuffer;
}

// Draws the texture bound to target over the framebuffer and returns the
// pixel in its last row.
static uint32_t draw(GLenum target)
{
	float s = target == GL_TEXTURE_2D ? 1 : W, t = target == GL_TEXTURE_2D ? 1 : H;
	glClearColor(0, 0, 0, 0);
	glClear(GL_COLOR_BUFFER_BIT);
	glEnable(target);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glBegin(GL_QUADS);
	glTexCoord2f(0, 0);
	glVertex2f(-1, -1);
	glTexCoord2f(s, 0);
	glVertex2f(1, -1);
	glTexCoord2f(s, t);
	glVertex2f(1, 1);
	glTexCoord2f(0, t);
	glVertex2f(-1, 1);
	glEnd();
	glDisable(target);
	uint32_t pixel = 0;
	glReadPixels(W / 2, H - 1, 1, 1, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, &pixel);
	return pixel;
}

static void rebind(GLenum target, GLuint texture)
{
	glBindTexture(target, 0);
	glBindTexture(target, texture);
}

static void write_in_other_process(const char *program, IOSurfaceRef surface, const char *color)
{
	char identifier[32];
	snprintf(identifier, sizeof(identifier), "%u", IOSurfaceGetID(surface));
	pid_t child = fork();
	if (child == 0) {
		execl(program, program, identifier, color, (char *) NULL);
		_exit(127);
	}
	int status = -1;
	waitpid(child, &status, 0);
	check("exit status of the writer", (uint32_t) status, 0);
}

static void run(const char *program, CGLContextObj context, CGLContextObj sharing, GLenum target)
{
	g_target = target == GL_TEXTURE_2D ? "GL_TEXTURE_2D" : "GL_TEXTURE_RECTANGLE";
	CGLSetCurrentContext(context);
	IOSurfaceRef surface = make_surface();
	fill(surface, 0xff112233);

	GLuint texture;
	glGenTextures(1, &texture);
	glBindTexture(target, texture);
	glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	CGLError error = CGLTexImageIOSurface2D(context, target, GL_RGBA, W, H, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV,
		surface, 0);
	if (error != kCGLNoError && target == GL_TEXTURE_2D) {
		printf("skipped: %s, the renderer takes no such texture (%d)\n", g_target, error);
		glDeleteTextures(1, &texture);
		CFRelease(surface);
		return;
	}
	check("CGLTexImageIOSurface2D", error, kCGLNoError);
	check("first contents", draw(target), 0xff112233);

	fill(surface, 0xff223344);
	rebind(target, texture);
	check("written by this process", draw(target), 0xff223344);

	write_in_other_process(program, surface, "0xff334455");
	rebind(target, texture);
	check("written by another process", draw(target), 0xff334455);

	// Bound while the surface is being written. Not on macOS's software
	// renderer, whose copy keeps what it had when the write began (26.7.3).
	const char *renderer = (const char *) glGetString(GL_RENDERER);
	if (renderer == NULL || strcmp(renderer, "Apple Software Renderer") != 0) {
		IOSurfaceLock(surface, 0, NULL);
		fill_rows(surface, 0, H / 2, 0xff445566);
		rebind(target, texture);
		draw(target);
		fill_rows(surface, H / 2, H, 0xff445566);
		IOSurfaceUnlock(surface, 0, NULL);
		rebind(target, texture);
		check("bound during the write and after it", draw(target), 0xff445566);
	}

	// The pixel store state is the application's
	fill(surface, 0xff556677);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 7);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 3);
	rebind(target, texture);
	GLint row_length = 0, skip_rows = 0;
	glGetIntegerv(GL_UNPACK_ROW_LENGTH, &row_length);
	glGetIntegerv(GL_UNPACK_SKIP_ROWS, &skip_rows);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
	check("with other pixel store state", draw(target), 0xff556677);
	check("GL_UNPACK_ROW_LENGTH", (uint32_t) row_length, 7);
	check("GL_UNPACK_SKIP_ROWS", (uint32_t) skip_rows, 3);

	// A context that shares the texture
	glFlush();
	CGLSetCurrentContext(sharing);
	fill(surface, 0xff667788);
	rebind(target, texture);
	check("in a context that shares the texture", draw(target), 0xff667788);
	glBindTexture(target, 0);
	glFlush();
	CGLSetCurrentContext(context);

	// Rendering into the texture after a write stays
	fill(surface, 0xff778899);
	rebind(target, texture);
	GLint previous = 0;
	glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &previous);
	GLuint framebuffer;
	glGenFramebuffersEXT(1, &framebuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, target, texture, 0);
	if (glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT) {
		glClearColor(1, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		rebind(target, texture);
		glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, (GLuint) previous);
		rebind(target, texture);
		check("rendered into", draw(target), 0xffff0000);
		glFlush();
		rebind(target, texture);
		check("rendered into and flushed", draw(target), 0xffff0000);
		IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL);
		uint32_t pixel = *(uint32_t *) IOSurfaceGetBaseAddress(surface);
		IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
		check("the rendering in the surface", pixel, 0xffff0000);
		fill(surface, 0xff8899aa);
		rebind(target, texture);
		check("written after the rendering", draw(target), 0xff8899aa);
	}
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, (GLuint) previous);
	glDeleteFramebuffersEXT(1, &framebuffer);
	check("glGetError", glGetError(), GL_NO_ERROR);

	glDeleteTextures(1, &texture);
	CFRelease(surface);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc == 3) {
		// The other process
		IOSurfaceRef surface = IOSurfaceLookup((IOSurfaceID) strtoul(argv[1], NULL, 0));
		if (surface == NULL)
			return 2;
		fill(surface, (uint32_t) strtoul(argv[2], NULL, 0));
		return 0;
	}

	CGLPixelFormatAttribute attributes[] = { kCGLPFAColorSize, (CGLPixelFormatAttribute) 24, (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj format = NULL;
	CGLContextObj context = NULL, sharing = NULL;
	GLint count = 0;
	if (CGLChoosePixelFormat(attributes, &format, &count) != kCGLNoError || format == NULL
		|| CGLCreateContext(format, NULL, &context) != kCGLNoError
		|| CGLCreateContext(format, context, &sharing) != kCGLNoError) {
		printf("skipped: no OpenGL context\n");
		return 77;
	}
	CGLSetCurrentContext(sharing);
	make_framebuffer();
	CGLSetCurrentContext(context);
	make_framebuffer();
	printf("renderer: %s\n", (const char *) glGetString(GL_RENDERER));

	run(argv[0], context, sharing, GL_TEXTURE_RECTANGLE_ARB);
	run(argv[0], context, sharing, GL_TEXTURE_2D);

	printf("%s\n", g_failures == 0 ? "PASS" : "FAIL");
	return g_failures != 0;
}
