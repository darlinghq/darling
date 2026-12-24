// Copyright (C) 2026 Lubos Dolezel
//
// Guest test (i386): BringToFront() puts a window in front of the others and does not activate it (Window Manager
// Reference). The active window stays active, also after the window system has had time to react. The order of the
// windows on the screen is checked on X11 only: a Wayland client cannot stack its windows.
//
// Needs a window system (X11 or Wayland). Prints PASS or FAIL.
//
// Build: clang -arch i386 carbon_window_bring_to_front.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int g_failures, g_activations;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static OSStatus activated(EventHandlerCallRef call, EventRef event, void* data)
{
	g_activations++;
	return eventNotHandledErr;
}

// lets the events of the window system arrive
static void run(void)
{
	UInt32 end = TickCount() + 40;

	while (TickCount() < end)
		RunCurrentEventLoop(0.05);
}

// 0 for the front window, 1 for the one behind it, as the window system has them; -1 when it is not listed
static int stackingIndex(int width)
{
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
	int index = -1, mine = 0;

	for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++)
	{
		CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
		CGRect bounds = CGRectZero;
		int pid = 0;

		CFNumberGetValue(CFDictionaryGetValue(info, kCGWindowOwnerPID), kCFNumberIntType, &pid);
		if (pid != getpid())
			continue;
		// the windows are told apart by their widths
		CGRectMakeWithDictionaryRepresentation(CFDictionaryGetValue(info, kCGWindowBounds), &bounds);
		if ((int) bounds.size.width == width)
			index = mine;
		mine++;
	}
	if (list)
		CFRelease(list);
	return index;
}

int main(void)
{
	Rect aBounds = { 100, 100, 300, 400 }, bBounds = { 150, 150, 350, 490 };
	WindowRef back = NULL, front = NULL;
	EventTypeSpec type = { kEventClassWindow, kEventWindowActivated };

	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &aBounds, &back) == noErr);
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &bBounds, &front) == noErr);
	ShowWindow(back);
	ShowWindow(front);
	CHECK(InstallWindowEventHandler(back, NewEventHandlerUPP(activated), 1, &type, NULL, NULL) == noErr);

	// (some window managers treat the first raise differently from the later ones, so there are several rounds)
	for (int round = 0; round < 4; round++)
	{
		SelectWindow(front);
		run();
		CHECK(IsWindowActive(front) && !IsWindowActive(back));
		g_activations = 0;

		BringToFront(back);
		run();
		CHECK(FrontNonFloatingWindow() == back);
		if (getenv("DISPLAY"))
			CHECK(stackingIndex(300) == 0 && stackingIndex(340) == 1);
		CHECK(IsWindowActive(front) && !IsWindowActive(back));
		CHECK(g_activations == 0);
	}

	DisposeWindow(back);
	DisposeWindow(front);
	printf(g_failures ? "FAIL carbon_window_bring_to_front\n" : "PASS carbon_window_bring_to_front\n");
	return g_failures != 0;
}
