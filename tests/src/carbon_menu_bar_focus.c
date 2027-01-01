// Copyright (C) 2026 Lubos Dolezel
//
// The menu bar is not a window of the application and never becomes its key or active window: hiding it and showing it
// again (HideMenuBar, ShowMenuBar, Carbon Menu Manager Reference) leaves the active and the front window as they are, sends
// no activation or deactivation, and keys go on reaching the application: typed ones, command keys with the bar shown and
// hidden, and the keys and the mouse that choose an item of a menu of the bar. A captured display (CGDisplayCapture)
// has no menu bar on it. Needs a window system.
#include <Carbon/Carbon.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int activations, keys, commands;

static OSStatus activationChanged(EventHandlerCallRef next, EventRef event, void *data)
{
	activations++;
	return eventNotHandledErr;
}

static OSStatus keyPressed(EventHandlerCallRef next, EventRef event, void *data)
{
	keys++;
	return noErr;
}

static OSStatus commandChosen(EventHandlerCallRef next, EventRef event, void *data)
{
	commands++;
	return noErr;
}

// A key pressed and released at the window system, as the user's
static void typeKeyWith(CGKeyCode code, CGEventFlags flags)
{
	for (int down = 1; down >= 0; down--)
	{
		CGEventRef event = CGEventCreateKeyboardEvent(NULL, code, down);

		CGEventSetFlags(event, flags);
		CGEventPost(kCGHIDEventTap, event);
		CFRelease(event);
	}
}

static void typeKey(void)
{
	typeKeyWith(0 /* kVK_ANSI_A */, 0);
}

static void mouse(CGEventType type, double x, double y)
{
	CGEventRef event = CGEventCreateMouseEvent(NULL, type, CGPointMake(x, y), kCGMouseButtonLeft);

	CGEventPost(kCGHIDEventTap, event);
	CFRelease(event);
}

// Chooses the first item of the first menu of the bar: by dragging to it with the mouse, or by opening the menu with a
// click and using the keys
static void *chooseFromBar(void *byKeys)
{
	usleep(500000);
	mouse(kCGEventLeftMouseDown, 25, 11);
	usleep(300000);
	if (byKeys)
	{
		mouse(kCGEventLeftMouseUp, 25, 11);
		usleep(500000);
		typeKeyWith(125 /* down */, 0);
		usleep(200000);
		typeKeyWith(36 /* return */, 0);
	}
	else
	{
		mouse(kCGEventLeftMouseDragged, 25, 25);
		usleep(200000);
		mouse(kCGEventLeftMouseDragged, 30, 35);
		usleep(300000);
		mouse(kCGEventLeftMouseUp, 30, 35);
	}
	return NULL;
}

// The menu bar along the top of the screen: a window of this process along the whole top edge. (Its level is not
// looked at: not every window system reports it.)
static bool barOnScreen(void)
{
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
	CGRect display = CGDisplayBounds(CGMainDisplayID());
	bool found = false;

	for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++)
	{
		CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
		CFNumberRef owner = CFDictionaryGetValue(info, kCGWindowOwnerPID);
		CGRect bounds = CGRectZero;
		int pid = 0;

		CFNumberGetValue(owner, kCFNumberIntType, &pid);
		CGRectMakeWithDictionaryRepresentation(CFDictionaryGetValue(info, kCGWindowBounds), &bounds);
		if (pid == getpid() && CGRectGetMinY(bounds) == CGRectGetMinY(display)
			&& CGRectGetWidth(bounds) == CGRectGetWidth(display) && CGRectGetHeight(bounds) < 50)
			found = true;
	}
	if (list)
		CFRelease(list);
	return found;
}

static void pump(double seconds)
{
	CFAbsoluteTime end = CFAbsoluteTimeGetCurrent() + seconds;
	EventRef event;

	while (CFAbsoluteTimeGetCurrent() < end)
	{
		if (ReceiveNextEvent(0, NULL, 0.02, true, &event) == noErr)
		{
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
	}
}

int main(void)
{
	// A window without a title bar, which cannot carry the menu bar inside it: the bar is along the top of the screen
	Rect r = { 100, 100, 300, 400 };
	EventTypeSpec types[] = { { kEventClassWindow, kEventWindowDeactivated }, { kEventClassWindow, kEventWindowActivated },
		{ kEventClassApplication, kEventAppDeactivated }, { kEventClassApplication, kEventAppActivated } };
	EventTypeSpec keyType = { kEventClassKeyboard, kEventRawKeyDown };
	EventTypeSpec commandType = { kEventClassCommand, kEventCommandProcess };
	MenuItemIndex item;
	WindowRef window;
	MenuRef menu;
	int failures = 0;

	if (CreateNewMenu(128, 0, &menu) != noErr
		|| CreateNewWindow(kPlainWindowClass, kWindowStandardHandlerAttribute, &r, &window) != noErr)
	{
		printf("FAIL: cannot create a menu and a window\n");
		return 1;
	}
	SetMenuTitleWithCFString(menu, CFSTR("Test"));
	AppendMenuItemTextWithCFString(menu, CFSTR("Item"), 0, 'item', &item);
	SetMenuItemCommandKey(menu, item, false, 'I');
	InsertMenu(menu, 0);
	InstallApplicationEventHandler(NewEventHandlerUPP(activationChanged), 4, types, NULL, NULL);
	InstallApplicationEventHandler(NewEventHandlerUPP(keyPressed), 1, &keyType, NULL, NULL);
	InstallApplicationEventHandler(NewEventHandlerUPP(commandChosen), 1, &commandType, NULL, NULL);
	ShowWindow(window);
	SelectWindow(window);
	DrawMenuBar();
	pump(2.0);
	if (!IsWindowActive(window))
	{
		printf("FAIL: the window is not active at the start\n");
		return 1;
	}

	typeKey();
	pump(0.5);
	if (keys != 1)
	{
		printf("FAIL: %d keys arrived with the bar shown at the start\n", keys);
		return 1;
	}

	activations = 0;
	for (int round = 0; round < 3; round++)
	{
		for (int shown = 0; shown <= 1; shown++)
		{
			if (shown)
				ShowMenuBar();
			else
				HideMenuBar();
			pump(1.0);
			keys = 0;
			typeKey();
			pump(0.5);
			if (!IsWindowActive(window) || FrontWindow() != window || activations != 0 || keys != 1)
			{
				printf("round %d, bar %s: active %d, front %d, activation events %d, keys %d\n", round,
					shown ? "shown" : "hidden", (int)IsWindowActive(window), FrontWindow() == window, activations, keys);
				failures++;
			}
			commands = 0;
			typeKeyWith(34 /* kVK_ANSI_I */, kCGEventFlagMaskCommand);
			pump(0.5);
			if (commands != 1)
			{
				printf("round %d, bar %s: %d commands from a command key\n", round, shown ? "shown" : "hidden", commands);
				failures++;
			}
		}
	}

	for (int byKeys = 0; byKeys <= 1; byKeys++)
	{
		pthread_t thread;

		commands = 0;
		activations = 0;
		pthread_create(&thread, NULL, chooseFromBar, byKeys ? "" : NULL);
		pump(3.0);
		pthread_join(thread, NULL);
		keys = 0;
		typeKey();
		pump(0.5);
		if (commands != 1 || !IsWindowActive(window) || FrontWindow() != window || activations != 0 || keys != 1)
		{
			printf("menu chosen by %s: commands %d, active %d, front %d, activation events %d, keys after %d\n",
				byKeys ? "keys" : "mouse", commands, (int)IsWindowActive(window), FrontWindow() == window, activations, keys);
			failures++;
		}
	}
	for (int captured = 1; captured >= 0; captured--)
	{
		if (captured)
			CGDisplayCapture(CGMainDisplayID());
		else
			CGDisplayRelease(CGMainDisplayID());
		pump(1.0);
		if (barOnScreen() == captured || !IsMenuBarVisible())
		{
			printf("display %s: bar on screen %d, IsMenuBarVisible %d\n", captured ? "captured" : "released",
				(int)barOnScreen(), (int)IsMenuBarVisible());
			failures++;
		}
	}
	printf(failures ? "FAIL: %d failures\n" : "PASS\n", failures);
	return failures != 0;
}
