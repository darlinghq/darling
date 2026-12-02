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

static void test_posted_events(void)
{
	EventRecord record;

	FlushEvents(everyEvent, 0);
	// The program became the front application: its resume event is not of interest here
	while (GetNextEvent(osMask | activMask | updateMask, &record))
		;
	SetEventMask(everyEvent);
	// Nothing is waiting: a null event, with the time, the mouse and the modifiers filled in
	memset(&record, 0xFF, sizeof(record));
	CHECK(!WaitNextEvent(everyEvent, &record, 0, NULL));
	CHECK(record.what == nullEvent);
	CHECK(record.when != 0 && record.when != 0xFFFFFFFF);
	CHECK(!GetNextEvent(everyEvent, &record) && record.what == nullEvent);
	CHECK(!EventAvail(everyEvent, &record) && record.what == nullEvent);

	// An event that was posted comes back the way it was posted: the message is the program's, the mouse and
	// the modifiers are those of the moment of the post
	CHECK(PostEvent(keyDown, 0x0000614D) == noErr);
	CHECK(PostEvent(keyUp, 0x0000614D) == noErr);
	CHECK(PostEvent(autoKey, 0x00000042) == noErr);
	CHECK(PostEvent(mouseDown, 0) == noErr);

	// EventAvail() does not take the event
	CHECK(EventAvail(keyDownMask, &record) && record.what == keyDown && record.message == 0x614D);
	CHECK(EventAvail(keyDownMask, &record) && record.what == keyDown);
	CHECK(EventAvail(everyEvent, &record) && record.what == keyDown);

	// The mask picks the kinds; the others stay in the queue, in order
	CHECK(WaitNextEvent(autoKeyMask, &record, 0, NULL) && record.what == autoKey && record.message == 0x42);
	CHECK(!WaitNextEvent(autoKeyMask, &record, 0, NULL) && record.what == nullEvent);
	CHECK(GetNextEvent(everyEvent, &record) && record.what == keyDown && record.message == 0x614D);
	CHECK(GetNextEvent(keyUpMask | mDownMask, &record) && record.what == keyUp);
	CHECK(GetNextEvent(keyUpMask | mDownMask, &record) && record.what == mouseDown);
	CHECK(!GetNextEvent(everyEvent, &record));

	// FlushEvents() removes the kinds of the first mask, up to an event of the second one
	PostEvent(keyDown, 1);
	PostEvent(mouseDown, 2);
	PostEvent(keyDown, 3);
	FlushEvents(keyDownMask, mDownMask);
	CHECK(GetNextEvent(everyEvent, &record) && record.what == mouseDown && record.message == 2);
	CHECK(GetNextEvent(everyEvent, &record) && record.what == keyDown && record.message == 3);
	PostEvent(keyDown, 4);
	PostEvent(mouseDown, 5);
	FlushEvents(everyEvent, 0);
	CHECK(!GetNextEvent(everyEvent, &record));

	// Only the kinds of the system event mask can be posted
	CHECK(PostEvent(updateEvt, 0) == evtNotEnb);
	CHECK(PostEvent(osEvt, 0) == evtNotEnb);
	SetEventMask(everyEvent & ~keyDownMask);
	CHECK(PostEvent(keyDown, 7) == evtNotEnb);
	CHECK(PostEvent(mouseUp, 7) == noErr);
	SetEventMask(everyEvent);
	CHECK(PostEvent(keyDown, 7) == noErr);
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
	PostEvent(keyDown, 9);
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
	CHECK(!StillDown() || Button());
	// The state of the buttons: nothing is pressed
	CHECK(!Button());
	CHECK(!StillDown());
	FlushEvents(everyEvent, 0);
	CHECK(!WaitMouseUp());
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

static void test_apple_events(void)
{
	EventRecord record;
	AEEventID id = 'tsti';

	CHECK(AEInstallEventHandler('tstc', id, appleEventHandler, 0, false) == noErr);

	// An Apple event a program sends to itself without waiting for the answer comes as a high-level event:
	// the event class is the message and the ID the `where` field, and it is not dispatched until the program
	// calls AEProcessAppleEvent()
	g_handled = 0;
	CHECK(sendToSelf('tstc', id, 1) == noErr);
	CHECK(!WaitNextEvent(everyEvent & ~highLevelEventMask, &record, 0, NULL));
	CHECK(g_handled == 0);
	CHECK(EventAvail(highLevelEventMask, &record) && record.what == kHighLevelEvent);
	CHECK(record.message == 'tstc' && memcmp(&record.where, &id, sizeof(id)) == 0);
	CHECK(g_handled == 0);
	CHECK(WaitNextEvent(highLevelEventMask, &record, 60, NULL) && record.what == kHighLevelEvent);
	CHECK(record.message == 'tstc' && memcmp(&record.where, &id, sizeof(id)) == 0);
	CHECK(g_handled == 0);
	CHECK(AEProcessAppleEvent(&record) == noErr);
	CHECK(g_handled == 1 && g_handledClass == 'tstc' && g_handledID == id);

	// The error of the handler is the result, and the event is processed once
	CHECK(sendToSelf('tstc', id, 42) == noErr);
	CHECK(WaitNextEvent(highLevelEventMask, &record, 60, NULL));
	CHECK(AEProcessAppleEvent(&record) == errAEWrongDataType);
	CHECK(AEProcessAppleEvent(&record) == errAEEventNotHandled);
	CHECK(g_handled == 2);

	// An event with no handler comes back as not handled
	CHECK(sendToSelf('tstc', 'none', 1) == noErr);
	CHECK(WaitNextEvent(highLevelEventMask, &record, 60, NULL));
	CHECK(AEProcessAppleEvent(&record) == errAEEventNotHandled);

	// Events come in the order they were sent
	CHECK(sendToSelf('tstc', id, 1) == noErr);
	CHECK(sendToSelf('tstc', 'none', 1) == noErr);
	CHECK(WaitNextEvent(highLevelEventMask, &record, 60, NULL) && memcmp(&record.where, &id, sizeof(id)) == 0);
	AEEventID second = 'none';
	EventRecord next;
	CHECK(WaitNextEvent(highLevelEventMask, &next, 60, NULL) && memcmp(&next.where, &second, sizeof(second)) == 0);
	CHECK(AEProcessAppleEvent(&next) == errAEEventNotHandled);
	CHECK(AEProcessAppleEvent(&record) == noErr);

	// What is not a high-level event is not an Apple event
	memset(&record, 0, sizeof(record));
	record.what = mouseDown;
	CHECK(AEProcessAppleEvent(&record) == errAENotAppleEvent);
	CHECK(AEProcessAppleEvent(NULL) == paramErr);

	CHECK(AEIdleUPP_check());
	AERemoveEventHandler('tstc', id, appleEventHandler, false);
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
	test_posted_events();
	test_sleep();
	test_mouse();
	test_apple_events();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
