// Copyright (C) 2026 Lubos Dolezel
//
// glFlushRenderAPPLE and glFinishRenderAPPLE (GL_APPLE_flush_render) submit and
// finish the rendering like glFlush and glFinish: the rendering of an off-screen
// context is in the client's memory afterwards. With no current context (built
// with -DTEST_NO_CURRENT_CONTEXT, as the calls are not safe on macOS) they
// return without effect. Needs an offscreen OpenGL context (a host EGL driver).
// CFLAGS: -framework OpenGL -DTEST_NO_CURRENT_CONTEXT
#define GL_GLEXT_PROTOTYPES 1
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { W = 16, H = 8 };

int main(void)
{
	CHECK(CGLGetCurrentContext() == NULL);
#ifdef TEST_NO_CURRENT_CONTEXT
	// Not for a Mac run: a GL call with no current context faults in some macOS processes.
	glFlushRenderAPPLE();
	glFinishRenderAPPLE();
	CHECK(CGLGetCurrentContext() == NULL);
#endif

	CGLPixelFormatAttribute attrs[] = { kCGLPFAOffScreen, kCGLPFAColorSize, 32, 0 };
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	CGLContextObj context = NULL;
	if (CGLChoosePixelFormat(attrs, &format, &screens) != kCGLNoError ||
	    CGLCreateContext(format, NULL, &context) != kCGLNoError || context == NULL) {
		printf("FAIL: no offscreen context\n");
		return 1;
	}
	CGLDestroyPixelFormat(format);
	CHECK(CGLSetCurrentContext(context) == kCGLNoError);

	static unsigned char memory[W * H * 4];
	CHECK(CGLSetOffScreen(context, W, H, W * 4, memory) == kCGLNoError);

	// Only the green or red byte and alpha are 255: two of the four bytes of a pixel, whatever their order.
	glClearColor(0.f, 1.f, 0.f, 1.f);
	glClear(GL_COLOR_BUFFER_BIT);
	glFlushRenderAPPLE();
	unsigned char green[4] = { memory[0], memory[1], memory[2], memory[3] };
	CHECK(green[0] + green[1] + green[2] + green[3] == 2 * 255);

	glClearColor(1.f, 0.f, 0.f, 1.f);
	glClear(GL_COLOR_BUFFER_BIT);
	glFinishRenderAPPLE();
	CHECK(memory[0] + memory[1] + memory[2] + memory[3] == 2 * 255);
	CHECK(memory[0] != green[0] || memory[1] != green[1] || memory[2] != green[2] || memory[3] != green[3]);
	CHECK(glGetError() == GL_NO_ERROR);
	CHECK(CGLGetCurrentContext() == context);

	CGLSetCurrentContext(NULL);
	CGLDestroyContext(context);
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures ? 1 : 0;
}
