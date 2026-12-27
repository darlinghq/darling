// Copyright (C) 2026 Lubos Dolezel
//
// A classic program (32-bit, windows made by NewWindow()) that shows a backdrop, then a window that the backdrop lies fully inside of,
// as a program does that covers the screen below the menu bar first and the whole screen after that. On the Mac the second window
// covers the first one. A compositor that gives a client no way to place a toplevel has to show it so as well: the second window
// becomes the one the others are attached to, and the first one is attached to it, below it. When the second window is closed the
// backdrop is seen again. A harness (classic_window_backdrop.py) asks the compositor what is on the screen.
//
// Lines the harness reads:
//   BACKDROP_READY   the backdrop (red) and a window inside it (green, 300,200 to 340,240) are shown
//   COVER_READY      the larger window (blue) is shown, in front of both, and then a window inside it (yellow, 100,100 to 140,140)
//   COVER_CLOSED     the larger window was closed: the yellow window is in front, the green one behind it, the backdrop last
//   GROWN_READY      a small window was shown inside the backdrop, and then moved and sized to the bounds of the larger one (blue)
//   PASS classic_window_backdrop / FAIL ...
//
// Needs a window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static void idle(int ticks)
{
	EventRecord record;
	UInt32 end = TickCount() + ticks;

	while (TickCount() < end)
		WaitNextEvent(everyEvent, &record, 5, NULL);
}

static WindowRef colored(const Rect* r, ConstStr255Param title, RGBColor color)
{
	WindowRef window = NewWindow(NULL, r, title, true, plainDBox, (WindowRef) -1, false, 0);
	Rect all;

	if (!window)
	{
		printf("FAIL: no window\n");
		exit(1);
	}
	SetPort(GetWindowPort(window));
	GetPortBounds(GetWindowPort(window), &all);
	RGBForeColor(&color);
	PaintRect(&all);
	QDFlushPortBuffer(GetWindowPort(window), NULL);
	idle(30);
	return window;
}

int main(void)
{
	const Rect backdrop = { 60, 40, 480, 640 }, inner = { 200, 300, 240, 340 }, cover = { 40, 40, 480, 640 }, last = { 100, 100, 140, 140 },
		seed = { 300, 100, 360, 200 };

	setvbuf(stdout, NULL, _IONBF, 0);
	if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP: no window system\n");
		return 0;
	}
	WindowRef back = colored(&backdrop, (ConstStr255Param) "\4Back", (RGBColor) { 0xFFFF, 0, 0 });
	WindowRef small = colored(&inner, (ConstStr255Param) "\5Inner", (RGBColor) { 0, 0xFFFF, 0 });
	idle(60);
	printf("BACKDROP_READY\n");
	idle(300);

	WindowRef front = colored(&cover, (ConstStr255Param) "\5Cover", (RGBColor) { 0, 0, 0xFFFF });
	WindowRef top = colored(&last, (ConstStr255Param) "\4Last", (RGBColor) { 0xFFFF, 0xFFFF, 0 });
	idle(60);
	printf("COVER_READY\n");
	idle(300);

	DisposeWindow(front);
	idle(60);
	printf("COVER_CLOSED\n");
	idle(300);

	WindowRef grown = colored(&seed, (ConstStr255Param) "\5Grown", (RGBColor) { 0, 0, 0xFFFF });
	Rect all;

	MoveWindow(grown, cover.left, cover.top, false);
	SizeWindow(grown, cover.right - cover.left, cover.bottom - cover.top, true);
	SetPort(GetWindowPort(grown));
	GetPortBounds(GetWindowPort(grown), &all);
	PaintRect(&all);
	QDFlushPortBuffer(GetWindowPort(grown), NULL);
	idle(60);
	printf("GROWN_READY\n");
	idle(300);

	if (!IsWindowVisible(back) || !IsWindowVisible(small) || !IsWindowVisible(top))
	{
		printf("FAIL: the other windows are still visible\n");
		return 1;
	}
	printf("PASS classic_window_backdrop\n");
	return 0;
}
