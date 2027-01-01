// Copyright (C) 2026 Lubos Dolezel
//
// A window with a window definition function of the program's own (Inside Macintosh volume I, Window Manager, "Defining Your Own Windows")
// in front of another window on the classic screen. The program draws in the window behind, the Window Manager paints both, and the
// definition draws its frame with calls of the Toolbox. The launcher looks after each such call at what the program wrote into the
// screen (_HIClassicScreenAcceptBlock); what the Window Manager has painted by then of the window behind is not the program's, so the
// front window keeps its own pixels. i386 only (the classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_definition_over_window (the classic screen is 32-bit)\n");
	return 77;
}
#else

typedef SInt32 (*DefProc)(SInt16, WindowRef, SInt16, SInt32);
typedef Boolean (*Resolver)(SInt16, DefProc*, WindowClass*, WindowAttributes*);

enum { kOwnProc = 128 * 16, kTitle = 16 };

static void (*acceptBlock)(void);
static Rect frontContent = { 150, 140, 250, 240 };
static int draws;

static SInt32 definition(SInt16 variation, WindowRef window, SInt16 message, SInt32 param)
{
	Rect all = frontContent;

	all.top -= kTitle;
	if (message == 2)   // wCalcRgns
	{
		RgnHandle structure;

		// the WindowRecord's strucRgn (Inside Macintosh volume I, "The Window Record")
		memcpy(&structure, (char*) window + 114, sizeof(structure));
		RectRgn(structure, &all);
	}
	else if (message == 0)   // wDraw
	{
		draws++;
		all.bottom = frontContent.top;
		PaintRect(&all);
		acceptBlock();
	}
	return 0;
}

static Boolean resolve(SInt16 procID, DefProc* proc, WindowClass* cls, WindowAttributes* attributes)
{
	if (procID != kOwnProc)
		return false;
	*proc = definition;
	*cls = kDocumentWindowClass;
	*attributes = 0;
	return true;
}

// Whether the screen's pixel at a global point (32 bits a pixel) is black
static int isBlack(int x, int y)
{
	CGDirectDisplayID display = CGMainDisplayID();
	const unsigned char* base = (const unsigned char*) CGDisplayBaseAddress(display);

	return (*(const UInt32*) (base + y * CGDisplayBytesPerRow(display) + x * 4) & 0xFFFFFF) == 0;
}

static int failures;

static void expect(const char* what, int x, int y, int black)
{
	if (isBlack(x, y) != black)
	{
		printf("FAIL: %s is %sblack\n", what, black ? "not " : "");
		failures++;
	}
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	void (*setDefinitions)(Resolver) = (void (*)(Resolver)) dlsym(RTLD_DEFAULT, "_HISetClassicWindowDefinitions");

	acceptBlock = (void (*)(void)) dlsym(RTLD_DEFAULT, "_HIClassicScreenAcceptBlock");
	if (!begin || !setDefinitions || !acceptBlock || begin(640, 480, 32, "definition", NULL, false) != noErr ||
		CGDisplayBitsPerPixel(CGMainDisplayID()) != 32)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	setDefinitions(resolve);

	// the window behind is black, also where the front window will cover it
	Rect behind = { 100, 80, 320, 400 }, all = { 0, 0, 220, 320 }, other = { 10, 220, 40, 300 };
	WindowRef back = NewCWindow(NULL, &behind, "\pb", true, plainDBox, (WindowRef) -1, false, 0);

	if (!back)
	{
		printf("FAIL: no window\n");
		return 1;
	}
	SetPortWindowPort(back);
	PaintRect(&all);
	QDFlushPortBuffer(GetWindowPort(back), NULL);
	expect("the window behind", 200, 200, 1);

	WindowRef front = NewCWindow(NULL, &frontContent, "\pf", true, kOwnProc, (WindowRef) -1, false, 0);

	if (!front)
	{
		printf("FAIL: no front window\n");
		return 1;
	}
	SetPortWindowPort(front);
	Rect inside = { 0, 0, 100, 100 }, box = { 60, 20, 80, 40 };
	EraseRect(&inside);
	PaintRect(&box);
	QDFlushPortBuffer(GetWindowPort(front), NULL);
	if (!draws)
	{
		printf("FAIL: the definition was not asked to draw\n");
		failures++;
	}
	expect("the frame of the front window", 200, 140, 1);
	expect("the front window", 200, 170, 0);
	expect("the box in the front window", 170, 220, 1);

	// twice: what the first round gave the front window would be on the screen after the second
	for (int i = 0; i < 2; i++)
	{
		SetPortWindowPort(back);
		EraseRect(&other);
		QDFlushPortBuffer(GetWindowPort(back), NULL);
		QDFlushPortBuffer(GetWindowPort(front), NULL);
	}
	expect("what was drawn in the window behind", 340, 125, 0);
	expect("the frame of the front window after drawing behind it", 200, 140, 1);
	expect("the front window after drawing behind it", 200, 170, 0);
	expect("the box in the front window after drawing behind it", 170, 220, 1);

	if (!failures)
		printf("PASS classic_screen_definition_over_window\n");
	return failures ? 1 : 0;
}
#endif
