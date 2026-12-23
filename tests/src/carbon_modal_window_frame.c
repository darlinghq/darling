// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// A modal window that cannot be moved (dBoxProc) has no title bar of the window system; the movable modal window (movableDBoxProc) has
// one (Inside Macintosh: Macintosh Toolbox Essentials, "Window Types"). The program shows one window of each kind, titled
// "modal-fixed" and "modal-movable", prints READY and waits; tests/carbon_modal_window_frame_x11.sh asks the X server what became of
// them. i386 and ppc only (NewWindow is 32-bit). Build:
//   guest-cc.sh -a i386 -t 10.9 -o t carbon_modal_window_frame.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
#ifndef __LP64__
	Rect fixed = { 100, 100, 260, 400 }, movable = { 320, 100, 480, 400 };
	WindowPtr a = NewWindow(NULL, &fixed, (ConstStr255Param) "\pmodal-fixed", true, dBoxProc, (WindowPtr) -1, false, 0);
	WindowPtr b = NewWindow(NULL, &movable, (ConstStr255Param) "\pmodal-movable", true, movableDBoxProc, (WindowPtr) -1, false, 0);

	if (!a || !b) {
		printf("FAIL: no window\n");
		return 1;
	}
	for (int i = 0; i < 100; i++)
	{
		EventRecord event;
		WaitNextEvent(everyEvent, &event, 6, NULL);
		if (i == 20)
		{
			printf("READY\n");
			fflush(stdout);
		}
	}
	return 0;
#else
	printf("SKIP: NewWindow is 32-bit only\n");
	return 0;
#endif
}
