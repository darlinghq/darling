// Copyright (C) 2026 Lubos Dolezel
//
// The content origin of a window is where the program put it (MoveWindow: the top left of the content area in global
// coordinates), however often the window system reports the window frame back, and also while the menu bar changes between a
// strip in the window and none; and its size stays what it was made. A window of a fixed size is held at its size by the window
// system, so the limits it is given have to follow the window when the strip comes and goes. A program that reads its window
// origin and moves the window there, as one that stores its position does on each activation, must find the window where it was
// and not 22 points further down each time.
// Contract: Inside Macintosh: Macintosh Toolbox Essentials, Window Manager (MoveWindow); Carbon Window Manager Reference
// (GetWindowBounds, kWindowContentRgn). Needs a window system. On Wayland, where the compositor places windows and a program
// cannot, the place is the one the program first saw: it stays through the strip going and coming. i386 only (the Carbon window calls of a classic program).
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static void spin(int n)
{
	for (int i = 0; i < n; i++) {
		EventRef e;
		if (ReceiveNextEvent(0, NULL, 0.05, true, &e) == noErr) {
			SendEventToEventTarget(e, GetEventDispatcherTarget());
			ReleaseEvent(e);
		}
	}
}

static Point origin(WindowRef w)
{
	Rect bounds;
	GetWindowBounds(w, kWindowContentRgn, &bounds);
	return (Point) { bounds.top, bounds.left };
}

static int sizeOk(WindowRef w)
{
	Rect b;
	GetWindowBounds(w, kWindowContentRgn, &b);
	return b.bottom - b.top == 100 && b.right - b.left == 200;
}

// where the window is: where MoveWindow put it, or where the window system placed it when it does not let a program place
// windows (Wayland)
static Point home;
static int placeable = 1;
#define AT_HOME (origin(w).v == home.v && origin(w).h == home.h && sizeOk(w))

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	// the program has a menu bar first (windows then carry it as a strip above their content); a window is made hidden, put
	// in place and sized, then shown: its content is where MoveWindow put it
	MenuRef menu = NULL;
	CreateNewMenu(128, 0, &menu);
	InsertMenu(menu, 0);
	DrawMenuBar();
	spin(4);
	Rect r = { 100, 100, 200, 300 };
	WindowRef w;
	CreateNewWindow(kDocumentWindowClass, kWindowCloseBoxAttribute | kWindowCollapseBoxAttribute | kWindowInWindowMenuAttribute, &r, &w);
	MoveWindow(w, 64, 150, false);
	SizeWindow(w, 200, 100, true);
	ShowWindow(w);
	spin(10);
	home = origin(w);
	// a window system that lets a program place windows puts it where it was asked to
	if (home.v != 150 || home.h != 64) {
		MoveWindow(w, 64, 150, false);
		spin(10);
		if (origin(w).v == 150) {
			printf("FAIL: MoveWindow was honoured only after the window was shown\n");
			failures++;
		}
		else
			placeable = 0;   // the window system places windows itself
		home = origin(w);
	}
	printf("home %d,%d\n", home.h, home.v);
	for (int i = 0; i < 6; i++) {
		CHECK(AT_HOME);
		spin(4);
	}

	// moving the window to its own origin again and again leaves it where it is
	for (int i = 0; i < 4; i++) {
		Point p = origin(w);
		MoveWindow(w, p.h, p.v, false);
		spin(6);
		CHECK(AT_HOME);
	}

	// the window becomes a floating window, which cannot carry the menu bar as a strip: the strip goes and the content stays
	SetWindowClass(w, kFloatingWindowClass);
	for (int i = 0; i < 6; i++) {
		CHECK(AT_HOME);
		spin(4);
	}
	for (int i = 0; i < 4; i++) {
		// what a program does to store and restore its window position: the origin of the port in global coordinates
		GrafPtr saved;
		Rect b;
		Point p;
		GetPort(&saved);
		SetPortWindowPort(w);
		GetPortBounds(GetWindowPort(w), &b);
		p = (Point) { b.top, b.left };
		LocalToGlobal(&p);
		SetPort(saved);
		CHECK(p.v == home.v && p.h == home.h);
		MoveWindow(w, p.h, p.v, false);
		SizeWindow(w, 200, 100, true);
		spin(6);
		CHECK(AT_HOME);
	}

	// a shown window gets the strip again: the content stays
	SetWindowClass(w, kDocumentWindowClass);
	for (int i = 0; i < 6; i++) {
		CHECK(AT_HOME);
		spin(4);
	}

	printf("at %d,%d\n", origin(w).h, origin(w).v);
	if (!failures)
		printf("PASS\n");
	return failures != 0;
}
