/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

/*
 * CAEAGLLayer (QuartzCore) as an EAGLDrawable for OpenGLES.framework's
 * EAGLContext: the public iOS contract is a CALayer subclass that is opaque by
 * default, has drawableProperties and presentsWithTransaction, and is a
 * render target for -renderbufferStorage:fromDrawable: and
 * -presentRenderbuffer:. 64-bit only, as OpenGLES is. Needs DISPLAY for the
 * window the layer is shown in.
 */

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/EAGLDrawable.h>
#import <OpenGLES/ES2/gl.h>

#include <stdio.h>
#include <stdlib.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

/* Reads the pixel at (x, y) of an image into r, g, b, a (RGBA order). */
static BOOL read_pixel(CGImageRef image, size_t x, size_t y, unsigned char px[4])
{
	unsigned char buf[4] = { 0 };
	CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
	CGContextRef ctx = CGBitmapContextCreate(buf, 1, 1, 8, 4, cs, kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(cs);
	if (ctx == NULL)
		return NO;
	CGContextDrawImage(ctx, CGRectMake(-(CGFloat)x, -(CGFloat)(CGImageGetHeight(image) - 1 - y),
	                                   CGImageGetWidth(image), CGImageGetHeight(image)), image);
	CGContextRelease(ctx);
	for (int i = 0; i < 4; i++)
		px[i] = buf[i];
	return YES;
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];

		/* The class and its defaults. */
		CAEAGLLayer *layer = [CAEAGLLayer layer];
		CHECK(layer != nil);
		CHECK([layer isKindOfClass:[CALayer class]]);
		CHECK([layer conformsToProtocol:@protocol(EAGLDrawable)]);
		CHECK([layer isOpaque]);
		CHECK(layer.drawableProperties == nil);
		CHECK(!layer.presentsWithTransaction);
		layer.presentsWithTransaction = YES;
		CHECK(layer.presentsWithTransaction);
		layer.presentsWithTransaction = NO;

		/* drawableProperties are copied. */
		NSMutableDictionary *props = [NSMutableDictionary dictionaryWithObjectsAndKeys:
			kEAGLColorFormatRGBA8, kEAGLDrawablePropertyColorFormat, nil];
		layer.drawableProperties = props;
		[props setObject:@YES forKey:kEAGLDrawablePropertyRetainedBacking];
		CHECK([layer.drawableProperties count] == 1);
		CHECK([[layer.drawableProperties objectForKey:kEAGLDrawablePropertyColorFormat]
			isEqual:kEAGLColorFormatRGBA8]);

		/* The layer is a window's content. */
		NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 64, 32)
			styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
		NSView *view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 64, 32)];
		[view setLayer:layer];
		[view setWantsLayer:YES];
		[window setContentView:view];
		layer.frame = CGRectMake(0, 0, 64, 32);
		[window orderFront:nil];
		[window displayIfNeeded];
		CHECK([view layer] == layer);

		/* Render with OpenGL ES into the layer and present. */
		EAGLContext *context = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES2];
		CHECK(context != nil);
		if (context == nil || ![EAGLContext setCurrentContext:context]) {
			printf("FAIL: no OpenGL ES context\n");
			return 1;
		}
		GLuint fbo = 0, rbo = 0;
		glGenFramebuffers(1, &fbo);
		glGenRenderbuffers(1, &rbo);
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glBindRenderbuffer(GL_RENDERBUFFER, rbo);
		CHECK([context renderbufferStorage:GL_RENDERBUFFER fromDrawable:layer]);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rbo);
		CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);

		GLint w = 0, h = 0;
		glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &w);
		glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &h);
		CGFloat scale = layer.contentsScale;
		CHECK(w == (GLint)(64 * scale) && h == (GLint)(32 * scale));

		/* Red left half, blue right half. */
		glEnable(GL_SCISSOR_TEST);
		glScissor(0, 0, w / 2, h);
		glClearColor(1, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glScissor(w / 2, 0, w - w / 2, h);
		glClearColor(0, 0, 1, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glDisable(GL_SCISSOR_TEST);

		CHECK([context presentRenderbuffer:GL_RENDERBUFFER]);
		for (int i = 0; i < 20 && layer.contents == nil; i++)
			[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		CHECK(layer.contents != nil);
		if (layer.contents != nil) {
			CGImageRef image = (__bridge CGImageRef)layer.contents;
			CHECK(CGImageGetWidth(image) == (size_t)w && CGImageGetHeight(image) == (size_t)h);
			unsigned char left[4] = { 0 }, right[4] = { 0 };
			CHECK(read_pixel(image, w / 4, h / 2, left));
			CHECK(read_pixel(image, 3 * w / 4, h / 2, right));
			CHECK(left[0] == 255 && left[1] == 0 && left[2] == 0 && left[3] == 255);
			CHECK(right[0] == 0 && right[1] == 0 && right[2] == 255 && right[3] == 255);
		}
		[window displayIfNeeded];

		/* A non-drawable is refused. */
		CHECK(![context renderbufferStorage:GL_RENDERBUFFER fromDrawable:nil]);

		[EAGLContext setCurrentContext:nil];
		[window orderOut:nil];
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
