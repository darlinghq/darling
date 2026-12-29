// Copyright (C) 2026 Lubos Dolezel
//
// Prints what a program learns about its renderer: the accelerated property of CGL's first renderer and the GL_RENDERER
// of a context. cgl_renderer_accelerated.sh runs it built for several architectures, which have to agree.
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
	alarm(60);
	CGLRendererInfoObj info = NULL;
	GLint count = 0, accelerated = -1;
	if (CGLQueryRendererInfo(0xFFFFFFFFu, &info, &count) != kCGLNoError || count < 1
		|| CGLDescribeRenderer(info, 0, kCGLRPAccelerated, &accelerated) != kCGLNoError) {
		printf("FAIL renderer information\n");
		return 1;
	}
	CGLPixelFormatAttribute attributes[] = { (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj format = NULL;
	CGLContextObj context = NULL;
	GLint formats = 0;
	if (CGLChoosePixelFormat(attributes, &format, &formats) != kCGLNoError || !format
		|| CGLCreateContext(format, NULL, &context) != kCGLNoError || CGLSetCurrentContext(context) != kCGLNoError) {
		printf("FAIL context\n");
		return 1;
	}
	const char *renderer = (const char *) glGetString(GL_RENDERER);
	printf("accelerated %d, renderer %s\n", accelerated, renderer ? renderer : "(none)");
	return 0;
}
