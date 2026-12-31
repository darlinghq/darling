// Copyright (C) 2026 Lubos Dolezel
//
// The classic screen at another size and with pixels that are not square (_HIClassicScreenSetMode), as a program that switches the mode of
// its monitor has it: the main device, the menu bar and a window follow the size, the pixels of the block are those of the size and depth,
// and a size that does not fill the window of the screen is refused. Then the corners of the screen, which are rounded unless asked for
// square ones (_HIClassicScreenSetSquareCorners), and title bars of another height (_HIClassicScreenSetTitleBarHeight). i386 only (the
// classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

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
	if (!failures)
		printf("PASS classic_screen_mode\n");
	return failures ? 1 : 0;
}
#endif
