// Copyright (C) 2026 Lubos Dolezel
//
// The menu strip of a Carbon application in its main window only (DarlingMenuBarStyle main, also what the default
// "auto" uses when the strips are used). The main window of a Carbon application is its active window
// (ActiveNonFloatingWindow, Window Manager Reference; Apple's Window Programming Guide on main and key windows):
//   1. two document windows and a floating window: only the active document window carries the strip (its frame has
//      the strip between the title bar and the content), the other document window and the floating window do not;
//   2. SelectWindow of the other document window moves the strip to it;
//   3. the window that gets or loses the strip grows or shrinks at its top: the content keeps its size, and where the
//      window system lets a program place its windows (X11), its place too;
//   4. with no active window (ActivateWindow(false)) the strip stays on the last main window;
//   5. the key equivalent of an item works whichever window is in front;
//   6. disposing of the main window moves the strip to the window that becomes active;
//   7. no menu bar window along the top of the screen while a window carries the strip.
// With the argument "each" (the harness sets DarlingMenuBarStyle to window) every document window carries the strip,
// as before the main-window style existed.
//
// Needs a window system (X11 or Wayland). Prints "STAGE n" lines where a harness may take a screenshot, and PASS or FAIL.
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d (step %d): %s\n", __LINE__, g_step - 1, #cond); g_failures++; } } while (0)

static MenuCommand g_commands[16];
static int g_commandCount;
static WindowRef g_first, g_second, g_floating;
static int g_step;
static bool g_each;      // every document window carries the strip
// The content rectangles the windows were made with, and whether the window system put them there (X11; Wayland places
// a window itself)
static const Rect kFirst = { 200, 100, 400, 500 }, kSecond = { 260, 620, 480, 1000 }, kFloating = { 520, 100, 620, 300 };
static Rect g_firstContent, g_secondContent;
static bool g_placed;

static OSStatus commandHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	HICommand command;

	if (GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) != noErr)
		return eventNotHandledErr;
	if (g_commandCount < 16)
		g_commands[g_commandCount++] = command.commandID;
	return command.commandID == 'new ' ? noErr : eventNotHandledErr;
}

static void key(CGKeyCode code, bool down, CGEventFlags flags)
{
	CGEventRef event = CGEventCreateKeyboardEvent(NULL, code, down);

	CGEventSetFlags(event, flags);
	CGEventPost(kCGSessionEventTap, event);
	CFRelease(event);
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

// The number of windows of this process that are a menu bar along the top of the main display
static int menuBarWindowCount(void)
{
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionAll, kCGNullWindowID);
	CGRect display = CGDisplayBounds(CGMainDisplayID());
	int count = 0;

	if (!list)
		return -1;
	for (CFIndex i = 0; i < CFArrayGetCount(list); i++)
	{
		CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
		CFNumberRef pidNumber = CFDictionaryGetValue(info, kCGWindowOwnerPID);
		CFDictionaryRef boundsDict = CFDictionaryGetValue(info, kCGWindowBounds);
		CFTypeRef onscreen = CFDictionaryGetValue(info, kCGWindowIsOnscreen);
		int pid = 0, shown = 1;
		CGRect bounds;

		if (!pidNumber || !boundsDict)
			continue;
		CFNumberGetValue(pidNumber, kCFNumberIntType, &pid);
		if (pid != getpid() || !CGRectMakeWithDictionaryRepresentation(boundsDict, &bounds))
			continue;
		if (onscreen && CFGetTypeID(onscreen) == CFBooleanGetTypeID())
			shown = CFBooleanGetValue(onscreen);
		else if (onscreen && CFGetTypeID(onscreen) == CFNumberGetTypeID())
			CFNumberGetValue(onscreen, kCFNumberIntType, &shown);
		if (shown && bounds.size.height == 22 && bounds.size.width >= display.size.width - 1 && bounds.origin.y <= display.origin.y + 1)
			count++;
	}
	CFRelease(list);
	return count;
}

static Rect boundsOf(WindowRef window, WindowRegionCode code)
{
	Rect r = { 0, 0, 0, 0 };

	GetWindowBounds(window, code, &r);
	return r;
}

// Whether the window's frame has the strip: its window of the window system then holds 22 points above the content. The regions a
// program asks for do not tell, as they are those of a Mac, where there is no strip.
static bool carriesStrip(WindowRef window)
{
	Rect content = { 0, 0, 0, 0 };
	bool carries = false;

	GetWindowBounds(window, kWindowContentRgn, &content);
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionAll, kCGNullWindowID);

	for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++)
	{
		CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
		CFNumberRef pidNumber = CFDictionaryGetValue(info, kCGWindowOwnerPID);
		CFDictionaryRef boundsDict = CFDictionaryGetValue(info, kCGWindowBounds);
		int pid = 0;
		CGRect bounds;

		if (!pidNumber || !boundsDict)
			continue;
		CFNumberGetValue(pidNumber, kCFNumberIntType, &pid);
		if (pid != getpid() || !CGRectMakeWithDictionaryRepresentation(boundsDict, &bounds))
			continue;
		if (bounds.origin.x == content.left && bounds.origin.y == content.top - 22
			&& bounds.size.width == content.right - content.left && bounds.size.height == content.bottom - content.top + 22)
			carries = true;
	}
	if (list)
		CFRelease(list);
	return carries;
}

static bool sameSize(Rect a, Rect b)
{
	return a.right - a.left == b.right - b.left && a.bottom - a.top == b.bottom - b.top;
}

// The content keeps its size, and its place where the window system placed the window where it was asked to
static bool contentKept(WindowRef window, Rect before)
{
	Rect now = boundsOf(window, kWindowContentRgn);

	return sameSize(now, before) && (!g_placed || EqualRect(&now, &before));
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

static void report(const char* stage)
{
	Rect first = boundsOf(g_first, kWindowContentRgn), second = boundsOf(g_second, kWindowContentRgn);

	printf("STAGE %s first=%d second=%d floating=%d bars=%d (content %d,%d %dx%d and %d,%d %dx%d)\n", stage, carriesStrip(g_first),
		carriesStrip(g_second), carriesStrip(g_floating), menuBarWindowCount(), first.left, first.top, first.right - first.left,
		first.bottom - first.top, second.left, second.top, second.right - second.left, second.bottom - second.top);
}

static void on_alarm(int sig)
{
	printf("FAIL: timed out in step %d\n", g_step);
	_exit(1);
}

static void stepTimer(EventLoopTimerRef timer, void* userData)
{
	switch (g_step++)
	{
		case 0:
			g_first = newWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute, kFirst);
			g_second = newWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute, kSecond);
			g_floating = newWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes | kWindowStandardHandlerAttribute, kFloating);
			CHECK(g_first && g_second && g_floating);
			ShowWindow(g_first);
			ShowWindow(g_second);
			ShowWindow(g_floating);
			break;
		case 1:
			// The second window was shown in front: it is the active (main) window and carries the strip
			report("1");
			CHECK(ActiveNonFloatingWindow() == g_second);
			g_firstContent = boundsOf(g_first, kWindowContentRgn);
			g_secondContent = boundsOf(g_second, kWindowContentRgn);
			g_placed = EqualRect(&g_firstContent, &kFirst) && EqualRect(&g_secondContent, &kSecond);
			printf("placed=%d\n", g_placed);
			CHECK(sameSize(g_firstContent, kFirst) && sameSize(g_secondContent, kSecond));
			CHECK(carriesStrip(g_second));
			CHECK(carriesStrip(g_first) == g_each);
			CHECK(!carriesStrip(g_floating));
			CHECK(menuBarWindowCount() == 0);
			SelectWindow(g_first);
			break;
		case 2:
			// The strip went over to the window that was selected: it grew at its top, the other one shrank
			report("2");
			CHECK(ActiveNonFloatingWindow() == g_first);
			CHECK(carriesStrip(g_first));
			CHECK(carriesStrip(g_second) == g_each);
			CHECK(!carriesStrip(g_floating));
			CHECK(contentKept(g_first, g_firstContent));
			CHECK(contentKept(g_second, g_secondContent));
			CHECK(menuBarWindowCount() == 0);
			// The key equivalent of an item: the menu bar is the application's whichever window carries the strip
			key(0x2D, true, kCGEventFlagMaskCommand);
			key(0x2D, false, kCGEventFlagMaskCommand);
			break;
		case 3:
			CHECK(g_commandCount == 1 && g_commands[0] == 'new ');
			// No active window: the strip stays on the last main window
			ActivateWindow(g_first, false);
			break;
		case 4:
			report("4");
			CHECK(ActiveNonFloatingWindow() == NULL);
			CHECK(carriesStrip(g_first));
			CHECK(carriesStrip(g_second) == g_each);
			CHECK(menuBarWindowCount() == 0);
			SelectWindow(g_second);
			break;
		case 5:
			report("5");
			CHECK(ActiveNonFloatingWindow() == g_second);
			CHECK(carriesStrip(g_second));
			CHECK(carriesStrip(g_first) == g_each);
			CHECK(contentKept(g_first, g_firstContent));
			CHECK(contentKept(g_second, g_secondContent));
			// The key equivalent again, with the floating window in front of everything
			key(0x2D, true, kCGEventFlagMaskCommand);
			key(0x2D, false, kCGEventFlagMaskCommand);
			break;
		case 6:
			CHECK(g_commandCount == 2 && g_commands[1] == 'new ');
			// The main window goes: the window that becomes active gets the strip
			DisposeWindow(g_second);
			g_second = NULL;
			break;
		case 7:
			printf("STAGE 7 first=%d floating=%d bars=%d\n", carriesStrip(g_first), carriesStrip(g_floating), menuBarWindowCount());
			CHECK(ActiveNonFloatingWindow() == g_first);
			CHECK(carriesStrip(g_first));
			CHECK(!carriesStrip(g_floating));
			CHECK(contentKept(g_first, g_firstContent));
			CHECK(menuBarWindowCount() == 0);
			DisposeWindow(g_first);
			DisposeWindow(g_floating);
			break;
		case 8:
			// No window can carry the strip: the menu bar window along the top of the screen
			CHECK(menuBarWindowCount() == 1);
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
	g_each = argc > 1 && strcmp(argv[1], "each") == 0;
	signal(SIGALRM, on_alarm);
	alarm(90);

	MenuRef file = menuWith(6001, "File"), edit = menuWith(6002, "Edit");

	item(file, "New", 'new ', 'n');
	item(edit, "Cut", 'cut ', 'x');
	InsertMenu(file, 0);
	InsertMenu(edit, 0);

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
	printf("PASS carbon_menu_strip_main%s\n", g_each ? " (each window)" : "");
	return 0;
}
