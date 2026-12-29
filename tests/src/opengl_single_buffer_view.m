// Copyright (C) 2026 Lubos Dolezel
//
// An NSOpenGLView with the default pixel format, which is single buffered: what drawRect: draws is seen after
// glFlush(), and -flushBuffer does the same (Apple's Technical Q&A QA1158). Needs a window system.
#import <AppKit/AppKit.h>
#import <OpenGL/gl.h>
#import <OpenGL/glext.h>
#include <stdio.h>
#include <unistd.h>

static float g_color[3] = { 1, 0, 0 };
static int g_useFlushBuffer;
// with an argument, stops at each picture for a screenshot (see opengl_single_buffer.c)
static int g_hold, g_unreadable;

@interface SingleView : NSOpenGLView
@end
@implementation SingleView
- (void) drawRect: (NSRect) rect
{
	[[self openGLContext] makeCurrentContext];
	glClearColor(g_color[0], g_color[1], g_color[2], 1);
	glClear(GL_COLOR_BUFFER_BIT);
	if (g_useFlushBuffer)
		[[self openGLContext] flushBuffer];
	else
		glFlush();
}
@end

// CGL posts this after it swaps a window's surface
static int g_swaps;
static void swapped(CFNotificationCenterRef center, void* observer, CFNotificationName name, const void* object,
	CFDictionaryRef info)
{
	g_swaps++;
}

// Draws into a framebuffer object of the current context, leaves it bound or not, and flushes
static void renderOffScreen(int leaveBound)
{
	GLuint framebuffer, texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glGenFramebuffersEXT(1, &framebuffer);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
	glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_TEXTURE_2D, texture, 0);
	glClearColor(1, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	if (!leaveBound)
		glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
	glFlush();
	glDeleteFramebuffersEXT(1, &framebuffer);
	glDeleteTextures(1, &texture);
}

static int shows(NSWindow* window, unsigned expected)
{
	[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.3]];
	if (g_hold) {
		static int step;
		printf("SHOW %d: %06x\n", step++, expected);
		fflush(stdout);
		sleep(5);
	}
	CGImageRef image = CGWindowListCreateImage(CGRectNull, kCGWindowListOptionIncludingWindow,
		(CGWindowID) [window windowNumber], kCGWindowImageBoundsIgnoreFraming);
	if (!image) {
		g_unreadable++;
		return 1;
	}
	NSBitmapImageRep* rep = [[[NSBitmapImageRep alloc] initWithCGImage: image] autorelease];
	CGImageRelease(image);
	NSColor* color = [[rep colorAtX: [rep pixelsWide] / 2 y: [rep pixelsHigh] - 100]
		colorUsingColorSpaceName: NSDeviceRGBColorSpace];
	unsigned seen = ([color redComponent] > 0.5 ? 0xff0000 : 0) | ([color greenComponent] > 0.5 ? 0xff00 : 0) |
		([color blueComponent] > 0.5 ? 0xff : 0);
	if (seen != expected)
		printf("expected %06x, the window shows %06x\n", expected, seen);
	return seen == expected;
}

int main(int argc, char** argv)
{
	g_hold = argc > 1;
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSRect frame = NSMakeRect(100, 100, 300, 200);

		// a context that was current before it had a view gets the viewport of the view it is given first
		NSOpenGLContext* early = [[NSOpenGLContext alloc] initWithFormat: [NSOpenGLView defaultPixelFormat]
			shareContext: nil];
		[early makeCurrentContext];
		NSWindow* other = [[NSWindow alloc] initWithContentRect: frame styleMask: NSTitledWindowMask
			backing: NSBackingStoreBuffered defer: NO];
		NSView* plain = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 300, 200)];
		[other setContentView: plain];
		[other makeKeyAndOrderFront: nil];
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.3]];
		[early setView: plain];
		[early makeCurrentContext];
		GLint viewport[4] = { 0 };
		glGetIntegerv(GL_VIEWPORT, viewport);
		printf("viewport of the first view: %d x %d\n", viewport[2], viewport[3]);
		int viewportRight = viewport[2] > 1 && viewport[3] > 1;
		[early clearDrawable];
		[NSOpenGLContext clearCurrentContext];
		[early release];
		[other orderOut: nil];
		NSWindow* window = [[NSWindow alloc] initWithContentRect: frame styleMask: NSTitledWindowMask
			backing: NSBackingStoreBuffered defer: NO];
		SingleView* view = [[SingleView alloc] initWithFrame: NSMakeRect(0, 0, 300, 200)
			pixelFormat: [SingleView defaultPixelFormat]];
		[window setContentView: view];
		[window makeKeyAndOrderFront: nil];
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.3]];
		[view display];
		int first = shows(window, 0xff0000);
		g_color[0] = 0;
		g_color[1] = 1;
		[view display];
		int second = shows(window, 0x00ff00);
		g_color[1] = 0;
		g_color[2] = 1;
		g_useFlushBuffer = 1;
		[view display];
		int third = shows(window, 0x0000ff);
		// drawing outside drawRect:, as a player of video does from its own thread
		[[view openGLContext] makeCurrentContext];
		glClearColor(1, 1, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		glFlush();
		int fourth = shows(window, 0xffff00);

		// drawing into framebuffer objects changes nothing in the window: its surface is not swapped
		CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), &g_swaps, swapped,
			CFSTR("CGLWindowDidSwapNotification"), NULL, CFNotificationSuspensionBehaviorDeliverImmediately);
		renderOffScreen(0);
		renderOffScreen(1);
		glFlush();
		int offScreen = g_swaps == 0;
		if (!offScreen)
			printf("drawing off screen swapped the window %d times\n", g_swaps);
		// and after the framebuffer that was bound is deleted, drawing goes to the window again
		glClear(GL_COLOR_BUFFER_BIT);
		glFlush();
		int after = g_swaps == 1;
		if (!after)
			printf("drawing after it swapped the window %d times\n", g_swaps);
		// GL_DRAW_FRAMEBUFFER, a binding that outlives the context not being current, and a copy into the window
		GLuint framebuffer, renderbuffer;
		glGenFramebuffersEXT(1, &framebuffer);
		glGenRenderbuffersEXT(1, &renderbuffer);
		glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, renderbuffer);
		glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, 16, 16);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
		glFramebufferRenderbufferEXT(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, renderbuffer);
		[NSOpenGLContext clearCurrentContext];
		[[view openGLContext] makeCurrentContext];
		glClear(GL_COLOR_BUFFER_BIT);
		glFlush();
		int bound = g_swaps == 1;
		if (!bound)
			printf("drawing into the framebuffer bound before swapped the window %d times\n", g_swaps - 1);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
		glBlitFramebuffer(0, 0, 16, 16, 0, 0, 16, 16, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		glFlush();
		int blitted = g_swaps == 2;
		if (!blitted)
			printf("a copy into the window: %d swaps\n", g_swaps);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
		glDeleteFramebuffersEXT(1, &framebuffer);
		glDeleteRenderbuffersEXT(1, &renderbuffer);
		CFNotificationCenterRemoveObserver(CFNotificationCenterGetLocalCenter(), &g_swaps,
			CFSTR("CGLWindowDidSwapNotification"), NULL);
		[window orderOut: nil];

		if (g_unreadable)
			printf("%d pictures could not be read back and were not checked\n", g_unreadable);
		if (!viewportRight || !first || !second || !third || !fourth || !offScreen || !after || !bound || !blitted) {
			printf("FAIL\n");
			return 1;
		}
		printf("PASS\n");
	}
	return 0;
}
