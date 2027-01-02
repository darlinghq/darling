// Copyright (C) 2026 Lubos Dolezel
//
// NewWindow makes a window whose rectangle is on no screen (a window kept away from the displays is valid, and a program may
// move it to a display later): the window exists and keeps its rectangle and its reference constant. Needs a window server
// (X11 or Wayland). Build for i386.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void test_window_on_no_screen(const Rect* r)
{
	WindowRef w = NewWindow(NULL, r, "\pOffscreen", false, zoomNoGrow, (WindowRef) NULL, false, 0);

	CHECK(w != NULL);
	if (!w)
		return;
	Rect bounds;
	GetWindowBounds(w, kWindowContentRgn, &bounds);
	CHECK(bounds.top == r->top && bounds.left == r->left && bounds.bottom == r->bottom && bounds.right == r->right);
	SetWRefCon(w, 1234);
	CHECK(GetWRefCon(w) == 1234);
	DisposeWindow(w);
}

int main(void)
{
	Rect far_away = { 16453, 16448, 16795, 16960 };
	Rect negative = { -3000, -3000, -2658, -2488 };
	Rect moderate = { 3000, 3000, 3342, 3512 };

	test_window_on_no_screen(&far_away);
	test_window_on_no_screen(&negative);
	test_window_on_no_screen(&moderate);
	if (g_failures) {
		printf("%d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
