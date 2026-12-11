// Copyright (C) 2026 Lubos Dolezel
//
// The Drag Manager (32-bit only), from the Drag Manager Reference: drags, items and flavors with their errors, promised flavors
// that a send procedure fulfils, the tracking and receive handlers, and a drag that TrackDrag tracks from one window to
// another, with the mouse moved by an input procedure (SetDragInputProc): the tracking handlers of the first window are told
// that the drag entered, moved in and left it, those of the second one the same, and the receive handler of the second window
// gets the drop, with the drop's mouse position and the flavor data.
//
//   carbon_drag_manager        prints PASS carbon_drag_manager, or FAIL lines
//
// Needs a window system (X11 or Wayland) for the part with the windows.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_drag_manager (32-bit only)\n");
	return 0;
}
#else

static int g_sendCalls;

static OSErr sendData(FlavorType theType, void* refCon, DragItemRef item, DragRef drag)
{
	g_sendCalls++;
	if (theType == 'prom')
		return SetDragItemFlavorData(drag, item, theType, "kept", 4, 0);
	return cantGetFlavorErr;
}

static OSErr dummyTracking(DragTrackingMessage message, WindowRef window, void* refCon, DragRef drag)
{
	return noErr;
}

static OSErr dummyReceive(WindowRef window, void* refCon, DragRef drag)
{
	return noErr;
}

static void testData(void)
{
	DragRef drag = 0;
	UInt16 count = 99;
	Size size = 0;
	FlavorFlags flags = 0;
	FlavorType type = 0;
	DragItemRef item = 0;
	char buffer[16];

	CHECK(NewDrag(NULL) == paramErr);
	CHECK(NewDrag(&drag) == noErr && drag != 0);
	CHECK(CountDragItems(drag, &count) == noErr && count == 0);

	CHECK(AddDragItemFlavor(drag, 1, 'TEXT', "hello", 5, flavorSenderOnly) == noErr);
	CHECK(AddDragItemFlavor(drag, 1, 'TEXT', "again", 5, 0) == duplicateFlavorErr);
	CHECK(AddDragItemFlavor(drag, 1, 'styl', "st", 2, 0) == noErr);
	CHECK(AddDragItemFlavor(drag, 7, 'TEXT', "other", 5, 0) == noErr);
	CHECK(CountDragItems(drag, &count) == noErr && count == 2);
	CHECK(GetDragItemReferenceNumber(drag, 1, &item) == noErr && item == 1);
	CHECK(GetDragItemReferenceNumber(drag, 2, &item) == noErr && item == 7);
	CHECK(GetDragItemReferenceNumber(drag, 3, &item) == badDragItemErr);
	CHECK(GetDragItemReferenceNumber(drag, 0, &item) == badDragItemErr);
	CHECK(CountDragItemFlavors(drag, 1, &count) == noErr && count == 2);
	CHECK(GetFlavorType(drag, 1, 2, &type) == noErr && type == 'styl');
	CHECK(GetFlavorType(drag, 1, 3, &type) == badDragFlavorErr);
	CHECK(GetFlavorFlags(drag, 1, 'TEXT', &flags) == noErr && (flags & flavorSenderOnly));
	CHECK(GetFlavorFlags(drag, 1, 'PICT', &flags) == badDragFlavorErr);
	CHECK(GetFlavorFlags(drag, 3, 'TEXT', &flags) == badDragItemErr);

	CHECK(GetFlavorDataSize(drag, 1, 'TEXT', &size) == noErr && size == 5);
	size = sizeof buffer;
	CHECK(GetFlavorData(drag, 1, 'TEXT', buffer, &size, 0) == noErr && size == 5 && memcmp(buffer, "hello", 5) == 0);
	size = 3;
	CHECK(GetFlavorData(drag, 1, 'TEXT', buffer, &size, 2) == noErr && size == 3 && memcmp(buffer, "llo", 3) == 0);
	CHECK(SetDragItemFlavorData(drag, 1, 'TEXT', "XY", 2, 1) == noErr);
	size = sizeof buffer;
	CHECK(GetFlavorData(drag, 1, 'TEXT', buffer, &size, 0) == noErr && size == 5 && memcmp(buffer, "hXYlo", 5) == 0);

	// A flavor without data is promised: the send procedure is asked for it when a receiver wants it
	CHECK(AddDragItemFlavor(drag, 1, 'prom', NULL, 0, 0) == noErr);
	CHECK(AddDragItemFlavor(drag, 1, 'none', NULL, 0, 0) == noErr);
	size = sizeof buffer;
	CHECK(GetFlavorData(drag, 1, 'prom', buffer, &size, 0) == cantGetFlavorErr);
	CHECK(SetDragSendProc(drag, sendData, NULL) == noErr);
	CHECK(GetFlavorDataSize(drag, 1, 'prom', &size) == noErr && size == 4 && g_sendCalls == 1);
	size = sizeof buffer;
	CHECK(GetFlavorData(drag, 1, 'prom', buffer, &size, 0) == noErr && size == 4 && memcmp(buffer, "kept", 4) == 0);
	CHECK(g_sendCalls == 1);
	size = sizeof buffer;
	CHECK(GetFlavorData(drag, 1, 'none', buffer, &size, 0) == cantGetFlavorErr);

	// Item bounds, the drop location, the actions
	Rect bounds = { 10, 20, 30, 40 }, got;
	CHECK(SetDragItemBounds(drag, 1, &bounds) == noErr);
	CHECK(GetDragItemBounds(drag, 1, &got) == noErr && EqualRect(&bounds, &got));
	CHECK(GetDragItemBounds(drag, 9, &got) == badDragItemErr);
	AEDesc where;
	CHECK(GetDropLocation(drag, &where) == noErr && where.descriptorType == typeNull);
	DragActions actions = 0;
	CHECK(SetDragAllowableActions(drag, kDragActionCopy, true) == noErr);
	CHECK(GetDragAllowableActions(drag, &actions) == noErr && actions == kDragActionCopy);
	DragAttributes attributes = 0xFFFFFFFF;
	CHECK(GetDragAttributes(drag, &attributes) == noErr && attributes == 0);

	CHECK(DisposeDrag(drag) == noErr);
	CHECK(DisposeDrag(drag) == badDragRefErr);
	CHECK(CountDragItems(drag, &count) == badDragRefErr);
	CHECK(CountDragItems(0, &count) == badDragRefErr);

	// The handlers
	CHECK(InstallTrackingHandler(NULL, NULL, NULL) == paramErr);
	CHECK(InstallTrackingHandler(dummyTracking, NULL, NULL) == noErr);
	CHECK(InstallTrackingHandler(dummyTracking, NULL, NULL) == duplicateHandlerErr);
	CHECK(RemoveTrackingHandler(dummyTracking, NULL) == noErr);
	CHECK(RemoveTrackingHandler(dummyTracking, NULL) == handlerNotFoundErr);
	CHECK(InstallReceiveHandler(dummyReceive, NULL, NULL) == noErr);
	CHECK(RemoveReceiveHandler(dummyReceive, NULL) == noErr);
	CHECK(RemoveReceiveHandler(dummyReceive, NULL) == handlerNotFoundErr);

	CHECK(ZoomRects(NULL, &bounds, 10, kZoomNoAcceleration) == paramErr);
	CHECK(ZoomRects(&bounds, &bounds, 10, kZoomAccelerate) == noErr);
}

// The tracking from one window to another
enum { kMaxLog = 64 };
static struct { char who; DragTrackingMessage message; } g_log[kMaxLog];
static int g_logged;
static WindowRef g_windows[2];
static Point g_path[8];
static int g_steps, g_step;
static int g_received;
static Point g_dropMouse;
static DragAttributes g_dropAttributes;
static char g_dropData[8];

static void logMessage(char who, DragTrackingMessage message)
{
	if (g_logged < kMaxLog)
	{
		g_log[g_logged].who = who;
		g_log[g_logged].message = message;
		g_logged++;
	}
}

static OSErr trackA(DragTrackingMessage message, WindowRef window, void* refCon, DragRef drag)
{
	CHECK(window == g_windows[0]);
	logMessage('A', message);
	return noErr;
}

static OSErr trackB(DragTrackingMessage message, WindowRef window, void* refCon, DragRef drag)
{
	CHECK(window == g_windows[1]);
	logMessage('B', message);
	return noErr;
}

static OSErr receiveB(WindowRef window, void* refCon, DragRef drag)
{
	Point mouse, pinned;
	Size size = sizeof g_dropData;

	g_received++;
	CHECK(window == g_windows[1] && refCon == (void*) 0x1234);
	GetDragMouse(drag, &mouse, &pinned);
	g_dropMouse = mouse;
	GetDragAttributes(drag, &g_dropAttributes);
	GetFlavorData(drag, 1, 'TEXT', g_dropData, &size, 0);
	return noErr;
}

// Moves the mouse along the path, holding the button down until its end
static OSErr input(Point* mouse, SInt16* modifiers, void* refCon, DragRef drag)
{
	if (g_step < g_steps)
	{
		*mouse = g_path[g_step++];
		*modifiers &= ~btnState;
	}
	else
	{
		// The Drag Manager passes the real mouse position: keep the drag at the end of the path when the button goes up
		if (g_steps > 0)
			*mouse = g_path[g_steps - 1];
		*modifiers |= btnState;
	}
	return noErr;
}

static Point centreOf(WindowRef window)
{
	Rect r;
	Point p;

	GetWindowBounds(window, kWindowContentRgn, &r);
	p.h = (short) ((r.left + r.right) / 2);
	p.v = (short) ((r.top + r.bottom) / 2);
	return p;
}

// The messages in g_log from index *at that are who's, in order, are the expected ones
static int expectRun(int at, char who, DragTrackingMessage first, DragTrackingMessage second)
{
	CHECK(at + 1 < g_logged && g_log[at].who == who && g_log[at].message == first && g_log[at + 1].who == who
		&& g_log[at + 1].message == second);
	return at + 2;
}

static void testTracking(void)
{
	Rect r1 = { 100, 60, 260, 260 }, r2 = { 100, 400, 260, 600 };

	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &r1, &g_windows[0]) == noErr);
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &r2, &g_windows[1]) == noErr);
	if (!g_windows[0] || !g_windows[1])
		return;
	ShowWindow(g_windows[0]);
	ShowWindow(g_windows[1]);

	// A point near the left edge of the first window: a tiling window manager may resize the windows so that they overlap
	Point a = centreOf(g_windows[0]), b = centreOf(g_windows[1]);
	Rect content;
	GetWindowBounds(g_windows[0], kWindowContentRgn, &content);
	a.h = (short) (content.left + 10);
	g_path[0] = a;
	g_path[1] = a;
	g_path[2] = b;
	g_path[3] = b;
	g_steps = 4;

	CHECK(InstallTrackingHandler(trackA, g_windows[0], NULL) == noErr);
	CHECK(InstallTrackingHandler(trackB, g_windows[1], NULL) == noErr);
	CHECK(InstallReceiveHandler(receiveB, g_windows[1], (void*) 0x1234) == noErr);

	DragRef drag = 0;
	CHECK(NewDrag(&drag) == noErr);
	CHECK(AddDragItemFlavor(drag, 1, 'TEXT', "drop", 4, 0) == noErr);
	CHECK(SetDragInputProc(drag, input, NULL) == noErr);

	RgnHandle rgn = NewRgn();
	Rect itemRect = { a.v - 5, a.h - 20, a.v + 5, a.h + 20 };
	RectRgn(rgn, &itemRect);
	EventRecord event;
	memset(&event, 0, sizeof event);
	event.what = mouseDown;
	event.where = a;
	event.modifiers = 0;   // the button is down

	CHECK(TrackDrag(drag, &event, rgn) == noErr);
	CHECK(g_received == 1);
	CHECK(g_dropMouse.h == b.h && g_dropMouse.v == b.v);
	CHECK((g_dropAttributes & kDragHasLeftSenderWindow) && (g_dropAttributes & kDragInsideSenderApplication)
		&& !(g_dropAttributes & kDragInsideSenderWindow));
	CHECK(memcmp(g_dropData, "drop", 4) == 0);

	// A: enter, in..., leave; then B: enter, in..., leave
	int at = expectRun(0, 'A', kDragTrackingEnterHandler, kDragTrackingEnterWindow);
	int inA = 0, inB = 0;
	while (at < g_logged && g_log[at].who == 'A' && g_log[at].message == kDragTrackingInWindow)
		at++, inA++;
	at = expectRun(at, 'A', kDragTrackingLeaveWindow, kDragTrackingLeaveHandler);
	at = expectRun(at, 'B', kDragTrackingEnterHandler, kDragTrackingEnterWindow);
	while (at < g_logged && g_log[at].who == 'B' && g_log[at].message == kDragTrackingInWindow)
		at++, inB++;
	at = expectRun(at, 'B', kDragTrackingLeaveWindow, kDragTrackingLeaveHandler);
	CHECK(inA >= 1 && inB >= 1);
	CHECK(at == g_logged);

	Point origin;
	CHECK(GetDragOrigin(drag, &origin) == noErr && origin.h == a.h && origin.v == a.v);
	SInt16 mods, down, up;
	CHECK(GetDragModifiers(drag, &mods, &down, &up) == noErr && (up & btnState));

	// The drag cannot be dropped where no window takes it: TrackDrag returns userCanceledErr
	g_step = 0;
	g_path[2] = a;
	g_path[3] = a;
	g_received = 0;
	CHECK(TrackDrag(drag, &event, rgn) == userCanceledErr);
	CHECK(g_received == 0);

	DisposeRgn(rgn);
	CHECK(DisposeDrag(drag) == noErr);
	RemoveTrackingHandler(trackA, g_windows[0]);
	RemoveTrackingHandler(trackB, g_windows[1]);
	RemoveReceiveHandler(receiveB, g_windows[1]);
	DisposeWindow(g_windows[0]);
	DisposeWindow(g_windows[1]);
}

int main(void)
{
	testData();
	testTracking();
	if (g_failures == 0)
		printf("PASS carbon_drag_manager\n");
	return g_failures != 0;
}
#endif
