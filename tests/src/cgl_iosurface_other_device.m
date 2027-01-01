// This file is part of Darling.
// Copyright (C) 2026 Lubos Dolezel

// What one context rendered into an IOSurface and flushed is what a context that does not share with it gets when it
// takes the surface as a texture, also when the two are of different devices: a context made before the program
// connected to the window system may be on the GPU while the window system's contexts are on a software renderer.
// (On a host with one renderer the two are on the same device.) Needs a window system.

#import <AppKit/AppKit.h>
#import <IOSurface/IOSurface.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/CGLIOSurface.h>
#import <OpenGL/gl.h>
#import <OpenGL/glext.h>
#include <stdio.h>

enum { kSide = 32 };

static int failures;

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static CGLContextObj newContext(void)
{
	CGLPixelFormatAttribute attributes[] = { (CGLPixelFormatAttribute) 0 };
	CGLPixelFormatObj format = NULL;
	CGLContextObj context = NULL;
	GLint screens = 0;

	CHECK(CGLChoosePixelFormat(attributes, &format, &screens) == kCGLNoError);
	CHECK(CGLCreateContext(format, NULL, &context) == kCGLNoError);
	CGLReleasePixelFormat(format);
	return context;
}

static GLuint surfaceTexture(CGLContextObj context, IOSurfaceRef surface)
{
	GLuint texture = 0;

	CHECK(CGLSetCurrentContext(context) == kCGLNoError);
	printf("renderer: %s\n", glGetString(GL_RENDERER));
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	CHECK(CGLTexImageIOSurface2D(context, GL_TEXTURE_2D, GL_RGBA8, kSide, kSide, GL_BGRA,
		GL_UNSIGNED_INT_8_8_8_8_REV, surface, 0) == kCGLNoError);
	return texture;
}

int main(void)
{
	@autoreleasepool {
		CGLContextObj producer = newContext();
		[NSApplication sharedApplication]; // the window system's renderer is known from here on
		CGLContextObj consumer = newContext();

		NSDictionary* properties = @{ (id) kIOSurfaceWidth: @(kSide), (id) kIOSurfaceHeight: @(kSide),
			(id) kIOSurfaceBytesPerElement: @4, (id) kIOSurfacePixelFormat: @((unsigned) 'BGRA') };
		IOSurfaceRef surface = IOSurfaceCreate((CFDictionaryRef) properties);
		CHECK(surface != NULL);

		GLuint texture = surfaceTexture(producer, surface), framebuffer = 0;
		glGenFramebuffersEXT(1, &framebuffer);
		glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
		glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, texture, 0);
		glViewport(0, 0, kSide, kSide);
		glClearColor(1, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glFlush();

		surfaceTexture(consumer, surface);
		static unsigned pixels[kSide * kSide];
		glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels);
		CHECK(glGetError() == GL_NO_ERROR);
		printf("pixel %08x\n", pixels[kSide * kSide / 2 + kSide / 2]);
		CHECK(pixels[kSide * kSide / 2 + kSide / 2] == 0xffff0000);

		CGLSetCurrentContext(NULL);
		CGLDestroyContext(consumer);
		CGLDestroyContext(producer);
		CFRelease(surface);
	}
	printf("failures=%d\n", failures);
	return failures != 0;
}
