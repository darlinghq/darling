// Copyright (C) 2026 Lubos Dolezel
//
// An application with AppKit windows and Carbon windows shows one menu strip when the strip is in the main window only
// (DarlingMenuBarStyle main, also what the default "auto" uses when the strips are used): it is in the window that was
// made main most recently, of either framework.
//   1. an NSWindow is made key and main: it carries the strip;
//   2. a Carbon document window is shown (and becomes the active window of the Window Manager): the strip moves to it,
//      the NSWindow gives it up;
//   3. the NSWindow is made key and main again: the strip comes back to it;
//   4. SelectWindow of the Carbon window: the strip goes to the Carbon window again;
//   5. the Carbon window is hidden: the NSWindow, the last main window still shown, carries the strip;
//   6. never a menu bar window along the top of the screen while a window carries the strip.
// With the argument "each" (the harness sets DarlingMenuBarStyle to window) both windows carry the strip.
// Needs a window system (X11 or Wayland). Prints "STAGE n" lines and PASS or FAIL.
#import <AppKit/AppKit.h>
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

@interface NSWindow (MenuStripMainTest)
- (BOOL) hasMainMenu;
@end

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// The windows of this process that are a menu bar along the top of the main display (22 high, as wide as the display)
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
		if (onscreen && CFGetTypeID(onscreen) == CFNumberGetTypeID())
			CFNumberGetValue(onscreen, kCFNumberIntType, &shown);
		else if (onscreen && CFGetTypeID(onscreen) == CFBooleanGetTypeID())
			shown = CFBooleanGetValue(onscreen);
		if (shown && bounds.size.height == 22 && bounds.size.width >= display.size.width - 1 && bounds.origin.y <= display.origin.y + 1)
			count++;
	}
	CFRelease(list);
	return count;
}

// Whether the Carbon window's frame has the strip: its window of the window system then holds 22 points above the content. The regions a
// program asks for do not tell, as they are those of a Mac, where there is no strip.
static bool carbonCarries(WindowRef window)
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

static void on_alarm(int sig)
{
	printf("FAIL: timed out\n");
	_exit(1);
}

static void runFor(double seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: seconds]];
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP: no window system\n");
		return 0;
	}
	bool each = argc > 1 && strcmp(argv[1], "each") == 0;

	signal(SIGALRM, on_alarm);
	alarm(90);

	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy: NSApplicationActivationPolicyRegular];

		NSMenu* main = [[NSMenu alloc] initWithTitle: @"Main"];
		NSMenuItem* top = [main addItemWithTitle: @"AppKit" action: NULL keyEquivalent: @""];
		NSMenu* sub = [[NSMenu alloc] initWithTitle: @"AppKit"];

		[sub addItemWithTitle: @"Item" action: NULL keyEquivalent: @""];
		[top setSubmenu: sub];
		[NSApp setMainMenu: main];

		MenuRef file;
		MenuItemIndex index;

		CreateNewMenu(6001, 0, &file);
		SetMenuTitleWithCFString(file, CFSTR("Carbon"));
		AppendMenuItemTextWithCFString(file, CFSTR("Open"), 0, 'open', &index);
		InsertMenu(file, 0);
		DrawMenuBar();
		[NSApp finishLaunching];
		[NSApp activateIgnoringOtherApps: YES];
		runFor(1.5);

		NSWindow* window = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 500, 400, 250)
			styleMask: NSWindowStyleMaskTitled | NSWindowStyleMaskClosable backing: NSBackingStoreBuffered defer: NO];

		[window makeKeyAndOrderFront: nil];
		runFor(1.5);
		printf("STAGE 1 appkit=%d bars=%d\n", [window hasMainMenu], menuBarWindowCount());
		CHECK([window hasMainMenu]);
		CHECK(menuBarWindowCount() == 0);

		Rect bounds = { 200, 600, 500, 1000 };
		WindowRef carbon = NULL;
		WindowAttributes attributes = kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute;

#ifdef __LP64__
		attributes |= kWindowCompositingAttribute;
#endif
		CHECK(CreateNewWindow(kDocumentWindowClass, attributes, &bounds, &carbon) == noErr);
		ShowWindow(carbon);
		runFor(1.5);
		printf("STAGE 2 appkit=%d carbon=%d bars=%d\n", [window hasMainMenu], carbonCarries(carbon), menuBarWindowCount());
		CHECK(ActiveNonFloatingWindow() == carbon);
		CHECK(carbonCarries(carbon));
		CHECK([window hasMainMenu] == each);
		CHECK(menuBarWindowCount() == 0);

		[window makeKeyAndOrderFront: nil];
		runFor(1.5);
		printf("STAGE 3 appkit=%d carbon=%d bars=%d\n", [window hasMainMenu], carbonCarries(carbon), menuBarWindowCount());
		CHECK([window hasMainMenu]);
		CHECK(carbonCarries(carbon) == each);
		CHECK(menuBarWindowCount() == 0);

		SelectWindow(carbon);
		runFor(1.5);
		printf("STAGE 4 appkit=%d carbon=%d bars=%d\n", [window hasMainMenu], carbonCarries(carbon), menuBarWindowCount());
		CHECK(carbonCarries(carbon));
		CHECK([window hasMainMenu] == each);
		CHECK(menuBarWindowCount() == 0);

		HideWindow(carbon);
		runFor(1.5);
		printf("STAGE 5 appkit=%d bars=%d\n", [window hasMainMenu], menuBarWindowCount());
		CHECK([window hasMainMenu]);
		CHECK(menuBarWindowCount() == 0);
		DisposeWindow(carbon);
	}
	if (g_failures)
	{
		printf("FAIL: %d checks failed\n", g_failures);
		return 1;
	}
	printf("PASS carbon_menu_strip_main_appkit%s\n", each ? " (each window)" : "");
	return 0;
}
