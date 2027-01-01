// Copyright (C) 2026 Lubos Dolezel
//
// The classic Event Manager (32-bit): WaitNextEvent(), GetNextEvent(), EventAvail(), PostEvent(), FlushEvents(),
// SetEventMask(), Button(), StillDown(), GetMouse(), the null event and its timing, and the high-level events
// that carry Apple events to AEProcessAppleEvent(). Contract: Event Manager Reference (Not Recommended) and the
// Apple Event Manager Reference (AEProcessAppleEvent). The event kinds that come from the window system (mouse,
// keys, update and activate events of classic windows) are covered by classic_event_windows.c.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// The time of an event record is the one the event was made at, not the one it is taken at
static void test_time_of_events(void)
{
	static const EventKind kinds[] = { mouseDown, mouseUp, keyDown };
	EventRecord record;

	FlushEvents(everyEvent, 0);
	for (unsigned i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
	{
		UInt32 posted = TickCount();

		CHECK(PostEvent(kinds[i], 0) == noErr);
		usleep(500000);
		CHECK(EventAvail(1 << kinds[i], &record) && record.when + 1 >= posted && record.when <= posted + 5);
		CHECK(GetNextEvent(1 << kinds[i], &record) && record.when + 1 >= posted && record.when <= posted + 5);
	}
	// a null event has the time of the call
	UInt32 now = TickCount();
	CHECK(!GetNextEvent(mDownMask, &record) && record.when >= now && record.when <= now + 5);
}

static void test_posted_events(void)
{
	EventRecord record;

	FlushEvents(everyEvent, 0);
	// The program became the front application: its resume event and the like are not of interest here
	while (GetNextEvent(everyEvent, &record))
		;
	// Nothing is waiting: a null event, with the time, the mouse and the modifiers filled in
	memset(&record, 0xFF, sizeof(record));
	CHECK(!WaitNextEvent(everyEvent, &record, 0, NULL));
	CHECK(record.what == nullEvent);
	CHECK(record.when != 0 && record.when != 0xFFFFFFFF);
	CHECK(record.where.h >= 0 && record.where.v >= 0 && record.where.h < CGDisplayPixelsWide(CGMainDisplayID())
		&& record.where.v < CGDisplayPixelsHigh(CGMainDisplayID()));
	CHECK(!GetNextEvent(everyEvent, &record) && record.what == nullEvent);
	CHECK(!EventAvail(everyEvent, &record) && record.what == nullEvent);

	// QUIRK (see PostEvent): the key code of the message of a key event is the program's, the character is the
	// one of the key on the keyboard layout; the message of a mouse event is 0
	CHECK(PostEvent(keyDown, 0x00006100) == noErr);
	CHECK(PostEvent(keyUp, 0x00006100) == noErr);
	CHECK(PostEvent(mouseDown, 0x12345) == noErr);
	CHECK(PostEvent(mouseUp, 0) == noErr);

	// An application-defined event of a classic program keeps its message; PostEvent() of Carbon refuses the kind
	extern OSStatus _HIPostClassicApplicationEvent(EventKind eventNum, UInt32 eventMsg);
	enum { app1Evt = 12 };  // Events.h has the masks only
	CHECK(PostEvent(app1Evt, 0x10006) == paramErr);
	CHECK(_HIPostClassicApplicationEvent(app1Evt, 0x10006) == noErr);
	CHECK(_HIPostClassicApplicationEvent(updateEvt, 0) == paramErr);
	CHECK(GetNextEvent(app1Mask, &record) && record.what == app1Evt && record.message == 0x10006);

	// EventAvail() does not take the event
	CHECK(EventAvail(keyDownMask, &record) && record.what == keyDown && (record.message & keyCodeMask) == 0x6100 && (record.message & charCodeMask) != 0);
	CHECK(EventAvail(keyDownMask, &record) && record.what == keyDown);
	CHECK(EventAvail(everyEvent, &record) && record.what == keyDown);

	// The mask picks the kinds; the others stay in the queue, in order
	CHECK(WaitNextEvent(mDownMask, &record, 0, NULL) && record.what == mouseDown && record.message == 0);
	CHECK(!WaitNextEvent(mDownMask, &record, 0, NULL) && record.what == nullEvent);
	CHECK(GetNextEvent(everyEvent, &record) && record.what == keyDown && (record.message & keyCodeMask) == 0x6100);
	CHECK(GetNextEvent(keyUpMask | mUpMask, &record) && record.what == keyUp);
	CHECK(GetNextEvent(keyUpMask | mUpMask, &record) && record.what == mouseUp);
	CHECK(!GetNextEvent(everyEvent, &record));

	// FlushEvents() removes the kinds of the first mask, up to an event of the second one
	PostEvent(keyDown, 0x0100);
	PostEvent(mouseDown, 0);
	PostEvent(keyDown, 0x0200);
	FlushEvents(keyDownMask, mDownMask);
	CHECK(GetNextEvent(everyEvent, &record) && record.what == mouseDown);
	CHECK(GetNextEvent(everyEvent, &record) && record.what == keyDown && (record.message & keyCodeMask) == 0x0200);
	PostEvent(keyDown, 0x0300);
	PostEvent(mouseDown, 0);
	FlushEvents(everyEvent, 0);
	CHECK(!GetNextEvent(everyEvent, &record));

	// QUIRK (see PostEvent): only the mouse and key events can be posted, the others are paramErr
	CHECK(PostEvent(updateEvt, 0) == paramErr);
	CHECK(PostEvent(osEvt, 0) == paramErr);
	CHECK(PostEvent(autoKey, 0) == paramErr);
	CHECK(PostEvent(diskEvt, 0) == paramErr);
	CHECK(PostEvent(nullEvent, 0) == paramErr);
	// ... and the system event mask does not stop a post
	SetEventMask(everyEvent & ~keyDownMask);
	CHECK(PostEvent(keyDown, 0x0700) == noErr);
	SetEventMask(everyEvent);
	CHECK(GetNextEvent(keyDownMask, &record) && record.what == keyDown);
	FlushEvents(everyEvent, 0);
}

static void test_sleep(void)
{
	EventRecord record;
	UInt32 before = TickCount(), after;

	// A program that sleeps for 30 ticks gets its null event at the end of them
	CHECK(!WaitNextEvent(everyEvent, &record, 30, NULL) && record.what == nullEvent);
	after = TickCount();
	CHECK(after - before >= 28 && after - before < 90);

	// An event that comes in the meantime ends the sleep
	PostEvent(keyDown, 0x0900);
	before = TickCount();
	CHECK(WaitNextEvent(everyEvent, &record, 120, NULL) && record.what == keyDown);
	CHECK(TickCount() - before < 30);
}

static void test_mouse(void)
{
	Point global, local;

	// Without a port the local mouse is the global one
	GetGlobalMouse(&global);
	GetMouse(&local);
	CHECK(abs(local.h - global.h) < 40 && abs(local.v - global.v) < 40);
	// The position is a point of the desktop, also where the window system has no pointer position to report (a Wayland client
	// is told only where the pointer is over its own surfaces): programs index their own tables with it
	CGRect desk = CGDisplayBounds(CGMainDisplayID());
	CHECK(global.h >= desk.origin.x && global.h < desk.origin.x + desk.size.width);
	CHECK(global.v >= desk.origin.y && global.v < desk.origin.y + desk.size.height);
	CHECK(!StillDown() || Button());
	// The state of the buttons: nothing is pressed
	CHECK(!Button());
	CHECK(!StillDown());
	FlushEvents(everyEvent, 0);
	CHECK(!WaitMouseUp());

	// A mouse outside the region given to WaitNextEvent() is reported as a mouse-moved event (an operating-system event whose
	// message has mouseMovedMessage in its high byte); a mouse inside the region is not
	EventRecord record;
	RgnHandle away = NewRgn(), around = NewRgn();

	SetRectRgn(away, (short) (global.h + 100), (short) (global.v + 100), (short) (global.h + 110), (short) (global.v + 110));
	SetRectRgn(around, (short) (global.h - 2000), (short) (global.v - 2000), (short) (global.h + 2000), (short) (global.v + 2000));
	CHECK(!WaitNextEvent(everyEvent, &record, 0, around) && record.what == nullEvent);
	CHECK(WaitNextEvent(everyEvent, &record, 0, away));
	CHECK(record.what == osEvt && (record.message >> 24) == mouseMovedMessage);
	CHECK(record.where.h == global.h && record.where.v == global.v);
	DisposeRgn(away);
	DisposeRgn(around);
}

static int g_handled;
static AEEventClass g_handledClass;
static AEEventID g_handledID;

static OSErr appleEventHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	DescType type;
	Size size;
	SInt32 value = 0;

	g_handled++;
	AEGetAttributePtr(event, keyEventClassAttr, typeType, &type, &g_handledClass, sizeof(g_handledClass), &size);
	AEGetAttributePtr(event, keyEventIDAttr, typeType, &type, &g_handledID, sizeof(g_handledID), &size);
	if (AEGetParamPtr(event, keyDirectObject, typeSInt32, &type, &value, sizeof(value), &size) == noErr && value == 42)
		return errAEWrongDataType;
	return noErr;
}

static OSStatus sendToSelf(AEEventClass cls, AEEventID id, SInt32 value)
{
	SInt32 pid = getpid();
	AEDesc target;
	AppleEvent event;

	AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &target);
	AECreateAppleEvent(cls, id, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	AEPutParamPtr(&event, keyDirectObject, typeSInt32, &value, sizeof(value));
	OSStatus status = AESendMessage(&event, NULL, kAENoReply, kAEDefaultTimeout);
	AEDisposeDesc(&event);
	return status;
}

int AEIdleUPP_check(void);

// The private entry of the Apple Event Manager that hands the program an event as if another process had sent it
extern OSStatus _AEReceiveEvent(const AppleEvent* event);

// An Apple event of the program for itself that comes through the event loop, like one of another process: the way the window
// system's request to close the classic screen reaches the program as the quit Apple event
static OSStatus receiveFromOutside(AEEventClass cls, AEEventID id)
{
	SInt32 pid = getpid();
	AEDesc target;
	AppleEvent event;

	AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &target);
	AECreateAppleEvent(cls, id, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	OSStatus status = _AEReceiveEvent(&event);
	AEDisposeDesc(&event);
	return status;
}

static OSErr g_openResult;

static OSErr openHandler(const AppleEvent* event, AppleEvent* reply, SRefCon refcon)
{
	g_handled++;
	return g_openResult;
}

static void test_apple_events(void)
{
	EventRecord record, again;
	AEEventID id = 'tsti';
	AEEventID openID = kAEOpenApplication;

	CHECK(AEInstallEventHandler('tstc', id, appleEventHandler, 0, false) == noErr);
	CHECK(AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, openHandler, 0, false) == noErr);

	// QUIRK (see AESendMessage): an Apple event a program sends to itself is dispatched during the send, also
	// when it does not wait for the reply; it is not a high-level event
	g_handled = 0;
	CHECK(sendToSelf('tstc', id, 1) == noErr);
	CHECK(g_handled == 1 && g_handledClass == 'tstc' && g_handledID == id);
	CHECK(!EventAvail(highLevelEventMask, &record) || record.message != 'tstc');

	// What another process sends comes as a high-level event: the class is the message and the ID the `where`
	// field. The system sends the open application event to a program that starts. It is not dispatched until the
	// program calls AEProcessAppleEvent().
	g_handled = 0;
	g_openResult = errAEWrongDataType;
	// (the program sleeps without looking at the event, for up to 4 seconds)
	for (int i = 0; i < 80 && !EventAvail(highLevelEventMask, &record); i++)
		WaitNextEvent(mDownMask, &again, 3, NULL);
	CHECK(EventAvail(highLevelEventMask, &record) && record.what == kHighLevelEvent);
	CHECK(record.message == kCoreEventClass && memcmp(&record.where, &openID, sizeof(openID)) == 0);
	CHECK(g_handled == 0);
	CHECK(!WaitNextEvent(everyEvent & ~highLevelEventMask, &again, 0, NULL) || again.what != kHighLevelEvent);
	CHECK(WaitNextEvent(highLevelEventMask, &record, 60, NULL) && record.what == kHighLevelEvent);
	CHECK(record.message == kCoreEventClass && memcmp(&record.where, &openID, sizeof(openID)) == 0);
	CHECK(g_handled == 0);
	CHECK(!EventAvail(highLevelEventMask, &again));

	// The error of the handler is the result, and the event is processed once
	CHECK(AEProcessAppleEvent(&record) == errAEWrongDataType);
	CHECK(g_handled == 1);
	// QUIRK (see AEProcessAppleEvent): without an event waiting, also for a record that is not a high-level
	// event, noOutstandingHLE is the result
	CHECK(AEProcessAppleEvent(&record) == noOutstandingHLE);
	memset(&again, 0, sizeof(again));
	again.what = mouseDown;
	CHECK(AEProcessAppleEvent(&again) == noOutstandingHLE);
	again.what = kHighLevelEvent;
	again.message = 'zzzz';
	CHECK(AEProcessAppleEvent(&again) == noOutstandingHLE);
	CHECK(g_handled == 1);

	// The event that is handed to the program as if from another process waits for the event loop as a high-level
	// event, and runs its handler when the program processes it
	g_handled = 0;
	CHECK(receiveFromOutside('tstc', id) == noErr);
	CHECK(g_handled == 0);
	for (int i = 0; i < 40 && !(EventAvail(highLevelEventMask, &record) && record.message == 'tstc'); i++)
		WaitNextEvent(mDownMask, &again, 3, NULL);
	CHECK(WaitNextEvent(highLevelEventMask, &record, 0, NULL) && record.what == kHighLevelEvent && record.message == 'tstc');
	CHECK(memcmp(&record.where, &id, sizeof(id)) == 0);
	CHECK(g_handled == 0);
	CHECK(AEProcessAppleEvent(&record) == noErr);
	CHECK(g_handled == 1 && g_handledClass == 'tstc' && g_handledID == id);

	CHECK(AEIdleUPP_check());
	AERemoveEventHandler('tstc', id, appleEventHandler, false);
	AERemoveEventHandler(kCoreEventClass, kAEOpenApplication, openHandler, false);
}

static Boolean idleProc(EventRecord* e, SInt32* sleep, void* mouse) { return *sleep == 7; }
static Boolean filterProc(EventRecord* e, SInt32 returnID, AETransactionID t, const AEAddressDesc* s) { return returnID == 9; }

int AEIdleUPP_check(void)
{
	AEIdleUPP idle = NewAEIdleUPP(idleProc);
	AEFilterUPP filter = NewAEFilterUPP(filterProc);
	SInt32 sleep = 7;
	int ok = InvokeAEIdleUPP(NULL, &sleep, NULL, idle) && !InvokeAEFilterUPP(NULL, 8, 0, NULL, filter) && InvokeAEFilterUPP(NULL, 9, 0, NULL, filter);

	DisposeAEIdleUPP(idle);
	DisposeAEFilterUPP(filter);
	return ok;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	// First: the open application event is waiting for the program
	test_apple_events();
	test_time_of_events();
	test_posted_events();
	test_sleep();
	test_mouse();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
