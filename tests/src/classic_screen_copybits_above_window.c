// Copyright (C) 2026 Lubos Dolezel
//
// On the classic screen the portBits of a window is the screen's bit map (Inside Macintosh: Imaging With QuickDraw, "The GrafPort Record"),
// and CopyBits clips to what is visible of the window only when the destination is the current port. So with another port current, a copy
// into the window's portBits to a rectangle above the window reaches the screen there: with the windows of the window system (a classic
// program's windows, _QDSetWindowPortsOnScreen) and on the classic screen (_HIClassicScreenBegin). 32-bit only.
#include <stdio.h>
#ifdef __LP64__
int main(void)
{
	printf("PASS classic_screen_copybits_above_window: 32-bit only\n");
	return 0;
}
#else
#include <Carbon/Carbon.h>
#include <dlfcn.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// the screen's pixel at a global point, 32 bits a pixel
static UInt32 screenPixel(int x, int y)
{
	CGDirectDisplayID display = CGMainDisplayID();
	const unsigned char* base = (const unsigned char*) CGDisplayBaseAddress(display);
	return *(const UInt32*) (base + y * CGDisplayBytesPerRow(display) + x * 4);
}

int main(int argc, char** argv)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	void (*onScreen)(int) = (void (*)(int)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
	// the argument "classic": on the classic screen
	int classic = argc > 1;
	if (!begin || !onScreen || (classic && begin(640, 480, 32, "copybits", NULL, false) != noErr))
	{
		printf("FAIL classic_screen_copybits_above_window: no classic screen\n");
		return 1;
	}
	onScreen(1);
	if (!CGDisplayBaseAddress(CGMainDisplayID()) || CGDisplayBitsPerPixel(CGMainDisplayID()) != 32)
	{
		printf("PASS classic_screen_copybits_above_window: no 32-bit screen memory here\n");
		return 0;
	}

	Rect content = { 100, 40, 200, 240 }, all = { 0, 0, 20, 64 }, above = { -40, 10, -20, 74 };
	WindowRef window = NewCWindow(NULL, &content, "\pw", true, plainDBox, (WindowRef) -1, false, 0);
	GWorldPtr source = NULL, other = NULL;
	if (!window || NewGWorld(&source, 32, &all, NULL, NULL, 0) != noErr || NewGWorld(&other, 32, &all, NULL, NULL, 0) != noErr)
	{
		printf("FAIL classic_screen_copybits_above_window: no window or GWorld\n");
		return 1;
	}
	SetGWorld(source, NULL);
	RGBColor red = { 0xFFFF, 0, 0 };
	RGBForeColor(&red);
	PaintRect(&all);
	SetGWorld(other, NULL);
	// Another window is where the rectangle lies. With the windows of the window system it takes what is written to the screen there; on the
	// classic screen the screen's memory is read.
	Rect upper = { 40, 40, 90, 240 }, one = { 10, 20, 11, 21 };
	WindowRef above_window = classic ? NULL : NewCWindow(NULL, &upper, "\pa", true, plainDBox, (WindowRef) -1, false, 0);
	RunCurrentEventLoop(1.0); // the windows come up
	SetGWorld(other, NULL);
	UInt32 before = classic ? screenPixel(40 + 20, 100 - 30) : 0;
	CopyBits(GetPortBitMapForCopyBits(source), GetPortBitMapForCopyBits(GetWindowPort(window)), &all, &above, srcCopy, NULL);
	if (classic)
	{
		UInt32 after = screenPixel(40 + 20, 100 - 30), outside = screenPixel(40 + 20, 100 - 45);
		if (after == before || outside == after)
		{
			printf("FAIL classic_screen_copybits_above_window: screen pixel %08x before, %08x after, %08x outside the rectangle\n",
				(unsigned) before, (unsigned) after, (unsigned) outside);
			return 1;
		}
	}
	else
	{
		// global (60, 70) is (20, 30) of the upper window; a copy out of the window takes what was written to the screen
		Rect from = { 30, 20, 31, 21 };
		RGBColor seen;
		CopyBits(GetPortBitMapForCopyBits(GetWindowPort(above_window)), GetPortBitMapForCopyBits(other), &from, &one, srcCopy, NULL);
		GetCPixel(one.left, one.top, &seen);
		if (seen.red < 0xF000 || seen.green > 0x1000 || seen.blue > 0x1000)
		{
			printf("FAIL classic_screen_copybits_above_window: the window there has %04x %04x %04x\n", seen.red, seen.green, seen.blue);
			return 1;
		}
	}
	printf("PASS classic_screen_copybits_above_window\n");
	return 0;
}
#endif
