// SPDX-License-Identifier: GPL-3.0-only
// HIToolbox for the first window: the event part only (CarbonEventsCore, CarbonEventQueue, CarbonEventLoop, CarbonEventStream, CarbonEvents,
// CarbonEventTargets). What those files call in the 36 HIToolbox sources that are left out (menus, windows, process events) is here. Two kinds:
//  1. Functions on the path of a window (the standard handler chain of the dispatcher, the wait for events): they give the TRUE answer for a build
//     without HIToolbox menus and windows ("not handled", "nothing to flush"); none answers "handled" or "done".
//  2. Functions that only menu commands, classic windows and the foreign-window calls reach: each ends the program with its own name.
// The first caller of each is in the comment.
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/CarbonEventsCore.h>
#define kHIStandardWindowEventTypeCount 21 // as in HIToolboxInternal.h

static void loud(const char *name)
{
	static const char head[] = "HIToolbox (first window) has no ";
	static const char tail[] = ": it is a stub that ends the program\n";
	write(2, head, sizeof head - 1);
	write(2, name, strlen(name));
	write(2, tail, sizeof tail - 1);
	abort();
}

// the C name only differs from the symbol, so that the headers' own prototypes of these functions do not clash
#define STUB(name) void stub_##name(void) __asm__("_" #name); void stub_##name(void) { loud(#name); }

STUB(_HIWindowCommand)              // MacWindows.c; first caller: CarbonEventLoop.c, a menu command of the window menu
STUB(_HIWindowCommandEnabled)       // MacWindows.c; first caller: CarbonEventLoop.c, the status of such a command
STUB(DisableMenuItem)               // Menus.c; first caller: CarbonEventLoop.c, the same
STUB(EnableMenuItem)                // Menus.c; first caller: CarbonEventLoop.c, the same
STUB(GetMenuItemProperty)           // Menus.c; first caller: CarbonEventLoop.c, the same
STUB(IsValidWindowPtr)              // MacWindows.c; first caller: CarbonEventLoop.c, the same
STUB(_HIWindowCreateForeign)        // MacWindows.c; only AppKit's windowRef of a foreign Carbon window
STUB(_HIWindowSetForeignContent)    // MacWindows.c; the same
STUB(_HIWindowDisposeForeign)       // MacWindows.c; the same

// On the path of a window. No HIToolbox menu bar, no HIToolbox window and no process events exist in this build.
OSStatus _HIHandleKeyEquivalent(EventRef event);
OSStatus _HIHandleMenuBarMouseDown(EventRef event);
OSStatus _HIStandardWindowEventHandler(EventHandlerCallRef call, EventRef event, void *userData);
Boolean _HIWindowsFlushPorts(void);
void _HIObserveFrontProcess(void);

// Menus.c: no menu bar of HIToolbox, so no key equivalent; first caller: the standard application handler (CarbonEventLoop.c) for a key down
OSStatus _HIHandleKeyEquivalent(EventRef event) { (void) event; return eventNotHandledErr; }
// MenuTracking.m: no menu bar window, the click is not for it; first caller: the same for a mouse down
OSStatus _HIHandleMenuBarMouseDown(EventRef event) { (void) event; return eventNotHandledErr; }
// MacWindows.c: the handler of the windows of HIToolbox. Every branch of the original ends in eventNotHandledErr when the event names no window of
// HIToolbox (IsValidWindowPtr, GetUserFocusWindow and windowForCGSWindow find none); the windows here are AppKit's. First caller: the dispatcher chain.
OSStatus _HIStandardWindowEventHandler(EventHandlerCallRef call, EventRef event, void *userData) { (void) call; (void) event; (void) userData; return eventNotHandledErr; }
// MacWindows.c: the ports of HIToolbox windows that wait for a flush: there are no such windows, so nothing waits. First caller: the wait for events.
Boolean _HIWindowsFlushPorts(void) { return false; }
// CarbonApplicationEvents.c: asks for the events about the front process; there is one process and no process manager, so none ever comes.
// First caller: GetApplicationEventTarget.
void _HIObserveFrontProcess(void) {}

// The event list of that handler, the real 21 pairs of MacWindows.c: the handler is called for the events that it would be called for, and answers as above.
const EventTypeSpec _HIStandardWindowEventTypes[kHIStandardWindowEventTypeCount] = {
	{ kEventClassMouse, kEventMouseDown }, { kEventClassMouse, kEventMouseUp }, { kEventClassMouse, kEventMouseDragged },
	{ kEventClassMouse, kEventMouseMoved }, { kEventClassMouse, kEventMouseWheelMoved },
	{ kEventClassKeyboard, kEventRawKeyDown }, { kEventClassKeyboard, kEventRawKeyRepeat }, { kEventClassKeyboard, kEventRawKeyUp },
	{ kEventClassKeyboard, kEventRawKeyModifiersChanged },
	{ kEventClassWindow, kEventWindowUpdate }, { kEventClassWindow, kEventWindowPaint }, { kEventClassWindow, kEventWindowDrawContent },
	{ kEventClassWindow, kEventWindowClose }, { kEventClassWindow, kEventWindowClosed }, { kEventClassWindow, kEventWindowActivated },
	{ kEventClassWindow, kEventWindowDeactivated }, { kEventClassWindow, kEventWindowBoundsChanged }, { kEventClassWindow, kEventWindowShown },
	{ kEventClassWindow, kEventWindowHidden },
	{ kEventClassCommand, kEventCommandProcess }, { kEventClassCommand, kEventCommandUpdateStatus },
};
