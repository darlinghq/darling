// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK: the update region of a window and the origin of its port (SetOrigin): the areas that the Window Manager calls are given are in
// the port's coordinates at the time of the call and keep their place in the window when the origin changes, before BeginUpdate() or
// between it and EndUpdate(). Expected values: Mac OS X 10.14.4 i386. i386 only (QuickDraw ports). Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
static WindowRef window;
static RgnHandle region;

static void expect(const char* what, short top, short left, short bottom, short right)
{
	Rect r;

	GetRegionBounds(region, &r);
	if (r.top == top && r.left == left && r.bottom == bottom && r.right == right)
		return;
	printf("FAIL %s: (%d, %d, %d, %d), expected (%d, %d, %d, %d)\n", what, r.top, r.left, r.bottom, r.right, top, left, bottom, right);
	failures++;
}

static void expectVisible(const char* what, short top, short left, short bottom, short right)
{
	GetPortVisibleRegion(GetWindowPort(window), region);
	expect(what, top, left, bottom, right);
}

// The update region in the coordinates of the content (GetWindowRegion gives the screen's)
static void expectUpdate(const char* what, short top, short left, short bottom, short right)
{
	Rect content;

	GetWindowBounds(window, kWindowContentRgn, &content);
	GetWindowRegion(window, kWindowUpdateRgn, region);
	OffsetRgn(region, -content.left, -content.top);
	expect(what, top, left, bottom, right);
}

static void clear(void)
{
	SetOrigin(0, 0);
	BeginUpdate(window);
	EndUpdate(window);
}

int main(void)
{
	static const Point origins[] = { { 0, 0 }, { 7, 5 }, { -100, -50 } };
	const Rect bounds = { 200, 200, 400, 500 }, area = { 10, 20, 30, 40 };

	if (CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) != noErr)
	{
		printf("SKIP carbon_window_update_origin: no window system\n");
		return 77;
	}
	region = NewRgn();
	ShowWindow(window);
	SetPortWindowPort(window);
	for (unsigned i = 0; i < sizeof(origins) / sizeof(origins[0]); i++)
	{
		const short v = origins[i].v, h = origins[i].h;
		Rect moved = area;

		printf("origin %d, %d\n", h, v);
		OffsetRect(&moved, h, v);

		// invalidated in the coordinates of the moment
		clear();
		SetOrigin(h, v);
		InvalWindowRect(window, &moved);
		expectUpdate("InvalWindowRect, update region", 10, 20, 30, 40);
		BeginUpdate(window);
		expectVisible("InvalWindowRect, visible in the update", 10 + v, 20 + h, 30 + v, 40 + h);
		EndUpdate(window);
		expectVisible("visible after the update", v, h, 200 + v, 300 + h);

		clear();
		SetOrigin(h, v);
		RectRgn(region, &moved);
		InvalWindowRgn(window, region);
		expectUpdate("InvalWindowRgn, update region", 10, 20, 30, 40);

		// the origin moves before the update
		clear();
		InvalWindowRect(window, &area);
		SetOrigin(h, v);
		BeginUpdate(window);
		expectVisible("origin moved before the update", 10 + v, 20 + h, 30 + v, 40 + h);
		EndUpdate(window);
		expectVisible("after that update", v, h, 200 + v, 300 + h);

		// and inside of it
		clear();
		InvalWindowRect(window, &area);
		BeginUpdate(window);
		SetOrigin(h, v);
		expectVisible("origin moved in the update", 10 + v, 20 + h, 30 + v, 40 + h);
		EndUpdate(window);
		expectVisible("after the update it moved in", v, h, 200 + v, 300 + h);
		SetOrigin(0, 0);
		expectVisible("the origin is back", 0, 0, 200, 300);
		InvalWindowRect(window, &area);
		BeginUpdate(window);
		expectVisible("the next update", 10, 20, 30, 40);
		EndUpdate(window);
	}

	// ValidWindowRect() too
	clear();
	InvalWindowRect(window, &(Rect) { 0, 0, 100, 100 });
	SetOrigin(-10, -10);
	ValidWindowRect(window, &(Rect) { -10, -10, 40, 90 });
	expectUpdate("ValidWindowRect", 50, 0, 100, 100);

	// all there is, whatever the origin
	clear();
	SetOrigin(5, 7);
	InvalWindowRect(window, &(Rect) { -32768, -32768, 32767, 32767 });
	BeginUpdate(window);
	expectVisible("everything", 7, 5, 207, 305);
	EndUpdate(window);
	DisposeRgn(region);
	DisposeWindow(window);
	printf("%s carbon_window_update_origin\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
