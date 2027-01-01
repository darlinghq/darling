// Copyright (C) 2026 Lubos Dolezel
//
// The window that the program selected last stays the active one: a focus report of the window system for an earlier
// selection, read afterwards, does not activate that window again (Carbon Window Manager Reference, SelectWindow: the
// selected window becomes the active window), and BringToFront activates nothing. Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static void pump(double seconds)
{
	CFAbsoluteTime end = CFAbsoluteTimeGetCurrent() + seconds;
	EventRef event;

	while (CFAbsoluteTimeGetCurrent() < end)
	{
		if (ReceiveNextEvent(0, NULL, 0.02, true, &event) == noErr)
		{
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
	}
}

int main(void)
{
	WindowRef windows[3];
	int failures = 0;

	for (int i = 0; i < 3; i++)
	{
		Rect r = { 100 + 40 * i, 100 + 60 * i, 300 + 40 * i, 400 + 60 * i };

		if (CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute | kWindowCompositingAttribute, &r, &windows[i]) != noErr)
		{
			printf("FAIL: CreateNewWindow\n");
			return 1;
		}
		ShowWindow(windows[i]);
	}
	pump(2.0);

	for (int round = 0; round < 40; round++)
	{
		int last = 0;

		// several selections in a row, with no time or a short time for the window system to answer in between
		for (int step = 0; step < 4; step++)
		{
			last = (round + step * (1 + round % 2)) % 3;
			SelectWindow(windows[last]);
			if (round % 4 >= 2)
				pump(0.001);
		}
		pump(0.5);
		if (ActiveNonFloatingWindow() != windows[last] || !IsWindowActive(windows[last]))
		{
			int active = -1;

			for (int i = 0; i < 3; i++)
				if (ActiveNonFloatingWindow() == windows[i])
					active = i;
			printf("round %d: selected %d, active %d\n", round, last, active);
			failures++;
		}
	}
	// BringToFront reorders only: the window that is active stays active (Window Manager Reference, BringToFront)
	for (int round = 0; round < 6; round++)
	{
		int active = round % 3, raised = (round + 1 + round / 3) % 3;

		SelectWindow(windows[active]);
		pump(0.5);
		BringToFront(windows[raised]);
		pump(0.5);
		if (ActiveNonFloatingWindow() != windows[active] || !IsWindowActive(windows[active]) || IsWindowActive(windows[raised]))
		{
			printf("BringToFront round %d: window %d lost the activation\n", round, active);
			failures++;
		}
	}
	printf(failures ? "FAIL: %d failures\n" : "PASS\n", failures);
	return failures != 0;
}
