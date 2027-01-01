// Copyright (C) 2026 Lubos Dolezel
//
// The Window Manager of the classic Mac OS has one list of windows without layers: BringToFront and SelectWindow put a window in front
// of all the others, also a document in front of tool windows, and a program that wants its tool windows in front puts them there.
// Contract: Inside Macintosh volume I, "Window Manager Routines" (BringToFront, SelectWindow, SendBehind). i386 only (the classic
// screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_tool_window_order (the classic screen is 32-bit)\n");
	return 77;
}
#else

static int failures;

// The three windows of the list from the front, which has no others
static void expectOrder(const char* what, WindowRef first, WindowRef second, WindowRef third)
{
	WindowRef a = GetWindowList(), b = a ? GetNextWindow(a) : NULL, c = b ? GetNextWindow(b) : NULL;

	if (a != first || b != second || c != third)
	{
		printf("FAIL: %s: the order is %p %p %p, not %p %p %p\n", what, a, b, c, first, second, third);
		failures++;
	}
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean) =
		(OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	Pattern gray = { { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 } };
	Rect r = { 60, 40, 200, 240 };

	if (!begin || begin(640, 480, 1, "tool windows", &gray, false) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	for (int shown = 0; shown < 2; shown++)
	{
		WindowRef document = NewCWindow(NULL, &r, "\pdocument", shown, noGrowDocProc, (WindowRef) -1, false, 0);
		// a floating window of the system's definition function (Mac OS 8 Window Manager Reference, floatProc)
		WindowRef tools = NewCWindow(NULL, &r, "\ptools", shown, floatProc, (WindowRef) -1, false, 0);
		WindowRef more = NewCWindow(NULL, &r, "\pmore", shown, floatProc, (WindowRef) -1, false, 0);

		if (!document || !tools || !more)
		{
			printf("FAIL: no windows\n");
			return 1;
		}
		expectOrder("new windows", more, tools, document);
		BringToFront(document);
		expectOrder("BringToFront of the document", document, more, tools);
		SendBehind(document, tools);
		expectOrder("SendBehind of the document", more, tools, document);
		BringToFront(tools);
		expectOrder("BringToFront of a tool window", tools, more, document);
		if (shown)
		{
			SelectWindow(document);
			expectOrder("SelectWindow of the document", document, tools, more);
			if (FrontWindow() != document)
			{
				printf("FAIL: FrontWindow is not the selected document\n");
				failures++;
			}
		}
		DisposeWindow(more);
		DisposeWindow(tools);
		DisposeWindow(document);
	}
	if (!failures)
		printf("PASS classic_screen_tool_window_order\n");
	return failures ? 1 : 0;
}
#endif
