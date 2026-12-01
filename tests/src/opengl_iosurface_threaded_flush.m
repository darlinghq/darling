// Copyright (C) 2026 Lubos Dolezel
//
// What another thread sees of a surface right after a render thread flushed a
// frame into it, with the render thread's context still bound to it.
//
// The usual layout of a GL application is a render thread that makes its context
// current once and keeps it. A consumer on another thread (the main thread
// filling a texture from the surface, or locking it) cannot finish that thread's
// work by making its context current: that waits for the render thread, which
// never gives the context up. The producer's flush therefore leaves a fence
// that any thread can wait for. A frame here is heavy (several passes of an
// expensive fragment shader over 1024x1024 pixels, then a solid pass), so that
// a consumer that does not wait reads a frame that is still being drawn on a
// hardware driver (on a software renderer the producer's flush finishes the frame
// itself, so the test cannot fail there).
//
// Each trial makes a surface filled grey. The producer thread, which keeps its
// context, specifies a texture from it, draws the frame, flushes with glFlush
// only and reports. Then the main thread
//  - even trials: specifies a rectangle texture from the surface in a context of
//    its own and reads it;
//  - odd trials: locks the surface for reading and reads the memory.
// Every pixel sampled has to be the solid colour of the last pass. 20 trials.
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

#define W 1024
#define H 1024
#define PASSES 6
#define ITERATIONS 400
#define TRIALS 20
#define GREY 0xff808080u
#define FINAL 0xff30c070u

static int g_failures;
static CGLPixelFormatObj g_pixelFormat;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;
static IOSurfaceRef g_surface;
static bool g_render, g_done, g_quit, g_failed;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void onAlarm(int sig) {
	(void) sig;
	static const char message[] = "FAIL: timed out\n";
	write(1, message, sizeof(message) - 1);
	_exit(1);
}

static void setNumber(CFMutableDictionaryRef dict, CFStringRef key, int value) {
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &value);
	CFDictionarySetValue(dict, key, number);
	CFRelease(number);
}

static IOSurfaceRef createSurface(void) {
	CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	setNumber(props, kIOSurfaceWidth, W);
	setNumber(props, kIOSurfaceHeight, H);
	setNumber(props, kIOSurfaceBytesPerElement, 4);
	setNumber(props, kIOSurfacePixelFormat, 'BGRA');
	IOSurfaceRef surface = IOSurfaceCreate(props);
	CFRelease(props);
	if (surface == NULL)
		return NULL;
	IOSurfaceLock(surface, 0, NULL);
	unsigned char *base = IOSurfaceGetBaseAddress(surface);
	size_t bytesPerRow = IOSurfaceGetBytesPerRow(surface);
	for (size_t y = 0; y < H; y++)
		for (size_t x = 0; x < W; x++)
			*(uint32_t *) (base + y * bytesPerRow + x * 4) = GREY;
	IOSurfaceUnlock(surface, 0, NULL);
	return surface;
}

static GLuint compile(GLenum type, const char *source) {
	GLuint shader = glCreateShader(type);
	glShaderSource(shader, 1, &source, NULL);
	glCompileShader(shader);
	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	return ok ? shader : 0;
}

static GLuint program(const char *fragment) {
	static const char *vertex =
		"#version 150\n"
		"void main() {\n"
		"  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
		"  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
		"}\n";
	GLuint vs = compile(GL_VERTEX_SHADER, vertex), fs = compile(GL_FRAGMENT_SHADER, fragment);
	if (!vs || !fs)
		return 0;
	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);
	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	return ok ? prog : 0;
}

// The render thread: makes its context current once and keeps it bound.
static void *renderThread(void *unused) {
	(void) unused;
	CGLContextObj context = NULL;
	if (CGLCreateContext(g_pixelFormat, NULL, &context) != kCGLNoError || CGLSetCurrentContext(context) != kCGLNoError)
		goto failed;
	static const char *heavy =
		"#version 150\n"
		"uniform int count;\n"
		"out vec4 color;\n"
		"void main() {\n"
		"  float v = gl_FragCoord.x * 0.001;\n"
		"  for (int i = 0; i < count; i++)\n"
		"    v = sin(v * 1.0001 + float(i)) + 0.5 * cos(v);\n"
		"  color = vec4(fract(v), 0.25, 0.75, 1.0);\n"
		"}\n";
	static const char *solid =
		"#version 150\n"
		"out vec4 color;\n"
		"void main() { color = vec4(0x30 / 255.0, 0xc0 / 255.0, 0x70 / 255.0, 1.0); }\n";
	GLuint heavyProgram = program(heavy), solidProgram = program(solid), vao = 0;
	if (!heavyProgram || !solidProgram)
		goto failed;
	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	pthread_mutex_lock(&g_lock);
	g_done = true;
	pthread_cond_broadcast(&g_cond);
	for (;;) {
		while (!g_render && !g_quit)
			pthread_cond_wait(&g_cond, &g_lock);
		if (g_quit)
			break;
		g_render = false;
		IOSurfaceRef surface = g_surface;
		pthread_mutex_unlock(&g_lock);

		GLuint texture = 0, framebuffer = 0;
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		bool ok = CGLTexImageIOSurface2D(context, GL_TEXTURE_2D, GL_RGBA8, W, H, GL_BGRA,
			GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0) == kCGLNoError;
		glGenFramebuffers(1, &framebuffer);
		glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
		ok = ok && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		glViewport(0, 0, W, H);
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		glUseProgram(heavyProgram);
		glUniform1i(glGetUniformLocation(heavyProgram, "count"), ITERATIONS);
		for (int i = 0; i < PASSES; i++)
			glDrawArrays(GL_TRIANGLES, 0, 3);
		glUseProgram(solidProgram);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		// Unbound, so that no later call of this thread is noted as more
		// rendering, and flushed, nothing more.
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glFlush();

		pthread_mutex_lock(&g_lock);
		if (!ok)
			g_failed = true;
		g_done = true;
		pthread_cond_broadcast(&g_cond);
		pthread_mutex_unlock(&g_lock);
		// The texture and framebuffer stay: the context is kept as it is.
		pthread_mutex_lock(&g_lock);
	}
	pthread_mutex_unlock(&g_lock);
	return NULL;
failed:
	pthread_mutex_lock(&g_lock);
	g_failed = true;
	g_done = true;
	pthread_cond_broadcast(&g_cond);
	pthread_mutex_unlock(&g_lock);
	return NULL;
}

// Samples of the surface's memory, under a lock: how many are not FINAL.
static int wrongInMemory(IOSurfaceRef surface) {
	int wrong = 0;
	IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL);
	unsigned char *base = IOSurfaceGetBaseAddress(surface);
	size_t bytesPerRow = IOSurfaceGetBytesPerRow(surface);
	for (size_t y = 0; y < H; y += 64)
		for (size_t x = 0; x < W; x += 64)
			if (*(uint32_t *) (base + y * bytesPerRow + x * 4) != FINAL)
				wrong++;
	IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
	return wrong;
}

// The same through a rectangle texture of the main thread's own context.
static int wrongInTexture(CGLContextObj mine, IOSurfaceRef surface) {
	static uint32_t texels[W * H];
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_RECTANGLE, texture);
	int wrong = W * H;
	if (CGLTexImageIOSurface2D(mine, GL_TEXTURE_RECTANGLE, GL_RGBA8, W, H, GL_BGRA,
			GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0) == kCGLNoError) {
		glGetTexImage(GL_TEXTURE_RECTANGLE, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, texels);
		wrong = 0;
		for (size_t y = 0; y < H; y += 64)
			for (size_t x = 0; x < W; x += 64)
				if (texels[y * W + x] != FINAL)
					wrong++;
	}
	glBindTexture(GL_TEXTURE_RECTANGLE, 0);
	glDeleteTextures(1, &texture);
	return wrong;
}

int main(int argc, char **argv) {
	signal(SIGALRM, onAlarm);
	alarm(120);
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

	pthread_t thread;
	pthread_create(&thread, NULL, renderThread, NULL);
	pthread_mutex_lock(&g_lock);
	while (!g_done)
		pthread_cond_wait(&g_cond, &g_lock);
	g_done = false;
	pthread_mutex_unlock(&g_lock);
	CHECK(!g_failed);
	if (g_failed)
		return 1;

	CGLSetCurrentContext(mine);
	int staleTexture = 0, staleLock = 0, textureTrials = 0, lockTrials = 0;
	for (int trial = 0; trial < TRIALS; trial++) {
		IOSurfaceRef surface = createSurface();
		CHECK(surface != NULL);
		if (surface == NULL)
			break;
		pthread_mutex_lock(&g_lock);
		g_surface = surface;
		g_render = true;
		g_done = false;
		pthread_cond_broadcast(&g_cond);
		while (!g_done)
			pthread_cond_wait(&g_cond, &g_lock);
		pthread_mutex_unlock(&g_lock);
		CHECK(!g_failed);
		int wrong;
		if (trial % 2 == 0) {
			wrong = wrongInTexture(mine, surface);
			textureTrials++;
			if (wrong != 0 && staleTexture++ < 2)
				printf("trial %d (texture): %d of the samples are not the final frame\n", trial, wrong);
		} else {
			wrong = wrongInMemory(surface);
			lockTrials++;
			if (wrong != 0 && staleLock++ < 2)
				printf("trial %d (lock): %d of the samples are not the final frame\n", trial, wrong);
		}
		CFRelease(surface);
	}
	printf("rectangle texture of another thread: %d of %d trials stale; lock of another thread: %d of %d trials stale\n",
		staleTexture, textureTrials, staleLock, lockTrials);
	CHECK(staleTexture == 0);
	CHECK(staleLock == 0);

	pthread_mutex_lock(&g_lock);
	g_quit = true;
	pthread_cond_broadcast(&g_cond);
	pthread_mutex_unlock(&g_lock);
	pthread_join(thread, NULL);
	printf(g_failures == 0 ? "PASS\n" : "FAIL: %d\n", g_failures);
	fflush(stdout);
	_exit(g_failures == 0 ? 0 : 1);
}
