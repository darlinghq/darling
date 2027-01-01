// Copyright (C) 2026 Lubos Dolezel
//
// Where the menu bar of a Carbon application is shown. As AppKit does with its main menu (the DarlingMenuBarStyle
// default, +[NSWindow _usesInWindowMenuBar]), the Menu Manager shows the menu bar as a strip in the frame of each
// document window (a window with the in-window menu attribute and a title bar), and in a menu bar window along
// the top of the main display only while no visible window carries a strip and the menu bar is visible:
//   1. no window: the menu bar window is on screen;
//   2. a document window: the menu bar window is gone, the strip is in the window's frame between the title bar and
//      the content (the structure region has it, the content region does not), and a click in the strip, a drag to
//      an item and the release make the command of the item (the same menu tracking as in the menu bar window);
//   3. only a window with no title bar (a plain window): the menu bar window is back;
//   4. HideMenuBar() takes the menu bar window away, and the strip too; ShowMenuBar() brings them back;
//   5. the key equivalent of an item works with the strip as it does with the menu bar window.
//
// Needs a window system (X11 or Wayland). The input is posted with CGEventPost() from the main thread between the steps.
// The program prints "STAGE n" lines where a harness may take a screenshot, with the place of the strip ("strip x y w h"
// in global coordinates), and PASS or FAIL.
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static MenuCommand g_commands[16];
static int g_commandCount;
static WindowRef g_document, g_plain;
static int g_step;
// Whether the window system put the window where it was asked to (X11); Wayland places a window itself, and the
// content of a window that gets its strip taken away then stays under the frame's top, not where it was
static bool g_placed;

static OSStatus commandHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	HICommand command;

	if (GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) != noErr)
		return eventNotHandledErr;
	if (g_commandCount < 16)
		g_commands[g_commandCount++] = command.commandID;
	return command.commandID == 'open' || command.commandID == 'new ' ? noErr : eventNotHandledErr;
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

static void key(CGKeyCode code, bool down, CGEventFlags flags)
{
	CGEventRef event = CGEventCreateKeyboardEvent(NULL, code, down);

	CGEventSetFlags(event, flags);
	post(event);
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

// The number of windows of this process that are a menu bar along the top of the main display (22 high, as wide as
// the display): the window list is what the window system has on screen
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

			// The window list says it with a number or a boolean
			if (CFGetTypeID(onscreen) == CFBooleanGetTypeID())
				shown = CFBooleanGetValue(onscreen);
			else if (CFGetTypeID(onscreen) == CFNumberGetTypeID())
				CFNumberGetValue(onscreen, kCFNumberIntType, &shown);
			if (!shown)
				continue;
		}
		if (bounds.size.height == 22 && bounds.size.width >= display.size.width - 1 && bounds.origin.y <= display.origin.y + 1)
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

// One step of the run, each a moment after the other so that the window system catches up
// With the strip in the window, the regions a program asks for are those of a Mac, where there is none (observed on Mac OS X
// 10.14.4 i386 for a document window: structure and title bar 22 above the content, widths 22 0 0 0)
static void test_strip_structure(WindowRef window)
{
	Rect content = boundsOf(window, kWindowContentRgn), structure = boundsOf(window, kWindowStructureRgn);
	Rect titleBar = boundsOf(window, kWindowTitleBarRgn);

	CHECK(structure.top == content.top - 22 && structure.left == content.left && structure.right == content.right
		&& structure.bottom == content.bottom);
	CHECK(titleBar.top == content.top - 22 && titleBar.bottom == content.top);
#ifndef __LP64__
	// QuickDraw regions and these calls are in the 32-bit API
	Rect widths = { -1, -1, -1, -1 }, region = { 0, 0, 0, 0 };
	RgnHandle rgn = NewRgn();

	CHECK(GetWindowStructureWidths(window, &widths) == noErr && widths.top == 22 && widths.left == 0 && widths.bottom == 0
		&& widths.right == 0);
	CHECK(GetWindowRegion(window, kWindowStructureRgn, rgn) == noErr);
	GetRegionBounds(rgn, &region);
	CHECK(EqualRect(&region, &structure));
	DisposeRgn(rgn);
#endif
}

static void stepTimer(EventLoopTimerRef timer, void* userData)
{
	Rect content, structure, titleBar;

	switch (g_step++)
	{
		case 0:
			// No window: the menu bar window
			CHECK(menuBarWindowCount() == 1);
			printf("STAGE 0 bar\n");
			g_document = newWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute,
				(Rect) { 200, 200, 500, 640 });
			CHECK(g_document != NULL);
			ShowWindow(g_document);
			break;
		case 1:
			// The strip replaces the menu bar window; it is in the frame, between the title bar and the content
			CHECK(menuBarWindowCount() == 0);
			content = boundsOf(g_document, kWindowContentRgn);
			structure = boundsOf(g_document, kWindowStructureRgn);
			titleBar = boundsOf(g_document, kWindowTitleBarRgn);
			CHECK(content.bottom - content.top == 300 && content.right - content.left == 440);
			g_placed = content.top == 200 && content.left == 200;
			// the strip is not part of what the program sees: the structure is the title bar and the content, as on a Mac
			test_strip_structure(g_document);
			printf("STAGE 1 strip %d %d %d %d\n", content.left, content.top - 22, content.right - content.left, 22);
			break;
		case 2:
			// Press the title File, drag to the first item
			content = boundsOf(g_document, kWindowContentRgn);
			mouse(kCGEventLeftMouseDown, content.left + 20, content.top - 11);
			break;
		case 3:
			content = boundsOf(g_document, kWindowContentRgn);
			mouse(kCGEventLeftMouseDragged, content.left + 22, content.top + 4);
			break;
		case 4:
			content = boundsOf(g_document, kWindowContentRgn);
			mouse(kCGEventLeftMouseDragged, content.left + 30, content.top + 12);
			break;
		case 5:
			printf("STAGE 4 menu open\n");
			break;
		case 6:
			content = boundsOf(g_document, kWindowContentRgn);
			mouse(kCGEventLeftMouseUp, content.left + 30, content.top + 12);
			break;
		case 7:
			CHECK(g_commandCount == 1 && g_commands[0] == 'open');
			// The key equivalent works as before
			key(0x2D, true, kCGEventFlagMaskCommand);
			key(0x2D, false, kCGEventFlagMaskCommand);
			break;
		case 8:
			CHECK(g_commandCount == 2 && g_commands[1] == 'new ');
			// Only a plain window (no title bar): the menu bar window is back, and the plain window has no strip
			g_plain = newWindow(kPlainWindowClass, 0, (Rect) { 300, 700, 500, 1000 });
			CHECK(g_plain != NULL);
			HideWindow(g_document);
			ShowWindow(g_plain);
			break;
		case 9:
			CHECK(menuBarWindowCount() == 1);
			content = boundsOf(g_plain, kWindowContentRgn);
			structure = boundsOf(g_plain, kWindowStructureRgn);
			CHECK(structure.top == content.top - 1);
			printf("STAGE 8 plain window, bar\n");
			HideMenuBar();
			break;
		case 10:
			CHECK(menuBarWindowCount() == 0);
			printf("STAGE 9 bar hidden\n");
			ShowMenuBar();
			break;
		case 11:
			CHECK(menuBarWindowCount() == 1);
			// The document window is back: bar window gone
			ShowWindow(g_document);
			break;
		case 12:
			CHECK(menuBarWindowCount() == 0);
			// A hidden menu bar takes the strip away, too: the content stays where it is
			HideMenuBar();
			break;
		case 13:
			CHECK(menuBarWindowCount() == 0);
			content = boundsOf(g_document, kWindowContentRgn);
			structure = boundsOf(g_document, kWindowStructureRgn);
			CHECK(!g_placed || content.top == 200);
			CHECK(structure.top == content.top - 22);
			CHECK(content.bottom - content.top == 300);
			printf("STAGE 12 no strip\n");
			ShowMenuBar();
			break;
		case 14:
			content = boundsOf(g_document, kWindowContentRgn);
			structure = boundsOf(g_document, kWindowStructureRgn);
			CHECK(!g_placed || content.top == 200);
			CHECK(structure.top == content.top - 22);
			test_strip_structure(g_document);
			CHECK(content.bottom - content.top == 300);
			CHECK(menuBarWindowCount() == 0);
			// The windows end: the menu bar window comes back
			DisposeWindow(g_document);
			DisposeWindow(g_plain);
			break;
		case 15:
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
	signal(SIGALRM, on_alarm);
	alarm(90);

	MenuRef file = menuWith(6001, "File"), edit = menuWith(6002, "Edit");

	item(file, "Open", 'open', 'o');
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
		printf("commands:");
		for (int i = 0; i < g_commandCount; i++)
			printf(" '%c%c%c%c'", (int) (g_commands[i] >> 24), (int) ((g_commands[i] >> 16) & 0xff), (int) ((g_commands[i] >> 8) & 0xff), (int) (g_commands[i] & 0xff));
		printf("\nFAIL: %d checks failed\n", g_failures);
		return 1;
	}
	printf("PASS carbon_menu_strip\n");
	return 0;
}
