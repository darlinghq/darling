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
// Two more windows lie inside both the first window and d, which the compositor keeps in front of the first window and of what is
// attached to it: e, shown last, is in front of d (attached to d); f, made behind d, is behind it (attached to the first window,
// covered by d). They are closed before the first window.
//
// Lines the harness reads:
//   WINDOWS_READY a=L,T,R,B b=L,T,R,B c=L,T,R,B d=L,T,R,B e=L,T,R,B f=L,T,R,B   the windows are shown (content rectangles)
//   FRONT_CLOSED                                  e and f were closed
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
	// The windows overlap: b over a, c over both. Each lies within the one it is attached to (a compositor may show only what
	// is inside the window the others are attached to), and c within b, which becomes the first window when a is closed.
	// d reaches past a: it cannot be attached, and stays a window of its own, related to a.
	Rect a = { 100, 100, 500, 600 }, b = { 160, 200, 460, 560 }, c = { 240, 260, 420, 460 }, d = { 140, 490, 260, 610 };
	Rect e = { 170, 495, 200, 595 }, f = { 225, 495, 255, 595 };
	WindowRef wa = NewWindow(NULL, &a, (ConstStr255Param) "\6ClassA", true, documentProc, (WindowRef) -1, true, 0);
	idle(30);
	WindowRef wb = NewWindow(NULL, &b, (ConstStr255Param) "\6ClassB", true, documentProc, (WindowRef) -1, true, 0);
	idle(30);
	WindowRef wc = NewWindow(NULL, &c, (ConstStr255Param) "\6ClassC", true, documentProc, (WindowRef) -1, true, 0);

	idle(30);
	WindowRef wd = NewWindow(NULL, &d, (ConstStr255Param) "\6ClassD", true, documentProc, (WindowRef) -1, true, 0);
	idle(30);
	WindowRef we = NewWindow(NULL, &e, (ConstStr255Param) "\6ClassE", true, documentProc, (WindowRef) -1, true, 0);
	idle(30);
	WindowRef wf = NewWindow(NULL, &f, (ConstStr255Param) "\6ClassF", true, documentProc, wd, true, 0);

	CHECK(wa && wb && wc && wd && we && wf);
	if (!wa || !wb || !wc || !wd || !we || !wf)
	{
		printf("FAIL: no windows\n");
		return 1;
	}
	idle(150);
	printf("WINDOWS_READY ");
	print_rect("a", a, 0);
	print_rect("b", b, 0);
	print_rect("c", c, 0);
	print_rect("d", d, 0);
	print_rect("e", e, 0);
	print_rect("f", f, 1);
	idle(360);

	DisposeWindow(we);
	DisposeWindow(wf);
	idle(60);
	printf("FRONT_CLOSED\n");
	idle(120);

	DisposeWindow(wa);
	idle(60);
	printf("ANCHOR_CLOSED\n");
	idle(360);

	CHECK(IsWindowVisible(wb) && IsWindowVisible(wc) && IsWindowVisible(wd));
	if (g_failures)
	{
		printf("FAIL: %d checks failed\n", g_failures);
		return 1;
	}
	printf("PASS classic_window_placement\n");
	return 0;
}
