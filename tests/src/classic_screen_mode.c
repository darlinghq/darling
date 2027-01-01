// Copyright (C) 2026 Lubos Dolezel
//
// The classic screen at another size and with pixels that are not square (_HIClassicScreenSetMode), as a program that switches the mode of
// its monitor has it: the main device, the menu bar and a window follow the size, the pixels of the block are those of the size and depth,
// and a size that does not fill the window of the screen is refused. Then the corners of the screen, which are rounded unless asked for
// square ones (_HIClassicScreenSetSquareCorners), title bars and a menu bar of another height (_HIClassicScreenSetTitleBarHeight,
// _HIClassicScreenSetMenuBarHeight), titles of a given width (_HIClassicScreenSetMenuTitleWidth, _HIClassicScreenSetMenuBarStart),
// and a handler for the close button of the window (_HIClassicScreenSetCloseHandler). i386 only (the
// classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_mode (the classic screen is 32-bit)\n");
	return 77;
}
#else

static int failures;

#define CHECK(condition) do { if (!(condition)) { printf("FAIL: line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static unsigned pixel(int h, int v)
{
	const PixMap* pm = *(*GetMainDevice())->gdPMap;
	int depth = pm->pixelSize;
	const unsigned char* row = (const unsigned char*) pm->baseAddr + (long) v * (pm->rowBytes & 0x3FFF);

	return (row[h * depth / 8] >> (8 - depth - h * depth % 8)) & ((1u << depth) - 1);
}

static void checkScreen(short width, short height, short depth)
{
	Rect all = (*GetMainDevice())->gdRect, bounds = { 60, 40, 120, (short) (width - 40) };
	const PixMap* pm = *(*GetMainDevice())->gdPMap;
	WindowRef window = NULL;
	unsigned black = (1u << depth) - 1;

	CHECK(all.left == 0 && all.top == 0 && all.right == width && all.bottom == height);
	CHECK(pm->pixelSize == depth && (pm->rowBytes & 0x3FFF) == width * depth / 8 && pm->baseAddr != NULL);
	if (!pm->baseAddr)
		return;
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &window) == noErr && window);
	if (!window)
		return;
	ShowWindow(window);
	DrawMenuBar();
	QDFlushPortBuffer(GetWindowPort(window), NULL);
	CHECK(pixel(width - 20, 5) == 0);                       // the menu bar is as wide as the screen
	int line = 0;
	while (line < 40 && pixel(width - 20, line) != black)
		line++;
	CHECK(line > 10 && line < 40);                          // and has its line
	CHECK(pixel(width - 60, 100) == 0);                     // the window
	CHECK(pixel(width - 40, 100) == black);                 // its frame
	Point inside = { 100, (short) (width - 60) };
	WindowRef found = NULL;
	CHECK(FindWindow(inside, &found) == inContent && found == window);
	DisposeWindow(window);
}

static short titleBar(void)
{
	Rect bounds = { 60, 40, 120, 200 }, structure = { 0, 0, 0, 0 };
	WindowRef window = NULL;

	if (CreateNewWindow(kDocumentWindowClass, kWindowCloseBoxAttribute, &bounds, &window) != noErr || !window)
		return -1;
	ShowWindow(window);
	GetWindowBounds(window, kWindowStructureRgn, &structure);
	Point inside = { (short) (structure.top + 6), 50 }, drag = { (short) (structure.top + 1), 100 };
	WindowRef found = NULL;
	CHECK(FindWindow(inside, &found) == inGoAway && found == window);
	CHECK(FindWindow(drag, &found) == inDrag);
	DisposeWindow(window);
	return (short) (bounds.top - structure.top);
}

// The highlighted title of the menu is black from its left end to the next title; the row is below the letters
static void checkTitle(MenuRef menu, short left, short right)
{
	HiliteMenu(GetMenuID(menu));
	for (short x = (short) (left - 3); x < right + 3; x++)
		if ((pixel(x, 11) == 15) != (x >= left && x < right))
		{
			printf("FAIL: title from %d to %d: pixel %d is %d\n", left, right, x, pixel(x, 11));
			failures++;
			break;
		}
	HiliteMenu(0);
}

static int closes;

static void closeAsked(void)
{
	closes++;
}

// Every close request of the window system goes to the handler
static void closeHandler(void)
{
	void (*set)(void (*)(void)) = (void (*)(void (*)(void))) dlsym(RTLD_DEFAULT, "_HIClassicScreenSetCloseHandler");
	void (*request)(void) = (void (*)(void)) dlsym(RTLD_DEFAULT, "_HIClassicScreenCloseRequested");

	CHECK(set && request);
	if (!set || !request)
		return;
	set(closeAsked);
	request();
	request();
	CHECK(closes == 2);
	set(NULL);
}

static void menuBar(void)
{
	OSStatus (*height)(SInt16) = (OSStatus (*)(SInt16)) dlsym(RTLD_DEFAULT, "_HIClassicScreenSetMenuBarHeight");
	OSStatus (*start)(SInt16) = (OSStatus (*)(SInt16)) dlsym(RTLD_DEFAULT, "_HIClassicScreenSetMenuBarStart");
	OSStatus (*width)(MenuRef, SInt16) = (OSStatus (*)(MenuRef, SInt16)) dlsym(RTLD_DEFAULT, "_HIClassicScreenSetMenuTitleWidth");
	MenuRef one = NewMenu(128, (ConstStr255Param) "\3" "One"), two = NewMenu(129, (ConstStr255Param) "\3" "Two");

	if (!height || !start || !width)
	{
		printf("FAIL: no classic menu bar with other sizes\n");
		failures++;
		return;
	}
	CHECK(GetMBarHeight() == 20);
	CHECK(height(12) == paramErr && height(21) == paramErr);
	CHECK(height(13) == noErr && GetMBarHeight() == 13);
	CHECK(width(NULL, 20) == paramErr && width(one, -1) == paramErr && start(-1) == paramErr);
	InsertMenu(one, 0);
	InsertMenu(two, 0);
	CHECK(width(one, 40) == noErr && width(two, 33) == noErr && start(5) == noErr);
	DrawMenuBar();
	checkTitle(one, 5, 45);
	checkTitle(two, 45, 78);
	CHECK(pixel(100, 11) == 0 && pixel(100, 12) == 15);   // the line under the bar

	// what a program draws over the bar stays when the window of the screen becomes the active one
	void (*activated)(void) = (void (*)(void)) dlsym(RTLD_DEFAULT, "_HIMenuBarActivated");
	const PixMap* pm = *(*GetMainDevice())->gdPMap;
	unsigned char* row = (unsigned char*) pm->baseAddr + 6L * (pm->rowBytes & 0x3FFF);
	CHECK(activated);
	if (activated)
	{
		memset(row, 0xFF, 40);
		activated();
		CHECK(pixel(0, 6) == 15 && pixel(60, 6) == 15);
		DrawMenuBar();
		CHECK(pixel(3, 6) == 0);
	}

	// the usual titles have 11 pixels on both sides of their text, and begin at 10
	CHECK(width(one, 0) == noErr && start(10) == noErr);
	DrawMenuBar();
	CGrafPtr old, port = CreateNewPort();
	GetPort(&old);
	SetPort(port);
	short usual = (short) (StringWidth((ConstStr255Param) "\3" "One") + 22);
	SetPort(old);
	DisposePort(port);
	checkTitle(one, 10, (short) (10 + usual));
	checkTitle(two, (short) (10 + usual), (short) (43 + usual));
	ClearMenuBar();
	DisposeMenu(one);
	DisposeMenu(two);
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	OSStatus (*mode)(SInt16, SInt16, SInt16, SInt16) = (OSStatus (*)(SInt16, SInt16, SInt16, SInt16)) dlsym(RTLD_DEFAULT, "_HIClassicScreenSetMode");
	OSStatus (*titleHeight)(SInt16) = (OSStatus (*)(SInt16)) dlsym(RTLD_DEFAULT, "_HIClassicScreenSetTitleBarHeight");
	void (*square)(Boolean) = (void (*)(Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenSetSquareCorners");

	if (!begin || !mode || !square || !titleHeight)
	{
		printf("FAIL: no classic screen with modes\n");
		return 1;
	}
	CHECK(mode(320, 200, 2, 2) == paramErr);   // before there is a screen
	if (begin(320, 200, 2, "classic_screen_mode", NULL, false) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	CHECK(SetDepth(GetMainDevice(), 4, 1, 1) == noErr);
	checkScreen(320, 200, 4);
	CHECK(mode(640, 200, 1, 1) == paramErr);
	CHECK(mode(640, 200, 2, 2) == paramErr);
	CHECK(mode(0, 200, 1, 2) == paramErr);
	checkScreen(320, 200, 4);
	CHECK(mode(640, 200, 1, 2) == noErr);
	CHECK(SetDepth(GetMainDevice(), 2, 1, 1) == noErr);
	checkScreen(640, 200, 2);
	CHECK(pixel(0, 199) == 3 && pixel(639, 0) == 3 && pixel(639, 199) == 3);
	square(true);
	CHECK(pixel(639, 0) == 0);                                       // the menu bar
	CHECK(pixel(0, 199) != pixel(1, 199) || pixel(0, 198) != pixel(1, 198));  // the gray desk
	square(false);
	CHECK(pixel(639, 0) == 3 && pixel(0, 199) == 3 && pixel(1, 199) == 3 && pixel(0, 198) == 3);
	CHECK(mode(320, 200, 2, 2) == noErr);
	CHECK(SetDepth(GetMainDevice(), 4, 1, 1) == noErr);
	checkScreen(320, 200, 4);
	CHECK(titleBar() == 19);
	CHECK(titleHeight(12) == paramErr && titleHeight(20) == paramErr);
	CHECK(titleHeight(13) == noErr);
	CHECK(titleBar() == 13);
	CHECK(titleHeight(19) == noErr);
	CHECK(titleBar() == 19);
	square(true);   // the round corners would be over the bar
	menuBar();
	closeHandler();
	if (!failures)
		printf("PASS classic_screen_mode\n");
	return failures ? 1 : 0;
}
#endif
