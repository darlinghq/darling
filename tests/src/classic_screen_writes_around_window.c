// Copyright (C) 2026 Lubos Dolezel
//
// A program may write into the screen's memory itself (Inside Macintosh volume I, QuickDraw: qd.screenBits). When it writes on both sides
// of a window, in the same rows, the window keeps what QuickDraw drew in it before, also when that is not on the screen yet. Run at each
// depth of the classic screen. i386 only (the classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_writes_around_window (the classic screen is 32-bit)\n");
	return 77;
}
#else

static int failures;

static unsigned char* rowOf(int v)
{
	CGDirectDisplayID display = CGMainDisplayID();

	return (unsigned char*) CGDisplayBaseAddress(display) + (size_t) v * CGDisplayBytesPerRow(display);
}

// The 8 pixels at a global point (h is a multiple of 8) hold one value
static int isBlack(int depth, int h, int v)
{
	const unsigned char* p = rowOf(v) + h * depth / 8;

	for (int i = 0; i < depth; i++)
	{
		if (depth <= 8 && p[i] != 0xFF)
			return 0;
		if (depth == 16 && (((const unsigned short*) p)[i / 2] & 0x7FFF) != 0)
			return 0;
		if (depth == 32 && (((const UInt32*) p)[i / 4] & 0xFFFFFF) != 0)
			return 0;
	}
	return 1;
}

static void writeBlack(int depth, int h, int v)
{
	unsigned char* p = rowOf(v) + h * depth / 8;

	for (int i = 0; i < depth; i++)
		p[i] = depth <= 8 ? 0xFF : 0;
}

static void expect(int depth, const char* what, int h, int v, int black)
{
	if (isBlack(depth, h, v) != black)
	{
		printf("FAIL: at %d bits %s is %sblack\n", depth, what, black ? "not " : "");
		failures++;
	}
}

static WindowRef newWindow(short left, short right)
{
	Rect content = { 100, left, 200, right };
	WindowRef window = NewCWindow(NULL, &content, "\pw", true, plainDBox, (WindowRef) -1, false, 0);

	if (window)
	{
		SetPortWindowPort(window);
		content = (Rect) { 0, 0, 100, (short) (right - left) };
		EraseRect(&content);
		QDFlushPortBuffer(GetWindowPort(window), NULL);
	}
	return window;
}

static void run(int depth)
{
	if (SetDepth(GetMainDevice(), (short) depth, 1, 1) != noErr || CGDisplayBitsPerPixel(CGMainDisplayID()) != (size_t) depth)
	{
		printf("FAIL: SetDepth %d\n", depth);
		failures++;
		return;
	}

	WindowRef left = newWindow(40, 140), middle = newWindow(200, 300), right = newWindow(360, 460);

	if (!left || !middle || !right)
	{
		printf("FAIL: no window\n");
		failures++;
		return;
	}
	expect(depth, "the middle window at the start", 240, 150, 0);

	// drawn in the port, not flushed
	Rect box = { 40, 32, 60, 64 };

	SetPortWindowPort(middle);
	PaintRect(&box);
	// the program's own writes in the same row, in the windows at the left and at the right
	writeBlack(depth, 80, 150);
	writeBlack(depth, 400, 150);
	QDFlushPortBuffer(GetWindowPort(middle), NULL);
	expect(depth, "the box in the middle window, in the row of the writes,", 240, 150, 1);
	expect(depth, "the box in the middle window, in another row,", 240, 145, 1);
	expect(depth, "the middle window beside the box", 272, 150, 0);

	// the writes are the windows' own pixels now: painted again, they are still there
	QDFlushPortBuffer(GetWindowPort(left), NULL);
	QDFlushPortBuffer(GetWindowPort(right), NULL);
	expect(depth, "the write in the left window", 80, 150, 1);
	expect(depth, "the left window beside the write", 88, 150, 0);
	expect(depth, "the write in the right window", 400, 150, 1);
	expect(depth, "the right window beside the write", 392, 150, 0);
	DisposeWindow(left);
	DisposeWindow(middle);
	DisposeWindow(right);
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	static const int depths[] = { 1, 2, 4, 8, 16, 32 };

	if (!begin || begin(640, 480, 1, "classic_screen_writes_around_window", NULL, false) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	for (unsigned i = 0; i < sizeof(depths) / sizeof(depths[0]); i++)
		run(depths[i]);
	if (!failures)
		printf("PASS classic_screen_writes_around_window\n");
	return failures ? 1 : 0;
}
#endif
