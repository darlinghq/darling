// Copyright (C) 2026 Lubos Dolezel
//
// A click on a part of the menu bar (here the menu strip of a window) that has no title opens no menu, and MenuSelect
// returns at the release (kEventMenuEndTracking), so the next click goes where it is made.
//
// Needs a window system (X11 or Wayland). The input is posted with CGEventPost() from the main thread between the steps.
// The program prints PASS or FAIL.
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_beginCount;
static int g_endCount;
static WindowRef g_document;
static int g_step;

static OSStatus trackingHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	if (GetEventKind(event) == kEventMenuBeginTracking)
		g_beginCount++;
	else
		g_endCount++;
	return eventNotHandledErr;
}

static void post(CGEventRef event)
{
	CGEventPost(kCGSessionEventTap, event);
	CFRelease(event);
}

static void mouse(CGEventType type, double x, double y)
{
	post(CGEventCreateMouseEvent(NULL, type, CGPointMake(x, y), kCGMouseButtonLeft));
}

static MenuRef menuWith(MenuID id, const char* title)
{
	MenuRef menu;
	CFStringRef string = CFStringCreateWithCString(NULL, title, kCFStringEncodingUTF8);

	CreateNewMenu(id, 0, &menu);
	SetMenuTitleWithCFString(menu, string);
	CFRelease(string);
	return menu;
}

static Rect boundsOf(WindowRef window, WindowRegionCode code)
{
	Rect r = { 0, 0, 0, 0 };

	GetWindowBounds(window, code, &r);
	return r;
}

static WindowRef newWindow(WindowClass cls, WindowAttributes attributes, Rect bounds)
{
	WindowRef window = NULL;

#ifdef __LP64__
	attributes |= kWindowCompositingAttribute;
#endif
	OSStatus status = CreateNewWindow(cls, attributes, &bounds, &window);

	if (status != noErr)
		printf("CreateNewWindow(%d) = %d\n", (int) cls, (int) status);
	return window;
}

static void on_alarm(int sig)
{
	printf("FAIL: timed out in step %d\n", g_step);
	_exit(1);
}

static void stepTimer(EventLoopTimerRef timer, void* userData)
{
	Rect content = { 0, 0, 0, 0 };

	if (g_document)
		content = boundsOf(g_document, kWindowContentRgn);
	switch (g_step++)
	{
		case 0:
			g_document = newWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute,
				(Rect) { 200, 200, 500, 640 });
			CHECK(g_document != NULL);
			ShowWindow(g_document);
			break;
		// press and release near the right end of the strip, where no title is
		case 1:
			mouse(kCGEventLeftMouseDown, content.right - 20, content.top - 11);
			break;
		case 2:
			CHECK(g_beginCount == 1);
			CHECK(g_endCount == 0);
			mouse(kCGEventLeftMouseUp, content.right - 20, content.top - 11);
			break;
		case 3:
			CHECK(g_endCount == 1);
			QuitApplicationEventLoop();
			break;
	}
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP: no window system\n");
		return 0;
	}
	signal(SIGALRM, on_alarm);
	alarm(60);

	InsertMenu(menuWith(6001, "File"), 0);

	EventTypeSpec trackingTypes[2] = { { kEventClassMenu, kEventMenuBeginTracking }, { kEventClassMenu, kEventMenuEndTracking } };

	InstallEventHandler(GetApplicationEventTarget(), trackingHandler, 2, trackingTypes, NULL, NULL);
	DrawMenuBar();

	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetCurrentEventLoop(), 1.5, 1.2, NewEventLoopTimerUPP(stepTimer), NULL, &timer);
	RunApplicationEventLoop();

	if (g_failures)
	{
		printf("FAIL: %d checks failed\n", g_failures);
		return 1;
	}
	printf("PASS carbon_menu_empty_bar_click\n");
	return 0;
}
