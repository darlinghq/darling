// Copyright (C) 2026 Lubos Dolezel
//
// ActivatePalette on the 8-bit main screen gives update events to the windows that ask for them, when it changes the screen's
// color table. Contract: Inside Macintosh: Advanced Color Imaging, "Palette Manager" (SetPalette, NSetPalette: pmFgUpdates for
// the window while it is the frontmost one, pmBkUpdates while it is not, pmAllUpdates for both, pmNoUpdates for neither).
// i386 and ppc only; linked against an SDK before 10.6 (see qd_device_depth_old_sdk.c). Needs a window system.

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <sys/time.h>

#ifndef __LP64__
static int failures = 0;

static double now(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec / 1e6;
}

static void pump(double seconds)
{
	double end = now() + seconds;
	while (now() < end) {
		EventRef event;
		if (ReceiveNextEvent(0, NULL, 0.05, true, &event) == noErr) {
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
	}
}

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static WindowRef newWindow(short left)
{
	Rect content = {120, left, 280, (short) (left + 200)};
	WindowRef window = NULL;
	CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &content, &window);
	ShowWindow(window);
	return window;
}

static void validate(WindowRef window)
{
	SetPortWindowPort(window);
	BeginUpdate(window);
	EndUpdate(window);
}

// Puts other colors into the palette, activates it, and says whether the window then has something to update
static int updatesAfterChange(PaletteHandle palette, WindowRef activated, WindowRef window)
{
	static unsigned short blue = 0x1000;

	blue += 0x800;
	for (short i = 0; i < 256; i++) {
		RGBColor c = {0x1234, (unsigned short) (i * 200), blue};
		SetEntryColor(palette, i, &c);
	}
	pump(0.3);
	validate(window);
	ActivatePalette(activated);
	return IsWindowUpdatePending(window);
}
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw is 32-bit only)\n");
	return 0;
#else
	setvbuf(stdout, NULL, _IONBF, 0);
	GDHandle device = GetMainDevice();
	if (HasDepth(device, 8, 0, 0) != 8 || SetDepth(device, 8, 0, 0) != noErr) {
		printf("FAIL: the main screen does not take 8 bits\n");
		return 1;
	}
	pump(0.5);

	WindowRef back = newWindow(100);
	WindowRef front = newWindow(340);
	SelectWindow(front);
	pump(0.5);
	expect("the second window is in front", FrontWindow() == front);

	PaletteHandle palette = NewPalette(256, NULL, pmTolerant | pmExplicit, 0);

	SetPalette(front, palette, true);
	expect("cUpdates true: the front window is updated", updatesAfterChange(palette, front, front));
	validate(front);
	ActivatePalette(front);
	expect("colors that are already on the screen give no update", !IsWindowUpdatePending(front));

	SetPalette(front, palette, false);
	expect("cUpdates false: no update", !updatesAfterChange(palette, front, front));
	NSetPalette(front, palette, pmFgUpdates);
	expect("pmFgUpdates: the front window is updated", updatesAfterChange(palette, front, front));
	NSetPalette(front, palette, pmBkUpdates);
	expect("pmBkUpdates: the front window is not updated", !updatesAfterChange(palette, front, front));

	// the window behind, with a palette of its own for what it asks; the front one changes the colors
	PaletteHandle behind = NewPalette(256, NULL, pmCourteous, 0);
	NSetPalette(front, palette, pmNoUpdates);
	NSetPalette(back, behind, pmBkUpdates);
	expect("pmBkUpdates: a window behind is updated", updatesAfterChange(palette, front, back));
	NSetPalette(back, behind, pmFgUpdates);
	expect("pmFgUpdates: a window behind is not updated", !updatesAfterChange(palette, front, back));

	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
#endif
}
