// Copyright (C) 2026 Lubos Dolezel
//
// Where the windows of a classic program (32-bit, windows made by NewWindow()) are put by a compositor that gives a
// client no way to place a toplevel: the program's windows overlap, and all of them belong to the first one that was shown
// (the classic Window Manager gives a program one window layer), so that every window is at its exact place relative to
// it. When the first window is closed, the next one takes its place and the rest follow it. The program creates the
// windows and prints what it asked for; a harness (classic_window_placement.py) asks the compositor where the windows are.
//
//   classic_window_placement
//
// Lines the harness reads:
//   WINDOWS_READY a=L,T,R,B b=L,T,R,B c=L,T,R,B   the three windows are shown (content rectangles)
//   ANCHOR_CLOSED                                 the first window was closed
//   PASS classic_window_placement / FAIL ...
//
// Needs a window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void idle(int ticks)
{
	EventRecord record;
	UInt32 end = TickCount() + ticks;

	while (TickCount() < end)
		WaitNextEvent(everyEvent, &record, 5, NULL);
}

static void print_rect(const char* name, Rect r, int last)
{
	printf("%s=%d,%d,%d,%d%s", name, r.left, r.top, r.right, r.bottom, last ? "\n" : " ");
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP: no window system\n");
		return 0;
	}
	// The windows overlap: b over a, c over both
	Rect a = { 120, 100, 340, 420 }, b = { 200, 260, 400, 520 }, c = { 260, 180, 450, 380 };
	WindowRef wa = NewWindow(NULL, &a, (ConstStr255Param) "\6ClassA", true, documentProc, (WindowRef) -1, true, 0);
	idle(30);
	WindowRef wb = NewWindow(NULL, &b, (ConstStr255Param) "\6ClassB", true, documentProc, (WindowRef) -1, true, 0);
	idle(30);
	WindowRef wc = NewWindow(NULL, &c, (ConstStr255Param) "\6ClassC", true, documentProc, (WindowRef) -1, true, 0);

	CHECK(wa && wb && wc);
	if (!wa || !wb || !wc)
	{
		printf("FAIL: no windows\n");
		return 1;
	}
	idle(150);
	printf("WINDOWS_READY ");
	print_rect("a", a, 0);
	print_rect("b", b, 0);
	print_rect("c", c, 1);
	idle(360);

	DisposeWindow(wa);
	idle(60);
	printf("ANCHOR_CLOSED\n");
	idle(360);

	CHECK(IsWindowVisible(wb) && IsWindowVisible(wc));
	if (g_failures)
	{
		printf("FAIL: %d checks failed\n", g_failures);
		return 1;
	}
	printf("PASS classic_window_placement\n");
	return 0;
}
