// Copyright (C) 2026 Lubos Dolezel
//
// What a Metal texture of a surface shows right after OpenGL flushed its
// rendering into the surface.
//
// A texture made from an IOSurface imports the surface's memory as a DMA-BUF
// without taking a lock, so nothing makes it wait for GL work submitted into
// that memory. On macOS the rendering is visible to any consumer once the
// producer has flushed. Each of 12 trials makes a fresh 1024x1024 surface filled
// grey, draws a heavy frame into it through a GL texture (several passes of an
// expensive fragment shader, then a solid pass; a frame that takes long enough
// for a reader that does not wait to see it half drawn), calls glFlush only,
// and at once reads the surface through a Metal texture (getBytes, a GPU copy
// of the imported image). A single stale read fails the test. A producer's
// flush that is not finished and a consumer that does not wait for it make
// every trial stale on a driver that draws asynchronously.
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

#define W 1024
#define H 1024
#define TRIALS 12
#define PASSES 6
#define ITERATIONS 400
#define GREY 0xff808080u
#define FINAL 0xff30c070u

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

// The first, middle and last texel of the Metal texture of the surface: their
// common value, or 0xdeadbeef.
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
	uint32_t middle = texels[(H / 2) * W + W / 2];
	return texels[0] == texels[W * H - 1] && texels[0] == middle ? texels[0] : 0xdeadbeefu;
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
		CHECK(heavyProgram != 0 && solidProgram != 0);
		if (!heavyProgram || !solidProgram)
			return 1;
		glGenVertexArrays(1, &vao);
		glBindVertexArray(vao);

		int stale = 0, exported = 0;
		for (int trial = 0; trial < TRIALS; trial++) {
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
			glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT);
			glUseProgram(heavyProgram);
			glUniform1i(glGetUniformLocation(heavyProgram, "count"), ITERATIONS);
			for (int i = 0; i < PASSES; i++)
				glDrawArrays(GL_TRIANGLES, 0, 3);
			glUseProgram(solidProgram);
			glDrawArrays(GL_TRIANGLES, 0, 3);
			glBindFramebuffer(GL_FRAMEBUFFER, 0);
			glFlush();
			uint32_t seen = metalPixel(device, surface);
			if (seen != FINAL && stale++ < 3)
				printf("trial %d: Metal sees %08x, GL rendered %08x\n", trial, seen, FINAL);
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
