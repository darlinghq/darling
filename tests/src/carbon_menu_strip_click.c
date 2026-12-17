// Copyright (C) 2026 Lubos Dolezel
//
// A click on a menu title of a window's menu strip, when the menu is too tall for the display. A menu that does not fit
// below its title is moved up over the bar, so the open menu lies over the title: the release of a click (the pointer
// has not moved since the press) is then over an item, not over the title. A click leaves the menu open until the next
// click, as a click on a title does (Menu Manager, MenuSelect: the menu stays up after a click and the item is chosen
// by the next one), so:
//   1. press and release on the title of File in the strip: the menu is open (a window taller than the document
//      window is on screen) and no command was made;
//   2. the next click chooses the item under the pointer: one command, the menu is gone.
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

static int g_commandCount;
static WindowRef g_document;
static int g_step;

static OSStatus commandHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	HICommand command;

	if (GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) != noErr)
		return eventNotHandledErr;
	g_commandCount++;
	return noErr;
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

static void item(MenuRef menu, const char* title, MenuCommand command, char key)
{
	MenuItemIndex index;
	CFStringRef string = CFStringCreateWithCString(NULL, title, kCFStringEncodingUTF8);

	AppendMenuItemTextWithCFString(menu, string, 0, command, &index);
	CFRelease(string);
	if (key)
		SetMenuItemCommandKey(menu, index, false, key);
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

// The number of windows of this process on screen that are at least 600 high: an open menu of 120 items (the document
// window is 344 high, a strip or a menu bar window 22)
static int tallWindowCount(void)
{
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionAll, kCGNullWindowID);
	int count = 0;

	if (!list)
		return -1;
	for (CFIndex i = 0; i < CFArrayGetCount(list); i++)
	{
		CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
		CFNumberRef pidNumber = CFDictionaryGetValue(info, kCGWindowOwnerPID);
		CFDictionaryRef boundsDict = CFDictionaryGetValue(info, kCGWindowBounds);
		CFTypeRef onscreen = CFDictionaryGetValue(info, kCGWindowIsOnscreen);
		int pid = 0;
		CGRect bounds;

		if (!pidNumber || !boundsDict)
			continue;
		CFNumberGetValue(pidNumber, kCFNumberIntType, &pid);
		if (pid != getpid() || !CGRectMakeWithDictionaryRepresentation(boundsDict, &bounds))
			continue;
		if (onscreen)
		{
			int shown = 1;

			if (CFGetTypeID(onscreen) == CFBooleanGetTypeID())
				shown = CFBooleanGetValue(onscreen);
			else if (CFGetTypeID(onscreen) == CFNumberGetTypeID())
				CFNumberGetValue(onscreen, kCFNumberIntType, &shown);
			if (!shown)
				continue;
		}
		if (bounds.size.height >= 600)
			count++;
	}
	CFRelease(list);
	return count;
}

static void on_alarm(int sig)
{
	printf("FAIL: timed out in step %d\n", g_step);
	_exit(1);
}

static void stepTimer(EventLoopTimerRef timer, void* userData)
{
	Rect content;
	double x, y;

	switch (g_step++)
	{
		case 0:
			g_document = newWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute,
				(Rect) { 200, 200, 500, 640 });
			CHECK(g_document != NULL);
			ShowWindow(g_document);
			break;
		case 1:
			CHECK(tallWindowCount() == 0);
			content = boundsOf(g_document, kWindowContentRgn);
			x = content.left + 20;
			y = content.top - 11;
			// the click: press and release at one point, on the title of File in the strip
			mouse(kCGEventLeftMouseDown, x, y);
			break;
		case 2:
			content = boundsOf(g_document, kWindowContentRgn);
			mouse(kCGEventLeftMouseUp, content.left + 20, content.top - 11);
			break;
		case 3:
			CHECK(g_commandCount == 0);
			CHECK(tallWindowCount() == 1);
			content = boundsOf(g_document, kWindowContentRgn);
			// the next click chooses the item under the pointer
			mouse(kCGEventLeftMouseDown, content.left + 20, content.top - 11);
			break;
		case 4:
			content = boundsOf(g_document, kWindowContentRgn);
			mouse(kCGEventLeftMouseUp, content.left + 20, content.top - 11);
			break;
		case 5:
			CHECK(g_commandCount == 1);
			CHECK(tallWindowCount() == 0);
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

	MenuRef file = menuWith(6001, "File");

	for (int i = 0; i < 120; i++)
	{
		char title[32];

		snprintf(title, sizeof title, "Item %d", i);
		item(file, title, (MenuCommand) 0x69743030 + i, 0);
	}
	InsertMenu(file, 0);

	EventTypeSpec commandTypes[1] = { { kEventClassCommand, kEventCommandProcess } };

	InstallEventHandler(GetApplicationEventTarget(), commandHandler, 1, commandTypes, NULL, NULL);
	DrawMenuBar();

	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetCurrentEventLoop(), 1.5, 1.2, NewEventLoopTimerUPP(stepTimer), NULL, &timer);
	RunApplicationEventLoop();

	if (g_failures)
	{
		printf("FAIL: %d checks failed\n", g_failures);
		return 1;
	}
	printf("PASS carbon_menu_strip_click\n");
	return 0;
}
