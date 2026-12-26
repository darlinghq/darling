// Copyright (C) 2026 Lubos Dolezel
//
// The window ports of a classic program are the screen's memory (Inside Macintosh: Imaging With QuickDraw, "The PixMap Record":
// a window's pixel map starts at the first pixel of the main screen). What QuickDraw draws in such a window replaces what the
// program wrote into the screen's memory there, and a value the program writes into the screen's memory afterwards replaces
// QuickDraw's pixel, also when the value is the one the program had written there before QuickDraw drew. A program that
// redraws its window after an update event (erase with QuickDraw, then write the same picture into the screen again)
// depends on the second write showing.
//
// The program asks for the window ports of the classic launcher (_QDSetWindowPortsOnScreen) without the 68k launcher's
// portBits (a PowerPC program's case), sets the main screen to 8 bits, and checks the window's pixels with GetCPixel, which
// reads the window port.
// i386 and ppc only (QuickDraw is 32-bit); linked against an SDK before 10.6, which gives the screen a base address. Build:
//   guest-cc.sh -a i386 -t 10.9 -o t qd_window_screen_rewrite.c -framework Carbon -Wl,-sdk_version,10.5
// Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void pump(double seconds)
{
	double end = now() + seconds;
	while (now() < end) {
		EventRecord e;
		if (WaitNextEvent(everyEvent, &e, 2, NULL) && e.what == updateEvt) {
			BeginUpdate((WindowPtr) e.message);
			EndUpdate((WindowPtr) e.message);
		}
	}
}

static Boolean sameColor(const RGBColor* a, const RGBColor* b)
{
	return (a->red >> 8) == (b->red >> 8) && (a->green >> 8) == (b->green >> 8) && (a->blue >> 8) == (b->blue >> 8);
}

// The screen's byte of the window's local point
static uint8_t* screenPixel(GDHandle main, short h, short v)
{
	PixMapHandle pm = (*main)->gdPMap;
	Point p = { v, h };
	LocalToGlobal(&p);
	return (uint8_t*) GetPixBaseAddr(pm) + (long) (p.v - (*pm)->bounds.top) * GetPixRowBytes(pm) + (p.h - (*pm)->bounds.left);
}

static Boolean pixelIs(short h, short v, uint8_t index)
{
	RGBColor seen, want;
	GetCPixel(h, v, &seen);
	Index2Color(index, &want);
	if (!sameColor(&seen, &want))
		printf("  pixel %d,%d is %04x %04x %04x, index %d is %04x %04x %04x\n", h, v, seen.red, seen.green, seen.blue, index,
			want.red, want.green, want.blue);
	return sameColor(&seen, &want);
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("SKIP qd_window_screen_rewrite (QuickDraw is 32-bit)\n");
	return 0;
#else
	void (*request)(int) = (void (*)(int)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
	expect("_QDSetWindowPortsOnScreen is served", request != NULL);
	if (request == NULL)
		return 1;
	request(1);

	GDHandle main = GetMainDevice();
	expect("SetDepth(8)", SetDepth(main, 8, 0, 0) == noErr);
	expect("the screen is 8 bits deep", (*(*main)->gdPMap)->pixelSize == 8);
	expect("the screen has a base address", GetPixBaseAddr((*main)->gdPMap) != NULL);

	static const unsigned char title[] = "\016screen rewrite";
	Rect bounds = { 80, 80, 180, 280 };
	WindowPtr window = NewCWindow(NULL, &bounds, title, true, noGrowDocProc, (WindowPtr) -1, false, 0);
	expect("NewCWindow", window != NULL);
	if (window == NULL || failures)
		return 1;
	SetPortWindowPort(window);
	pump(1.0);

	Rect all = { 0, 0, 100, 200 }, part = { 0, 0, 50, 100 };
	ForeColor(blackColor);
	PaintRect(&all);

	// 1. a value written into the screen's memory is the window's pixel
	*screenPixel(main, 10, 10) = 5;
	*screenPixel(main, 20, 10) = 9;
	expect("1: the written pixel shows in the window", pixelIs(10, 10, 5));
	expect("1: the second written pixel shows in the window", pixelIs(20, 10, 9));

	// 2. QuickDraw draws over both: the window has QuickDraw's pixels, not the values written before
	ForeColor(whiteColor);
	PaintRect(&part);
	expect("2: QuickDraw's pixel replaces the written one", pixelIs(10, 10, 0));
	expect("2: QuickDraw's pixel replaces the second written one", pixelIs(20, 10, 0));

	// 3. the program writes the same value as before into one of them: it replaces QuickDraw's pixel there, the other stays
	*screenPixel(main, 10, 10) = 5;
	expect("3: the value written again shows in the window", pixelIs(10, 10, 5));
	expect("3: the pixel not written again keeps QuickDraw's color", pixelIs(20, 10, 0));

	// 4. the same through the event loop, as a program that redraws after an update event: erase, write the same again
	ForeColor(blackColor);
	PaintRect(&part);
	pump(0.3);
	*screenPixel(main, 10, 10) = 5;
	pump(0.3);
	expect("4: the value written again after the event loop shows in the window", pixelIs(10, 10, 5));
	expect("4: the pixel not written again keeps QuickDraw's color", pixelIs(20, 10, 255));

	// 5. a window that is shown, with nothing drawn in it yet, has the screen: the value that the screen's memory had before the window came
	// replaces the window's background when the program writes it there now; and so in the part that a larger window gains
	static const unsigned char second[] = "\005fresh";
	Rect place = { 220, 80, 260, 180 };
	uint8_t* first = (uint8_t*) GetPixBaseAddr((*main)->gdPMap) + 230L * GetPixRowBytes((*main)->gdPMap) + 90;
	uint8_t* gained = (uint8_t*) GetPixBaseAddr((*main)->gdPMap) + 290L * GetPixRowBytes((*main)->gdPMap) + 90;
	*first = 255;
	*gained = 255;
	pump(0.3);
	WindowPtr fresh = NewCWindow(NULL, &place, second, true, plainDBox, (WindowPtr) -1, false, 0);
	expect("5: NewCWindow", fresh != NULL);
	if (fresh != NULL) {
		SetPortWindowPort(fresh);
		expect("5: the memory has the background of the shown window", *first == 0);
		*first = 255;
		expect("5: the value written into the shown window shows", pixelIs(10, 10, 255));
		SizeWindow(fresh, 100, 100, true);
		expect("5: the memory has the background of the part it gained", *gained == 0);
		*gained = 255;
		expect("5: the value written into the part it gained shows", pixelIs(10, 70, 255));
		DisposeWindow(fresh);
	}

	// 6. what the program wrote into the screen before a window comes in front there stays with the window it was written in (the case of a
	// 68k program, whose windows' portBits is the screen)
	void (*bitsAreScreen)(Boolean) = (void (*)(Boolean)) dlsym(RTLD_DEFAULT, "_QDSetPortBitsAreScreen");
	expect("_QDSetPortBitsAreScreen is served", bitsAreScreen != NULL);
	if (bitsAreScreen != NULL)
		bitsAreScreen(true);
	static const unsigned char third[] = "\005cover";
	Rect over = { 100, 100, 140, 160 };
	WindowPtr cover = NewCWindow(NULL, &over, third, false, plainDBox, (WindowPtr) -1, false, 0);
	expect("6: NewCWindow", cover != NULL);
	if (cover != NULL) {
		SetPortWindowPort(window);
		ForeColor(blackColor);
		PaintRect(&all);
		pump(0.3);
		*screenPixel(main, 40, 30) = 5;
		ShowWindow(cover);
		SetPortWindowPort(cover);
		expect("6: the window that came in front has its background", pixelIs(20, 10, 0));
		SetPortWindowPort(window);
		expect("6: the window behind it has the value", pixelIs(40, 30, 5));
		DisposeWindow(cover);
	}
	if (bitsAreScreen != NULL)
		bitsAreScreen(false);

	DisposeWindow(window);
	SetDepth(main, 32, 0, 0);
	request(0);
	printf(failures ? "FAIL qd_window_screen_rewrite\n" : "PASS qd_window_screen_rewrite\n");
	return failures != 0;
#endif
}
