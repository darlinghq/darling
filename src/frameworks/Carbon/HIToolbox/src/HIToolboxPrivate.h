/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef HITOOLBOX_PRIVATE_H
#define HITOOLBOX_PRIVATE_H

// Not part of the public headers, and not installed in the SDK: the interface of HIToolbox for the
// frameworks above it that need more than the documented event queue and event loop functions
// (a filter that is not a list of event types, a run loop mode, posting in front of the queue).

#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/Appearance.h>
#include <CoreGraphics/CGEvent.h>

#ifdef __cplusplus
extern "C" {
#endif

// The space on each side of a menu title's label
CGFloat _HIThemeMenuTitleLabelInset(Boolean squished);

// The RGBA of a text color (kThemeTextColor*), as HIThemeSetTextFill() sets it; paramErr for an index outside the enum
OSStatus _HIThemeTextColorRGBA(ThemeTextColor inColor, CGFloat outRGBA[4]);
// HIThemeDrawTextBox with a chosen text color (NULL: the context's fill color) and wrap width (0: one line). The info is a
// HIThemeTextInfo (HITheme.h).
struct HIThemeTextInfo;
OSStatus _HIThemeDrawTextBoxWithColor(CFTypeRef inString, const CGRect *inBounds, struct HIThemeTextInfo *inTextInfo,
	CGContextRef inContext, UInt32 inOrientation, CGColorRef inColor, CGFloat inWrapWidth);

typedef Boolean (*HIEventMatchProc)(EventRef event, void* info);

// Posts an event in front of every other event of the queue, whatever its priority. Like
// PostEventToQueue(), it retains the event.
OSStatus _HIPostEventToQueueAtHead(EventQueueRef queue, EventRef event);

// PostEventToQueue(), except that with mouse coalescing enabled (SetMouseCoalescingEnabled())
// a queued mouse moved or dragged event of the same kind and for the same window (for events made
// from CGEvents: of the same CGEvent type and kCGMouseEventWindowUnderMousePointer) is replaced
// by this one, which takes over its deltas. For the events that come from the window system.
OSStatus _HIPostEventToQueueCoalescing(EventQueueRef queue, EventRef event, EventPriority priority);

// ReceiveNextEvent() with an arbitrary filter (NULL matches every event) and the run loop mode
// to wait in (NULL for the default mode).
OSStatus _HIReceiveNextEventMatching(HIEventMatchProc match, void* info, CFStringRef runLoopMode, EventTimeout timeout, Boolean pull, EventRef* outEvent);

// Options of _HIReceiveNextEventMatchingWithOptions()
enum {
	// The event leaves the queue and the caller owns it (ReceiveNextEvent's inPullEvent)
	kHIReceiveNextEventPull = 1 << 0,
	// The filter looks only at the event it is given and calls no event queue function, so it
	// can run with the queue locked (no copy of the queue is made for it)
	kHIReceiveNextEventFilterIsPure = 1 << 1,
	// The run loop runs once, as -[NSRunLoop runMode:beforeDate:] does: without waiting when a
	// matching event is queued, otherwise until a source of the mode was handled or the timeout
	// is over; then the queue is looked at once more. eventLoopTimedOutErr when nothing matched.
	kHIReceiveNextEventSinglePass = 1 << 2,
};

// _HIReceiveNextEventMatching() with options. With kHIReceiveNextEventSinglePass the caller
// gets control back after every source the run loop handled, for the work it does between
// waits.
OSStatus _HIReceiveNextEventMatchingWithOptions(HIEventMatchProc match, void* info, CFStringRef runLoopMode, EventTimeout timeout, OptionBits options, EventRef* outEvent);

// The main event loop starts to read the window system events of CoreGraphics (its event stream)
// now, instead of at its first wait: what arrives before that wait is kept. For a framework that
// connects to the window system before it waits for events. Any thread.
void _HIBeginEventStreamReading(void);

// A framework above HIToolbox can take part in the reading of the stream: each event that
// arrives is handed to its filter on the reading (main) thread, in the order of the stream, and
// the filter passes on the events of the queue that come of it with emit: the event itself, none
// (it is dropped) or others (a window system event that the framework turns into events of
// another kind, such as a finger that moves the mouse). The filter may call emit only while it
// runs. NULL removes the filter. Any thread.
typedef void (*HIEventStreamEmitProc)(CGEventRef event, void* info);
typedef void (*HIEventStreamFilterProc)(CGEventRef event, HIEventStreamEmitProc emit, void* info);
void _HISetEventStreamFilter(HIEventStreamFilterProc filter);

// Removes the events of the queue the filter matches (NULL: every event). Only the events in
// front of beforeEvent are considered when it is not NULL and in the queue.
OSStatus _HIFlushEventsMatching(EventQueueRef queue, HIEventMatchProc match, void* info, EventRef beforeEvent);

// Event sources that are not run loop sources of their own, such as a stream of window system
// events that has to be read by the thread that waits: the function is called on the thread
// that waits for events in the event loop before it looks at its queue, each time it does so
// (before a wait, and after each wake up). It can post events to the queue. A source that must
// end the wait when new data arrives is a run loop source of the thread, as usual.
typedef void (*HIEventPollProc)(EventQueueRef queue, void* info);
OSStatus _HIAddEventPollProc(HIEventPollProc proc, void* info);
OSStatus _HIRemoveEventPollProc(HIEventPollProc proc, void* info);

// An event target of a framework's object (a menu, a window): it has handlers of its own, and the events
// that none of them handles go on to the target behind it (the application target, usually).
// _HIDestroyEventTarget() removes its handlers and the target itself.
EventTargetRef _HICreateEventTarget(EventTargetRef next);
void _HIDestroyEventTarget(EventTargetRef target);
// Changes the target that an event target passes events on to (NULL: the application target)
void _HISetEventTargetNext(EventTargetRef target, EventTargetRef next);

// The standard commands of the Window menu and of the application menu (see Menus.c, MacWindows.c)
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/HIObject.h>
OSStatus _HIWindowCommand(UInt32 command, WindowRef window);
Boolean _HIWindowCommandEnabled(UInt32 command);
// Where a DialogRecord's own fields (items, textH, editField, editOpen, aDefItem) are in a dialog's window (32-bit; NULL otherwise)
void* _HIWindowDialogFields(WindowRef window);
// The visible windows that can be active, front to back, minimized ones included; the caller frees the array
ItemCount _HICopyWindowList(WindowRef** outWindows);
void _HIHideApplicationWindows(Boolean hide);
void _HIObserveProcessCommands(void);
// The back buffers of the windows that need it are flushed to the screen (32-bit; QDFlushPortBuffer); true if a flush was put off
Boolean _HIWindowsFlushPorts(void);
// Puts the window where the position word that ends a 'WIND', 'DLOG' or 'ALRT' resource says (0 and the words that
// the Window Manager does not know leave it where it is); parent is the window to position on, if any
void _HIWindowPositionByWord(WindowRef window, WindowRef parent, UInt16 position);
// The class and attributes of the window that a window definition ID (the procID of NewWindow(), 'WIND', 'DLOG' and
// 'ALRT' resources) stands for; false for an ID the Window Manager has no window for
bool _HIWindowClassOfProcID(SInt16 procID, WindowClass* cls, WindowAttributes* attributes);
// Sends the application the quit Apple event; without a handler for it the application event loop ends
void _HIQuitApplication(void);

// The process is a classic application (the classic launcher): its Apple menu holds only the items it put there, without the
// system's items of an application menu (Services, Hide, Hide Others, Show All and Quit, see Menus.c)
void _HIMenuSetClassicAppleMenu(Boolean classic);
// A program of the classic Mac OS: its dialogs outline the default button, another program's button has the default look
void _HIDialogsSetClassicProgram(Boolean classic);

// The look of the push buttons, check boxes, radio buttons, pop-up menus and scroll bars, set by the classic launcher from the user's
// settings (classic_screen.h): Automatic is the classic, black and white look in a port of 1 bit and the modern one with more colours
enum {
	kHIClassicControlLookAutomatic = 0,
	kHIClassicControlLookClassic = 1,
	kHIClassicControlLookModern = 2
};
void _HIClassicSetControlLook(SInt32 look);

// The window definition functions of a classic environment (the classic launcher): a window definition ID (NewWindow's
// procID) whose definition function the Window Manager does not have is looked up there, as the classic Window Manager
// loaded the 'WDEF' resource of ID procID / 16 from the resource chain (Inside Macintosh volume I and Macintosh Toolbox
// Essentials, Window Manager, "Window Definition IDs" and "Defining Your Own Windows"). A definition function is called as
// the classic Window Manager calls one: the variation code (procID % 16), the window, the message and its parameter.
typedef SInt32 (*HIClassicWindowDefProc)(SInt16 varCode, WindowRef window, SInt16 message, SInt32 param);
// The messages (Inside Macintosh volume I, Window Manager, "Defining Your Own Windows")
enum {
	kHIClassicWindowMsgDraw = 0, kHIClassicWindowMsgHit = 1, kHIClassicWindowMsgCalcRgns = 2, kHIClassicWindowMsgNew = 3,
	kHIClassicWindowMsgDispose = 4, kHIClassicWindowMsgGrow = 5, kHIClassicWindowMsgDrawGrowIcon = 6,
};
// The resolver answers for a window definition ID: true with the class and attributes of the window, and the definition function
// that draws it (NULL: the window's class gives its frame, a definition of the environment's System that the Window Manager draws
// as that class), or false: the environment has no such definition (NewWindow then makes no window). NULL removes it.
typedef Boolean (*HIClassicWindowDefResolver)(SInt16 procID, HIClassicWindowDefProc* proc, WindowClass* cls,
	WindowAttributes* attributes);
void _HISetClassicWindowDefinitions(HIClassicWindowDefResolver resolver);
void _HIWindowUseClassicDefinition(WindowRef window, SInt16 procID);
void _HIWindowClearClassic(WindowRef window);

// The 'CDEF' resources of a classic environment (the classic launcher): a control whose definition ID (NewControl's procID) is
// not registered (RegisterControlDefinition) is looked up there, as the classic Control Manager loaded the 'CDEF' resource of ID
// procID / 16 from the resource chain (Macintosh Toolbox Essentials, Control Manager, "Defining Your Own Controls"). The loader
// registers the resource's code through RegisterControlDefinition and answers true, or answers false: no such resource
// (NewControl then makes no control). NULL removes it.
typedef Boolean (*HIClassicControlDefLoader)(SInt16 definitionID);
void _HISetClassicControlDefinitions(HIClassicControlDefLoader loader);

// A program of the classic environment knows a window that it gave the storage for by the address of that storage, and so its port. The
// records that such a program reads (a ControlRecord's contrlOwner, a TextEdit record's inPort, a list record's port) name the window so.
// forProgram gives the program's address of a window or port of this framework, fromProgram the reverse; both answer NULL for the
// addresses that are the same for both. Call _HIWindowProgramAddressChanged() when a window that exists gets such an address.
typedef void* (*HIProgramAddressMap)(const void* address);
void _HISetProgramWindowAddresses(HIProgramAddressMap forProgram, HIProgramAddressMap fromProgram);
void _HIWindowProgramAddressChanged(WindowRef window);

// The 'LDEF' resources of a classic environment (the classic launcher): LNew with a theProc other than 0 makes a list whose
// definition is the 'LDEF' resource of that ID in the resource chain (Macintosh Toolbox Essentials, List Manager, "Defining
// Your Own List"). The loader answers a procedure that runs the resource's code with the messages and parameters of a list
// definition function, or NULL: no such resource (LNew then makes no list). NULL removes it.
#include <HIToolbox/Lists.h>
typedef ListDefUPP (*HIClassicListDefLoader)(SInt16 resourceID);
void _HISetClassicListDefinitions(HIClassicListDefLoader loader);

// The resources of a classic program that keeps them packed: the Resource Manager's check-load vector of such a program (trap $A0FC)
// unpacks a resource each time it is loaded, and the Dialog and Control Managers load the resources they read ('DLOG', 'DITL', 'ALRT',
// 'CNTL', 'PICT', 'ICON') through the same routine as the program's own GetResource. The loader answers a malloc'ed copy of the resource
// as that routine gives it (its size in *size), or NULL: the program has no such routine or the resource is not in its files, and the
// managers read the resource from the Resource Manager themselves. NULL removes it.
typedef unsigned char* (*HIClassicResourceLoader)(ResType type, SInt16 resourceID, Size* size);
void _HISetClassicResourceLoader(HIClassicResourceLoader loader);
unsigned char* _HICopyClassicResource(ResType type, SInt16 resourceID, Size* size);
Handle _HINewClassicResourceHandle(ResType type, SInt16 resourceID);  // the copy in a new handle (DisposeHandle), or NULL

// Posts an application-defined event for a classic program (ClassicEvents.c)
OSStatus _HIPostClassicApplicationEvent(EventKind eventNum, UInt32 eventMsg);

#ifdef __cplusplus
}
#endif

bool _HIMenuItemHasSubmenuByMark(MenuRef inMenu, MenuItemIndex inItem);

#endif
