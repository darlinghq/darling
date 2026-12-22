/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#include <AGL/agl.h>
#include <OpenGL/CGLContext.h>
#include <stdio.h>
#include <stdint.h>

extern AGLContext _AGLCreateContextForCFM(AGLPixelFormat, AGLContext);

static int failures;

#define CHECK(condition, message) do { \
	if (!(condition)) { \
		fprintf(stderr, "FAIL: %s\n", message); \
		failures++; \
	} \
} while (0)

int main(void)
{
	GLint attributes[] = { AGL_RGBA, AGL_NONE };
	AGLPixelFormat format = aglChoosePixelFormat(NULL, 0, attributes);
	CHECK(format != NULL, "pixel format is available");
	if (!format)
		return failures;

	AGLContext context = aglCreateContext(format, NULL);
	CHECK(context != NULL, "context is created");
	if (context) {
		CGLContextObj macro = (CGLContextObj) context;
		CHECK(macro->rend != NULL, "AGL context exposes the CGL renderer");
		CHECK(macro->disp.clear_color != NULL,
			"AGL context exposes the CGL dispatch table");
		CHECK(macro->disp.get_error != NULL,
			"AGL context exposes the complete CGL dispatch table");
		CHECK(aglSetCurrentContext(context), "AGL context can be made current");
		while (macro->disp.get_error(macro->rend) != GL_NO_ERROR)
			;
		macro->disp.clear(macro->rend, GL_COLOR_BUFFER_BIT);
		CHECK(macro->disp.get_error(macro->rend) == GL_NO_ERROR,
			"context without a drawable has a complete default framebuffer");
		macro->disp.hint(macro->rend, GL_TRANSFORM_HINT_APPLE, GL_NICEST);
		CHECK(macro->disp.get_error(macro->rend) == GL_NO_ERROR,
			"CGL dispatch accepts the Apple transform hint");
		aglSetCurrentContext(NULL);
		aglDestroyContext(context);
	}

	GLint retainedAttributes[] = { AGL_RGBA, AGL_DOUBLEBUFFER, AGL_NONE };
	AGLPixelFormat retainedFormat = aglChoosePixelFormat(NULL, 0, retainedAttributes);
	context = retainedFormat ? aglCreateContext(retainedFormat, NULL) : NULL;
	CHECK(context != NULL, "context for pixel-format lifetime test is created");
	if (retainedFormat)
		aglDestroyPixelFormat(retainedFormat);
	if (context)
		CHECK(aglDestroyContext(context), "context outlives its pixel-format wrapper");

	context = _AGLCreateContextForCFM(format, NULL);
	CHECK(context != NULL, "CFM context is created");
	if (context) {
		CGLContextObj macro = (CGLContextObj) context;
		uintptr_t vector = (uintptr_t)macro->disp.clear_color;
		uintptr_t *words = (uintptr_t *)vector;
		CHECK(vector != 0 && words[0] != 0 && words[1] == 0,
			"CFM dispatch entry is a code and TOC transition vector");
		aglDestroyContext(context);
	}
	aglDestroyPixelFormat(format);
	return failures;
}
