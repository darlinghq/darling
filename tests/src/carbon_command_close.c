// Copyright (C) 2026 Lubos Dolezel
//
// The Close command (kHICommandClose): the standard application handler sends kEventWindowClose to the active window,
// whose standard window handler closes it unless a handler of the program takes the event first. Documented with the
// command ID in the public CarbonEvents.h. Needs a window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_command_close (the Window Manager is 32-bit only)\n");
	return 0;
}
#else
static int g_closes;
static Boolean g_keep;

static OSStatus onClose(EventHandlerCallRef call, EventRef event, void* userData)
{
	g_closes++;
	return g_keep ? noErr : eventNotHandledErr;
}

static void quitTimer(EventLoopTimerRef t, void* u) { QuitApplicationEventLoop(); }

static void spin(int ms)
{
	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetMainEventLoop(), ms / 1000.0, 0, NewEventLoopTimerUPP(quitTimer), NULL, &timer);
	RunApplicationEventLoop();
	RemoveEventLoopTimer(timer);
}

static OSStatus closeCommand(void)
{
	HICommand command;

	memset(&command, 0, sizeof(command));
	command.commandID = kHICommandClose;
	return ProcessHICommand(&command);
}

static WindowRef makeWindow(WindowAttributes attributes)
{
	Rect bounds = { 100, 100, 220, 300 };
	WindowRef window = NULL;
	static const EventTypeSpec type = { kEventClassWindow, kEventWindowClose };

	CHECK(CreateNewWindow(kDocumentWindowClass, attributes, &bounds, &window) == noErr);
	CHECK(InstallWindowEventHandler(window, NewEventHandlerUPP(onClose), 1, &type, NULL, NULL) == noErr);
	ShowWindow(window);
	SelectWindow(window);
	spin(500);
	return window;
}

int main(void)
{
	// No window to close: nobody takes the command
	CHECK(closeCommand() == eventNotHandledErr);

	// A handler of the program that takes the event keeps the window
	WindowRef window = makeWindow(kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute);
	g_keep = true;
	CHECK(closeCommand() == noErr);
	spin(100);
	CHECK(g_closes == 1 && IsValidWindowPtr(window));

	// Otherwise the standard window handler closes it
	g_keep = false;
	CHECK(closeCommand() == noErr);
	spin(100);
	CHECK(g_closes == 2 && !IsValidWindowPtr(window));

	// A window without the standard handler gets the event and stays
	window = makeWindow(kWindowStandardDocumentAttributes);
	CHECK(closeCommand() == noErr);
	spin(100);
	CHECK(g_closes == 3 && IsValidWindowPtr(window));
	DisposeWindow(window);

	printf("%s carbon_command_close\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
#endif
