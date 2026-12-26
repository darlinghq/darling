// Copyright (C) 2026 Lubos Dolezel
//
// One OpenGL context can draw into a view of an opaque window and into one of
// a translucent window. On X11 these windows have different visuals, and EGL
// makes a surface for a window only with a configuration of the window's
// visual; NVIDIA's driver has no configuration with an alpha channel for the
// visual of an opaque window (Mesa has), so nothing could be drawn into it.
//
// Needs a display. The visuals matter only with NVIDIA's driver on X11.
#define GL_SILENCE_DEPRECATION 1
#import <Cocoa/Cocoa.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/CGLInternal.h>
#import <OpenGL/gl.h>
#include <stdint.h>
#include <stdio.h>

@interface NSWindow (SubWindowFixture)
- (CGSubWindow *) _createSubWindowWithFrame: (CGRect) frame;
@end

static int g_failures;

static void check_value(const char *window, const char *what, uint32_t got, uint32_t wanted)
{
	printf("%s: %s window: %s: %x", got == wanted ? "ok" : "FAIL", window, what, got);
	if (got != wanted) {
		printf(", wanted %x", wanted);
		g_failures++;
	}
	printf("\n");
}

static NSWindow *make_window(CGFloat x, BOOL translucent)
{
	NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(x, 100, 100, 80)
		styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
	if (translucent) {
		[window setOpaque:NO];
		[window setBackgroundColor:[NSColor clearColor]];
	}
	[window orderFront:nil];
	return window;
}

static void draw(CGLContextObj context, NSWindow *window, const char *name)
{
	CGSubWindow *child = [window _createSubWindowWithFrame:CGRectMake(0, 0, 100, 80)];
	CGLWindowRef drawable = CGLGetWindowForContext(context, [child nativeWindow]);
	check_value(name, "has a surface", drawable != NULL, 1);
	if (drawable == NULL)
		return;
	check_value(name, "attach", CGLContextMakeCurrentAndAttachToWindow(context, drawable), kCGLNoError);
	GLint buffer = 0;
	glGetIntegerv(GL_DRAW_BUFFER, &buffer);
	check_value(name, "draw buffer", (uint32_t) buffer, GL_BACK);
	glClearColor(0, 1, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	uint32_t pixel = 0;
	glReadPixels(50, 40, 1, 1, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, &pixel);
	check_value(name, "pixel", pixel, 0xff00ff00);
	check_value(name, "swap", CGLFlushDrawable(context), kCGLNoError);
	check_value(name, "glGetError", glGetError(), GL_NO_ERROR);
	CGLClearDrawable(context);
	CGLDestroyWindow(drawable);
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSWindow *opaque = make_window(100, NO), *translucent = make_window(300, YES);
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1]];
		CGLContextObj context = NULL;
		if (CGLCreateContext(NULL, NULL, &context) != kCGLNoError) {
			printf("skipped: no OpenGL context\n");
			return 77;
		}
		draw(context, opaque, "opaque");
		draw(context, translucent, "translucent");
		draw(context, opaque, "opaque");
		CGLDestroyContext(context);
		printf("%s\n", g_failures == 0 ? "PASS" : "FAIL");
	}
	return g_failures != 0;
}
