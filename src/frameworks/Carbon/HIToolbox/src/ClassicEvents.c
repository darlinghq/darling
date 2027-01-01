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

// The classic Event Manager (32-bit only): the events of the program come one at a time as EventRecords
// (WaitNextEvent, GetNextEvent, EventAvail), and the mouse and the system event queue are read with
// Button, StillDown, GetMouse and PostEvent. It sits on the Carbon event queue: every event that has a
// classic form is turned into an EventRecord when the program asks for it, and the events that have none
// (the ones Carbon handlers are installed for) are dispatched in the meantime, as WaitNextEvent
// does in a Carbon program. The classic forms:
//   mouse down / up        mouseDown / mouseUp, for a window that is classic (no Carbon handlers) or none
//   raw key down/repeat/up keyDown / autoKey / keyUp, when the user focus window is classic or none
//   window update          updateEvt, for a classic window
//   window (de)activated   activateEvt, for a classic window
//   application (de)activ. osEvt, suspend or resume
//   Apple event            kHighLevelEvent (the event waits in the Apple Event Manager for AEProcessAppleEvent)
//   PostEvent()            the event posted
// The first call of an event fetching function turns this on for the process.

#include <HIToolbox/Events.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/MacWindows.h>
#include <CoreGraphics/CGEvent.h>
#include <CoreGraphics/CGEventSource.h>
#include <CoreGraphics/CGDirectDisplay.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include "HIToolboxInternal.h"
#include "HIToolboxPrivate.h"
#include <string.h>
#include <pthread.h>
#include <time.h>

// A program of the classic Toolbox can run its frames without ever waiting for an event: it polls the keyboard and the mouse (GetKeys,
// GetMouse, Button), keeps time with Microseconds, and writes its pixels straight into the screen's memory or draws with QuickDraw. On a
// Mac all of that is at once visible and current. Here the state of the keys and of the mouse is that of the events the window system
// has delivered to the main run loop, the screen's memory is shown by a timer of that run loop (CGDisplayBaseAddress), and the pixels of
// the windows are shown when the ports are flushed, which the event fetching calls do: a program that polls only would see no input
// and show no picture. So each of these calls first gives the main run loop one pass that does not wait, and flushes the ports that have
// changed, as the event fetching calls do; at most once in a millisecond, since the program may poll many times in a frame. The calls of
// other threads and the calls made while such a pass runs leave the run loop alone.
#ifndef __LP64__
static void observeMouse(Boolean fresh);

static void servicePoll(void)
{
	static __thread bool inside;
	static uint64_t last;
	uint64_t now = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);

	observeMouse(false);
	if (inside || !pthread_main_np() || now - __atomic_load_n(&last, __ATOMIC_RELAXED) < 1000000)
		return;
	__atomic_store_n(&last, now, __ATOMIC_RELAXED);
	inside = true;
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true);
	_HIWindowsFlushPorts();
	inside = false;
	observeMouse(true);
}
#else
#define servicePoll() ((void) 0)
#endif

// For the classic layer's calls that let time pass without looking at the input (Delay): what the program drew is on a
// Mac's screen at once, so it is shown before the wait.
void _HIClassicShowDrawing(void)
{
	servicePoll();
}

// The state of the keys: bit n of the map, counted from the lowest bit of the first byte, is set while the key
// with the virtual key code n is down. The keyboard is read once for all the keys: programs poll this for every
// frame, and on a slow processor (an emulated one) a question for each of the 128 keys is most of a frame.
void GetKeys(KeyMap theKeys)
{
	uint8_t bitmap[32];

	servicePoll();
	_CGEventSourceGetKeyBitmap(kCGEventSourceStateCombinedSessionState, bitmap);
	memcpy(theKeys, bitmap, 16);
}

#ifndef __LP64__

#include <QD/QD.h>
#include <AE/AE.h>
#include <AE/AEPrivate.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MixedModeCallable.h>
#include <HIServices/Processes.h>
#include <pthread.h>
#include <stdatomic.h>

// The kind of the events PostEvent() makes: an event of this class carries an EventRecord that is complete but for
// the time, kind in the event kind
#define kHIEventClassClassic 'clsc'
#define kHIParamClassicMessage 'cmsg'
#define kHIParamClassicWhere 'cwhr'
#define kHIParamClassicModifiers 'cmod'

enum
{
	kSuspendResumeMessage = 1,
	kMouseMovedMessage = 0xFA,
	kResumeFlag = 1,
};

static atomic_bool g_enabled;
// The program runs in the classic launcher (_HIClassicQueueAppleEvents)
static atomic_bool g_classicLauncher;
static atomic_int g_suspendResume = -1;
static pthread_mutex_t g_stateLock = PTHREAD_MUTEX_INITIALIZER;
static EventMask g_systemEventMask = everyEvent & ~keyUpMask;

Boolean _HIClassicEventsEnabled(void)
{
	return atomic_load(&g_enabled);
}

#pragma mark Mouse and modifiers

// The mouse position, which an Event Manager program can always ask for: it is a point on the desktop. The window system
// may not report one (a Wayland client is told where the pointer is only when it is over one of the program's surfaces, and
// CoreGraphics then gives an invalid location, CGFLOAT_MAX), and a point such as (-1, -1) from converting that is nowhere on the
// desktop, where programs index their own tables with the position. In that case the last position that was known is the answer,
// and before there is one the middle of the main display, where a pointer that nobody has moved is found on a freshly started
// display.
static Point g_lastMouse;
static Boolean g_haveLastMouse;

static Boolean mouseLocationIsKnown(CGPoint location)
{
	return location.x > -32768.0 && location.x < 32768.0 && location.y > -32768.0 && location.y < 32768.0;
}

static Point globalMouse(void)
{
	CGEventRef event = CGEventCreate(NULL);
	Point where = { 0, 0 };
	Boolean known = false;

	if (event)
	{
		CGPoint location = CGEventGetLocation(event);

		if (mouseLocationIsKnown(location))
		{
			where.h = (short) location.x;
			where.v = (short) location.y;
			known = true;
		}
		CFRelease(event);
	}
	pthread_mutex_lock(&g_stateLock);
	if (known)
	{
		g_lastMouse = where;
		g_haveLastMouse = true;
	}
	else if (g_haveLastMouse)
	{
		where = g_lastMouse;
	}
	else
	{
		CGRect bounds = CGDisplayBounds(CGMainDisplayID());

		where.h = (short) (bounds.origin.x + bounds.size.width / 2);
		where.v = (short) (bounds.origin.y + bounds.size.height / 2);
	}
	pthread_mutex_unlock(&g_stateLock);
	return where;
}

// For the classic launcher, whose programs read the position of the mouse from low memory and move the cursor by writing it there
// (not an Apple API, exported on purpose like _HISetWindowListObserver). The observer is called on the main thread by the calls that ask the
// Event Manager for events, the mouse, the button or the keys, with the global position; a nonzero result asks for the cursor to be moved to the
// position it put there. With NULL it only says whether it would ask for that. NULL as the observer removes it.
static int (*g_mouseObserver)(Point* mouse);

void _HISetMouseObserver(int (*observer)(Point* mouse))
{
	g_mouseObserver = observer;
}

// fresh: the position may have changed since the last time, so the observer gets it; otherwise it is asked for only when the program wants
// the cursor somewhere else
static void observeMouse(Boolean fresh)
{
	if (!g_mouseObserver || !pthread_main_np() || (!fresh && !g_mouseObserver(NULL)))
		return;

	Point where = globalMouse();

	if (g_mouseObserver(&where))
	{
		// The mouse goes on moving the cursor after the jump, without the pause that CoreGraphics makes after one
		CGSetLocalEventsSuppressionInterval(0);
		CGWarpMouseCursorPosition(CGPointMake(where.h, where.v));
	}
}

void GetGlobalMouse(Point* globalMouseLocation)
{
	servicePoll();
	if (globalMouseLocation)
		*globalMouseLocation = globalMouse();
}

void GetMouse(Point* mouseLoc)
{
	if (!mouseLoc)
		return;
	servicePoll();
	*mouseLoc = globalMouse();
	GlobalToLocal(mouseLoc);
}

// The state of the button as the events delivered so far left it, for the code that runs while events are converted
static Boolean buttonIsDown(void)
{
	return (GetCurrentButtonState() & 1) != 0;
}

Boolean Button(void)
{
	servicePoll();
	return buttonIsDown();
}

// The modifiers of a record: the key modifiers, and btnState when the mouse button is up
static EventModifiers currentModifiers(void)
{
	EventModifiers modifiers = (EventModifiers) GetCurrentKeyModifiers();

	if (!buttonIsDown())
		modifiers |= btnState;
	return modifiers;
}

#pragma mark Conversion

enum
{
	kNotClassic,
	kClassic,
	kClassicMasked,   // classic, but not in the mask
};

static EventMask maskOfKind(EventKind what)
{
	// A high-level event has the mask of the network events (the kind 23 is out of the range of a mask)
	if (what == kHighLevelEvent)
		return highLevelEventMask;
	return what > nullEvent && what < 16 ? (EventMask) (1U << what) : 0;
}

static EventModifiers modifiersOf(EventRef event)
{
	UInt32 modifiers = 0;

	if (GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers) != noErr)
		modifiers = GetCurrentKeyModifiers();
	// The mouse button state of the event: a mouse event is made while its button is down, a key
	// event reports the state now
	EventModifiers result = (EventModifiers) (modifiers & 0xFF00);
	return result;
}

void _HIClassicSetSuspendResumeEvents(Boolean accepts)
{
	atomic_store(&g_suspendResume, accepts != 0);
}

Boolean _HIClassicAcceptsSuspendResume(void)
{
	return atomic_load(&g_suspendResume) == 1;
}

extern Boolean _ResourceManagerReadResourcePrefix(ResFileRefNum, ResType, ResID, UInt8*, size_t);

static Boolean acceptsSuspendResume(ResFileRefNum file)
{
	UInt8 flags;

	// SIZE 0 is the user override. With no explicit flags, preserve event delivery.
	if (!_ResourceManagerReadResourcePrefix(file, 'SIZE', 0, &flags, sizeof(flags)) &&
		!_ResourceManagerReadResourcePrefix(file, 'SIZE', -1, &flags, sizeof(flags)))
		return true;
	return (flags & (modeNeedSuspendResume >> 8)) != 0;
}

void _HIClassicSetSuspendResumeResourceFile(ResFileRefNum file)
{
	_HIClassicSetSuspendResumeEvents(acceptsSuspendResume(file));
}

// ConvertEventRefToEventRecord can also convert a caller-created activation event,
// which has no clipboard state attached to it.
static UInt32 suspendResumeMessageOf(EventRef event, UInt32 kind)
{
	Boolean convert = false;
	UInt32 message = (UInt32) kSuspendResumeMessage << 24;

	if (kind == kEventAppActivated)
	{
		message |= kResumeFlag;
		if (GetEventParameter(event, kHIParamConvertClipboard, typeBoolean, NULL, sizeof(convert), NULL, &convert) == noErr && convert)
			message |= convertClipboardFlag;
	}
	return message;
}

// The time an event was made, in ticks: the `when` of its record, however long it waited in the queue. A program tells a click from a
// longer press by the two events' times.
static UInt32 ticksOf(EventRef event)
{
	return (UInt32) (GetEventTime(event) * 60);
}

// Fills the record for the event, if it has a classic form
static bool recordOf(EventRef event, EventRecord* record)
{
	OSType cls = GetEventClass(event);
	UInt32 kind = GetEventKind(event);

	memset(record, 0, sizeof(*record));
	record->when = ticksOf(event);
	record->where = globalMouse();
	record->modifiers = currentModifiers();

	if (cls == kHIEventClassClassic)
	{
		UInt32 message = 0;
		UInt16 modifiers = 0;
		Point where = record->where;

		GetEventParameter(event, kHIParamClassicMessage, typeUInt32, NULL, sizeof(message), NULL, &message);
		GetEventParameter(event, kHIParamClassicWhere, typeQDPoint, NULL, sizeof(where), NULL, &where);
		GetEventParameter(event, kHIParamClassicModifiers, typeUInt16, NULL, sizeof(modifiers), NULL, &modifiers);
		record->what = (EventKind) kind;
		record->message = message;
		record->where = where;
		record->modifiers = modifiers;
		return true;
	}
	if (cls == kEventClassMouse && (kind == kEventMouseDown || kind == kEventMouseUp))
	{
		if (!_HIEventIsForClassicWindow(event))
			return false;
		record->what = kind == kEventMouseDown ? mouseDown : mouseUp;
		Point where;
		if (GetEventParameter(event, kEventParamMouseLocation, typeQDPoint, NULL, sizeof(where), NULL, &where) == noErr)
			record->where = where;
		record->modifiers = modifiersOf(event);
		// A mouse down is made while the button goes down, a mouse up while it goes up
		if (kind == kEventMouseUp)
			record->modifiers |= btnState;
		return true;
	}
	if (cls == kEventClassKeyboard && (kind == kEventRawKeyDown || kind == kEventRawKeyRepeat || kind == kEventRawKeyUp))
	{
		char ch = 0;
		UInt32 code = 0;

		if (!_HIEventIsForClassicWindow(event))
			return false;
		GetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, NULL, sizeof(ch), NULL, &ch);
		GetEventParameter(event, kEventParamKeyCode, typeUInt32, NULL, sizeof(code), NULL, &code);
		record->what = kind == kEventRawKeyDown ? keyDown : (kind == kEventRawKeyRepeat ? autoKey : keyUp);
		record->message = ((UInt32) (unsigned char) ch) | ((code & 0xFF) << 8);
		record->modifiers = modifiersOf(event) | (buttonIsDown() ? 0 : btnState);
		return true;
	}
	if (cls == kEventClassWindow && (kind == kEventWindowUpdate || kind == kEventWindowPaint || kind == kEventWindowActivated || kind == kEventWindowDeactivated))
	{
		WindowRef window = NULL;

		GetEventParameter(event, kEventParamDirectObject, typeWindowRef, NULL, sizeof(window), NULL, &window);
		if (!window)
			return false;
		bool updates = kind == kEventWindowUpdate || kind == kEventWindowPaint;

		// Activation is reported for a classic window; updates also for the Carbon windows the Event Manager updates
		if (updates ? !_HIWindowUpdatesThroughEventManager(window) : !_HIWindowIsClassic(window))
			return false;
		// A window with a picture of its own is updated by the Window Manager, so the program gets no update event (SetWindowPic)
		if ((kind == kEventWindowUpdate || kind == kEventWindowPaint) && _HIWindowHasPicture(window))
			return false;
		record->what = (kind == kEventWindowUpdate || kind == kEventWindowPaint) ? updateEvt : activateEvt;
		record->message = (unsigned long) window;
		if (kind == kEventWindowActivated)
			record->modifiers |= activeFlag;
		return true;
	}
	if (cls == kEventClassApplication && (kind == kEventAppActivated || kind == kEventAppDeactivated))
	{
		record->what = osEvt;
		record->message = suspendResumeMessageOf(event, kind);
		return true;
	}
	if (cls == kEventClassAppleEvent && kind == kEventAppleEvent)
	{
		OSType eventClass = 0, eventID = 0;

		if (GetEventParameter(event, kEventParamAEEventClass, typeType, NULL, sizeof(eventClass), NULL, &eventClass) != noErr ||
			GetEventParameter(event, kEventParamAEEventID, typeType, NULL, sizeof(eventID), NULL, &eventID) != noErr)
			return false;
		record->what = kHighLevelEvent;
		record->message = eventClass;
		memcpy(&record->where, &eventID, sizeof(eventID));
		return true;
	}
	return false;
}

// The classic form of any event of the kinds that have one (CarbonEventsCore.h), whether or not the Event Manager would report it to this
// program. A null event and false are the answer for the others. The parameters an event must have and the values are those of
// Mojave 10.14.4 i386 (tests/src/carbon_convert_event.c): a mouse event needs its location and its modifiers, a key its character.
Boolean ConvertEventRefToEventRecord(EventRef inEvent, EventRecord* outEvent)
{
	EventRecord record;
	UInt32 modifiers = 0;

	if (!inEvent || !outEvent)
		return false;

	OSType cls = GetEventClass(inEvent);
	UInt32 kind = GetEventKind(inEvent);
	Boolean converted = false;

	memset(&record, 0, sizeof(record));

	Boolean haveModifiers = GetEventParameter(inEvent, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers) == noErr;

	if (cls == kHIEventClassClassic || cls == kEventClassAppleEvent)
		// an Apple event becomes the record that AEProcessAppleEvent takes
		converted = recordOf(inEvent, &record);
	else if (cls == kEventClassMouse && (kind == kEventMouseDown || kind == kEventMouseUp))
	{
		Boolean haveLocation = GetEventParameter(inEvent, kEventParamMouseLocation, typeQDPoint, NULL, sizeof(record.where), NULL, &record.where) == noErr;

		if (haveLocation && haveModifiers)
		{
			EventMouseButton button = kEventMouseButtonPrimary;

			GetEventParameter(inEvent, kEventParamMouseButton, typeMouseButton, NULL, sizeof(button), NULL, &button);
			record.what = kind == kEventMouseDown ? mouseDown : mouseUp;
			// the secondary button is a click with the Control key
			record.modifiers = (EventModifiers) modifiers | (button == kEventMouseButtonSecondary ? controlKey : 0);
			converted = true;
		}
	}
	else if (cls == kEventClassKeyboard && (kind == kEventRawKeyDown || kind == kEventRawKeyRepeat || kind == kEventRawKeyUp))
	{
		char ch;
		UInt32 code;

		if (GetEventParameter(inEvent, kEventParamKeyMacCharCodes, typeChar, NULL, sizeof(ch), NULL, &ch) == noErr &&
			GetEventParameter(inEvent, kEventParamKeyCode, typeUInt32, NULL, sizeof(code), NULL, &code) == noErr)
		{
			record.what = kind == kEventRawKeyDown ? keyDown : (kind == kEventRawKeyRepeat ? autoKey : keyUp);
			record.message = ((UInt32) (unsigned char) ch) | ((code & 0xFF) << 8);
			record.modifiers = (EventModifiers) modifiers;
			record.where = globalMouse();
			converted = true;
		}
	}
	else if (cls == kEventClassWindow && (kind == kEventWindowUpdate || kind == kEventWindowActivated || kind == kEventWindowDeactivated))
	{
		WindowRef window = NULL;

		GetEventParameter(inEvent, kEventParamDirectObject, typeWindowRef, NULL, sizeof(window), NULL, &window);
		record.what = kind == kEventWindowUpdate ? updateEvt : activateEvt;
		record.message = (unsigned long) window;
		record.modifiers = kind == kEventWindowActivated ? activeFlag : 0;
		record.where = globalMouse();
		converted = true;
	}
	else if (cls == kEventClassApplication && (kind == kEventAppActivated || kind == kEventAppDeactivated))
	{
		record.what = osEvt;
		record.message = suspendResumeMessageOf(inEvent, kind);
		record.where = globalMouse();
		converted = true;
	}
	record.when = ticksOf(inEvent);
	*outEvent = record;
	return converted;
}

static void postClassicMouse(EventKind kind, Point where, UInt16 modifiers)
{
	EventRef event;
	UInt32 message = 0;

	if (CreateEvent(NULL, kHIEventClassClassic, kind, 0, kEventAttributeNone, &event) != noErr)
		return;
	SetEventParameter(event, kHIParamClassicMessage, typeUInt32, sizeof(message), &message);
	SetEventParameter(event, kHIParamClassicWhere, typeQDPoint, sizeof(where), &where);
	SetEventParameter(event, kHIParamClassicModifiers, typeUInt16, sizeof(modifiers), &modifiers);
	PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard);
	ReleaseEvent(event);
}

// A close request of the window system that no handler took, for a classic window (see _HIWindowClickGoAway)
static void postGoAwayClick(EventRef close)
{
	WindowRef window = NULL;
	Point where;

	if (GetEventParameter(close, kEventParamDirectObject, typeWindowRef, NULL, sizeof(window), NULL, &window) != noErr ||
		!_HIWindowClickGoAway(window, &where))
		return;
	postClassicMouse(mouseDown, where, 0);
	postClassicMouse(mouseUp, where, btnState);
}

Boolean IsEventInMask(EventRef inEvent, EventMask inMask)
{
	EventRecord record;

	return ConvertEventRefToEventRecord(inEvent, &record) && (maskOfKind(record.what) & inMask) != 0;
}

static int classify(EventRef event, EventMask mask)
{
	EventRecord record;

	if (!recordOf(event, &record))
		return kNotClassic;
	return (maskOfKind(record.what) & mask) ? kClassic : kClassicMasked;
}

// For the event queue: with the match `info` an EventMask, the events with a classic form in the mask, and when
// everything is set, the events without one (they are dispatched, not returned)
struct MatchInfo
{
	EventMask mask;
	bool dispatchOthers;
};

static Boolean matchEvent(EventRef event, void* info)
{
	const struct MatchInfo* match = info;
	int kind = classify(event, match->mask);

	return kind == kClassic || (kind == kNotClassic && match->dispatchOthers);
}

#pragma mark Receiving

static void aeQueued(void)
{
	_HIWakeEventLoop(_HIMainEventLoop());
}

// The Apple events that wait in the Apple Event Manager become events of the queue
static void aePoll(EventQueueRef queue, void* info)
{
	AEEventClass eventClass;
	AEEventID eventID;

	while (_AEClaimQueuedEvent(&eventClass, &eventID))
	{
		EventRef event;

		if (CreateEvent(NULL, kEventClassAppleEvent, kEventAppleEvent, 0, kEventAttributeNone, &event) != noErr)
			continue;
		SetEventParameter(event, kEventParamAEEventClass, typeType, sizeof(eventClass), &eventClass);
		SetEventParameter(event, kEventParamAEEventID, typeType, sizeof(eventID), &eventID);
		PostEventToQueue(queue, event, kEventPriorityStandard);
		ReleaseEvent(event);
		// An application that is opened again comes to the front, whether or not it looks at the event
		if (eventClass == kCoreEventClass && eventID == kAEReopenApplication)
		{
			ProcessSerialNumber current = { 0, kCurrentProcess };

			SetFrontProcess(&current);
		}
	}
}

// The Apple events wait from here on for the program's event loop. g_stateLock is held.
static void queueAppleEvents(void)
{
	static bool queueing;

	if (queueing)
		return;
	_HIAddEventPollProc(aePoll, NULL);
	_AESetEventQueueing(true, aeQueued);
	queueing = true;
}

// For the launcher of a classic program, before the program runs: a high-level event that arrives while the program
// is starting up is its event loop's to receive (Inside Macintosh: Interapplication Communication, "Accepting and
// Processing Apple Events"), and no handler runs before the program asks for it with AEProcessAppleEvent.
void _HIClassicQueueAppleEvents(void)
{
	pthread_mutex_lock(&g_stateLock);
	queueAppleEvents();
	pthread_mutex_unlock(&g_stateLock);
	atomic_store(&g_classicLauncher, true);
}

static Boolean notAppleEvent(EventRef event, void* info)
{
	return GetEventClass(event) != kEventClassAppleEvent;
}

// The next event for the loop of ModalDialog. In a program of the classic launcher a high-level event stays in the queue for the
// program's own event loop, which gives it to AEProcessAppleEvent: the loop of the dialog would take it out and nobody would process it
// (the event of the launch, when the program asks something before it installs its handlers).
// QUIRK: ModalDialog leaves high-level events in the queue, and its filter function sees none.  Inside Macintosh does not say what
// happens to them.  Black-box observation through the public API on Mac OS X 10.14.4 (i386): neither the event of the launch nor one
// that a program sends to itself by its process number is taken by a modal dialog; the program's event loop gets them afterwards.
// Test: classic_modal_dialog_apple_event
OSStatus _HIClassicReceiveModalEvent(EventTimeout timeout, EventRef* event)
{
	if (!atomic_load(&g_classicLauncher))
		return ReceiveNextEvent(0, NULL, timeout, true, event);
	return _HIReceiveNextEventMatching(notAppleEvent, NULL, NULL, timeout, true, event);
}

static void enable(void)
{
	pthread_mutex_lock(&g_stateLock);
	if (!atomic_load(&g_enabled))
	{
		if (atomic_load(&g_suspendResume) == -1)
			_HIClassicSetSuspendResumeResourceFile(kResFileNotOpened);
		queueAppleEvents();
		atomic_store(&g_enabled, true);
		_HIObserveFrontProcess();
	}
	pthread_mutex_unlock(&g_stateLock);
}

static Boolean nullRecord(EventRecord* record, RgnHandle mouseRgn, Point* lastMouse)
{
	memset(record, 0, sizeof(*record));
	record->what = nullEvent;
	record->when = TickCount();
	record->where = globalMouse();
	record->modifiers = currentModifiers();

	// A mouse that left the region the program is not interested in is reported as an event
	if (mouseRgn && !EmptyRgn(mouseRgn) && !PtInRgn(record->where, mouseRgn) &&
		(record->where.h != lastMouse->h || record->where.v != lastMouse->v))
	{
		*lastMouse = record->where;
		record->what = osEvt;
		record->message = (UInt32) kMouseMovedMessage << 24;
		return true;
	}
	return false;
}

// Where the mouse was when WaitNextEvent() last reported that it left the program's region: a position of its own, apart
// from the last known position of the mouse (g_lastMouse), which every question about the mouse updates
static Point g_mouseMovedAt;

static Boolean waitNextEvent(EventMask eventMask, EventRecord* theEvent, EventTime sleep, void* mouseRgn)
{
	EventRecord scratch;

	if (!theEvent)
		theEvent = &scratch;
	enable();

	struct MatchInfo match = { eventMask, true };
	EventTime deadline = _HICurrentTime() + sleep;

	for (;;)
	{
		EventRef event = NULL;
		EventTime remaining = deadline - _HICurrentTime();
		OSStatus status = _HIReceiveNextEventMatching(matchEvent, &match, NULL, remaining > 0 ? remaining : 0, true, &event);

		if (status != noErr || !event)
			return nullRecord(theEvent, mouseRgn, &g_mouseMovedAt);

		if (recordOf(event, theEvent))
		{
			// QUIRK: a key down is sent to the handlers of the application before it is handed out: the
			// Command-key equivalents of the menu bar run their commands, and a handler of the raw key event
			// can take the key; a key that nobody handled (a menu command that no handler took included) is
			// returned as a key down record. Not documented. Evidence: black-box observation on macOS 10.14.4
			// i386 (tier 2, mac-probes/rl1210-host5/cmdkey.c: a Command-key equivalent of a menu item, with a
			// command handler that handled the command or did not, without one, and a raw key handler, in a
			// program with a classic window and in one with a Carbon window).
			// Test: test_menu_key_equivalents in tests/src/classic_event_manager_menu_keys.c
			if ((theEvent->what == keyDown || theEvent->what == autoKey ||
				(theEvent->what == keyUp && _HIKeyUpIsOfferedToHandlers())) && GetEventClass(event) == kEventClassKeyboard &&
				SendEventToEventTarget(event, GetEventDispatcherTarget()) == noErr)
			{
				ReleaseEvent(event);
				continue;
			}
			// The handlers of a window that is not a classic one have the first say on its update (_HIWindowOfferUpdate)
			if (theEvent->what == updateEvt && GetEventClass(event) == kEventClassWindow &&
				!_HIWindowIsClassic((WindowRef) theEvent->message) &&
				_HIWindowOfferUpdate((WindowRef) theEvent->message, event) != eventNotHandledErr)
			{
				ReleaseEvent(event);
				continue;
			}
			// The handlers of such a window have the first say on its clicks too
			if ((theEvent->what == mouseDown || theEvent->what == mouseUp) && GetEventClass(event) == kEventClassMouse &&
				_HIEventIsForCarbonWindow(event) && _HIWindowOfferMouse(event) != eventNotHandledErr)
			{
				ReleaseEvent(event);
				continue;
			}
			// The program is told, and so are the handlers of the application, of the changes of the front process
			if (theEvent->what == osEvt)
				SendEventToEventTarget(event, GetApplicationEventTarget());
			else if (theEvent->what == updateEvt)
				_HIWindowUpdateReported((WindowRef) theEvent->message);
			ReleaseEvent(event);
			return true;
		}
		if (SendEventToEventTarget(event, GetEventDispatcherTarget()) == eventNotHandledErr &&
			GetEventClass(event) == kEventClassWindow && GetEventKind(event) == kEventWindowClose)
			postGoAwayClick(event);
		ReleaseEvent(event);
	}
}

// The classic launcher keeps ScrapStuff in the guest's low memory.
static void (*g_refreshScrap)(int);

void _HIClassicSetScrapRefresh(void (*refresh)(int))
{
	g_refreshScrap = refresh;
}

static void refreshScrap(Boolean got, const EventRecord* event)
{
	if (g_refreshScrap == NULL || !pthread_main_np())
		return;
	Boolean immediate = got && event && (event->what == mouseDown || event->what == keyDown ||
		(event->what == osEvt && (event->message >> 24) == kSuspendResumeMessage));
	g_refreshScrap(immediate);
}

// For the classic launcher (not an Apple API): WaitNextEvent with a time in seconds, which ends between whole ticks from now
Boolean _HIWaitNextEventFor(EventMask eventMask, EventRecord* theEvent, EventTime seconds)
{
	observeMouse(false);

	Boolean result = waitNextEvent(eventMask, theEvent, seconds, NULL);

	observeMouse(true);
	refreshScrap(result, theEvent);
	return result;
}

Boolean WaitNextEvent(EventMask eventMask, EventRecord* theEvent, UInt32 sleep, void* mouseRgn)
{
	observeMouse(false);

	Boolean result = waitNextEvent(eventMask, theEvent, sleep / 60.0, mouseRgn);

	observeMouse(true);
	refreshScrap(result, theEvent);
	return result;
}

Boolean GetNextEvent(EventMask eventMask, EventRecord* theEvent)
{
	return WaitNextEvent(eventMask, theEvent, 0, NULL);
}

Boolean EventAvail(EventMask eventMask, EventRecord* theEvent)
{
	EventRecord scratch;
	EventRef event = NULL;
	struct MatchInfo match = { eventMask, false };

	if (!theEvent)
		theEvent = &scratch;
	enable();
	observeMouse(true);
	if (_HIReceiveNextEventMatching(matchEvent, &match, NULL, 0, false, &event) != noErr || !event || !recordOf(event, theEvent))
	{
		nullRecord(theEvent, NULL, &g_mouseMovedAt);
		refreshScrap(false, theEvent);
		return false;
	}
	// Consecutive peeks can see the same event. Keep them on the idle polling interval.
	refreshScrap(false, theEvent);
	return true;
}

// GetOSEvent and OSEventAvail ask for the events of the Operating System event queue, which belongs to the application, not to
// a thread (Inside Macintosh: Toolbox Essentials, "Event Manager"): a Time Manager task, which runs on a thread of its own here,
// polls the keyboard and the mouse through it. The queue of the main event loop is that queue, and only the main thread runs the
// loop that fills it. The main thread asks as WaitNextEvent() does (GetNextEvent() takes the event, EventAvail() leaves it); any
// other thread looks at the queue as it is, takes nothing that is not an event of the mask, and dispatches nothing.
Boolean _HIClassicOSEvent(EventMask eventMask, EventRecord* theEvent, Boolean remove)
{
	if (_HIEventLoopForCurrentThread() == _HIMainEventLoop())
		return remove ? GetNextEvent(eventMask, theEvent) : EventAvail(eventMask, theEvent);

	EventRecord scratch;
	struct MatchInfo match = { eventMask, false };

	if (!theEvent)
		theEvent = &scratch;
	enable();
	EventRef event = _HIQueueTakeMatching(GetMainEventQueue(), matchEvent, &match, false, remove);
	if (!event)
	{
		nullRecord(theEvent, NULL, &g_mouseMovedAt);
		return false;
	}
	Boolean found = recordOf(event, theEvent);
	if (remove)
		ReleaseEvent(event);
	if (!found)
		nullRecord(theEvent, NULL, &g_mouseMovedAt);
	return found;
}

#pragma mark Apple events

// The Apple event of a high-level event record waits in the Apple Event Manager, which dispatches it here. The
// record carries the event class in its message and the event ID in its `where` field, as WaitNextEvent() hands
// out an Apple event.
OSErr AEProcessAppleEvent(const EventRecord* theEventRecord)
{
	if (theEventRecord == NULL)
		return paramErr;
	// QUIRK: an event record that is not a high-level event, like one whose Apple event was processed already or
	// never was, is noOutstandingHLE (not errAENotAppleEvent). Not documented. Evidence: black-box observation on
	// Mojave 10.14.4 i386 (tier 2: a second call for the same record, a mouse-down record and a made-up
	// high-level record all gave -608). Test: test_apple_events in tests/src/classic_event_manager.c
	if (theEventRecord->what != kHighLevelEvent)
		return noOutstandingHLE;

	AEEventID eventID;

	memcpy(&eventID, &theEventRecord->where, sizeof(eventID));
	return _AEProcessQueuedEvent((AEEventClass) theEventRecord->message, eventID);
}

// The procedure pointers of the idle and filter functions of AESend(), which take an EventRecord
AEIdleUPP NewAEIdleUPP(AEIdleProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeAEIdleUPP(AEIdleUPP userUPP)
{
}

Boolean InvokeAEIdleUPP(EventRecord* theEvent, SInt32* sleepTime, void* mouseRgn, AEIdleUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(theEvent, sleepTime, mouseRgn);
}

AEFilterUPP NewAEFilterUPP(AEFilterProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeAEFilterUPP(AEFilterUPP userUPP)
{
}

Boolean InvokeAEFilterUPP(EventRecord* theEvent, SInt32 returnID, AETransactionID transactionID, const AEAddressDesc* sender, AEFilterUPP userUPP)
{
	return (*_MixedModeCallableProc(userUPP))(theEvent, returnID, transactionID, sender);
}

#pragma mark Posting and flushing

// Whether the event is an activate or deactivate event of the window `info` that the program has not read yet
static Boolean activationOfWindow(EventRef event, void* info)
{
	OSType cls = GetEventClass(event);
	UInt32 kind = GetEventKind(event);

	if (cls == kEventClassWindow && (kind == kEventWindowActivated || kind == kEventWindowDeactivated))
	{
		WindowRef window = NULL;

		return GetEventParameter(event, kEventParamDirectObject, typeWindowRef, NULL, sizeof(window), NULL, &window) == noErr &&
			window == info;
	}
	if (cls == kHIEventClassClassic && kind == activateEvt)
	{
		UInt32 message = 0;

		return GetEventParameter(event, kHIParamClassicMessage, typeUInt32, NULL, sizeof(message), NULL, &message) == noErr &&
			message == (UInt32) (unsigned long) info;
	}
	return false;
}

// QUIRK: a window has at most one activate event waiting for the program, the latest one: a program that selects windows
// before it asks for events gets no activate event for a window that was deactivated again, only its deactivation. Inside
// Macintosh: Toolbox Essentials ("Event Manager") describes activate events as something the Window Manager leaves pending
// rather than queues, without saying what is replaced. Evidence: black-box observation on macOS 26.7.3 x86_64 (tier 2;
// CreateNewWindow windows read with WaitNextEvent). Without this, a program that answers an activate event with
// SelectWindow() is kept busy for ever by the events of the windows it showed before its event loop.
// Test: tests/src/classic_activate_events.c
void _HIDropPendingActivation(WindowRef window)
{
	_HIFlushEventsMatching(GetMainEventQueue(), activationOfWindow, window, NULL);
}

// An activate event record for a window whose Carbon events are not the record's source
void _HIPostActivateRecord(WindowRef window, Boolean active)
{
	EventRef event;
	UInt32 message = (UInt32) (unsigned long) window;
	UInt16 modifiers = active ? activeFlag : 0;

	if (CreateEvent(NULL, kHIEventClassClassic, activateEvt, 0, kEventAttributeNone, &event) != noErr)
		return;
	SetEventParameter(event, kHIParamClassicMessage, typeUInt32, sizeof(message), &message);
	SetEventParameter(event, kHIParamClassicModifiers, typeUInt16, sizeof(modifiers), &modifiers);
	PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard);
	ReleaseEvent(event);
}

// Queues an event of PostEvent()
static OSStatus postClassicEvent(EventKind eventNum, UInt32 eventMsg)
{
	EventRef event;
	Point where = globalMouse();
	UInt16 modifiers = currentModifiers();

	enable();
	if (CreateEvent(NULL, kHIEventClassClassic, eventNum, 0, kEventAttributeNone, &event) != noErr)
		return memFullErr;
	SetEventParameter(event, kHIParamClassicMessage, typeUInt32, sizeof(eventMsg), &eventMsg);
	SetEventParameter(event, kHIParamClassicWhere, typeQDPoint, sizeof(where), &where);
	SetEventParameter(event, kHIParamClassicModifiers, typeUInt16, sizeof(modifiers), &modifiers);
	OSStatus status = PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard);
	ReleaseEvent(event);
	return status;
}

OSErr PostEvent(EventKind eventNum, UInt32 eventMsg)
{
	// QUIRK: only the mouse and key events can be posted (any other kind, autoKey and diskEvt included, is
	// paramErr), the system event mask does not stop a post, and the message is made again: that of a mouse event
	// is 0, that of a key event keeps the key code (bits 8-15) and gets the character the key produces on the
	// keyboard layout (0x10 for a key that produces none). Not documented. Evidence: black-box observation on
	// Mojave 10.14.4 i386 (tier 2: posts of every kind with the mask cleared and set, and of key messages
	// 0x614D, 0x7800, 0x0041 and 0x2000). Test: test_posted_events in tests/src/classic_event_manager.c
	if (eventNum != mouseDown && eventNum != mouseUp && eventNum != keyDown && eventNum != keyUp)
		return paramErr;
	if (eventNum == mouseDown || eventNum == mouseUp)
		eventMsg = 0;
	else
	{
		UniChar character = _HICharacterOfKey((eventMsg >> 8) & 0xFF, false);

		eventMsg = (eventMsg & 0xFF00) | (character > 0 && character < 0x80 ? character : 0x10);
	}
	return postClassicEvent(eventNum, eventMsg);
}

// The application-defined events (app1Evt to app3Evt; System 7 took app4Evt for osEvt), which a classic program posts to
// itself with PostEvent and takes like any other event (Inside Macintosh volume I, "The Toolbox Event Manager", and volume
// II, pages 67 to 70: PostEvent refuses only a kind that the system event mask leaves out, and that mask starts with every
// kind but keyUp). The classic Event Managers of LaunchCFMApp call this; PostEvent() above is the Carbon program's, which
// refuses these kinds.
// Test: test_posted_events in tests/src/classic_event_manager.c, check_events.c in tests/m68k-classic
OSStatus _HIPostClassicApplicationEvent(EventKind eventNum, UInt32 eventMsg)
{
	enum { firstApplicationEvent = 12, lastApplicationEvent = 14 };  // app1Evt and app3Evt, which Events.h no longer names

	if (eventNum < firstApplicationEvent || eventNum > lastApplicationEvent)
		return paramErr;
	return postClassicEvent(eventNum, eventMsg);
}

OSStatus SetEventMask(EventMask value)
{
	g_systemEventMask = value;
	return noErr;
}

struct FlushInfo
{
	EventMask flush, stop;
	bool stopped;
};

static Boolean flushMatch(EventRef event, void* info)
{
	struct FlushInfo* flush = info;
	EventRecord record;

	// Only the low-level events of the queue: the mouse, the keys and disks
	if (flush->stopped || !recordOf(event, &record))
		return false;
	if (!(maskOfKind(record.what) & (mDownMask | mUpMask | keyDownMask | keyUpMask | autoKeyMask | diskMask)))
		return false;
	if (maskOfKind(record.what) & flush->stop)
	{
		flush->stopped = true;
		return false;
	}
	return (maskOfKind(record.what) & flush->flush) != 0;
}

void FlushEvents(EventMask whichMask, EventMask stopMask)
{
	struct FlushInfo info = { whichMask, stopMask, false };

	if (!atomic_load(&g_enabled))
		enable();
	_HIFlushEventsMatching(GetMainEventQueue(), flushMatch, &info, NULL);
}

#pragma mark Mouse

static Boolean mouseUpQueued(EventRef event, void* info)
{
	return GetEventClass(event) == kEventClassMouse && GetEventKind(event) == kEventMouseUp;
}

// The button is down and the mouse up that would end the click has not come yet. A mouse up in the queue means the
// button was released (and perhaps pressed again) since the click.
Boolean StillDown(void)
{
	enable();
	return Button() && _HIQueueTakeMatching(GetMainEventQueue(), mouseUpQueued, NULL, true, false) == NULL;
}

// Like StillDown(), and when the button is up the mouse up event is taken out of the queue so that the
// program does not see it again.
Boolean WaitMouseUp(void)
{
	if (StillDown())
		return true;
	FlushEvents(mUpMask, 0);
	return false;
}

UInt32 GetDblTime(void)
{
	return 30;
}

// The DoubleTime low-memory global (Carbon's LowMem.h spelling): the double-click interval in ticks, which GetDblTime() answers
UInt32 LMGetDoubleTime(void)
{
	return GetDblTime();
}

UInt32 GetCaretTime(void)
{
	return 32;
}

#endif
