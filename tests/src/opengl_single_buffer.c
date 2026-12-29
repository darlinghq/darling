// Copyright (C) 2026 Lubos Dolezel
//
// Single-buffered contexts on a window (a pixel format without the double buffer attribute): the program draws into
// the front buffer, and glFlush(), glFinish() or a flush of the drawable is all it takes for that to be seen; what
// was drawn stays, and later drawing adds to it (Apple's Technical Q&A QA1158, the OpenGL specification's default
// framebuffer). Through AGL and CGL, reading the window's picture back with CGWindowListCreateImage(). It also
// prints what flushing costs. Needs a window system.
#include <AGL/agl.h>
#include <Carbon/Carbon.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <OpenGL/OpenGL.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// every 64-bit window is a compositing window
#ifdef __LP64__
#define COMPOSITING kWindowCompositingAttribute
#else
#define COMPOSITING 0
#endif

extern unsigned int _HIWindowGetCGSWindowID(WindowRef window);

static int failures, checks;
// With an argument, stops at each picture for a screenshot to be taken: the pictures that cannot be read back (on
// Wayland there is no screen capture for the program) are looked at that way
static int hold, unreadable;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; printf("FAIL line=%d %s\n", __LINE__, #x); fflush(stdout); } } while (0)

static void pump(void)
{
	EventRef event;
	while (ReceiveNextEvent(0, NULL, 0.05, true, &event) == noErr) {
		SendEventToEventTarget(event, GetEventDispatcherTarget());
		ReleaseEvent(event);
	}
}

// Whether the window shows the color (0xRRGGBB) at a point given in fractions of its content.
static int shows(WindowRef window, double x, double y, unsigned expected)
{
	pump();
	usleep(150000);
	if (hold) {
		static int step;
		printf("SHOW %d: %06x at %.2f\n", step++, expected, x);
		fflush(stdout);
		sleep(5);
	}
	// the window as the display shows it: its drawable is a window of its own in the window system
	Rect content;
	GetWindowBounds(window, kWindowContentRgn, &content);
	CGImageRef image = CGDisplayCreateImageForRect(CGMainDisplayID(),
		CGRectMake(content.left, content.top, content.right - content.left, content.bottom - content.top));
	if (!image) {
		unreadable++;
		return 1;
	}
	size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	unsigned char* pixels = calloc(width * height, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, width * 4, space, kCGImageAlphaPremultipliedLast);
	CGContextSetBlendMode(context, kCGBlendModeCopy);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	size_t row = (size_t) (y * height), column = (size_t) (x * width);
	const unsigned char* p = pixels + (row * width + column) * 4;
	unsigned color = ((p[0] > 127) ? 0xff0000 : 0) | ((p[1] > 127) ? 0xff00 : 0) | ((p[2] > 127) ? 0xff : 0);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	CGImageRelease(image);
	free(pixels);
	return color == expected;
}

static void color(float r, float g, float b)
{
	glClearColor(r, g, b, 1);
	glClear(GL_COLOR_BUFFER_BIT);
}

static void quad(float left, float right, float z)
{
	glBegin(GL_QUADS);
	glVertex3f(left, -1, z);
	glVertex3f(right, -1, z);
	glVertex3f(right, 1, z);
	glVertex3f(left, 1, z);
	glEnd();
}

static double seconds(uint64_t since)
{
	mach_timebase_info_data_t base;
	mach_timebase_info(&base);
	return (mach_absolute_time() - since) * (double) base.numer / base.denom / 1e9;
}

static void flushTimes(const char* name)
{
	uint64_t start = mach_absolute_time();
	for (int i = 0; i < 1000; i++) {
		glColor3f(0, 0, 1);
		quad(-0.1f, 0.1f, 0);
		glFlush();
	}
	glFinish();
	double drawn = seconds(start);
	start = mach_absolute_time();
	for (int i = 0; i < 100000; i++)
		glFlush();
	glFinish();
	printf("%s: 1000 x (draw, glFlush) %.3f s, 100000 x glFlush %.3f s\n", name, drawn, seconds(start));
}

// A program of EXT_framebuffer_object may use names it never generated. They are its own, also in a context whose
// contents are kept over a swap with objects of the framework's.
static void ownNames(void)
{
	GLuint framebuffer = 1, renderbuffer = 1;
	unsigned char pixel[4] = { 0 };
	GLint value = -1;

	CHECK(!glIsFramebufferEXT(framebuffer) && !glIsRenderbufferEXT(renderbuffer));
	glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, renderbuffer);
	glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, 16, 16);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, renderbuffer);
	CHECK(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT);
	color(1, 0, 1);
	glFlush();
	glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
	CHECK(pixel[0] == 255 && pixel[1] == 0 && pixel[2] == 255);
	glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &value);
	CHECK(value == 1);
	glGetIntegerv(GL_RENDERBUFFER_BINDING_EXT, &value);
	CHECK(value == 1);
	CHECK(glGetError() == GL_NO_ERROR);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
}

// The objects of a context that has been destroyed are gone from the share group.
static void destroyedWithItsContext(WindowRef window, AGLPixelFormat format, int detached)
{
	AGLContext first = aglCreateContext(format, NULL);
	AGLContext second = aglCreateContext(format, first);
	CHECK(aglSetWindowRef(first, window));
	CHECK(aglSetCurrentContext(first));
	color(1, 0, 0);
	glFlush();
	aglSetCurrentContext(NULL);
	if (detached)
		CHECK(aglSetWindowRef(first, NULL));
	aglDestroyContext(first);
	CHECK(aglSetWindowRef(second, window));
	CHECK(aglSetCurrentContext(second));
	int left = 0;
	for (GLuint name = 0x7ffe0000u; name < 0x7ffe0040u; name++)
		left += glIsRenderbufferEXT(name);
	CHECK(left == 0);
	CHECK(glGetError() == GL_NO_ERROR);
	aglSetCurrentContext(NULL);
	aglDestroyContext(second);
}

int main(int argc, char** argv)
{
	hold = argc > 1;
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NULL;
	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute | COMPOSITING, &bounds, &window) != noErr)
		return 77;
	ShowWindow(window);
	pump();

	GLint attributes[] = { AGL_RGBA, AGL_DEPTH_SIZE, 16, AGL_NONE };
	AGLPixelFormat format = aglChoosePixelFormat(NULL, 0, attributes);
	CHECK(format != NULL);
	AGLContext context = aglCreateContext(format, NULL);
	CHECK(context != NULL);
	CHECK(aglSetWindowRef(context, window));
	CHECK(aglSetCurrentContext(context));

	GLint value = -1;
	GLboolean boolean = 1;
	glGetIntegerv(GL_DOUBLEBUFFER, &value);
	CHECK(value == GL_FALSE);
	glGetBooleanv(GL_DOUBLEBUFFER, &boolean);
	CHECK(boolean == GL_FALSE);
	glGetIntegerv(GL_DRAW_BUFFER, &value);
	CHECK(value == GL_FRONT);
	glGetIntegerv(GL_READ_BUFFER, &value);
	CHECK(value == GL_FRONT);
	glDrawBuffer(GL_BACK);
	CHECK(glGetError() == GL_INVALID_OPERATION);
	glDrawBuffer(GL_FRONT);
	glReadBuffer(GL_FRONT);
	CHECK(glGetError() == GL_NO_ERROR);

	// glFlush() shows what was drawn
	color(1, 0, 0);
	glFlush();
	CHECK(shows(window, 0.25, 0.5, 0xff0000));

	// what was drawn stays, and later drawing adds to it
	glColor3f(0, 1, 0);
	quad(-1, 0, 0);
	glFlush();
	CHECK(shows(window, 0.25, 0.5, 0x00ff00));
	CHECK(shows(window, 0.75, 0.5, 0xff0000));
	unsigned char pixel[4] = { 0 };
	glReadPixels(value = 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
	CHECK(pixel[0] == 0 && pixel[1] == 255);

	// the depth buffer stays too
	glEnable(GL_DEPTH_TEST);
	glClear(GL_DEPTH_BUFFER_BIT);
	glColor3f(1, 1, 0);
	quad(-1, 0, -0.5f);
	glFlush();
	glColor3f(0, 1, 1);
	quad(-1, 1, 0.5f);
	glFlush();
	CHECK(shows(window, 0.25, 0.5, 0xffff00));
	CHECK(shows(window, 0.75, 0.5, 0x00ffff));
	glDisable(GL_DEPTH_TEST);

	// glFinish() and the flushes of the drawable do the same
	color(1, 0, 1);
	glFinish();
	CHECK(shows(window, 0.5, 0.5, 0xff00ff));
	color(0, 0, 1);
	CHECK(CGLFlushDrawable(CGLGetCurrentContext()) == kCGLNoError);
	CHECK(shows(window, 0.5, 0.5, 0x0000ff));
	color(0, 1, 0);
	aglSwapBuffers(context);
	CHECK(shows(window, 0.5, 0.5, 0x00ff00));
	CHECK(glGetError() == GL_NO_ERROR);

	// the state that the copy behind a flush uses is the program's again
	glEnable(GL_SCISSOR_TEST);
	glScissor(0, 0, 10, 10);
	color(1, 0, 0);
	glFlush();
	CHECK(glIsEnabled(GL_SCISSOR_TEST));
	CHECK(shows(window, 0.5, 0.5, 0x00ff00));
	glDisable(GL_SCISSOR_TEST);

	ownNames();
	// the window shows what was drawn to it after that, too
	color(0, 1, 0);
	glFlush();
	CHECK(shows(window, 0.5, 0.5, 0x00ff00));
	flushTimes("single buffered");

	aglSetCurrentContext(NULL);
	aglDestroyContext(context);
	destroyedWithItsContext(window, format, 0);
	destroyedWithItsContext(window, format, 1);
	aglDestroyPixelFormat(format);

	// a double-buffered context is as it was
	GLint doubled[] = { AGL_RGBA, AGL_DOUBLEBUFFER, AGL_DEPTH_SIZE, 16, AGL_NONE };
	format = aglChoosePixelFormat(NULL, 0, doubled);
	context = aglCreateContext(format, NULL);
	CHECK(aglSetWindowRef(context, window));
	CHECK(aglSetCurrentContext(context));
	glGetIntegerv(GL_DOUBLEBUFFER, &value);
	CHECK(value == GL_TRUE);
	GLboolean flag = GL_FALSE;
	glGetBooleanv(GL_DOUBLEBUFFER, &flag);
	CHECK(flag == GL_TRUE);
	glGetIntegerv(GL_DRAW_BUFFER, &value);
	CHECK(value == GL_BACK);
	color(1, 1, 0);
	aglSwapBuffers(context);
	CHECK(shows(window, 0.5, 0.5, 0xffff00));
	color(0, 0, 1);
	glFlush();
	CHECK(shows(window, 0.5, 0.5, 0xffff00));
	glDeleteFramebuffersEXT(1, (const GLuint[]) { 1 });
	glDeleteRenderbuffersEXT(1, (const GLuint[]) { 1 });
	ownNames();
	flushTimes("double buffered");

	aglSetCurrentContext(NULL);
	aglDestroyContext(context);
	aglDestroyPixelFormat(format);
	DisposeWindow(window);
	if (unreadable)
		printf("%d pictures could not be read back and were not checked\n", unreadable);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
