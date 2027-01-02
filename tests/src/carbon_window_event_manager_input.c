// Copyright (C) 2026 Lubos Dolezel
//
// Guest test (i386): a program that reads events with WaitNextEvent() gets the mouse down, the mouse up and the key of
// a window made with CreateNewWindow() without the standard handler, compositing or not, and FindWindow() places the
// click in its content (Event Manager and Window Manager references); the program also gets the window's activate
// event. A handler of the window that takes the mouse down keeps it from the program. With the standard handler the
// mouse down is taken by it, and the mouse up and the key are still returned (QUIRK, observed on macOS 10.14.4).
//
// Needs a window system (X11 or Wayland). The events are posted with CGEventPost(). Prints PASS or FAIL.
//
// Build: clang -arch i386 carbon_window_event_manager_input.c -framework Carbon
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static WindowRef g_window;
static int g_failures, g_taken;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(1);
}

// the window-system number of the window of this process (there is one)
static int windowNumber(void)
{
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
	int number = 0;

	for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++)
	{
		CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
		int pid = 0;

		CFNumberGetValue(CFDictionaryGetValue(info, kCGWindowOwnerPID), kCFNumberIntType, &pid);
		if (pid == getpid())
			CFNumberGetValue(CFDictionaryGetValue(info, kCGWindowNumber), kCFNumberIntType, &number);
	}
	if (list)
		CFRelease(list);
	return number;
}

static void mouse(CGEventType type, double x, double y)
{
	CGEventRef event = CGEventCreateMouseEvent(NULL, type, CGPointMake(x, y), kCGMouseButtonLeft);

	// as the events of the pointer do, it names the window under it
	CGEventSetIntegerValueField(event, kCGMouseEventWindowUnderMousePointer, windowNumber());
	CGEventPost(kCGSessionEventTap, event);
	CFRelease(event);
}

// the next event of the wanted kind within two seconds
static Boolean next(EventKind what, EventRecord* event)
{
	UInt32 end = TickCount() + 120;

	while (TickCount() < end)
		if (WaitNextEvent(everyEvent, event, 5, NULL) && event->what == what)
			return true;
	return false;
}

static OSStatus takeClick(EventHandlerCallRef call, EventRef event, void* data)
{
	g_taken++;
	return noErr;
}

static void key(bool down)
{
	CGEventRef event = CGEventCreateKeyboardEvent(NULL, 0, down);

	CGEventPost(kCGSessionEventTap, event);
	CFRelease(event);
}

static void run(WindowAttributes attributes)
{
	Rect bounds = { 100, 100, 300, 400 };
	EventRecord event;
	WindowRef found = NULL;
	EventTypeSpec down = { kEventClassMouse, kEventMouseDown };
	bool standard = attributes & kWindowStandardHandlerAttribute;

	CHECK(CreateNewWindow(kDocumentWindowClass, attributes, &bounds, &g_window) == noErr);
	ShowWindow(g_window);
	SelectWindow(g_window);
	// only a window without the standard handler has activate events
	if (standard)
		CHECK(!next(activateEvt, &event));
	else
		CHECK(next(activateEvt, &event) && (WindowRef) event.message == g_window && (event.modifiers & activeFlag));
	while (WaitNextEvent(everyEvent, &event, 30, NULL))
		;

	mouse(kCGEventLeftMouseDown, 150, 150);
	if (standard)
		CHECK(!next(mouseDown, &event));
	else
	{
		CHECK(next(mouseDown, &event));
		CHECK(event.where.h == 150 && event.where.v == 150);
		CHECK(FindWindow(event.where, &found) == inContent && found == g_window);
	}
	mouse(kCGEventLeftMouseUp, 150, 150);
	CHECK(next(mouseUp, &event));

	key(true);
	CHECK(next(keyDown, &event) && (event.message & charCodeMask) == 'a');
	key(false);
	CHECK(next(keyUp, &event));

	CHECK(InstallWindowEventHandler(g_window, NewEventHandlerUPP(takeClick), 1, &down, NULL, NULL) == noErr);
	g_taken = 0;
	mouse(kCGEventLeftMouseDown, 150, 150);
	CHECK(!next(mouseDown, &event));
	CHECK(g_taken == 1);
	mouse(kCGEventLeftMouseUp, 150, 150);
	DisposeWindow(g_window);
	while (WaitNextEvent(everyEvent, &event, 30, NULL))
		;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	signal(SIGALRM, on_alarm);
	alarm(120);
	run(kWindowNoAttributes);
	run(kWindowCompositingAttribute);
	run(kWindowStandardHandlerAttribute);
	run(kWindowStandardHandlerAttribute | kWindowCompositingAttribute);

	printf(g_failures ? "FAIL carbon_window_event_manager_input\n" : "PASS carbon_window_event_manager_input\n");
	return g_failures != 0;
}
