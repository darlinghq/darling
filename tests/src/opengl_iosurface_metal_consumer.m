// Copyright (C) 2026 Lubos Dolezel
//
// What a Metal texture of a surface shows right after OpenGL flushed its
// rendering into the surface.
//
// A texture made from an IOSurface imports the surface's memory as a DMA-BUF
// without taking a lock, so nothing makes it wait for GL work submitted into
// that memory. On macOS the rendering is visible to any consumer once the
// producer has flushed. Each of 40 trials makes a fresh 128x128 surface filled
// grey, renders a colour into it through a GL texture (framebuffer unbound),
// calls glFlush only, and at once reads the surface through a Metal texture
// (getBytes, a GPU copy of the imported image). A single stale read fails the
// test. Where GL and Metal are on one GPU driver that orders them through the
// buffer's kernel fences this holds without a wait; a software renderer needs
// the producer's flush to have finished the work.
//
// The test needs the DMA-BUF export (the race is in the imported memory) and a
// Metal device; it prints SKIP, and passes, without them.
#define GL_GLEXT_PROTOTYPES 1
#define GL_SILENCE_DEPRECATION 1
#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOSurface/IOSurface.h>
#include <IOSurface/IOSurfacePriv.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/CGLIOSurface.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define W 128
#define H 128
#define TRIALS 40
#define GREY 0xff808080u
#define RED 0xffff0000u
#define GREEN 0xff00ff00u

static int g_failures;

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

static bool exports(IOSurfaceRef surface) {
	_IOSurfaceDMABuf buffer = { .version = _IOSURFACE_DMABUF_VERSION, .fd = -1 };
	return _IOSurfaceGetDMABuf(surface, 0, &buffer);
}

// The first and last texel of the Metal texture of the surface, or 0xdeadbeef.
static uint32_t metalPixel(id<MTLDevice> device, IOSurfaceRef surface) {
	MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
		width:W height:H mipmapped:NO];
	d.usage = MTLTextureUsageShaderRead;
	d.storageMode = MTLStorageModeShared;
	id<MTLTexture> texture = [device newTextureWithDescriptor:d iosurface:surface plane:0];
	if (texture == nil)
		return 0xdeadbeefu;
	static uint32_t texels[W * H];
	[texture getBytes:texels bytesPerRow:W * 4 fromRegion:MTLRegionMake2D(0, 0, W, H) mipmapLevel:0];
	[texture release];
	return texels[0] == texels[W * H - 1] ? texels[0] : 0xdeadbeefu;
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
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		if (device == nil) {
			printf("SKIP: no Metal device\n");
			return 0;
		}
		CGLPixelFormatAttribute attrs[] = {
			kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute) kCGLOGLPVersion_3_2_Core,
			kCGLPFAColorSize, (CGLPixelFormatAttribute) 24,
			kCGLPFAAlphaSize, (CGLPixelFormatAttribute) 8,
			(CGLPixelFormatAttribute) 0
		};
		GLint screens = 0;
		CGLPixelFormatObj pixelFormat = NULL;
		CGLContextObj context = NULL;
		if (CGLChoosePixelFormat(attrs, &pixelFormat, &screens) != kCGLNoError || pixelFormat == NULL
			|| CGLCreateContext(pixelFormat, NULL, &context) != kCGLNoError) {
			printf("FAIL: no offscreen context\n");
			return 1;
		}
		CGLSetCurrentContext(context);
		printf("renderer: %s, Metal device: %s\n", (const char *) glGetString(GL_RENDERER), [[device name] UTF8String]);

		int stale = 0, exported = 0;
		for (int trial = 0; trial < TRIALS; trial++) {
			uint32_t color = trial % 2 ? RED : GREEN;
			IOSurfaceRef surface = createSurface();
			CHECK(surface != NULL);
			if (surface == NULL)
				break;
			GLuint texture = 0, framebuffer = 0;
			glGenTextures(1, &texture);
			glBindTexture(GL_TEXTURE_2D, texture);
			CHECK(CGLTexImageIOSurface2D(context, GL_TEXTURE_2D, GL_RGBA8, W, H, GL_BGRA,
				GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0) == kCGLNoError);
			glBindTexture(GL_TEXTURE_2D, 0);
			exported += exports(surface);
			glGenFramebuffers(1, &framebuffer);
			glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
			glViewport(0, 0, W, H);
			glClearColor(((color >> 16) & 0xff) / 255.0f, ((color >> 8) & 0xff) / 255.0f, (color & 0xff) / 255.0f, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT);
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			glFlush();
			uint32_t seen = metalPixel(device, surface);
			if (seen != color && stale++ < 3)
				printf("trial %d: Metal sees %08x, GL rendered %08x\n", trial, seen, color);
			glDeleteFramebuffers(1, &framebuffer);
			glDeleteTextures(1, &texture);
			CFRelease(surface);
		}
		printf("surfaces that exported a DMA-BUF: %d of %d\n", exported, TRIALS);
		if (exported == 0) {
			printf("SKIP: no surface exported a DMA-BUF here\n");
			return 0;
		}
		printf("Metal read: %d of %d trials stale\n", stale, TRIALS);
		CHECK(exported == TRIALS);
		CHECK(stale == 0);
	}
	printf(g_failures == 0 ? "PASS\n" : "FAIL: %d\n", g_failures);
	fflush(stdout);
	_exit(g_failures == 0 ? 0 : 1);
}
