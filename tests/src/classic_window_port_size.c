// Copyright (C) 2026 Lubos Dolezel
//
// A program writes the port rectangle in the record of a window it has hidden, and the window has that size when it is shown.
// Contract: Inside Macintosh: Macintosh Toolbox Essentials, Window Manager, "Calculating Regions": the structure and the content region of
// a window are calculated from the rectangle of its port, in global coordinates, and only if the window is visible.
// For a program of the classic launcher, whose window ports share the screen (_QDSetWindowPortsOnScreen). 32-bit only. Build:
//   guest-cc.sh -a i386 -t 10.9 -o t classic_window_port_size.c -framework Carbon -Wl,-sdk_version,10.5
// Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifndef __LP64__
enum { kPortRectAt = 16, kContRgnAt = 108 + 6 + 4 };

static Rect contentRegion(WindowPtr window)
{
	Rect r = { 0, 0, 0, 0 };
	RgnHandle region = *(RgnHandle*) ((char*) window + kContRgnAt);

	if (region)
		GetRegionBounds(region, &r);
	return r;
}

static void checkSize(int line, WindowPtr window, int width, int height)
{
	Rect content = { 0, 0, 0, 0 }, region = contentRegion(window), port;

	GetWindowBounds(window, kWindowContentRgn, &content);
	GetPortBounds(GetWindowPort(window), &port);
	if (content.right - content.left != width || content.bottom - content.top != height || !EqualRect(&region, &content)
		|| port.right - port.left != width || port.bottom - port.top != height)
	{
		printf("FAIL %d: content %dx%d, contRgn %dx%d, portRect %dx%d, not %dx%d\n", line, content.right - content.left,
			content.bottom - content.top, region.right - region.left, region.bottom - region.top, port.right - port.left,
			port.bottom - port.top, width, height);
		g_failures++;
	}
}
// Lets the window system answer what was asked of it: a Wayland compositor's configure for the size from before is on its way for a moment
static void settle(void)
{
	RunCurrentEventLoop(0.3);
}

#define CHECK_SIZE(window, width, height) checkSize(__LINE__, window, width, height)
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (the classic Window Manager is 32-bit only)\n");
	return 0;
#else
	void (*onScreen)(int) = (void (*)(int)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
	Rect bounds = { 54, 50, 254, 350 }, corner;

	setvbuf(stdout, NULL, _IONBF, 0);
	CHECK(onScreen != NULL);
	if (onScreen)
		onScreen(1);
	WindowPtr window = NewCWindow(NULL, &bounds, (ConstStr255Param) "\1w", true, plainDBox, (WindowPtr) -1, false, 0);
	CHECK(window != NULL);
	if (!window || !onScreen)
		return 1;
	CHECK_SIZE(window, 300, 200);

	// nothing changes while it is hidden; the move takes the place, and the port has its origin where the program puts it
	settle();
	HideWindow(window);
	settle();
	SetRect((Rect*) ((char*) window + kPortRectAt), 0, 0, 480, 360);
	corner = contentRegion(window);
	CHECK(corner.right - corner.left == 300 && corner.bottom - corner.top == 200);
	MoveWindow(window, 0, 40, false);
	SetPort((GrafPtr) window);
	SetOrigin(-90, -80);
	ShowWindow(window);
	settle();
	CHECK_SIZE(window, 480, 360);
	GetPortBounds(GetWindowPort(window), &corner);
	CHECK(corner.left == -90 && corner.top == -80);

	// a window shown again with its size as it was keeps it
	settle();
	HideWindow(window);
	settle();
	ShowWindow(window);
	settle();
	CHECK_SIZE(window, 480, 360);

	// an empty rectangle is no size
	settle();
	HideWindow(window);
	settle();
	SetRect((Rect*) ((char*) window + kPortRectAt), 0, 0, 0, 0);
	ShowWindow(window);
	corner = contentRegion(window);
	CHECK(corner.right - corner.left == 480 && corner.bottom - corner.top == 360);
	DisposeWindow(window);
	printf(g_failures ? "FAIL classic_window_port_size\n" : "PASS classic_window_port_size\n");
	return g_failures != 0;
#endif
}
