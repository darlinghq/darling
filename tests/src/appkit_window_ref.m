// Copyright (C) 2026 Lubos Dolezel
//
// -[NSWindow windowRef], from the NSWindow reference: the Carbon WindowRef of a Cocoa window, the same one each time.
// Its content bounds are those of the window, its port (32-bit) leads back to it, and AGL draws into the content of
// the window through it. Disposing of it leaves the Cocoa window alone.
// Needs a window system (X11 or Wayland) and a GL driver. Exits non-zero on failure.
#import <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>
#include <AGL/agl.h>
#include <OpenGL/gl.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void spin(double seconds)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow: seconds];
	while ([end timeIntervalSinceNow] > 0) {
		NSAutoreleasePool *pool = [NSAutoreleasePool new];
		NSEvent *event = [NSApp nextEventMatchingMask: NSAnyEventMask untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.05]
			inMode: NSDefaultRunLoopMode dequeue: YES];
		if (event)
			[NSApp sendEvent: event];
		[pool drain];
	}
}

static void drawRed(AGLContext context, int width, int height)
{
	unsigned char pixel[4] = { 0, 0, 0, 0 };
	aglUpdateContext(context);
	glViewport(0, 0, width, height);
	glClearColor(1, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	// the last pixel of the content is in the drawable
	glReadPixels(width - 1, height - 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
	CHECK(pixel[0] == 255 && pixel[1] == 0 && pixel[2] == 0);
	aglSwapBuffers(context);
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	[NSApplication sharedApplication];
	[NSApp setActivationPolicy: NSApplicationActivationPolicyRegular];
	NSMenu *mainMenu = [[NSMenu alloc] initWithTitle: @"main"];
	NSMenuItem *item = [mainMenu addItemWithTitle: @"Test" action: NULL keyEquivalent: @""];
	[item setSubmenu: [[[NSMenu alloc] initWithTitle: @"Test"] autorelease]];
	[NSApp setMainMenu: mainMenu];
	[NSApp finishLaunching];

	NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(120, 200, 320, 240)
		styleMask: NSTitledWindowMask | NSClosableWindowMask | NSResizableWindowMask backing: NSBackingStoreBuffered defer: NO];
	[window setReleasedWhenClosed: NO];
	[window makeKeyAndOrderFront: nil];
	[NSApp activateIgnoringOtherApps: YES];
	spin(1.5);

	WindowRef ref = (WindowRef) [window windowRef];
	CHECK(ref != NULL);
	if (ref == NULL)
		return 1;
	CHECK((WindowRef) [window windowRef] == ref);
	CHECK(IsValidWindowPtr(ref));

	NSRect content = [window contentRectForFrameRect: [window frame]];
	Rect bounds = { 0, 0, 0, 0 };
	CHECK(GetWindowBounds(ref, kWindowContentRgn, &bounds) == noErr);
	// (a tiling window system chooses the size itself: the window's own content rectangle is what counts)
	int width = (int) NSWidth(content), height = (int) NSHeight(content);
	CHECK(bounds.right - bounds.left == width && bounds.bottom - bounds.top == height);
	CHECK(bounds.left == (short) NSMinX(content));
	CHECK(bounds.top == (short) (NSMaxY([[[NSScreen screens] objectAtIndex: 0] frame]) - NSMaxY(content)));

	GLint attributes[] = { AGL_RGBA, AGL_DOUBLEBUFFER, AGL_NONE };
	AGLPixelFormat format = aglChoosePixelFormat(NULL, 0, attributes);
	AGLContext context = aglCreateContext(format, NULL);
	CHECK(context != NULL);
#ifdef __LP64__
	CHECK(aglSetWindowRef(context, ref));
#else
	CGrafPtr port = GetWindowPort(ref);
	CHECK(port != NULL);
	CHECK(GetWindowFromPort(port) == ref);
	Rect portBounds = { 0, 0, 0, 0 };
	GetPortBounds(port, &portBounds);
	CHECK(portBounds.right - portBounds.left == width && portBounds.bottom - portBounds.top == height);
	CHECK(aglSetDrawable(context, port));
#endif
	CHECK(aglSetCurrentContext(context));
	// attaching a context sets its viewport to the area of the drawable
	GLint viewport[4] = { -1, -1, -1, -1 };
	glGetIntegerv(GL_VIEWPORT, viewport);
	CHECK(viewport[0] == 0 && viewport[1] == 0 && viewport[2] == width && viewport[3] == height);
	drawRed(context, width, height);
	spin(1.0);

	[window setContentSize: NSMakeSize(400, 300)];
	spin(1.0);
	CHECK(GetWindowBounds(ref, kWindowContentRgn, &bounds) == noErr);
	content = [window contentRectForFrameRect: [window frame]];
	width = (int) NSWidth(content);
	height = (int) NSHeight(content);
	CHECK(bounds.right - bounds.left == width && bounds.bottom - bounds.top == height);
	drawRed(context, width, height);
	spin(1.0);

	aglSetCurrentContext(NULL);
	aglDestroyContext(context);
	aglDestroyPixelFormat(format);

	DisposeWindow(ref);
	CHECK(IsValidWindowPtr(ref));
	CHECK([window isVisible]);

	[window close];
	[window release];
	spin(0.5);
	[pool drain];

	printf("%s\n", g_failures ? "FAILED" : "PASSED");
	return g_failures != 0;
}
