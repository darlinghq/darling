// Copyright (C) 2026 Lubos Dolezel
//
// Where a menu of the menu strip of a window drops down. The strip is in the frame of a document window (see
// carbon_menu_strip.c), and a menu that is pressed there drops down under its title, inside the window: where the
// window is, as shown by the window system. A window system that places windows itself (Wayland) gives no program
// the position of its windows, so a menu has to be placed relative to the window it comes out of, and not by the
// global coordinates the program believes its windows have, even when a window with the menu bar is on screen too.
//
// The program makes a document window titled "carbon-menu-popup-position" with a File menu, and (by asking for the
// address of the screen, as a program of the era that drew straight into it did) the window that shows the screen
// behind all the others, which is a surface of its own along the whole output; then it prints "READY" and "OFFSET x y"
// (where the title File of the strip is, from the top left corner of the window's surface, which has no title bar) and waits 40 seconds. The harness
// (carbon_menu_popup_wayland.sh) presses that title with a pointer of the compositor, and looks at the pixels under it.
// Link it for an SDK from before Mac OS X 10.6 (-Wl,-sdk_version,10.5): that is what gives the address of the screen.
// Usage: carbon_menu_popup_position (no arguments); prints READY, OFFSET, then "COMMAND <id>" for each menu command.
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void on_alarm(int sig)
{
	printf("DONE\n");
	_exit(0);
}

static OSStatus commandHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	HICommand command;

	if (GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) != noErr)
		return eventNotHandledErr;
	printf("COMMAND %c%c%c%c\n", (int) (command.commandID >> 24), (int) ((command.commandID >> 16) & 0xff),
		(int) ((command.commandID >> 8) & 0xff), (int) (command.commandID & 0xff));
	return noErr;
}

static void readyTimer(EventLoopTimerRef timer, void* userData)
{
	// The strip is 22 high, above the content; a compositor draws the title bar outside the surface
	printf("OFFSET 20 11\n");
	printf("READY\n");
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (!getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP: no Wayland compositor\n");
		return 0;
	}
	signal(SIGALRM, on_alarm);
	alarm(40);

	volatile unsigned char* screen = CGDisplayBaseAddress(CGMainDisplayID());

	if (screen == NULL)
	{
		printf("SKIP: the screen has no address for this program\n");
		return 0;
	}
	// A program of the era draws into the screen; the window that shows it is made for the first pixels
	for (int i = 0; i < 4096; i++)
		screen[i] = 0x40;

	MenuRef file;
	MenuItemIndex index;

	CreateNewMenu(6001, 0, &file);
	SetMenuTitleWithCFString(file, CFSTR("File"));
	for (int i = 0; i < 6; i++)
		AppendMenuItemTextWithCFString(file, CFSTR("A menu item"), 0, 'item', &index);
	InsertMenu(file, 0);
	DrawMenuBar();

	EventTypeSpec commandTypes[1] = { { kEventClassCommand, kEventCommandProcess } };

	InstallEventHandler(GetApplicationEventTarget(), commandHandler, 1, commandTypes, NULL, NULL);

	WindowRef window = NULL;
	Rect bounds = { 200, 200, 500, 640 };
	WindowAttributes attributes = kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute;
#ifdef __LP64__
	attributes |= kWindowCompositingAttribute;
#endif

	if (CreateNewWindow(kDocumentWindowClass, attributes, &bounds, &window) != noErr)
	{
		printf("FAIL: no window\n");
		return 1;
	}
	SetWindowTitleWithCFString(window, CFSTR("carbon-menu-popup-position"));
	ShowWindow(window);

	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetCurrentEventLoop(), 3.0, 0, NewEventLoopTimerUPP(readyTimer), NULL, &timer);
	RunApplicationEventLoop();
	return 0;
}
