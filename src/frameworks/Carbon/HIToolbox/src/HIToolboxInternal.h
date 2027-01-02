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

#ifndef HITOOLBOX_INTERNAL_H
#define HITOOLBOX_INTERNAL_H

// Not part of the public headers.
//
// The Carbon events made from CoreGraphics events (CreateEventWithCGEvent) have this class, and the
// CGEventType as their kind; kind 14 is a system-defined event. Observed on macOS 26.7.3 (tier 2,
// mac-probes/v443-systemdefined-carbon-event.m, MC-V443-APPKIT-IMPORTS in MAC-EVIDENCE.md).
#define kHIEventClassRaw 'cgs '
#define kHIEventRawSystemDefined 14

#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/HIObject.h>   // ControlRef
#include <HIToolbox/MacWindows.h>
#include <CoreGraphics/CGSServerSPI.h>
#include <CoreGraphics/CGEvent.h>
#include <CoreFoundation/CFRunLoop.h>
#include <pthread.h>
// GCC has no C11 atomics in Objective-C: there the atomic types come from its compatibility header (the ppc slice,
// cmake/ppc/darling-gcc-compat.h), with the same layout
#if !defined(__OBJC__) || defined(__clang__)
#include <stdatomic.h>
#endif
#include <stdbool.h>

// An event. The queue fields belong to CarbonEventQueue.c.
__attribute__((visibility("hidden"))) OSStatus _HISetEventCFParameter(EventRef event, EventParamName name,
	EventParamType type, CFTypeRef value);
// The value of a parameter that holds a CF object; an error for a parameter of another type
__attribute__((visibility("hidden"))) OSStatus _HIGetEventCFParameter(EventRef event, EventParamName name, CFTypeRef* value);

struct EventParameter;
struct OpaqueEventRef
{
	atomic_uint retainCount;
	OSType eventClass;
	UInt32 kind;
	EventTime time;
	EventAttributes attributes;
	CFAllocatorRef allocator;
	struct EventParameter* parameters;
	CGEventRef cgEvent;   // for the events made from a CGEvent

	_Atomic(struct OpaqueEventQueueRef*) queue;   // the queue holding the event, or NULL
	struct OpaqueEventRef* queueNext;
	EventPriority queuePriority;
};

#if !__LP64__
__attribute__((visibility("hidden"))) void _HITrackMouseRegions(WindowRef window, HIPoint global, EventTime time);
__attribute__((visibility("hidden"))) void _HIForgetMouseRegions(WindowRef window);
#endif

__attribute__((visibility("hidden"))) OSStatus _HIInstallStandardWindowHandler(EventTargetRef target);

// The event being dispatched by the calling thread (see GetCurrentEvent). Returns the
// previous value, to be restored.
EventRef _HISetCurrentEvent(EventRef event);

#ifndef __LP64__
// Installs the handlers of a class and of its base classes on the target of a new object (ToolboxObjectClass.c). paramErr if there is no such class
struct OpaqueToolboxObjectClassRef;
OSStatus _HIToolboxObjectClassAttach(struct OpaqueToolboxObjectClassRef* cls, EventTargetRef target);
#endif

// Time now, in the unit of EventTime
EventTime _HICurrentTime(void);

// The Carbon modifier bits that correspond to CGEventFlags
UInt32 _HIModifiersFromCGEventFlags(CGEventFlags flags);

// The Carbon event class and kind of a CGEvent type. Types without a Carbon equivalent give
// kHIEventClassRaw and the CGEventType.
void _HIClassAndKindForCGEventType(CGEventType type, OSType* outClass, UInt32* outKind);

// A parameter derived from the CGEvent of an event, for the parameters not set on the event.
// Returns false if there is none.
bool _HICopyCGEventParameter(EventRef event, EventParamName name, EventParamType* outType, ByteCount* outSize, void* outData, ByteCount dataCapacity);

// The standard handler of the application target
OSStatus _HIStandardApplicationHandler(EventHandlerCallRef call, EventRef event, void* userData);


// The event queues and event loops. Every thread has one of each, which are made when the thread
// first uses them; the main thread's are the main queue and the main event loop.
struct OpaqueEventQueueRef
{
	pthread_mutex_t lock;
	// The queued events, in the order they are taken: events posted in front of the
	// others, then high, standard and low priority
	struct OpaqueEventRef* head[4];
	struct OpaqueEventRef* tail[4];
	ItemCount count;
	atomic_uint posted;   // how many events have been put into the queue
	struct OpaqueEventLoopRef* loop;
};

struct OpaqueEventLoopRef
{
	CFRunLoopRef runLoop;
	CFRunLoopSourceRef wakeSource;   // signalled when something happens the waiting thread must see
	atomic_bool quitRequested;
	struct OpaqueEventQueueRef queue;
};

struct OpaqueEventLoopRef* _HIEventLoopForCurrentThread(void);
struct OpaqueEventLoopRef* _HIMainEventLoop(void);
__attribute__((visibility("hidden"))) void _HINoteUserEvent(EventRef event);
void _HIWakeEventLoop(struct OpaqueEventLoopRef* loop);
// Drops a quit of the current thread's event loop that no wait has seen yet
void _HIClearEventLoopQuit(void);
void _HIRunEventPollProcs(EventQueueRef queue);

// The event stream of CoreGraphics (CarbonEventStream.c). The thread that waits for events in the
// main event loop is its reader: _HIEventStreamWillWait() registers it before the first wait, and
// _HIDrainEventStream() moves the events that have arrived into the queue, in the order they came.
void _HIEventStreamWillWait(struct OpaqueEventLoopRef* loop, CFStringRef mode);
void _HIDrainEventStream(EventQueueRef queue);
// Posts an event at standard priority, coalescing mouse moves, from the thread that owns the
// queue and is about to look into it: nothing needs to be woken.
OSStatus _HIPostEventFromWaitingThread(EventQueueRef queue, EventRef event);

// Takes the first event of the queue that match accepts. With pull, the event leaves the queue
// and the queue's reference to it becomes the caller's; without, it stays and nothing is
// retained. A filter that is only a function of the event (it uses no event queue function)
// can be applied with the queue locked; others see a snapshot of the queue.
EventRef _HIQueueTakeMatching(EventQueueRef queue, Boolean (*match)(EventRef, void*), void* info, bool pure, bool pull);
void _HIDiscardQueuedEvents(EventQueueRef queue);

// Reads a parameter that was set on the event (not the ones derived from its CGEvent). False if
// there is none; the value is copied up to dataCapacity bytes.
bool _HICopyEventParameter(EventRef event, EventParamName name, EventParamType* outType, ByteCount* outSize, void* outData, ByteCount dataCapacity);

struct HIEventTypeList { ItemCount count; const EventTypeSpec* types; };
Boolean _HIMatchesEventTypes(EventRef event, void* typeList);   // typeList: struct HIEventTypeList*, count 0 matches everything

// Starts the delivery of the application events about the front process (kEventAppFrontSwitched,
// kEventAppActivated, kEventAppDeactivated) to the application target. Once per process, any thread.
void _HIObserveFrontProcess(void);

// The application target without starting the front process events (for them, which run inside
// their own start).
EventTargetRef _HIApplicationEventTarget(void);

// The classic Event Manager (ClassicEvents.c, MacWindows.c)
Boolean _HIClassicEventsEnabled(void);
#ifndef __LP64__
void _HIClassicSetSuspendResumeEvents(Boolean accepts);
void _HIClassicSetSuspendResumeResourceFile(SInt16 file);
void _HIClassicSetScrapRefresh(void (*refresh)(int));
Boolean _HIClassicAcceptsSuspendResume(void);
OSStatus _HIClassicReceiveModalEvent(EventTimeout timeout, EventRef* event);
UInt32 _HIScrapClipboardGeneration(void);
OSStatus _HIClearClipboardScrap(UInt32* generation);
#define kHIParamConvertClipboard 'cvcb'
#endif
Boolean _HIWindowIsClassic(WindowRef window);
// Whether _HIDialogsSetClassicProgram() was called for a program of the classic Mac OS (Dialogs.c)
Boolean _HIDialogsClassicProgram(void);
Boolean _HIWindowClickGoAway(WindowRef window, Point* where);
void _HIWindowSetClassic(WindowRef window);
void _HIWindowUpdateReported(WindowRef window);
// Whether WaitNextEvent() reports updateEvt for the window, and offers its paint or update event to the handlers first
Boolean _HIWindowUpdatesThroughEventManager(WindowRef window);
OSStatus _HIWindowOfferUpdate(WindowRef window, EventRef event);
// The update event of the window was taken from the queue while a modal dialog ran, and nobody updated the window: it is asked for
// again by _HIWindowsPostHeldUpdates() when the dialog is done, if there is something left to update then
void _HIWindowHoldUpdate(WindowRef window);
void _HIWindowsPostHeldUpdates(void);
// The address of a window or its port as the program knows it, and back (_HISetProgramWindowAddresses)
void* _HIAddressForProgram(void* windowOrPort);
void* _HIAddressFromProgram(void* windowOrPort);
// The first control of the window's list, for controlList of its WindowRecord
void _HIWindowSetControlList(WindowRef window, ControlRef first);
void _HIControlsProgramAddressChanged(WindowRef window);
void _HIDialogsProgramAddressChanged(WindowRef window);
// Sends a mouse down or up that WaitNextEvent() is about to hand out to its handlers; eventNotHandledErr when the
// program gets it
OSStatus _HIWindowOfferMouse(EventRef event);
// Whether the Window Manager draws the window itself, from the picture that SetWindowPic stored (32-bit only)
Boolean _HIWindowHasPicture(WindowRef window);
Boolean _HIEventIsForClassicWindow(EventRef event);
// Whether a key up goes to the handlers of the window that has the keys before WaitNextEvent() hands it out
Boolean _HIKeyUpIsOfferedToHandlers(void);
// Whether a mouse event that the program gets from the Event Manager is one for a window that is not classic
Boolean _HIEventIsForCarbonWindow(EventRef event);
// Queues the activate event record of a window for WaitNextEvent()
void _HIPostActivateRecord(WindowRef window, Boolean active);
// Takes the activate or deactivate event of the window that the program has not read yet out of the queue
void _HIDropPendingActivation(WindowRef window);

// Whether the mouse event is over a window that is not one of HIToolbox's, such as an AppKit panel of the application
// (MacWindows.c). The Window Manager, the menu bar and the Event Manager leave such a click to the window's owner.
Boolean _HIEventIsInForeignWindow(EventRef event);
// Whether the CoreGraphics window is that of the menu bar along the top of the display (MenuTracking.m)
bool _HIMenuIsBarWindow(CGSWindowID window);

// The character a virtual key produces in the current ASCII-capable layout, with or without Shift; 0 for none
// (Menus.c)
UniChar _HICharacterOfKey(UInt32 keyCode, bool shift);

// The event types of the standard handler of the windows (MacWindows.c)
#define kHIStandardWindowEventTypeCount 21
// The CoreGraphics window of a Carbon window (MacWindows.c)
CGSWindowID _HIWindowGetCGSWindowID(WindowRef window);

// The menu strips of windows. A window that can carry the menu bar (a document window that is in the window
// menu, see kWindowInWindowMenuAttribute, with a title bar) has a strip along the top of its content when
// _HIMenuStripsWanted(): the strip is part of the structure region (the frame), not of the content region.
// Takes the strips the windows should have and gives up those they should not; returns whether any
// window changed.
bool _HIWindowsUpdateStrips(void);
void _HIWindowSetProgramDefinition(WindowRef window, Boolean own,
	SInt32 (*proc)(SInt16 varCode, WindowRef window, SInt16 message, SInt32 param), SInt16 variation);
// Whether a visible window has a strip
bool _HIWindowsAnyStripVisible(void);
// Calls the block with every visible window that has a strip, and the rectangle of the strip in global coordinates
void _HIWindowsForEachStrip(void (*callback)(WindowRef window, CGRect strip, void* context), void* context);
// The visible window that has a strip at the global point, and the rectangle of the strip. The windows are
// searched from the front, and one that covers the point with something else does not have the strip there.
bool _HIWindowsStripAtPoint(CGPoint point, CGRect* strip);
// Whether the global point is in the menu bar window along the top of the display (the bar when no window carries a strip)
bool _HIMenuBarWindowAtPoint(Point point);
// Puts the image (as wide as the content) in the strip of the window
void _HIWindowDrawStrip(WindowRef window, CGImageRef image);

// The place of the program's screen in the window system when the screen is only a part of the host display (_HIClassicDisplaySetSize
// in ClassicScreen.c), as an offset to add to a global place that goes to the window system and to take from one that comes from it
// (the windows' frames, the menus' places); {0, 0} when the program's screen is the host display or a window of its own.
CGPoint _HIClassicHostOffset(void);
// The classic screen (ClassicScreen.c): one window of the window system that is the program's screen, into which the
// Window Manager paints the desk, the menu bar and its windows. Whether it is on
Boolean _HIClassicScreenOn(void);
// The height GetMBarHeight() gives while the menu bar is shown, which it gives as 0 while the bar is hidden
SInt16 _HIMenuBarPreferredHeight(void);
SInt16 _HIClassicScreenMenuBarHeight(void);
// How many pixels across are as wide as a pixel is high: 2 on a screen whose pixels are half as wide (_HIClassicScreenSetMode), else 1.
// What the Toolbox draws itself has vertical lines of that many pixels, and its boxes, circles and marks are that much wider, so that
// they have the same shape on every screen. Rectangles that a program gives stay as they are.
SInt16 _HIClassicScreenPixelsAcross(void);
// Whether the screen has fewer lines than that of any Macintosh (342), for which the standard controls are made lower
Boolean _HIClassicScreenIsLow(void);
// The width of the size box of a window and of the room for a vertical scroll bar
SInt16 _HIClassicScreenSizeBoxWidth(void);
// Paints the part of the screen (global coordinates) again: the desk, then the windows from the back to the front
void _HIClassicScreenInvalidate(const Rect* global);
// The window's port changed in the part (global coordinates, in its content): that part, and the windows in front of it
void _HIClassicScreenWindowDrew(WindowRef window, const Rect* global);
// Paints all of the screen again when its pixels changed under it (each time through the event loop), and takes what the program wrote
// into the screen's block into the windows. Says whether the screen was painted again or the program had written into it.
Boolean _HIClassicScreenCheck(void);
void _HIClassicScreenPoll(void);
// Only the first part of that: paints the screen again when its pixels changed under the Window Manager (SetDepth), without taking the
// program's writes, so that the layer that serves a call that changed the screen can have the screen painted before the program writes
// to it, as the Window Manager of a Mac that repaints the desktop when the depth changes.
Boolean _HIClassicScreenRepaintChanged(void);
// Whether the window system's window is the classic screen's, and a close request for it (the window system's close button)
Boolean _HIClassicScreenIsSurface(CGSWindowID window);
void _HIClassicScreenCloseRequested(void);
void _HIClassicScreenSetCloseHandler(void (*handler)(void));
// Has the window system's events of the windows go to this layer (done once a window exists)
void _HIWindowsObserveWindowSystem(void);
// Sends the program the quit Apple event (kCoreEventClass, kAEQuitApplication), as the Finder asks a program to quit
OSStatus _HISendQuitAppleEvent(Boolean fromOutside);
void _HIClassicScreenAcceptBlock(void);
// The frame that the Window Manager draws around a window of the classic screen: the standard window definitions of Inside
// Macintosh volume I (Window Manager, "Window Definition IDs")
enum
{
	kHIClassicFrameNone = 0,      // no frame (the content is all of the window)
	kHIClassicFrameDocument,      // documentProc and its variants: a title bar, a one-pixel outline and a shadow
	kHIClassicFrameRounded,       // rDocProc: a title bar and rounded corners, the whole title bar inverted when active
	kHIClassicFrameDBox,          // dBoxProc: a double border
	kHIClassicFramePlain,         // plainDBox: a one-pixel outline
	kHIClassicFrameAltDBox,       // altDBoxProc: a one-pixel outline and a two-pixel shadow
};
struct HIClassicFrame
{
	UInt8 kind;
	bool goAway;       // a close box
	bool zoom;         // a zoom box
	bool grow;         // a size box in the content's bottom right corner
	short diameter;    // kHIClassicFrameRounded: the diameter of the corners
};
// How far the structure reaches past the content on each side (top, left, bottom, right)
Rect _HIClassicFrameInsets(const struct HIClassicFrame* frame);
// The title bar (the outline around it included), the close box (inGoAway), the zoom box (inZoomIn) or the size box (inGrow) of
// a window whose content is at content (global); an empty rectangle when the window has none
Rect _HIClassicFramePart(const struct HIClassicFrame* frame, const Rect* content, WindowPartCode part);
// What part of a window of the frame the global point is in (FindWindow): inContent, inDrag, inGrow, inGoAway, inZoomIn or
// inZoomOut (zoomed says the window is in its standard state), or inDesk for the rest of its structure and outside it. The
// boxes are parts only of the active window (Inside Macintosh volume I, FindWindow).
WindowPartCode _HIClassicFrameHit(const struct HIClassicFrame* frame, const Rect* content, bool active, bool zoomed, Point where);
// For the tracking of the Window Manager on the classic screen: inverts the pixels of r (a box while the button is down in it),
// and draws or takes away (it is its own inverse) a dotted gray outline of r, with a line along titleRow, scrollColumn and
// scrollRow (-1: none), as the outlines of DragWindow and GrowWindow
void _HIClassicScreenInvert(const Rect* r);
void _HIClassicFrameClipContent(const struct HIClassicFrame* frame, const Rect* content, RgnHandle visible);
void _HIClassicScreenGrayOutline(const Rect* r, short titleRow, short scrollColumn, short scrollRow);

// For the Menu Manager on the classic screen. The menu bar: its picture (32-bit pixels, B, G, R and A in memory, width by height),
// which the screen shows along its top from now on, and in every painting of it; NULL takes it away.
void _HIClassicScreenSetMenuBar(const void* pixels, size_t width, size_t height, size_t rowBytes);
// Puts a picture (as the menu bar's) at r, global: at 8 bits and less dark pixels are black and light ones white, or
// with color the nearest colours of the screen's colour table
void _HIClassicScreenPutImage(const Rect* r, const void* pixels, size_t rowBytes, bool color);
// The pixels of the screen in r, saved (a pulled-down menu saves what is behind it, Inside Macintosh volume I, Menu Manager), and
// put back (which frees them); NULL when the screen is off
void* _HIClassicScreenSaveBits(const Rect* r);
void _HIClassicScreenRestoreBits(void* saved);
// Text of the menus on the classic screen in the system font, 12 points, through QuickDraw (ClassicText.c): its width, and drawing it
// into a Quartz context whose origin is at the top left, its left (or right) edge at x and the middle of its line at midY, in the
// color. False when the text has a character the system font does not have (the caller draws it as it would elsewhere).
bool _HIClassicTextWidth(CFStringRef text, UInt8 face, CGFloat* width);
// The ascent and the descent of that font together
CGFloat _HIClassicTextHeight(void);

// Restores what GetGWorld gave before the Toolbox drew somewhere else. Not SetGWorld, which sets the device of the port over the
// one given for an offscreen world: the program may have had another device current with that port (SetPort leaves the device).
static inline void _HIRestorePortAndDevice(CGrafPtr port, GDHandle device)
{
	SetPort((GrafPtr) port);
	SetGDevice(device);
}
bool _HIClassicTextDraw(CGContextRef ctx, CFStringRef text, UInt8 face, CGFloat x, CGFloat midY, CGColorRef color, bool rightAligned);

// A window of the screen as the painter sees it, from the back to the front (MacWindows.c)
struct HIScreenWindow
{
	WindowRef window;
	Rect content;     // global
	Rect structure;   // global
	CGrafPtr port;
	bool hilited;
	struct HIClassicFrame frame;
	bool definition;  // the application's own window definition function draws the frame (no frame of ours)
};
// The window's own definition function draws the frame of the window, into the part of the screen in clip (global coordinates)
void _HIWindowDrawWithDefinition(WindowRef window, const Rect* clip);
// The visible windows of the screen, from the back to the front, in a list the caller frees; the count
ItemCount _HIWindowsCopyScreenList(struct HIScreenWindow** list);

// Whether the reference is a live control (Controls.c)
bool _HIIsControl(ControlRef control);
// The Help Manager (HelpManager.c, 32-bit only) drops what it keeps for a control, window or menu that goes away
void _HIHelpForget(void* object);

// MacWindows.c: the content color of a window from a 'wctb', 'dctb' or 'actb' resource
void _HIWindowApplyColorTable(WindowRef window, OSType type, short resID);

#endif
