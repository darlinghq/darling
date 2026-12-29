/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// glGetString() of a current CGL context, from ARM64 code. OpenGL.framework answers GL_VERSION,
// GL_SHADING_LANGUAGE_VERSION and GL_EXTENSIONS from what the host's context reports, which it asks through the GL
// functions eglGetProcAddress() gives: host functions the ARM64 code calls through pointers. Prints the strings and
// PASS when each is a string that starts as its kind of string should, SKIP when no context can be made (no host GL).
// Build: clang -target arm64-apple-macos11 -framework OpenGL dynarmic-cgl-strings-guest.c, sign, run in the prefix.

#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdio.h>
#include <string.h>

static int digits_dot_digits(const char* s)
{
	if (!s || s[0] < '0' || s[0] > '9')
		return 0;
	while (*s >= '0' && *s <= '9')
		s++;
	return *s == '.' && s[1] >= '0' && s[1] <= '9';
}

int main(void)
{
	CGLPixelFormatAttribute attributes[] = { kCGLPFAAccelerated, kCGLPFAColorSize, 24, 0 };
	CGLPixelFormatObj format = NULL;
	GLint count = 0;
	CGLContextObj context = NULL;
	if (CGLChoosePixelFormat(attributes, &format, &count) != kCGLNoError || !format ||
		CGLCreateContext(format, NULL, &context) != kCGLNoError || !context) {
		printf("SKIP: no CGL context\n");
		return 0;
	}
	CGLDestroyPixelFormat(format);
	if (CGLSetCurrentContext(context) != kCGLNoError) {
		printf("FAIL: CGLSetCurrentContext\n");
		return 1;
	}

	int failures = 0;
	const char* version = (const char*)glGetString(GL_VERSION);
	const char* glsl = (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION);
	const char* extensions = (const char*)glGetString(GL_EXTENSIONS);
	const char* renderer = (const char*)glGetString(GL_RENDERER);
	printf("version: %s\nshading language: %s\nrenderer: %s\n", version ? version : "(null)",
		glsl ? glsl : "(null)", renderer ? renderer : "(null)");
	if (!digits_dot_digits(version)) {
		printf("FAIL: GL_VERSION\n");
		failures++;
	}
	if (!digits_dot_digits(glsl)) {
		printf("FAIL: GL_SHADING_LANGUAGE_VERSION\n");
		failures++;
	}
	if (!extensions || !strstr(extensions, "GL_")) {
		printf("FAIL: GL_EXTENSIONS\n");
		failures++;
	}
	if (!renderer || !*renderer) {
		printf("FAIL: GL_RENDERER\n");
		failures++;
	}

	CGLSetCurrentContext(NULL);
	CGLDestroyContext(context);
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
