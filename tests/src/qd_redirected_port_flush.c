// Copyright (C) 2026 Lubos Dolezel
//
// A window port that draws into a BitMap of the program (SetPortBits of classic QuickDraw, which the 68k launcher asks for with
// _QDPortSetBitMap) is not flushed: _QDFlushChangedPorts, which says whether the screen changed, and _QDFlushDirtyPorts, which says
// whether a port has to be looked at again, must not report it, and what was drawn in the window before stays to be flushed until the
// port has its own bits back.
// i386 and ppc only (QuickDraw is 32-bit). Build:
//   guest-cc.sh -a i386 -o t qd_redirected_port_flush.c -framework Carbon
// Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

#ifndef __LP64__

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("SKIP qd_redirected_port_flush (QuickDraw is 32-bit)\n");
	return 0;
#else
	void (*layout)(CGrafPtr) = (void (*)(CGrafPtr)) dlsym(RTLD_DEFAULT, "_QDPortUseGrafPortLayout");
	Boolean (*setBits)(CGrafPtr, Ptr, short, const Rect*) =
		(Boolean (*)(CGrafPtr, Ptr, short, const Rect*)) dlsym(RTLD_DEFAULT, "_QDPortSetBitMap");
	Boolean (*flush)(void) = (Boolean (*)(void)) dlsym(RTLD_DEFAULT, "_QDFlushChangedPorts");
	Boolean (*flushDirty)(void) = (Boolean (*)(void)) dlsym(RTLD_DEFAULT, "_QDFlushDirtyPorts");
	expect("the SPI is served", layout != NULL && setBits != NULL && flush != NULL && flushDirty != NULL);
	if (failures)
		return 1;

	static const unsigned char title[] = "\010redirect";
	Rect bounds = { 80, 80, 144, 144 }, all = { 0, 0, 64, 64 };
	WindowPtr window = NewCWindow(NULL, &bounds, title, true, plainDBox, (WindowPtr) -1, false, 0);
	expect("NewCWindow", window != NULL);
	if (window == NULL)
		return 1;
	CGrafPtr port = GetWindowPort(window);
	SetPort(port);
	layout(port);
	Ptr own = GetPixBaseAddr(GetPortPixMap(port));
	short ownRowBytes = (short) GetPixRowBytes(GetPortPixMap(port));
	flush();

	static unsigned char bits[8 * 64];
	// _QDFlushDirtyPorts answers true for a window port that it has to look at again later, within 16 ms of its last flush
	PaintRect(&all);
	flushDirty();
	expect("the port takes the BitMap", setBits(port, (Ptr) bits, 8, &all));
	expect("a redirected port is not to be looked at again", !flushDirty());
	expect("the port takes its own bits again", setBits(port, own, ownRowBytes, &all));
	flush();

	PaintRect(&all);
	expect("the port takes the BitMap", setBits(port, (Ptr) bits, 8, &all));
	PaintRect(&all);
	flush();
	expect("a redirected port is not reported", !flush());

	expect("the port takes its own bits again", setBits(port, own, ownRowBytes, &all));
	expect("what was changed is flushed once the bits are back", flush());
	expect("and only once", !flush());

	DisposeWindow(window);
	printf(failures ? "FAIL qd_redirected_port_flush\n" : "PASS qd_redirected_port_flush\n");
	return failures != 0;
#endif
}
