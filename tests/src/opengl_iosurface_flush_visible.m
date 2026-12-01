// Copyright (C) 2026 Lubos Dolezel
//
// What another OpenGL context sees of a surface right after the producer
// flushed its rendering into it.
//
// On macOS, rendering into a texture specified from an IOSurface is in the
// surface once the producer has called glFlush: a context that then samples the
// surface, in this process or another, sees it. Where the host imports the
// surface's memory as a DMA-BUF the texture is that memory, and a flush that
// only submitted the work (all glFlush guarantees) leaves the rendering to the
// GPU or, with a software renderer, to its own threads, while the second context
// reads the memory. Nothing orders the read after the work: the DMA-BUF the
// second context imports carries no fence of the first context's work. So the
// producer's flush has to leave the rendering complete.
//
// Each trial makes a fresh 128x128 surface (64 KiB: a whole number of 4 KiB and
// of 16 KiB host pages, so it exports a DMA-BUF on either), fills it grey, renders a
// colour into it through a texture and flushes with glFlush only, and at once
// has a second context, which shares nothing with the producer, specify a
// rectangle texture from the surface and read it. Forty trials; a
// single stale read fails the test (a race shows in most trials on a software
// renderer, but not in every one).
//  - flush:     the rendering is complete at the flush;
//  - control:   the second context's read of a surface nothing has rendered
//               into yet is the grey the surface was filled with, not the colour
//               later rendered, so a stale read is told from a fresh one.
// The second context reads through a rectangle texture, as macOS applications do.
// A driver that refuses the GPU copy between the imported memory and a rectangle
// texture (Asahi's GL does) leaves that texture empty unless it falls back to the
// CPU copy, so the test also fails there when the fallback is missing.
// The test prints which path the producer's surface took (DMA-BUF export or
// copy); on a host that exports no surface it still has to hold.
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
#include <dlfcn.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#if __has_include(<IOSurface/IOSurfacePriv.h>)
#include <IOSurface/IOSurfacePriv.h>
#define HAVE_PRIVATE_HEADER 1
#endif

#ifndef GL_TEXTURE_RECTANGLE
#define GL_TEXTURE_RECTANGLE GL_TEXTURE_RECTANGLE_ARB
#endif

#define W 128
#define H 128
#define TRIALS 40

#define GREY 0xff808080u
#define RED 0xffff0000u
#define GREEN 0xff00ff00u

static int g_failures;
static CGLPixelFormatObj g_pixelFormat;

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

// A surface filled with GREY.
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

// Whether the surface exports a DMA-BUF (Darling only).
static bool exports(IOSurfaceRef surface) {
#ifdef HAVE_PRIVATE_HEADER
	_IOSurfaceDMABuf buffer = { .version = _IOSURFACE_DMABUF_VERSION, .fd = -1 };
	return _IOSurfaceGetDMABuf(surface, 0, &buffer);
#else
	(void) surface;
	return false;
#endif
}

// In the current context: texture (of target 2D) specified from surface.
static bool specify(GLuint texture, IOSurfaceRef surface) {
	glBindTexture(GL_TEXTURE_2D, texture);
	CGLError error = CGLTexImageIOSurface2D(CGLGetCurrentContext(), GL_TEXTURE_2D, GL_RGBA8, W, H,
		GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	return error == kCGLNoError;
}

// Renders a colour into the texture of framebuffer and unbinds it.
static void render(GLuint framebuffer, uint32_t color) {
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glViewport(0, 0, W, H);
	glClearColor(((color >> 16) & 0xff) / 255.0f, ((color >> 8) & 0xff) / 255.0f, (color & 0xff) / 255.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// What the consumer context sees of the surface as a rectangle texture of its
// own: the common value of the first and last texel, or 0xdeadbeef.
static uint32_t consumerPixel(CGLContextObj consumer, IOSurfaceRef surface) {
	static uint32_t texels[W * H];
	CGLContextObj previous = CGLGetCurrentContext();
	CGLSetCurrentContext(consumer);
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_RECTANGLE, texture);
	uint32_t result = 0xdeadbeefu;
	if (CGLTexImageIOSurface2D(consumer, GL_TEXTURE_RECTANGLE, GL_RGBA8, W, H, GL_BGRA,
			GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0) == kCGLNoError) {
		glGetTexImage(GL_TEXTURE_RECTANGLE, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, texels);
		result = texels[0] == texels[W * H - 1] ? texels[0] : 0xdeadbeefu;
	}
	glBindTexture(GL_TEXTURE_RECTANGLE, 0);
	glDeleteTextures(1, &texture);
	CGLSetCurrentContext(previous);
	return result;
}

struct producer {
	GLuint texture, framebuffer;
};

static bool startProducer(struct producer *p, IOSurfaceRef surface) {
	glGenTextures(1, &p->texture);
	if (!specify(p->texture, surface))
		return false;
	glGenFramebuffers(1, &p->framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, p->framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, p->texture, 0);
	bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return complete;
}

static void stopProducer(struct producer *p) {
	glDeleteFramebuffers(1, &p->framebuffer);
	glDeleteTextures(1, &p->texture);
}

static void flushCase(CGLContextObj producer, CGLContextObj consumer, int *exported) {
	int stale = 0;
	for (int trial = 0; trial < TRIALS; trial++) {
		uint32_t color = trial % 2 ? RED : GREEN;
		CGLSetCurrentContext(producer);
		IOSurfaceRef surface = createSurface();
		struct producer p;
		CHECK(surface != NULL);
		if (surface == NULL || !startProducer(&p, surface)) {
			printf("FAIL: no producer texture\n");
			g_failures++;
			if (surface != NULL)
				CFRelease(surface);
			return;
		}
		*exported += exports(surface);
		render(p.framebuffer, color);
		glFlush();
		uint32_t seen = consumerPixel(consumer, surface);
		if (seen != color) {
			if (stale++ < 3)
				printf("trial %d: consumer sees %08x, producer rendered %08x\n", trial, seen, color);
		}
		CGLSetCurrentContext(producer);
		stopProducer(&p);
		CFRelease(surface);
	}
	printf("flush: %d of %d trials stale\n", stale, TRIALS);
	CHECK(stale == 0);
}

static void controlCase(CGLContextObj producer, CGLContextObj consumer) {
	CGLSetCurrentContext(producer);
	IOSurfaceRef surface = createSurface();
	CHECK(surface != NULL);
	if (surface == NULL)
		return;
	// Nothing has rendered into the surface: the consumer sees the fill, which
	// is not what the producer renders later, so a stale read has a different
	// value from a fresh one.
	uint32_t before = consumerPixel(consumer, surface);
	CHECK(before == GREY);
	CHECK(before != RED && before != GREEN);
	CFRelease(surface);
}

int main(int argc, char **argv) {
	signal(SIGALRM, onAlarm);
	alarm(100);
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
	CGLContextObj producer = NULL, consumer = NULL;
	if (CGLChoosePixelFormat(attrs, &g_pixelFormat, &screens) != kCGLNoError || g_pixelFormat == NULL
		|| CGLCreateContext(g_pixelFormat, NULL, &producer) != kCGLNoError
		|| CGLCreateContext(g_pixelFormat, NULL, &consumer) != kCGLNoError) {
		printf("FAIL: no offscreen context\n");
		return 1;
	}
	CGLSetCurrentContext(producer);
	printf("renderer: %s\n", (const char *) glGetString(GL_RENDERER));
	CGLSetCurrentContext(NULL);

	// The race exists only where the texture is the surface's DMA-BUF memory, so
	// the test needs the export: without it (no writable /dev/udmabuf on the host,
	// or turned off in the org.darlinghq.iosurface defaults) it has nothing to
	// test and says so; any other reason for no export is a failure.
	CGLSetCurrentContext(producer);
	IOSurfaceRef probe = createSurface();
	bool canExport = probe != NULL && exports(probe);
	if (probe != NULL)
		CFRelease(probe);
	if (!canExport) {
		bool hostCan = access("/Volumes/SystemRoot/dev/udmabuf", R_OK | W_OK) == 0;
		CFPropertyListRef value = CFPreferencesCopyAppValue(CFSTR("DMABuf"), CFSTR("org.darlinghq.iosurface"));
		bool off = value != NULL && CFGetTypeID(value) == CFBooleanGetTypeID() && !CFBooleanGetValue(value);
		if (value)
			CFRelease(value);
		if (!hostCan || off || dlsym(RTLD_DEFAULT, "_IOSurfaceGetDMABuf") == NULL) {
			printf("SKIP: the surface has no DMA-BUF here (%s)\n",
				!hostCan ? "no usable /dev/udmabuf" : off ? "turned off in the defaults" : "not Darling");
			return 0;
		}
		printf("FAIL: the host can export surfaces but this one has no DMA-BUF\n");
		return 1;
	}
	CGLSetCurrentContext(NULL);

	int exported = 0;
	controlCase(producer, consumer);
	flushCase(producer, consumer, &exported);
	printf("producer surfaces that exported a DMA-BUF: %d of %d\n", exported, TRIALS);
	CHECK(exported == TRIALS);

	CGLSetCurrentContext(NULL);
	CGLReleaseContext(producer);
	CGLReleaseContext(consumer);
	CGLReleasePixelFormat(g_pixelFormat);
	printf(g_failures == 0 ? "PASS\n" : "FAIL: %d\n", g_failures);
	fflush(stdout);
	_exit(g_failures == 0 ? 0 : 1);
}
