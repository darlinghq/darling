// Copyright (C) 2026 Lubos Dolezel
//
// An application that has AppKit windows and Carbon windows, each with a menu bar of its own (the main menu of
// NSApp and the menus of the Menu Manager), shows no second menu: the menu bar window along the top of the main
// display is shown by one framework only, and by none while a visible window of either framework carries the menu
// bar as a strip. Needs a window system (X11 or Wayland); the program counts the menu bar windows in the window list.
//   1. no window: one menu bar window;
//   2. an NSWindow is shown: it carries the strip, no menu bar window;
//   3. a Carbon document window is shown too: no menu bar window;
//   4. the NSWindow goes: the Carbon window carries the strip, no menu bar window;
//   5. the Carbon window goes: one menu bar window again.
#import <AppKit/AppKit.h>
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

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
	signal(SIGALRM, on_alarm);
	alarm(90);

	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy: NSApplicationActivationPolicyRegular];

		// The main menu of AppKit
		NSMenu* main = [[NSMenu alloc] initWithTitle: @"Main"];
		NSMenuItem* top = [main addItemWithTitle: @"AppKit" action: NULL keyEquivalent: @""];
		NSMenu* sub = [[NSMenu alloc] initWithTitle: @"AppKit"];

		[sub addItemWithTitle: @"Item" action: NULL keyEquivalent: @""];
		[top setSubmenu: sub];
		[NSApp setMainMenu: main];

		// The menus of the Menu Manager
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

		printf("STAGE 1 no window\n");
		CHECK(menuBarWindowCount() == 1);

		NSWindow* window = [[NSWindow alloc] initWithContentRect: NSMakeRect(100, 500, 400, 250)
			styleMask: NSWindowStyleMaskTitled | NSWindowStyleMaskClosable backing: NSBackingStoreBuffered defer: NO];

		[window makeKeyAndOrderFront: nil];
		runFor(1.5);
		printf("STAGE 2 NSWindow\n");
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
		printf("STAGE 3 both\n");
		CHECK(menuBarWindowCount() == 0);

		[window orderOut: nil];
		runFor(1.5);
		printf("STAGE 4 Carbon window\n");
		CHECK(menuBarWindowCount() == 0);

		HideWindow(carbon);
		runFor(1.5);
		printf("STAGE 5 no window\n");
		CHECK(menuBarWindowCount() == 1);
		DisposeWindow(carbon);
	}
	if (g_failures)
	{
		printf("FAIL: %d checks failed\n", g_failures);
		return 1;
	}
	printf("PASS carbon_menu_strip_appkit\n");
	return 0;
}
