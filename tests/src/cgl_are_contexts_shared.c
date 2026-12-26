// Copyright (C) 2026 Lubos Dolezel
//
// CGLAreContextsShared(a, b), private: covers the QUIRK in OpenGL.c. Observed on macOS 15.8.4 (arm64 and x86_64) with
// b created to share with a, d with b, and c with none:
//  - 1 for a,b and b,a, for a,d (which share through b), and for a,a;
//  - 0 for a,c and c,d, and for a,NULL and NULL,a.
//
// Needs an offscreen OpenGL context (a host EGL driver).
#include <OpenGL/OpenGL.h>
#include <dlfcn.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	CGLPixelFormatAttribute attrs[] = { 0 };
	CGLPixelFormatObj format = NULL;
	GLint screens = 0;
	CGLContextObj a = NULL, b = NULL, c = NULL, d = NULL;

	// Looked up by name: no SDK header declares it, and a missing one is a plain failure.
	int (*shared)(CGLContextObj, CGLContextObj) =
		(int (*)(CGLContextObj, CGLContextObj)) dlsym(RTLD_DEFAULT, "CGLAreContextsShared");
	if (!shared) {
		printf("FAIL: CGLAreContextsShared is missing\n");
		return 1;
	}

	CHECK(CGLChoosePixelFormat(attrs, &format, &screens) == kCGLNoError);
	CHECK(CGLCreateContext(format, NULL, &a) == kCGLNoError);
	CHECK(CGLCreateContext(format, a, &b) == kCGLNoError);
	CHECK(CGLCreateContext(format, NULL, &c) == kCGLNoError);
	CHECK(CGLCreateContext(format, b, &d) == kCGLNoError);
	if (!a || !b || !c || !d) {
		printf("FAIL: contexts not created\n");
		return 1;
	}

	CHECK(shared(a, b) == 1);
	CHECK(shared(b, a) == 1);
	CHECK(shared(a, c) == 0);
	CHECK(shared(a, a) == 1);
	CHECK(shared(a, d) == 1);
	CHECK(shared(c, d) == 0);
	CHECK(shared(a, NULL) == 0);
	CHECK(shared(NULL, a) == 0);

	CGLDestroyContext(d);
	CGLDestroyContext(c);
	CGLDestroyContext(b);
	CGLDestroyContext(a);
	CGLDestroyPixelFormat(format);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
