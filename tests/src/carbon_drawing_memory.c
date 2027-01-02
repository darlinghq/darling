/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * A Carbon program draws through QuickDraw and the Toolbox without an autorelease pool of its own, for instance while it loads
 * and calls no event function for a long time. The calls below give back everything they make: repeated, they do not grow the
 * heap. Each is measured alone, on the main thread and without a pool around it.
 *
 * Exit status 0: nothing grew. 77: there is no display.
 */
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <malloc/malloc.h>
#include <stdio.h>
#include <string.h>

static WindowRef window;
static GWorldPtr world8, world32;
static PicHandle picture;
static const Rect small = { 0, 0, 48, 64 };

/* A world is made, drawn in, copied to another port and disposed of */
static void worldRound(short depth, CGrafPtr to)
{
	GWorldPtr world = NULL;
	CGrafPtr port;
	GDHandle device;
	GetGWorld(&port, &device);
	if (NewGWorld(&world, depth, &small, NULL, NULL, 0) != noErr)
		return;
	SetGWorld(world, NULL);
	LockPixels(GetGWorldPixMap(world));
	EraseRect(&small);
	PaintOval(&small);
	SetPort(to);
	CopyBits((BitMap *) *GetGWorldPixMap(world), GetPortBitMapForCopyBits(to), &small, &small, srcCopy, NULL);
	UnlockPixels(GetGWorldPixMap(world));
	SetGWorld(port, device);
	DisposeGWorld(world);
}

static void worlds8(void) { worldRound(8, GetWindowPort(window)); }
static void worlds16(void) { worldRound(16, world32); }
static void worlds32(void) { worldRound(32, GetWindowPort(window)); }

static void maskedCopy(void)
{
	RgnHandle mask = NewRgn();
	OpenRgn();
	FrameOval(&small);
	CloseRgn(mask);
	SetPortWindowPort(window);
	CopyBits((BitMap *) *GetGWorldPixMap(world8), GetPortBitMapForCopyBits(GetWindowPort(window)), &small, &small, srcCopy, mask);
	DisposeRgn(mask);
}

static void shapes(void)
{
	Rect r = small;
	RGBColor c = { 0x8000, 0x1000, 0xC000 };
	SetPortWindowPort(window);
	RGBForeColor(&c);
	FrameRect(&r);
	PaintRoundRect(&r, 8, 8);
	FrameArc(&r, 0, 90);
	MoveTo(1, 1);
	LineTo(30, 40);
	PolyHandle poly = OpenPoly();
	MoveTo(0, 0);
	LineTo(20, 5);
	LineTo(5, 20);
	ClosePoly();
	PaintPoly(poly);
	KillPoly(poly);
}

static void regions(void)
{
	RgnHandle a = NewRgn(), b = NewRgn();
	SetRectRgn(a, 0, 0, 30, 30);
	SetRectRgn(b, 10, 10, 60, 40);
	XorRgn(a, b, a);
	SetPortWindowPort(window);
	PaintRgn(a);
	GetClip(b);
	SetClip(a);
	EraseRect(&small);
	SetClip(b);
	DisposeRgn(a);
	DisposeRgn(b);
}

static void textIn(CGrafPtr port)
{
	CGrafPtr old;
	GetPort(&old);
	SetPort(port);
	TextFont(3);
	TextSize(12);
	MoveTo(4, 20);
	DrawString("\pSome text");
	(void) StringWidth("\pSome text");
	TextFont(0);
	TextSize(9);
	TextFace(bold);
	DrawString("\pMore");
	TextFace(normal);
	SetPort(old);
}

static void textWindow(void) { textIn(GetWindowPort(window)); }
static void text8(void) { textIn(world8); }
static void text32(void) { textIn(world32); }

static void drawPicture(void)
{
	SetPortWindowPort(window);
	DrawPicture(picture, &small);
}

static void recordPicture(void)
{
	SetPort(world32);
	PicHandle p = OpenPicture(&small);
	PaintRect(&small);
	MoveTo(2, 12);
	DrawString("\pText");
	CopyBits((BitMap *) *GetGWorldPixMap(world8), GetPortBitMapForCopyBits(world32), &small, &small, srcCopy, NULL);
	ClosePicture();
	KillPicture(p);
}

static void quartzIn(CGrafPtr port)
{
	CGContextRef context = NULL;
	if (QDBeginCGContext(port, &context) != noErr)
		return;
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(1, 1, 20, 20));
	QDEndCGContext(port, &context);
}

static void quartz8(void) { quartzIn(world8); }
static void quartz32(void) { quartzIn(world32); }
static void quartzWindow(void) { quartzIn(GetWindowPort(window)); }

static void flush(void) { QDFlushPortBuffer(GetWindowPort(window), NULL); }

/* what the window server has told the program waits until the program asks for its events, so that is part of the call */
static void handleEvents(void)
{
	EventRecord e;
	while (WaitNextEvent(everyEvent, &e, 0, NULL))
		;
}

static void mouse(void)
{
	Point p;
	GetMouse(&p);
	(void) Button();
	(void) TickCount();
}

/* the mouse over the window, and over the windows that newWindow makes there: a question about its position then leads to one */
static void pointAt(CGFloat x, CGFloat y)
{
	CGEventRef moved = CGEventCreateMouseEvent(NULL, kCGEventMouseMoved, CGPointMake(x, y), kCGMouseButtonLeft);
	int i;
	CGEventPost(kCGHIDEventTap, moved);
	CFRelease(moved);
	for (i = 0; i < 10; i++) {
		EventRecord e;
		(void) WaitNextEvent(everyEvent, &e, 3, NULL);
	}
}

static void showHide(void)
{
	HideWindow(window);
	ShowWindow(window);
	handleEvents();
}

static void newWindow(void)
{
	Rect r = { 120, 120, 200, 260 };
	WindowRef w = NULL;
	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &r, &w) != noErr)
		return;
	SetWTitle(w, "\pWindow");
	ShowWindow(w);
	SetPortWindowPort(w);
	PaintRect(&small);
	handleEvents();
	mouse();
	DisposeWindow(w);
	handleEvents();
}

static void controls(void)
{
	static ControlRef button, bar;
	Rect r = { 50, 4, 70, 90 }, s = { 75, 4, 91, 120 };
	if (button == NULL) {
		button = NewControl(window, &r, "\pButton", true, 0, 0, 1, kControlPushButtonProc, 0);
		bar = NewControl(window, &s, "\p", true, 0, 0, 100, kControlScrollBarProc, 0);
	}
	SetControlValue(bar, (GetControlValue(bar) + 7) % 100);
	HiliteControl(button, GetControlValue(bar) & 1);
	DrawControls(window);
}

static void cursor(void)
{
	Cursor c;
	(void) GetQDGlobalsArrow(&c);
	SetCursor(&c);
}

static void theme(void)
{
	Rect r = { 4, 4, 24, 90 };
	ThemeButtonDrawInfo info = { kThemeStateActive, kThemeButtonOff, kThemeAdornmentNone };
	SetPortWindowPort(window);
	DrawThemeButton(&r, kThemePushButton, &info, NULL, NULL, NULL, 0);
	DrawThemeWindowFrame(kThemeUtilityWindow, &r, kThemeStateActive, NULL, 0, NULL, 0);
	DrawThemeTextBox(CFSTR("Theme"), kThemeSystemFont, kThemeStateActive, false, &r, teJustLeft, NULL);
}

static void menus(void)
{
	MenuRef menu = NewMenu(200, "\pMenu");
	AppendMenu(menu, "\pOne;Two;Three");
	InsertMenu(menu, 0);
	DrawMenuBar();
	DeleteMenu(200);
	DisposeMenu(menu);
	DrawMenuBar();
	handleEvents();
}

static void menuBar(void)
{
	HideMenuBar();
	ShowMenuBar();
	handleEvents();
}

static void devices(void)
{
	Rect r = small;
	GDHandle device = GetMaxDevice(&r);
	(void) HasDepth(device, 8, 0, 0);
	CTabHandle table = GetCTable(8);
	DisposeCTable(table);
	RGBColor c = { 0x1234, 0x5678, 0x9abc };
	(void) Color2Index(&c);
}

static size_t inUse(void)
{
	malloc_statistics_t statistics;
	malloc_zone_statistics(NULL, &statistics);
	return statistics.size_in_use;
}

/* limit: the bytes a call may leave behind, 0 for the usual 16 */
static int check(const char *name, void (*call)(void), int calls, int limit)
{
	size_t grown[3], least = (size_t) -1;
	int i, round;
	for (i = 0; i < 20; i++)
		call();
	for (round = 0; round < 3; round++) {
		size_t before = inUse();
		for (i = 0; i < calls; i++)
			call();
		size_t after = inUse();
		grown[round] = after > before ? after - before : 0;
		if (grown[round] < least)
			least = grown[round];
	}
	/* what a call leaves behind it leaves in every round; a cache that grows once, or another thread, shows in one of them */
	int good = least / calls < (limit ? limit : 16);
	printf("%s: %s, %lu, %lu and %lu bytes in %d calls\n", good ? "ok" : "FAIL", name, (unsigned long) grown[0],
		(unsigned long) grown[1], (unsigned long) grown[2], calls);
	return good ? 0 : 1;
}

int main(int argc, char **argv)
{
	static const struct { const char *name; void (*call)(void); int calls, limit; } cases[] = {
		{ "worlds of 8 bits", worlds8, 200 }, { "worlds of 16 bits", worlds16, 200 }, { "worlds of 32 bits", worlds32, 200 },
		{ "a copy through a region", maskedCopy, 200 }, { "shapes", shapes, 200 }, { "regions", regions, 200 },
		{ "text in a window", textWindow, 200 }, { "text in 8 bits", text8, 200 }, { "text in 32 bits", text32, 200 },
		{ "drawing a picture", drawPicture, 200 }, { "recording a picture", recordPicture, 200 },
		{ "a Quartz context of 8 bits", quartz8, 200 }, { "a Quartz context of 32 bits", quartz32, 200 },
		{ "a Quartz context of a window", quartzWindow, 200 }, { "flushing", flush, 200 }, { "controls", controls, 100 },
		{ "the cursor", cursor, 200 }, { "theme drawing", theme, 100 }, { "devices", devices, 200 }, { "the mouse", mouse, 200 },
		/* these talk to the window server on other threads, whose work items libdispatch keeps for reuse */
		{ "menus", menus, 50, 320 }, { "the menu bar", menuBar, 30, 320 },
		{ "hiding and showing a window", showHide, 30, 320 }, { "windows", newWindow, 30, 320 },
	};
	Rect r = { 100, 100, 300, 400 };
	int failures = 0;
	size_t i;
	setbuf(stdout, NULL);
	if (CGMainDisplayID() == kCGNullDirectDisplay) {
		printf("skipped: no display\n");
		return 77;
	}
	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute, &r, &window) != noErr
		|| NewGWorld(&world8, 8, &small, NULL, NULL, 0) != noErr || NewGWorld(&world32, 32, &small, NULL, NULL, 0) != noErr) {
		printf("FAIL: no window or no world\n");
		return 1;
	}
	ShowWindow(window);
	pointAt(190, 160);
	SetPort(world32);
	picture = OpenPicture(&small);
	PaintOval(&small);
	MoveTo(2, 12);
	DrawString("\pText");
	CopyBits((BitMap *) *GetGWorldPixMap(world8), GetPortBitMapForCopyBits(world32), &small, &small, srcCopy, NULL);
	ClosePicture();
	for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
		if (argc < 2 || strcmp(argv[1], cases[i].name) == 0)
			failures += check(cases[i].name, cases[i].call, cases[i].calls, cases[i].limit);
	printf(failures ? "FAILED %d of the calls\n" : "PASS carbon_drawing_memory\n", failures);
	return failures != 0;
}
