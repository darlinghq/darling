// Copyright (C) 2026 Lubos Dolezel
//
// Pixels written straight into a window port's pixel map are on the screen: the Mac OS X Window Manager keeps a back buffer
// for the window, the program may write it through the pixel map (GetGWorldPixMap of the window, GetPortPixMap), and the back
// buffer is flushed to the display each time through the event loop and by QDFlushPortBuffer.
// Contract: Quartz/Carbon documentation of QDFlushPortBuffer ("the back buffer is automatically flushed to the display each
// time through the event loop"), LockPortBits and UnlockPortBits, and Inside Macintosh: Imaging With QuickDraw.
//
// Phases, each announced by a "PHASEn" line, after which the program keeps its window for three seconds so that
// qd_window_direct_pixels.sh photographs the display; the window shows four bars of 200 x 100 pixels:
//   PHASE1  pixels written to the base address, then only WaitNextEvent calls: red, green, blue, yellow
//   PHASE2  written again, then only GetNextEvent calls: yellow, blue, green, red
//   PHASE3  written again, then only EventAvail calls: green, yellow, red, blue
//   PHASE4  drawn with QuickDraw (PaintRect), then only GetNextEvent calls: blue, red, yellow, green
//   PHASE5  written, then QDFlushPortBuffer and no event call at all: yellow, red, blue, green
//   PHASE6  the display at 8 bits (SetDepth, the window port follows): indices 1 to 4 written to the pixel map, with the colors
//           red, green, blue, yellow set by SetEntries, then only WaitNextEvent calls: red, green, blue, yellow
//   PHASE7  the colors changed by SetEntries and the pixels not written again: yellow, blue, green, red
//   PHASE8  a window port of the classic launcher (_QDSetWindowPortsOnScreen), its pixel map read from the port's record with no
//           call that gives the address, written, then only GetKeys calls: green, red, yellow, blue
// i386 and ppc only (QuickDraw is 32-bit). Build:
//   guest-cc.sh -a i386 -t 10.9 -o t qd_window_direct_pixels.c -framework Carbon -Wl,-sdk_version,10.5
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

enum { BarWidth = 200, BarHeight = 100, WindowWidth = 800, WindowHeight = 200 };

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void handleUpdate(const EventRecord* e)
{
	if (e->what == updateEvt) {
		WindowPtr w = (WindowPtr) e->message;
		BeginUpdate(w);
		EndUpdate(w);
	}
}

typedef enum { ViaWaitNextEvent, ViaGetNextEvent, ViaEventAvail } Pump;

static void pump(Pump how, double seconds)
{
	double end = now() + seconds;
	while (now() < end) {
		EventRecord e;
		switch (how) {
			case ViaWaitNextEvent: WaitNextEvent(everyEvent, &e, 4, NULL); handleUpdate(&e); break;
			case ViaGetNextEvent: GetNextEvent(everyEvent, &e); handleUpdate(&e); usleep(8000); break;
			case ViaEventAvail: EventAvail(everyEvent, &e); usleep(8000); break;
		}
	}
}

static const uint32_t Red = 0x00FF0000, Green = 0x0000FF00, Blue = 0x000000FF, Yellow = 0x00FFFF00;

// The four bars, written to the pixels of the window's pixel map with no call of QuickDraw or the Window Manager
static void writeBars(WindowPtr window, uint32_t v0, uint32_t v1, uint32_t v2, uint32_t v3)
{
	PixMapHandle pm = GetGWorldPixMap((GWorldPtr) window);
	char* base = (*pm)->baseAddr;
	long rowBytes = GetPixRowBytes(pm);
	uint32_t values[4] = {v0, v1, v2, v3};
	for (int y = 0; y < WindowHeight; y++)
		for (int x = 0; x < WindowWidth; x++) {
			int inBars = y >= 50 && y < 50 + BarHeight;
			((uint32_t*) (base + y * rowBytes))[x] = inBars ? (0xFF000000u | values[x / BarWidth]) : 0xFFFFFFFFu;
		}
}

static void paintBars(WindowPtr window, uint32_t v0, uint32_t v1, uint32_t v2, uint32_t v3)
{
	uint32_t values[4] = {v0, v1, v2, v3};
	SetPort((GrafPtr) window);
	for (int i = 0; i < 4; i++) {
		RGBColor c = {(unsigned short) (((values[i] >> 16) & 0xFF) * 0x101), (unsigned short) (((values[i] >> 8) & 0xFF) * 0x101),
			(unsigned short) ((values[i] & 0xFF) * 0x101)};
		RGBForeColor(&c);
		Rect r = {50, (short) (i * BarWidth), 50 + BarHeight, (short) ((i + 1) * BarWidth)};
		PaintRect(&r);
	}
}

// Indices 1 to 4 for the four bars, in the window's 8-bit pixel map (index 0 is white in the standard table)
static void writeIndices(WindowPtr window)
{
	PixMapHandle pm = GetGWorldPixMap((GWorldPtr) window);
	char* base = (*pm)->baseAddr;
	long rowBytes = GetPixRowBytes(pm);
	for (int y = 0; y < WindowHeight; y++)
		for (int x = 0; x < WindowWidth; x++) {
			int inBars = y >= 50 && y < 50 + BarHeight;
			((uint8_t*) (base + y * rowBytes))[x] = inBars ? (uint8_t) (x / BarWidth + 1) : 0;
		}
}

static void setColors(const uint16_t rgb[4][3])
{
	ColorSpec entries[4];
	for (int i = 0; i < 4; i++) {
		entries[i].value = (short) (i + 1);
		entries[i].rgb.red = rgb[i][0];
		entries[i].rgb.green = rgb[i][1];
		entries[i].rgb.blue = rgb[i][2];
	}
	SetEntries(-1, 3, entries);
	expect("SetEntries has no error", QDError() == noErr);
}

static void phase(int n, Pump how)
{
	printf("PHASE%d\n", n);
	fflush(stdout);
	pump(how, 3.0);
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw is 32-bit only)\n");
	return 0;
#else
	setvbuf(stdout, NULL, _IONBF, 0);
	Rect bounds = {200, 200, 200 + WindowHeight, 200 + WindowWidth};
	Str255 title = {6, 'd', 'i', 'r', 'e', 'c', 't'};
	WindowPtr window = NewCWindow(NULL, &bounds, title, true, noGrowDocProc, (WindowPtr) -1, false, 0);
	expect("a window", window != NULL);
	if (!window)
		return 1;
	// The display's framebuffer (a program of this SDK gets one) is a window of its own, made after the program's window: it is
	// behind the windows, which a window manager sees from its type, and which has to hold on a display with none too
	expect("the main device has a base address", (*(*GetMainDevice())->gdPMap)->baseAddr != NULL);
	printf("READY\n");
	pump(ViaWaitNextEvent, 1.0); // the first update event
	PixMapHandle pm = GetGWorldPixMap((GWorldPtr) window);
	expect("the window's pixel map has a base address", pm != NULL && *pm != NULL && (*pm)->baseAddr != NULL);
	if (pm == NULL || *pm == NULL || (*pm)->baseAddr == NULL) {
		printf("FAIL qd_window_direct_pixels\n");
		return 1;
	}
	expect("32 bits per pixel", GetPixDepth(pm) == 32);

	writeBars(window, Red, Green, Blue, Yellow);
	phase(1, ViaWaitNextEvent);

	writeBars(window, Yellow, Blue, Green, Red);
	phase(2, ViaGetNextEvent);

	writeBars(window, Green, Yellow, Red, Blue);
	phase(3, ViaEventAvail);

	paintBars(window, Blue, Red, Yellow, Green);
	phase(4, ViaGetNextEvent);

	writeBars(window, Yellow, Red, Blue, Green);
	QDFlushPortBuffer(GetWindowPort(window), NULL);
	printf("PHASE5\n");
	sleep(3);

	// The display at 8 bits: the window's pixel map is indexed, with the color table of the display
	GDHandle main = GetMainDevice();
	expect("SetDepth(8)", SetDepth(main, 8, 0, 0) == noErr);
	pm = GetGWorldPixMap((GWorldPtr) window);
	expect("the window's pixel map is 8 bits", pm != NULL && *pm != NULL && GetPixDepth(pm) == 8 && (*pm)->baseAddr != NULL);
	if (pm && *pm && GetPixDepth(pm) == 8) {
		static const uint16_t first[4][3] = {{0xFFFF, 0, 0}, {0, 0xFFFF, 0}, {0, 0, 0xFFFF}, {0xFFFF, 0xFFFF, 0}};
		static const uint16_t second[4][3] = {{0xFFFF, 0xFFFF, 0}, {0, 0, 0xFFFF}, {0, 0xFFFF, 0}, {0xFFFF, 0, 0}};
		SetGDevice(main);
		setColors(first);
		writeIndices(window);
		phase(6, ViaWaitNextEvent);
		setColors(second);
		phase(7, ViaWaitNextEvent);
	}
	expect("SetDepth(32)", SetDepth(main, 32, 0, 0) == noErr);

	DisposeWindow(window);

	void (*request)(int) = (void (*)(int)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
	expect("_QDSetWindowPortsOnScreen is served", request != NULL);
	if (request) {
		request(1);
		window = NewCWindow(NULL, &bounds, title, true, noGrowDocProc, (WindowPtr) -1, false, 0);
		pump(ViaGetNextEvent, 1.0);
		// Inside Macintosh: Imaging With QuickDraw, "CGrafPort": the handle of the port's pixel map is at offset 2 of the record
		PixMapHandle direct = *(PixMapHandle*) ((char*) window + 2);
		char* base = (*direct)->baseAddr;
		long rowBytes = (*direct)->rowBytes & 0x3FFF;
		uint32_t values[4] = {Green, Red, Yellow, Blue};
		for (int y = 0; y < WindowHeight; y++)
			for (int x = 0; x < WindowWidth; x++)
				((uint32_t*) (base + (long) (y - (*direct)->bounds.top) * rowBytes))[x - (*direct)->bounds.left] =
					y >= 50 && y < 50 + BarHeight ? (0xFF000000u | values[x / BarWidth]) : 0xFFFFFFFFu;
		printf("PHASE8\n");
		for (double end = now() + 3.0; now() < end; usleep(8000)) {
			KeyMap keys;
			GetKeys(keys);
		}
		DisposeWindow(window);
		request(0);
	}
	printf(failures ? "FAIL qd_window_direct_pixels\n" : "PASS qd_window_direct_pixels\n");
	return failures != 0;
#endif
}
