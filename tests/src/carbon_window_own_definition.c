// Copyright (C) 2026 Lubos Dolezel
//
// A window of the window system whose window definition function is the program's own has that function's frame and no other: the
// structure region it calculates (wCalcRgns), drawn by it (wDraw, also when the window is highlighted or not) and hit-tested by it
// (wHit: the title strip drags, its box closes). Contract: Inside Macintosh volume I, Window Manager, "Defining Your Own Windows".
// The program reports what it gets; tests/carbon-window-own-definition.sh looks at the screen and clicks. The definition is made
// known through HIToolbox's hook for the classic environment (not a public API).
// i386 only; needs a window system.

#include <Carbon/Carbon.h>
#include <stdio.h>

#ifndef __LP64__
typedef SInt32 (*DefProc)(SInt16, WindowRef, SInt16, SInt32);
typedef Boolean (*Resolver)(SInt16, DefProc*, WindowClass*, WindowAttributes*);
extern void _HISetClassicWindowDefinitions(Resolver resolver);

enum { kOwnProc = 128 * 16, kLocalProc = kOwnProc + 1, kTitle = 16, kEdge = 4, kBox = 10 };

// The WindowRecord's strucRgn and hilited, after the 108 bytes of its port (Inside Macintosh volume I, "The Window Record")
static RgnHandle structureRegion(WindowRef window) { RgnHandle r; memcpy(&r, (char*) window + 114, sizeof(r)); return r; }
static RgnHandle contentRegion(WindowRef window) { RgnHandle r; memcpy(&r, (char*) window + 118, sizeof(r)); return r; }
static Boolean isHilited(WindowRef window) { return ((char*) window)[111] != 0; }

static Rect contentOf(WindowRef window)
{
	Rect r;
	GrafPtr saved;
	GetPort(&saved);
	SetPortWindowPort(window);
	GetPortBounds(GetWindowPort(window), &r);
	Point a = {r.top, r.left}, b = {r.bottom, r.right};
	LocalToGlobal(&a);
	LocalToGlobal(&b);
	SetPort(saved);
	return (Rect) {a.v, a.h, b.v, b.h};
}

static SInt32 definition(SInt16 variation, WindowRef window, SInt16 message, SInt32 param)
{
	Rect content = contentOf(window);
	Rect all = {content.top - kTitle, content.left - kEdge, content.bottom + kEdge, content.right + kEdge};
	Rect box = {all.top + 3, all.left + 6, all.top + 3 + kBox, all.left + 6 + kBox};

	if (message == 2 && variation == 1) {   // wCalcRgns that answers in local coordinates
		Rect r;
		GetPortBounds(GetWindowPort(window), &r);
		RectRgn(contentRegion(window), &r);
		InsetRect(&r, -kEdge, -kEdge);
		r.top -= kTitle - kEdge;
		RectRgn(structureRegion(window), &r);
	} else if (message == 2)   // wCalcRgns
		RectRgn(structureRegion(window), &all);
	else if (message == 0 && param == 0) {   // wDraw
		RGBColor blue = {0, 0, 0xffff}, gray = {0x8000, 0x8000, 0x8000}, yellow = {0xffff, 0xffff, 0};
		const Rect bands[4] = {{all.top, all.left, content.top, all.right}, {content.bottom, all.left, all.bottom, all.right},
			{content.top, all.left, content.bottom, content.left}, {content.top, content.right, content.bottom, all.right}};
		RGBForeColor(isHilited(window) ? &blue : &gray);
		for (int i = 0; i < 4; i++)
			PaintRect(&bands[i]);
		RGBForeColor(&yellow);
		PaintRect(&box);
	} else if (message == 1) {   // wHit
		Point p = {(short) (param >> 16), (short) param};
		if (PtInRect(p, &box))
			return 4;
		if (PtInRect(p, &content))
			return 1;
		return PtInRect(p, &all) ? 2 : 0;
	}
	return 0;
}

static Boolean resolve(SInt16 procID, DefProc* proc, WindowClass* cls, WindowAttributes* attributes)
{
	if (procID != kOwnProc && procID != kLocalProc)
		return false;
	*proc = definition;
	*cls = kDocumentWindowClass;
	*attributes = 0;
	return true;
}

static void paint(WindowRef window, unsigned short red, unsigned short green)
{
	Rect r;
	RGBColor c = {red, green, 0};
	SetPortWindowPort(window);
	GetPortBounds(GetWindowPort(window), &r);
	RGBForeColor(&c);
	PaintRect(&r);
	QDFlushPortBuffer(GetWindowPort(window), NULL);
}
#endif

int main(void)
{
#ifndef __LP64__
	setvbuf(stdout, NULL, _IONBF, 0);
	int failed = 0;
	_HISetClassicWindowDefinitions(resolve);
	Rect first = {120, 120, 300, 400}, second = {170, 180, 250, 340};
	WindowRef plain = NewWindow(NULL, &first, "\pplain", true, documentProc, (WindowRef) -1, false, 0);
	WindowRef own = NewWindow(NULL, &second, "\pown", true, kOwnProc, (WindowRef) -1, true, 0);
	if (!plain || !own) {
		printf("FAIL no window\n");
		return 1;
	}
	Rect structure;
	GetWindowBounds(own, kWindowStructureRgn, &structure);
	printf("STRUCTURE %d %d %d %d\n", structure.left - second.left, structure.top - second.top, structure.right - second.right,
		structure.bottom - second.bottom);
	// regions calculated away from the content keep their shape and belong to the content
	WindowRef local = NewWindow(NULL, &second, "\plocal", false, kLocalProc, (WindowRef) -1, false, 0);
	Rect content, where;
	GetWindowBounds(local, kWindowStructureRgn, &structure);
	GetRegionBounds(contentRegion(local), &content);
	GetWindowBounds(local, kWindowContentRgn, &where);
	printf("LOCAL %d %d %d %d %d %d\n", structure.left - where.left, structure.top - where.top, structure.right - where.right,
		structure.bottom - where.bottom, content.left - where.left, content.top - where.top);
	if (structure.left - where.left != -kEdge || structure.top - where.top != -kTitle || structure.right - where.right != kEdge ||
		structure.bottom - where.bottom != kEdge || content.left != where.left || content.top != where.top) {
		printf("FAIL regions calculated in local coordinates\n");
		failed = 1;
	}
	DisposeWindow(local);
	// the frame follows the highlighting
	for (int step = 0; step < 2; step++) {
		HiliteWindow(own, step != 0);
		printf("HILITE %d\n", step);
		UInt32 until = TickCount() + 4 * 60;
		while (TickCount() < until) {
			EventRecord event;
			if (WaitNextEvent(everyEvent, &event, 10, NULL) && event.what == updateEvt) {
				BeginUpdate((WindowRef) event.message);
				EndUpdate((WindowRef) event.message);
			}
			paint(plain, 0xffff, 0);
			paint(own, 0, 0xffff);
		}
	}
	printf("READY\n");
	UInt32 end = TickCount() + 60 * 60;
	while (TickCount() < end) {
		EventRecord event;
		WindowRef hit;
		if (WaitNextEvent(everyEvent, &event, 10, NULL)) {
			if (event.what == updateEvt) {
				BeginUpdate((WindowRef) event.message);
				EndUpdate((WindowRef) event.message);
			} else if (event.what == mouseDown) {
				short part = FindWindow(event.where, &hit);
				if (hit != own) {
					printf("PLAIN %d\n", part);
					SelectWindow(plain);
					continue;
				}
				printf("HIT %d\n", part);
				if (part == inDrag) {
					Rect limit = {-20000, -20000, 20000, 20000};
					DragWindow(own, event.where, &limit);
					Rect now = contentOf(own);
					printf("DRAGGED %d %d\n", now.left, now.top);
				} else if (part == inGoAway) {
					Boolean close = TrackGoAway(own, event.where);
					printf("GOAWAY %d\n", close);
					if (close)
						break;
				} else
					SelectWindow(own);
			}
		}
		paint(plain, 0xffff, 0);
		paint(own, 0, 0xffff);
	}
	printf("DONE\n");
	return failed;
#else
	return 0;
#endif
}
