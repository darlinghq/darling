// Copyright (C) 2026 Lubos Dolezel
//
// A change of the screen's palette shows the windows of a classic program again: _QDWindowPortsComposeOnScreen, which says whether the
// screen changed, must answer true at the next call, also when nothing was drawn.
// i386 and ppc only (QuickDraw is 32-bit). Build:
//   guest-cc.sh -a i386 -o t qd_palette_recompose.c -framework Carbon
// Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
#ifdef __LP64__
	printf("SKIP qd_palette_recompose (QuickDraw is 32-bit)\n");
	return 0;
#else
	void (*onScreen)(Boolean) = (void (*)(Boolean)) dlsym(RTLD_DEFAULT, "_QDSetWindowPortsOnScreen");
	void (*bitsAreScreen)(Boolean) = (void (*)(Boolean)) dlsym(RTLD_DEFAULT, "_QDSetPortBitsAreScreen");
	Boolean (*compose)(void) = (Boolean (*)(void)) dlsym(RTLD_DEFAULT, "_QDWindowPortsComposeOnScreen");

	if (onScreen == NULL || bitsAreScreen == NULL || compose == NULL) {
		printf("FAIL: the SPI is not served\n");
		return 1;
	}
	onScreen(true);
	bitsAreScreen(true);
	SetDepth(GetMainDevice(), 8, 0, 0);

	static const unsigned char title[] = "\007palette";
	Rect bounds = { 80, 80, 144, 144 }, all = { 0, 0, 64, 64 };
	WindowPtr window = NewCWindow(NULL, &bounds, title, true, plainDBox, (WindowPtr) -1, false, 0);
	PixMapHandle pixels = (*GetMainDevice())->gdPMap;
	if (window == NULL || (*pixels)->pixelSize != 8) {
		printf("FAIL: no window on a screen of 8 bits\n");
		return 1;
	}
	SetPort(GetWindowPort(window));
	PaintRect(&all);
	compose();
	int failed = compose(); // nothing is left to compose
	ColorSpec red = { 0, { 0xFFFF, 0, 0 } };
	SetGDevice(GetMainDevice());
	SetEntries(1, 0, &red);
	failed |= !compose() << 1;
	DisposeWindow(window);
	printf(failed ? "FAIL qd_palette_recompose %d\n" : "PASS qd_palette_recompose\n", failed);
	return failed;
#endif
}
