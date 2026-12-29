// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
// Windows that the user cannot resize (no size box: a plain box, and a document window without the grow box) are made with the
// Window Manager calls of a classic program and stay up for the host-side check, tests/carbon_window_fixed_size.py, which asks
// the window system whether it was told the size is fixed (Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager": only a
// window with a size box is resized by the user). Writes "READY" to stdout once the windows are shown. 32-bit only.
// Build: guest-cc.sh -a i386 -o carbon_window_fixed_size carbon_window_fixed_size.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
	Rect box = { 100, 100, 300, 400 }, doc = { 100, 500, 340, 820 };
	WindowPtr plain = NewCWindow(NULL, &box, (ConstStr255Param) "\005Plain", true, plainDBox, (WindowPtr) -1, false, 0);
	WindowPtr fixed = NewCWindow(NULL, &doc, (ConstStr255Param) "\005Fixed", true, noGrowDocProc, (WindowPtr) -1, true, 0);

	if (!plain || !fixed) {
		printf("FAIL: NewCWindow\n");
		return 1;
	}
	SetPortWindowPort(plain);
	PaintRect(&(Rect) { 0, 0, 200, 300 });
	QDFlushPortBuffer(GetWindowPort(plain), NULL);
	printf("READY\n");
	fflush(stdout);
	for (int i = 0; i < 300; i++) {
		EventRecord event;
		WaitNextEvent(everyEvent, &event, 6, NULL);
	}
	return 0;
}
