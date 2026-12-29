// Copyright (C) 2026 Lubos Dolezel
//
// Update events of windows made by CreateNewWindow() for a program that takes its events with WaitNextEvent() (32-bit).
// QUIRK (Mac OS X 10.14.4 i386): a window without the standard handler and the compositing attribute gets updateEvt when
// it is shown, invalidated or grown, unless its handlers take the update or draw-content event. With either attribute the
// Window Manager's handlers update it, and no updateEvt comes. Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_handled, g_seen;

static OSStatus handler(EventHandlerCallRef call, EventRef event, void* window)
{
	g_seen++;
	if (!g_handled)
		return eventNotHandledErr;
	BeginUpdate((WindowRef) window);
	EndUpdate((WindowRef) window);
	return noErr;
}

// The number of update events of the window that WaitNextEvent() gives in half a second
static int updates(WindowRef window)
{
	EventRecord record;
	int count = 0;

	for (int i = 0; i < 30; i++)
		if (WaitNextEvent(everyEvent, &record, 1, NULL) && record.what == updateEvt && (WindowRef) record.message == window)
		{
			count++;
			BeginUpdate(window);
			EndUpdate(window);
		}
	return count;
}

static WindowRef make(WindowAttributes attributes, UInt32 kind, int handled)
{
	Rect bounds = { 100, 100, 300, 300 };
	WindowRef window = NULL;

	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | attributes, &bounds, &window) == noErr);
	g_handled = handled;
	g_seen = 0;
	if (kind)
	{
		EventTypeSpec spec = { kEventClassWindow, kind };

		InstallEventHandler(GetWindowEventTarget(window), NewEventHandlerUPP(handler), 1, &spec, window, NULL);
	}
	ShowWindow(window);
	return window;
}

static void invalidate(WindowRef window)
{
	Rect part = { 0, 0, 50, 50 };

	InvalWindowRect(window, &part);
}

static void test_quirk_update_event_of_carbon_windows(void)
{
	WindowRef window = make(0, 0, 0);

	CHECK(updates(window) == 1);
	invalidate(window);
	CHECK(updates(window) == 1);
	SizeWindow(window, 250, 250, true);
	CHECK(updates(window) == 1);
	DisposeWindow(window);

	window = make(kWindowStandardHandlerAttribute, 0, 0);
	CHECK(updates(window) == 0);
	invalidate(window);
	CHECK(updates(window) == 0);
	DisposeWindow(window);

	window = make(kWindowCompositingAttribute, 0, 0);
	CHECK(updates(window) == 0);
	invalidate(window);
	CHECK(updates(window) == 0);
	DisposeWindow(window);

	// A handler that does not take the update event is asked, and the program still gets updateEvt
	window = make(0, kEventWindowUpdate, 0);
	CHECK(updates(window) == 1);
	invalidate(window);
	CHECK(updates(window) == 1);
	CHECK(g_seen >= 1);
	DisposeWindow(window);

	// A handler that takes it: no updateEvt
	window = make(0, kEventWindowUpdate, 1);
	CHECK(updates(window) == 0);
	invalidate(window);
	CHECK(updates(window) == 0);
	CHECK(g_seen >= 1);
	DisposeWindow(window);
}

int main(void)
{
	ProcessSerialNumber process = { 0, kCurrentProcess };

	TransformProcessType(&process, kProcessTransformToForegroundApplication);
	test_quirk_update_event_of_carbon_windows();
	puts(g_failures ? "FAILED" : "PASSED");
	return g_failures != 0;
}
