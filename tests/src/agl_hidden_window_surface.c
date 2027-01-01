// Copyright (C) 2027 Lubos Dolezel
//
// AGL: the drawable of a context is as large as its window (AGL Reference: aglUpdateContext is to be called when the
// window's size changes) and holds all that is drawn there, also while the window has not been shown yet and wherever it
// is: also with a part of it outside of the screen. A program may read its contents, or take them as a texture, without
// ever showing the window. The window is then resized while it is hidden, moved to the screen and shown.
// Needs a window system (X11 or Wayland) and a GL driver. Exits non-zero on failure.
#include <Carbon/Carbon.h>
#include <AGL/agl.h>
#include <OpenGL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// a window of a 64-bit program is always a compositing one
#ifdef __LP64__
#define ATTRIBUTES kWindowCompositingAttribute
#else
#define ATTRIBUTES 0
#endif

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void quitTimer(EventLoopTimerRef timer, void *data) { QuitApplicationEventLoop(); }

// Lets the window system show the window.
static void runEventLoop(double seconds)
{
	EventLoopTimerRef timer;
	EventLoopTimerUPP callback = NewEventLoopTimerUPP(quitTimer);
	InstallEventLoopTimer(GetMainEventLoop(), seconds, 0, callback, NULL, &timer);
	RunApplicationEventLoop();
	RemoveEventLoopTimer(timer);
	DisposeEventLoopTimerUPP(callback);
}

// Fills the drawable with a color of its own for each quarter and counts the pixels that do not come back.
static int wrongPixels(int width, int height)
{
	static const unsigned char colors[4][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}};
	glDisable(GL_DITHER);
	glEnable(GL_SCISSOR_TEST);
	for (int i = 0; i < 4; i++) {
		int x = (i & 1) ? width / 2 : 0, y = (i & 2) ? height / 2 : 0;
		glScissor(x, y, width - width / 2, height - height / 2);
		glClearColor(colors[i][0] / 255.0f, colors[i][1] / 255.0f, colors[i][2] / 255.0f, 1);
		glClear(GL_COLOR_BUFFER_BIT);
	}
	glDisable(GL_SCISSOR_TEST);

	unsigned char *pixels = malloc((size_t) width * height * 4);
	memset(pixels, 7, (size_t) width * height * 4);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	int wrong = 0;
	for (int y = 0; y < height; y++)
		for (int x = 0; x < width; x++) {
			int i = (x >= width / 2) + 2 * (y >= height / 2);
			if (memcmp(pixels + ((size_t) y * width + x) * 4, colors[i], 3) != 0)
				wrong++;
		}
	free(pixels);
	if (wrong)
		printf("   %d of %d x %d pixels are wrong\n", wrong, width, height);
	return wrong;
}

static void check(int left, int top, int width, int height, int doubleBuffered)
{
	printf("%d x %d at %d,%d, %s buffered\n", width, height, left, top, doubleBuffered ? "double" : "single");
	Rect bounds = {top, left, top + height, left + width};
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kPlainWindowClass, ATTRIBUTES, &bounds, &window) == noErr);
	GLint attributes[] = {AGL_RGBA, AGL_RED_SIZE, 8, doubleBuffered ? AGL_DOUBLEBUFFER : AGL_NONE, AGL_NONE};
	AGLPixelFormat format = aglChoosePixelFormat(NULL, 0, attributes);
	AGLContext context = aglCreateContext(format, NULL);
	CHECK(context != NULL);
	if (!window || !context)
		return;
	CHECK(aglSetWindowRef(context, window));
	CHECK(aglSetCurrentContext(context));

	// the initial viewport is the size of the drawable
	GLint viewport[4] = {0, 0, 0, 0};
	glGetIntegerv(GL_VIEWPORT, viewport);
	CHECK(viewport[2] == width && viewport[3] == height);
	CHECK(wrongPixels(width, height) == 0);

	// smaller and larger, still hidden
	SizeWindow(window, width / 2, height / 2, false);
	CHECK(aglUpdateContext(context));
	CHECK(wrongPixels(width / 2, height / 2) == 0);
	SizeWindow(window, width - 10, height - 10, false);
	CHECK(aglUpdateContext(context));
	CHECK(wrongPixels(width - 10, height - 10) == 0);

	// shown, with all of it on the screen
	SizeWindow(window, 200, 150, false);
	MoveWindow(window, 60, 60, false);
	CHECK(aglUpdateContext(context));
	ShowWindow(window);
	CHECK(aglUpdateContext(context));
	CHECK(wrongPixels(200, 150) == 0);
	if (doubleBuffered)
		aglSwapBuffers(context);
	else
		glFlush();
	runEventLoop(0.2);
	CHECK(wrongPixels(200, 150) == 0);
	CHECK(glGetError() == GL_NO_ERROR);

	aglSetCurrentContext(NULL);
	aglSetWindowRef(context, NULL);
	aglDestroyContext(context);
	aglDestroyPixelFormat(format);
	DisposeWindow(window);
}

int main(void)
{
	CGRect screen = CGDisplayBounds(CGMainDisplayID());
	int width = screen.size.width, height = screen.size.height;
	for (int doubleBuffered = 0; doubleBuffered < 2; doubleBuffered++) {
		check(50, 50, 256, 256, doubleBuffered);
		// as large as the screen, but not at its origin
		check(50, 50, width, height, doubleBuffered);
		// all but a corner is outside
		check(width - 40, height - 40, 300, 200, doubleBuffered);
	}
	printf(g_failures ? "FAIL agl_hidden_window_surface\n" : "PASS agl_hidden_window_surface\n");
	return g_failures != 0;
}
