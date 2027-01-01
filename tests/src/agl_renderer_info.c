// Copyright (C) 2026 Lubos Dolezel
//
// AGL renderer information describes CGL's renderers: aglNextRendererInfo() walks as many renderers as CGL has, and
// aglDescribeRenderer() gives for each what CGLDescribeRenderer() gives, the video and texture memory included.
#include <AGL/agl.h>
#include <OpenGL/OpenGL.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);

	CGLRendererInfoObj cgl = NULL;
	GLint count = 0;
	CHECK(CGLQueryRendererInfo(0xFFFFFFFFu, &cgl, &count) == kCGLNoError);
	AGLRendererInfo first = aglQueryRendererInfo(NULL, 0);
	CHECK(first != NULL);
	if (!cgl || !first) {
		printf("FAILED\n");
		return 1;
	}

	static const GLint properties[] = { AGL_RENDERER_ID, AGL_ACCELERATED, AGL_ROBUST, AGL_MP_SAFE, AGL_WINDOW,
	    AGL_BACKING_STORE, AGL_COMPLIANT, AGL_FULLSCREEN, AGL_OFFSCREEN, AGL_VIDEO_MEMORY, AGL_TEXTURE_MEMORY,
	    AGL_RENDERER_COUNT };
	AGLRendererInfo renderer = first;
	GLint seen = 0;
	for (; renderer && seen < count; renderer = aglNextRendererInfo(renderer), seen++) {
		for (size_t i = 0; i < sizeof(properties) / sizeof(properties[0]); i++) {
			GLint expected = 0x5a5a, value = 0x3c3c;
			CHECK(CGLDescribeRenderer(cgl, seen, (CGLRendererProperty) properties[i], &expected) == kCGLNoError);
			CHECK(aglDescribeRenderer(renderer, properties[i], &value));
			if (value != expected)
				printf("renderer %d property %d: AGL %d, CGL %d\n", seen, properties[i], value, expected);
			CHECK(value == expected);
		}
	}
	CHECK(seen == count);
	CHECK(renderer == NULL);

	GLint value = 0;
	aglGetError();
	CHECK(!aglDescribeRenderer(first, 31337, &value));
	CHECK(aglGetError() == AGL_BAD_PROPERTY);

	aglDestroyRendererInfo(first);
	CHECK(aglGetError() == AGL_NO_ERROR);
	CGLDestroyRendererInfo(cgl);
	puts(g_failures ? "FAILED" : "PASSED");
	return g_failures != 0;
}
