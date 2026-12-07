// Copyright (C) 2026 Lubos Dolezel
//
// The classic Window Manager (32-bit), zoom, highlight, grow and window resources: ZoomWindow(), HiliteWindow(),
// GrowWindow(), DrawGrowIcon(), GetNewWindow() and GetNewCWindow(). Contract: Window Manager Reference (the
// deprecated functions), Macintosh Toolbox Essentials ('WIND' and 'wctb' resources). The values that the reference
// leaves open are those that Mojave 10.14.4 i386 gives, black-box (marked QUIRK in the sources): the standard
// state, the user state a window starts with, what HiliteWindow() does to the activation, the pixels of the grow
// icon and the use of the 'wctb' resource. Needs a window system; GrowWindow() takes its mouse from events posted
// with CGEventPost().
#include <Carbon/Carbon.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/xattr.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS classic_window_manager_zoom_grow (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_zoomed, g_activated, g_deactivated;
static UInt32 g_lastAttributes;

static OSStatus logger(EventHandlerCallRef call, EventRef event, void* data)
{
	switch (GetEventKind(event)) {
		case kEventWindowZoomed: g_zoomed++; break;
		case kEventWindowActivated: g_activated++; break;
		case kEventWindowDeactivated: g_deactivated++; break;
		case kEventWindowBoundsChanged:
			GetEventParameter(event, kEventParamAttributes, typeUInt32, NULL, sizeof(g_lastAttributes), NULL, &g_lastAttributes);
			break;
	}
	return eventNotHandledErr;
}

static void watch(WindowRef w)
{
	static const EventTypeSpec spec[] = {
		{ kEventClassWindow, kEventWindowZoomed }, { kEventClassWindow, kEventWindowActivated },
		{ kEventClassWindow, kEventWindowDeactivated }, { kEventClassWindow, kEventWindowBoundsChanged },
	};
	InstallEventHandler(GetWindowEventTarget(w), NewEventHandlerUPP(logger), 4, spec, NULL, NULL);
}

static void pump(int ms)
{
	for (int t = 0; t < ms; t += 10) {
		EventRecord ev;
		while (WaitNextEvent(everyEvent, &ev, 0, NULL)) {
			if (ev.what == updateEvt) {
				BeginUpdate((WindowRef) ev.message);
				EndUpdate((WindowRef) ev.message);
			}
		}
		usleep(10000);
	}
}

static Rect content(WindowRef w)
{
	Rect r;
	GetWindowBounds(w, kWindowContentRgn, &r);
	return r;
}

// Whether the window system lets the program place a window: Wayland does not, and a window keeps the place it was
// given, so that only the size of a rectangle can be compared there
static int g_sizeOnly;

static int rectIs(Rect r, int top, int left, int bottom, int right)
{
	if (g_sizeOnly)
		return r.bottom - r.top == bottom - top && r.right - r.left == right - left;
	return r.top == top && r.left == left && r.bottom == bottom && r.right == right;
}

// ---------------------------------------------------------------------------------------------- HiliteWindow

static void test_classic_hilite_window(void)
{
	Rect r1 = { 100, 100, 300, 400 }, r2 = { 150, 150, 350, 450 };
	WindowRef w1 = NewWindow(NULL, &r1, (ConstStr255Param) "\2w1", true, zoomDocProc, (WindowRef) -1, true, 1);

	CHECK(w1 != NULL);
	if (!w1)
		return;
	pump(200);
	// A window that is shown and active is highlighted; HiliteWindow() changes the highlighting and nothing else
	CHECK(IsWindowActive(w1) && IsWindowHilited(w1));
	watch(w1);
	g_activated = g_deactivated = 0;
	HiliteWindow(w1, false);
	pump(100);
	CHECK(!IsWindowHilited(w1) && IsWindowActive(w1) && FrontWindow() == w1);
	HiliteWindow(w1, false);
	CHECK(!IsWindowHilited(w1));
	HiliteWindow(w1, true);
	HiliteWindow(w1, true);
	CHECK(IsWindowHilited(w1) && IsWindowActive(w1));
	CHECK(g_activated == 0 && g_deactivated == 0);

	// An invalid window is ignored, and is not highlighted
	HiliteWindow(NULL, true);
	CHECK(!IsWindowHilited(NULL));

	WindowRef w2 = NewWindow(NULL, &r2, (ConstStr255Param) "\2w2", true, zoomDocProc, (WindowRef) -1, true, 2);

	pump(200);
	CHECK(!IsWindowHilited(w1) && !IsWindowActive(w1));
	CHECK(IsWindowHilited(w2) && IsWindowActive(w2));
	// A window behind the frontmost one is highlighted without being active
	HiliteWindow(w1, true);
	CHECK(IsWindowHilited(w1) && !IsWindowActive(w1));
	HiliteWindow(w1, false);
	CHECK(!IsWindowHilited(w1));
	// Deactivating the window removes its highlighting, activating highlights it
	ActivateWindow(w2, false);
	pump(100);
	CHECK(!IsWindowHilited(w2) && !IsWindowActive(w2));
	// QUIRK pinned here (test_quirk_hilite_activates_front): the frontmost window that is not active becomes
	// active when it is highlighted, and a window behind it does not
	HiliteWindow(w1, true);
	CHECK(IsWindowHilited(w1) && !IsWindowActive(w1) && !IsWindowActive(w2));
	HiliteWindow(w2, true);
	CHECK(IsWindowHilited(w2) && IsWindowActive(w2));
	HiliteWindow(w2, false);
	CHECK(!IsWindowHilited(w2) && IsWindowActive(w2));
	ActivateWindow(w2, true);
	CHECK(IsWindowHilited(w2) && IsWindowActive(w2));
	// A hidden window is highlighted and not active
	HideWindow(w2);
	pump(100);
	CHECK(!IsWindowHilited(w2));
	HiliteWindow(w2, true);
	CHECK(IsWindowHilited(w2) && !IsWindowActive(w2));
	DisposeWindow(w1);
	DisposeWindow(w2);
	pump(50);
}

// ---------------------------------------------------------------------------------------------- ZoomWindow

static void test_classic_zoom_window(void)
{
	Rect r1 = { 100, 100, 300, 400 }, r2 = { 150, 150, 350, 450 };
	WindowRef w1 = NewWindow(NULL, &r1, (ConstStr255Param) "\2w1", true, zoomDocProc, (WindowRef) -1, true, 1);
	WindowRef w2 = NewWindow(NULL, &r2, (ConstStr255Param) "\2w2", true, zoomDocProc, (WindowRef) -1, true, 2);
	CGRect screen = CGDisplayBounds(CGMainDisplayID());
	short bar = GetMBarHeight();
	// The standard state: the structure is the screen less the menu bar and the line under it, 3 points in from each
	// side; the content is what the 22 points of the title bar leave of it (QUIRK, Mojave: test_quirk_standard_state)
	short top = (bar ? bar + 1 : 0) + 3 + 22, left = 3, bottom = (short) screen.size.height - 3, right = (short) screen.size.width - 3;

	CHECK(w1 && w2);
	if (!w1 || !w2)
		return;
	watch(w1);
	pump(300);
	CHECK(rectIs(content(w1), 100, 100, 300, 400));

	g_zoomed = 0;
	g_lastAttributes = 0;
	ZoomWindow(w1, inZoomOut, false);
	pump(200);
	CHECK(rectIs(content(w1), top, left, bottom, right));
	CHECK(g_zoomed == 1);
	CHECK((g_lastAttributes & (kWindowBoundsChangeZoom | kWindowBoundsChangeSizeChanged)) ==
		(kWindowBoundsChangeZoom | kWindowBoundsChangeSizeChanged));
	CHECK(g_sizeOnly || (g_lastAttributes & kWindowBoundsChangeOriginChanged));
	// FindWindow() reports the zoom box of a window in its standard state as the way back
	{
		Rect structure;
		WindowRef found = NULL;
		GetWindowBounds(w1, kWindowStructureRgn, &structure);
		CHECK(FindWindow((Point) { structure.top + 10, structure.left + 50 }, &found) == inZoomIn && found == w1);
	}
	// Zoomed out already: nothing happens
	ZoomWindow(w1, inZoomOut, false);
	pump(100);
	CHECK(g_zoomed == 1);
	// QUIRK (Mojave: test_quirk_zoom_user_state): the user state of a window that was made at 100,100 is the content
	// rectangle moved up by the title bar, and front is not honored (w1 is behind w2)
	ZoomWindow(w1, inZoomIn, true);
	pump(200);
	CHECK(rectIs(content(w1), 78, 100, 278, 400));
	CHECK(g_zoomed == 2);
	CHECK(FrontWindow() == w2 && !IsWindowActive(w1));
	ZoomWindow(w1, inZoomIn, false);
	pump(100);
	CHECK(g_zoomed == 2);
	// Any part code but inZoomIn goes to the standard state
	ZoomWindow(w1, inContent, false);
	pump(100);
	CHECK(rectIs(content(w1), top, left, bottom, right));
	// A move or a resize by the program is not a new user state
	ZoomWindow(w1, inZoomIn, false);
	MoveWindow(w1, 300, 200, false);
	ZoomWindow(w1, inZoomOut, false);
	pump(100);
	CHECK(rectIs(content(w1), top, left, bottom, right));
	ZoomWindow(w1, inZoomIn, false);
	pump(100);
	CHECK(rectIs(content(w1), 78, 100, 278, 400));
	// The zoom of the window leaves a window that is not on screen where it is hidden
	DisposeWindow(w1);

	// A window without the zoom box does not zoom
	WindowRef w3 = NewWindow(NULL, &r1, (ConstStr255Param) "\2w3", true, noGrowDocProc, (WindowRef) -1, true, 3);
	pump(100);
	ZoomWindow(w3, inZoomOut, false);
	pump(100);
	CHECK(rectIs(content(w3), 100, 100, 300, 400));
	DisposeWindow(w3);
	// A hidden one does, and stays hidden
	WindowRef w4 = NewWindow(NULL, &r1, (ConstStr255Param) "\2w4", false, zoomDocProc, (WindowRef) -1, true, 4);
	ZoomWindow(w4, inZoomOut, false);
	CHECK(rectIs(content(w4), top, left, bottom, right) && !IsWindowVisible(w4));
	DisposeWindow(w4);
	ZoomWindow(NULL, inZoomOut, false);
	DisposeWindow(w2);
	pump(50);
}

// ---------------------------------------------------------------------------------------------- DrawGrowIcon

// The pixels of the 15 by 15 grow icon (Mojave 10.14.4 i386, black-box, gray values)
static const unsigned char kIcon[15][15] = {
	{ 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0 },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE3, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE3, 0x99, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE2, 0x99, 0xED, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE2, 0x99, 0xED, 0xFF, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE0, 0x99, 0xED, 0xFF, 0xE3, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xDF, 0x99, 0xED, 0xFF, 0xE3, 0x99, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xDF, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xDF, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xDD, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF },
	{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
};

static void fill(WindowRef w, unsigned gray)
{
	Rect pr;
	RGBColor color = { gray * 257, gray * 257, gray * 257 };

	SetPortWindowPort(w);
	GetPortBounds(GetWindowPort(w), &pr);
	RGBForeColor(&color);
	PaintRect(&pr);
	ForeColor(blackColor);
}

// The gray values of the 24 by 24 pixels at the bottom right corner of the port of the window, through CopyBits
static void corner(WindowRef w, unsigned char out[24][24])
{
	CGrafPtr saved;
	GDHandle savedDevice;
	GWorldPtr world;
	Rect pr, gr = { 0, 0, 24, 24 };

	GetGWorld(&saved, &savedDevice);
	SetPortWindowPort(w);
	GetPortBounds(GetWindowPort(w), &pr);
	memset(out, 0, 24 * 24);
	if (NewGWorld(&world, 32, &gr, NULL, NULL, 0) != noErr)
		return;

	Rect src = { pr.bottom - 24, pr.right - 24, pr.bottom, pr.right };

	QDFlushPortBuffer(GetWindowPort(w), NULL);
	CopyBits(GetPortBitMapForCopyBits(GetWindowPort(w)), GetPortBitMapForCopyBits(world), &src, &gr, srcCopy, NULL);

	PixMapHandle pm = GetGWorldPixMap(world);

	LockPixels(pm);
	for (int y = 0; y < 24; y++) {
		unsigned char* row = (unsigned char*) GetPixBaseAddr(pm) + y * (GetPixRowBytes(pm) & 0x3FFF);

		for (int x = 0; x < 24; x++)
			out[y][x] = (row[x * 4 + 1] + row[x * 4 + 2] + row[x * 4 + 3]) / 3;
	}
	UnlockPixels(pm);
	DisposeGWorld(world);
	SetGWorld(saved, savedDevice);
}

static int iconIsDrawn(unsigned char px[24][24], unsigned background)
{
	for (int y = 0; y < 24; y++)
		for (int x = 0; x < 24; x++) {
			unsigned expected = (x >= 9 && y >= 9) ? kIcon[y - 9][x - 9] : background;

			if (px[y][x] != expected)
				return 0;
		}
	return 1;
}

static void test_classic_draw_grow_icon(void)
{
	Rect r1 = { 100, 100, 300, 400 }, r2 = { 150, 150, 350, 450 };
	WindowRef w1 = NewWindow(NULL, &r1, (ConstStr255Param) "\2w1", true, zoomDocProc, (WindowRef) -1, true, 1);
	unsigned char px[24][24];

	CHECK(w1 != NULL);
	if (!w1)
		return;
	pump(200);
	fill(w1, 0xFF);
	DrawGrowIcon(w1);
	corner(w1, px);
	CHECK(iconIsDrawn(px, 0xFF));

	// It is opaque: what was there is replaced, also in the white of the icon
	fill(w1, 0x80);
	DrawGrowIcon(w1);
	corner(w1, px);
	CHECK(iconIsDrawn(px, 0x80));

	// The same for a window that is not active or not highlighted
	WindowRef w2 = NewWindow(NULL, &r2, (ConstStr255Param) "\2w2", true, noGrowDocProc, (WindowRef) -1, true, 2);

	pump(200);
	fill(w1, 0xFF);
	DrawGrowIcon(w1);
	corner(w1, px);
	CHECK(!IsWindowActive(w1) && iconIsDrawn(px, 0xFF));
	// QUIRK (Mojave: test_quirk_grow_icon_ignores_clip): the clip region of the port does not cut the icon
	{
		Rect pr, clip;

		fill(w1, 0xFF);
		GetPortBounds(GetWindowPort(w1), &pr);
		clip = (Rect) { pr.bottom - 8, pr.right - 8, pr.bottom, pr.right };
		ClipRect(&clip);
		DrawGrowIcon(w1);
		ClipRect(&pr);
		corner(w1, px);
		CHECK(iconIsDrawn(px, 0xFF));
	}
	HiliteWindow(w1, false);
	fill(w1, 0xFF);
	DrawGrowIcon(w1);
	corner(w1, px);
	CHECK(iconIsDrawn(px, 0xFF));

	// A window without the grow box has none
	fill(w2, 0xFF);
	DrawGrowIcon(w2);
	corner(w2, px);
	CHECK(iconIsDrawn(px, 0xFF) == 0);
	{
		int blank = 1;

		for (int y = 0; y < 24; y++)
			for (int x = 0; x < 24; x++)
				blank = blank && px[y][x] == 0xFF;
		CHECK(blank);
	}
	DrawGrowIcon(NULL);
	DisposeWindow(w1);
	DisposeWindow(w2);
	pump(50);
}

// ---------------------------------------------------------------------------------------------- GrowWindow

struct drag {
	Point start, end;
};

static void post(CGEventType type, Point p)
{
	CGEventRef e = CGEventCreateMouseEvent(NULL, type, CGPointMake(p.h, p.v), kCGMouseButtonLeft);

	CGEventPost(kCGSessionEventTap, e);
	CFRelease(e);
}

// The user presses the button at the start, moves to the end and lets go
static void* mouseDrag(void* arg)
{
	struct drag* d = arg;

	usleep(700000);
	post(kCGEventMouseMoved, d->start);
	usleep(100000);
	post(kCGEventLeftMouseDown, d->start);
	usleep(150000);
	for (int i = 1; i <= 4; i++) {
		post(kCGEventLeftMouseDragged, (Point) { d->start.v + (d->end.v - d->start.v) * i / 4, d->start.h + (d->end.h - d->start.h) * i / 4 });
		usleep(100000);
	}
	post(kCGEventLeftMouseUp, d->end);
	return NULL;
}

static long grow(WindowRef w, Point end, const Rect* limits)
{
	Rect r = content(w);
	struct drag d = { { r.bottom - 5, r.right - 5 }, end };
	pthread_t thread;
	long result;

	pthread_create(&thread, NULL, mouseDrag, &d);
	result = GrowWindow(w, d.start, limits);
	pthread_join(thread, NULL);
	pump(100);
	return result;
}

static void test_classic_grow_window(void)
{
	Rect r1 = { 100, 100, 300, 400 };
	WindowRef w1 = NewWindow(NULL, &r1, (ConstStr255Param) "\2w1", true, zoomDocProc, (WindowRef) -1, true, 1);
	Rect limits = { 50, 60, 500, 700 };

	CHECK(w1 != NULL);
	if (!w1)
		return;
	pump(300);
	// The new size is the old one plus the way the mouse went, the height in the high word and the width in the low one
	long result = grow(w1, (Point) { 345, 495 }, &limits);

	CHECK(result == ((250L << 16) | 400));
	// The call does not resize the window: the program does that with SizeWindow()
	CHECK(rectIs(content(w1), 100, 100, 300, 400));
	// Not past the limits: the smallest height and width are in top and left, the largest in bottom and right
	result = grow(w1, (Point) { 345, 495 }, &(Rect) { 150, 200, 220, 350 });
	CHECK(result == ((220L << 16) | 350));
	result = grow(w1, (Point) { 95, 95 }, &(Rect) { 150, 200, 220, 350 });
	CHECK(result == ((150L << 16) | 200));
	// Only the height changes
	result = grow(w1, (Point) { 325, 395 }, &limits);
	CHECK(result == ((230L << 16) | 300));
	// The size the window has is 0
	result = grow(w1, (Point) { 295, 395 }, &limits);
	CHECK(result == 0);
	// The limits are a size: a window of 300 by 200 cannot be made smaller than the smallest size, and a size that is
	// larger than the largest one is the largest
	result = grow(w1, (Point) { 295, 395 }, &(Rect) { 50, 60, 100, 100 });
	CHECK(result == ((100L << 16) | 100));
	CHECK(GrowWindow(NULL, (Point) { 0, 0 }, &limits) == 0);
	DisposeWindow(w1);
	pump(50);
}

// ---------------------------------------------------------------------------------------------- GetNewWindow

static void put16(unsigned char* p, int v)
{
	p[0] = v >> 8;
	p[1] = v;
}

static void put32(unsigned char* p, unsigned v)
{
	put16(p, v >> 16);
	put16(p + 2, v & 0xFFFF);
}

struct Res {
	OSType type;
	short id;
	unsigned char data[96];
	int length;
};

static struct Res g_resources[16];
static int g_resourceCount;

// A 'WIND' resource as it is in the file: the rectangle, the procID, visible and the close box (a byte each, with a
// byte of filler), the reference constant, the title and, if position is not negative, the position word
static void addWindow(short id, short top, short left, short bottom, short right, short proc, int visible, int goAway, long refCon,
	const char* title, int position)
{
	struct Res* r = &g_resources[g_resourceCount++];
	unsigned char* buf = r->data;
	int n = 0;
	short v[4] = { top, left, bottom, right };

	r->type = 'WIND';
	r->id = id;
	for (int i = 0; i < 4; i++, n += 2)
		put16(buf + n, v[i]);
	put16(buf + n, proc);
	n += 2;
	buf[n++] = visible;
	buf[n++] = 0;
	buf[n++] = goAway;
	buf[n++] = 0;
	put32(buf + n, (unsigned) refCon);
	n += 4;
	buf[n++] = (unsigned char) strlen(title);
	memcpy(buf + n, title, strlen(title));
	n += strlen(title);
	if (position >= 0) {
		if (n & 1)
			buf[n++] = 0;
		put16(buf + n, position);
		n += 2;
	}
	r->length = n;
}

// A 'wctb' of five entries, the part codes 0 to 4, each with a color of its own
static void addColors(short id)
{
	struct Res* r = &g_resources[g_resourceCount++];
	unsigned char* buf = r->data;
	int n = 0;

	r->type = 'wctb';
	r->id = id;
	memset(buf, 0, 8 + 5 * 8);
	n += 4;
	put16(buf + n, 0);
	n += 2;
	put16(buf + n, 4);
	n += 2;
	for (int i = 0; i < 5; i++) {
		put16(buf + n, i);
		put16(buf + n + 2, 0x1000 * (i + 1));
		put16(buf + n + 4, 0x2000 * (i + 1) / 2);
		put16(buf + n + 6, 0x0100 * (i + 1));
		n += 8;
	}
	r->length = n;
}

// The resource fork of the resources added so far: header, data, map (type list, reference lists)
static long buildFork(unsigned char* out)
{
	unsigned char *data = out + 256, *p = data;
	long offsets[16];
	OSType types[4];
	int nt = 0;

	for (int i = 0; i < g_resourceCount; i++) {
		offsets[i] = p - data;
		put32(p, (unsigned) g_resources[i].length);
		memcpy(p + 4, g_resources[i].data, g_resources[i].length);
		p += 4 + g_resources[i].length;
	}

	long dataLength = p - data;
	unsigned char* map = p;
	unsigned char* q = map;

	for (int i = 0; i < g_resourceCount; i++) {
		int seen = 0;

		for (int j = 0; j < nt; j++)
			seen = seen || types[j] == g_resources[i].type;
		if (!seen)
			types[nt++] = g_resources[i].type;
	}
	memset(q, 0, 28);
	put16(q + 24, 28);
	q += 28;
	put16(q, nt - 1);
	q += 2;

	long refs = 2 + 8 * nt;

	for (int t = 0; t < nt; t++) {
		int count = 0;

		for (int i = 0; i < g_resourceCount; i++)
			count += g_resources[i].type == types[t];
		put32(q, types[t]);
		put16(q + 4, count - 1);
		put16(q + 6, (int) refs);
		q += 8;
		refs += 12 * count;
	}
	put16(map + 26, (int) ((q - map) + 12 * g_resourceCount));
	for (int t = 0; t < nt; t++)
		for (int i = 0; i < g_resourceCount; i++)
			if (g_resources[i].type == types[t]) {
				put16(q, g_resources[i].id);
				put16(q + 2, 0xFFFF);
				put32(q + 4, (unsigned) offsets[i]);
				put32(q + 8, 0);
				q += 12;
			}
	long mapLength = q - map;

	memset(out, 0, 256);
	put32(out, 256);
	put32(out + 4, (unsigned) (256 + dataLength));
	put32(out + 8, (unsigned) dataLength);
	put32(out + 12, (unsigned) mapLength);
	memcpy(map, out, 16);
	return 256 + dataLength + mapLength;
}

static int describe(WindowRef w, WindowClass cls, WindowAttributes attributes, Boolean visible, long refCon, const char* title, Rect r)
{
	WindowClass gotClass = 0;
	WindowAttributes gotAttributes = 0;
	CFStringRef gotTitle = NULL;
	int ok;

	GetWindowClass(w, &gotClass);
	GetWindowAttributes(w, &gotAttributes);
	CopyWindowTitleAsCFString(w, &gotTitle);
	ok = gotClass == cls && gotAttributes == attributes && IsWindowVisible(w) == visible && GetWRefCon(w) == refCon &&
		GetWindowKind(w) == userKind && rectIs(content(w), r.top, r.left, r.bottom, r.right);
	if (title && *title)
		ok = ok && gotTitle && CFStringCompare(gotTitle, CFStringCreateWithCString(NULL, title, kCFStringEncodingUTF8), 0) == kCFCompareEqualTo;
	if (gotTitle)
		CFRelease(gotTitle);
	return ok;
}

static void test_classic_get_new_window(void)
{
	char dirPath[64] = "/tmp/classic-wm-dir.XXXXXX";
	char path[100], forkPath[130];
	static unsigned char fork[4096];
	FSRef ref;
	ResFileRefNum file = -1;

	addWindow(128, 100, 120, 300, 420, zoomDocProc, 1, 1, 0x12345678, "Hello", -1);
	addWindow(129, 80, 90, 200, 250, noGrowDocProc, 0, 0, 7, "Hidden", -1);
	addWindow(130, 100, 100, 200, 300, documentProc, 1, 1, 9, "Pos", 0x280A);
	addWindow(131, 100, 100, 200, 300, 18, 1, 1, 9, "BadProc", -1);
	addWindow(133, 100, 100, 200, 300, floatGrowProc, 1, 1, 9, "Float", -1);
	addWindow(134, 100, 100, 200, 300, dBoxProc, 0, 0, 9, "", -1);
	addWindow(140, 100, 120, 300, 420, documentProc, 0, 0, 5, "Colors", -1);
	addColors(140);

	// The resources are the resource fork of a file, which is the current resource file
	long length = buildFork(fork);
	int fd;

	CHECK(mkdtemp(dirPath) != NULL);
	snprintf(path, sizeof(path), "%s/windows.rsrc", dirPath);
	snprintf(forkPath, sizeof(forkPath), "%s/..namedfork/rsrc", path);
	close(open(path, O_CREAT | O_WRONLY | O_TRUNC, 0644));
	fd = open(forkPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd >= 0) {
		CHECK(write(fd, fork, (size_t) length) == length);
		close(fd);
	} else {
		// A file system without named forks keeps the fork as an extended attribute
		CHECK(setxattr(path, "com.apple.ResourceFork", fork, (size_t) length, 0, 0) == 0);
	}
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	CHECK((file = FSOpenResFile(&ref, fsRdPerm)) > 0);
	UseResFile(file);

	const WindowAttributes zoomAttributes = kWindowInWindowMenuAttribute | kWindowCollapseBoxAttribute | kWindowResizableAttribute |
		kWindowFullZoomAttribute | kWindowCloseBoxAttribute;
	WindowRef w = GetNewWindow(128, NULL, (WindowRef) -1);

	CHECK(w != NULL);
	if (w) {
		// The window as NewWindow() makes it from the same parameters
		CHECK(describe(w, kDocumentWindowClass, zoomAttributes, true, 0x12345678, "Hello", (Rect) { 100, 120, 300, 420 }));
		DisposeWindow(w);
	}
	// GetNewCWindow() reads the same resource
	w = GetNewCWindow(128, NULL, (WindowRef) -1);
	CHECK(w != NULL);
	if (w) {
		CHECK(describe(w, kDocumentWindowClass, zoomAttributes, true, 0x12345678, "Hello", (Rect) { 100, 120, 300, 420 }));
		DisposeWindow(w);
	}
	// Invisible, with no close box
	w = GetNewWindow(129, NULL, (WindowRef) -1);
	CHECK(w != NULL);
	if (w) {
		CHECK(describe(w, kDocumentWindowClass, kWindowInWindowMenuAttribute | kWindowCollapseBoxAttribute, false, 7, "Hidden", (Rect) { 80, 90, 200, 250 }));
		CHECK(FrontWindow() != w);
		DisposeWindow(w);
	}
	// The position word puts the window on the screen: centered across the width of the main display
	w = GetNewCWindow(130, NULL, (WindowRef) -1);
	CHECK(w != NULL);
	if (w) {
		Rect r = content(w);
		CGRect screen = CGDisplayBounds(CGMainDisplayID());

		CHECK(IsWindowVisible(w) && r.right - r.left == 200 && r.bottom - r.top == 100);
		CHECK(g_sizeOnly || r.left == (short) ((screen.size.width - 200) / 2));
		DisposeWindow(w);
	}
	// Other classes of window definitions
	w = GetNewWindow(133, NULL, (WindowRef) -1);
	CHECK(w != NULL);
	if (w) {
		CHECK(describe(w, kFloatingWindowClass, kWindowHideOnSuspendAttribute | kWindowResizableAttribute | kWindowCloseBoxAttribute, true, 9, "Float", (Rect) { 100, 100, 200, 300 }));
		DisposeWindow(w);
	}
	w = GetNewWindow(134, NULL, (WindowRef) -1);
	CHECK(w != NULL);
	if (w) {
		CHECK(describe(w, kModalWindowClass, 0, false, 9, "", (Rect) { 100, 100, 200, 300 }));
		DisposeWindow(w);
	}
	// No window: a definition that does not exist, a resource that does not exist
	CHECK(GetNewWindow(131, NULL, (WindowRef) -1) == NULL);
	CHECK(GetNewWindow(999, NULL, (WindowRef) -1) == NULL);
	CHECK(GetNewCWindow(999, NULL, (WindowRef) -1) == NULL);
	// The storage is not the window
	{
		char storage[256];

		w = GetNewWindow(128, storage, (WindowRef) -1);
		CHECK(w != NULL && (void*) w != (void*) storage);
		if (w)
			DisposeWindow(w);
	}
	// Behind another window: not in front of it
	{
		WindowRef a = GetNewWindow(128, NULL, (WindowRef) -1), b = GetNewWindow(128, NULL, a);

		CHECK(a && b);
		CHECK(GetNextWindow(a) == b);
		if (a)
			DisposeWindow(a);
		if (b)
			DisposeWindow(b);
	}
	// QUIRK (Mojave: test_quirk_get_new_window_uses_wctb): the entry 0 of the 'wctb' resource of the same ID is the
	// color of the content, for GetNewWindow() as well as GetNewCWindow(); without one it is white
	for (int color = 0; color < 2; color++) {
		RGBColor c = { 1, 2, 3 };

		w = color ? GetNewCWindow(140, NULL, (WindowRef) -1) : GetNewWindow(140, NULL, (WindowRef) -1);
		CHECK(w != NULL);
		if (w) {
			CHECK(GetWindowContentColor(w, &c) == noErr && c.red == 0x1000 && c.green == 0x1000 && c.blue == 0x0100);
			DisposeWindow(w);
		}
	}
	w = GetNewWindow(128, NULL, (WindowRef) -1);
	if (w) {
		RGBColor c = { 1, 2, 3 };

		CHECK(GetWindowContentColor(w, &c) == noErr && c.red == 0xFFFF && c.green == 0xFFFF && c.blue == 0xFFFF);
		DisposeWindow(w);
	}
	CloseResFile(file);
	unlink(forkPath);
	removexattr(path, "com.apple.ResourceFork", 0);
	unlink(path);
	rmdir(dirPath);
}

int main(int argc, char** argv)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);

	// Can the program place a window?
	{
		Rect r = { 100, 100, 300, 400 };
		WindowRef w = NewWindow(NULL, &r, (ConstStr255Param) "\1t", true, documentProc, (WindowRef) -1, false, 0);

		pump(200);
		MoveWindow(w, 321, 234, false);
		pump(200);
		g_sizeOnly = content(w).left != 321 || content(w).top != 234;
		DisposeWindow(w);
		pump(100);
		printf("windows can be placed: %s\n", g_sizeOnly ? "no (only sizes are compared)" : "yes");
	}
	test_classic_hilite_window();
	test_classic_zoom_window();
	test_classic_draw_grow_icon();
	test_classic_get_new_window();
	test_classic_grow_window();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
#endif
