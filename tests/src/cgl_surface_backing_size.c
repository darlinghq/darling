// Copyright (C) 2026 Lubos Dolezel
// CFLAGS: -framework OpenGL
//
// kCGLCPSurfaceBackingSize: a context starts with {0, 0}, CGLSetParameter takes any pair of sizes and
// CGLGetParameter reads the last one back; enabling kCGLCESurfaceBackingSize does not change it. Godot 4 sets it
// for each of its windows. Every expected value was measured on macOS 26.7.3.
#include <OpenGL/OpenGL.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL %d: %s\n", __LINE__, #cond); } } while (0)

static int reads(CGLContextObj ctx, GLint width, GLint height)
{
	GLint size[2] = { -7, -7 };
	return CGLGetParameter(ctx, kCGLCPSurfaceBackingSize, size) == kCGLNoError && size[0] == width && size[1] == height;
}

int main(void)
{
	CGLPixelFormatAttribute attrs[] = { kCGLPFAColorSize, (CGLPixelFormatAttribute) 24, (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj pf = NULL;
	GLint n = 0;
	CGLContextObj ctx = NULL, other = NULL;
	CHECK(CGLChoosePixelFormat(attrs, &pf, &n) == kCGLNoError && pf);
	CHECK(CGLCreateContext(pf, NULL, &ctx) == kCGLNoError && ctx);
	CHECK(CGLCreateContext(pf, NULL, &other) == kCGLNoError && other);
	if (!ctx || !other) {
		printf("FAIL: no context\n");
		return 1;
	}

	CHECK(reads(ctx, 0, 0));
	const GLint sizes[][2] = { { 720, 480 }, { 0, 0 }, { -1, 100 }, { 100, -1 } };
	for (int i = 0; i < 4; i++) {
		CHECK(CGLSetParameter(ctx, kCGLCPSurfaceBackingSize, sizes[i]) == kCGLNoError);
		CHECK(reads(ctx, sizes[i][0], sizes[i][1]));
	}
	CHECK(CGLEnable(ctx, kCGLCESurfaceBackingSize) == kCGLNoError);
	CHECK(reads(ctx, 100, -1));
	CHECK(CGLDisable(ctx, kCGLCESurfaceBackingSize) == kCGLNoError);
	CHECK(reads(ctx, 100, -1));
	CHECK(reads(other, 0, 0));

	CGLDestroyContext(other);
	CGLDestroyContext(ctx);
	CGLDestroyPixelFormat(pf);
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
