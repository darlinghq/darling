// Copyright (C) 2026 Lubos Dolezel
//
// Specifying a texture from a surface does not wait for a context that another
// thread holds.
//
// A texture that the CPU fills from a surface's memory (a rectangle texture
// where the GPU copy is not used or is refused) must not read the memory
// before the GL work that other contexts have submitted into it is finished,
// which is what a lock of the surface waits for. The call does so by making the
// contexts that have textures on the surface current for a glFinish. A context
// that another thread holds cannot be made current without asking that thread
// to give it up and waiting for the answer (up to 10 seconds, until the thread
// next locks or unlocks the context), and a thread that draws and then does
// something else for a long time never answers. The call has to skip such a
// context, as the contract of the IOSurface callbacks says, and return at once.
//
// A producer thread makes a context current, renders into a texture specified
// from a surface and flushes, and keeps the context (no CGLLockContext, no
// other GL call) while the main thread specifies a rectangle texture from the
// same surface in a context of its own and times the call. The call has to
// succeed and take well under the hand-off wait.
//
// Needs an offscreen OpenGL context. AppKit is set up first so that the window
// system's display is the one used, unless the argument --no-window-system is
// given.
#define GL_GLEXT_PROTOTYPES 1
#define GL_SILENCE_DEPRECATION 1
#import <AppKit/AppKit.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOSurface/IOSurface.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/CGLIOSurface.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef GL_TEXTURE_RECTANGLE
#define GL_TEXTURE_RECTANGLE GL_TEXTURE_RECTANGLE_ARB
#endif

#define W 128
#define H 128
#define LIMIT_MS 3000.0

static int g_failures;
static CGLPixelFormatObj g_pixelFormat;
static IOSurfaceRef g_surface;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;
static bool g_producerReady, g_mainDone, g_producerFailed;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void onAlarm(int sig) {
	(void) sig;
	static const char message[] = "FAIL: timed out\n";
	write(1, message, sizeof(message) - 1);
	_exit(1);
}

static double nowMs(void) {
	static mach_timebase_info_data_t timebase;
	if (timebase.denom == 0)
		mach_timebase_info(&timebase);
	return (double) mach_absolute_time() * timebase.numer / timebase.denom / 1e6;
}

static void setNumber(CFMutableDictionaryRef dict, CFStringRef key, int value) {
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &value);
	CFDictionarySetValue(dict, key, number);
	CFRelease(number);
}

static void *producer(void *unused) {
	(void) unused;
	CGLContextObj context = NULL;
	GLuint texture = 0, framebuffer = 0;
	if (CGLCreateContext(g_pixelFormat, NULL, &context) != kCGLNoError || CGLSetCurrentContext(context) != kCGLNoError)
		goto fail;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	if (CGLTexImageIOSurface2D(context, GL_TEXTURE_2D, GL_RGBA8, W, H, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV,
			g_surface, 0) != kCGLNoError)
		goto fail;
	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
	glViewport(0, 0, W, H);
	glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glFlush();
	pthread_mutex_lock(&g_lock);
	g_producerReady = true;
	pthread_cond_broadcast(&g_cond);
	// Keep the context, doing nothing with it, until the main thread is done.
	while (!g_mainDone)
		pthread_cond_wait(&g_cond, &g_lock);
	pthread_mutex_unlock(&g_lock);
	CGLSetCurrentContext(NULL);
	return NULL;
fail:
	pthread_mutex_lock(&g_lock);
	g_producerFailed = true;
	g_producerReady = true;
	pthread_cond_broadcast(&g_cond);
	pthread_mutex_unlock(&g_lock);
	return NULL;
}

int main(int argc, char **argv) {
	signal(SIGALRM, onAlarm);
	alarm(60);
	setvbuf(stdout, NULL, _IOLBF, 0);

	if (argc < 2 || strcmp(argv[1], "--no-window-system") != 0) {
		@autoreleasepool {
			[NSApplication sharedApplication];
		}
	}

	CGLPixelFormatAttribute attrs[] = {
		kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute) kCGLOGLPVersion_3_2_Core,
		kCGLPFAColorSize, (CGLPixelFormatAttribute) 24,
		kCGLPFAAlphaSize, (CGLPixelFormatAttribute) 8,
		(CGLPixelFormatAttribute) 0
	};
	GLint screens = 0;
	CGLContextObj mine = NULL;
	if (CGLChoosePixelFormat(attrs, &g_pixelFormat, &screens) != kCGLNoError || g_pixelFormat == NULL
		|| CGLCreateContext(g_pixelFormat, NULL, &mine) != kCGLNoError) {
		printf("FAIL: no offscreen context\n");
		return 1;
	}

	CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	setNumber(props, kIOSurfaceWidth, W);
	setNumber(props, kIOSurfaceHeight, H);
	setNumber(props, kIOSurfaceBytesPerElement, 4);
	setNumber(props, kIOSurfacePixelFormat, 'BGRA');
	g_surface = IOSurfaceCreate(props);
	CFRelease(props);
	CHECK(g_surface != NULL);
	if (g_surface == NULL)
		return 1;

	pthread_t thread;
	pthread_create(&thread, NULL, producer, NULL);
	pthread_mutex_lock(&g_lock);
	while (!g_producerReady)
		pthread_cond_wait(&g_cond, &g_lock);
	pthread_mutex_unlock(&g_lock);
	CHECK(!g_producerFailed);

	CGLSetCurrentContext(mine);
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_RECTANGLE, texture);
	double start = nowMs();
	CGLError error = CGLTexImageIOSurface2D(mine, GL_TEXTURE_RECTANGLE, GL_RGBA8, W, H, GL_BGRA,
		GL_UNSIGNED_INT_8_8_8_8_REV, g_surface, 0);
	double elapsed = nowMs() - start;
	printf("CGLTexImageIOSurface2D while another thread holds the producer context: %.0f ms\n", elapsed);
	CHECK(error == kCGLNoError);
	CHECK(elapsed < LIMIT_MS);

	pthread_mutex_lock(&g_lock);
	g_mainDone = true;
	pthread_cond_broadcast(&g_cond);
	pthread_mutex_unlock(&g_lock);
	pthread_join(thread, NULL);

	CGLSetCurrentContext(NULL);
	CGLReleaseContext(mine);
	CGLReleasePixelFormat(g_pixelFormat);
	printf(g_failures == 0 ? "PASS\n" : "FAIL: %d\n", g_failures);
	fflush(stdout);
	_exit(g_failures == 0 ? 0 : 1);
}
