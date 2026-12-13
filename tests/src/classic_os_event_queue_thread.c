// Copyright (C) 2026 Lubos Dolezel
//
// The Operating System event queue of the classic Event Manager belongs to the application, not to a thread: a thread other
// than the main one (a Time Manager task of a PowerPC program runs on one) that asks for the events of that queue, as GetOSEvent()
// and OSEventAvail() do, sees the events the main thread's queue holds, takes only those of the mask it names, and leaves the
// others alone. HIToolbox's _HIClassicOSEvent(mask, record, remove) is what both calls are served with (remove is GetOSEvent()).
// Contract: Inside Macintosh: Macintosh Toolbox Essentials, "Event Manager" (the Operating System event queue, GetOSEvent,
// OSEventAvail, PostEvent). Needs a window system.
#include <Carbon/Carbon.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

extern Boolean _HIClassicOSEvent(EventMask eventMask, EventRecord* theEvent, Boolean remove);

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void drain(void)
{
	EventRecord record;

	while (WaitNextEvent(everyEvent, &record, 5, NULL))
		;
}

// What the other thread saw, reported to the main thread
static struct
{
	Boolean wrongKind, peek, peekAgain, take, takeAgain;
	EventRecord peekRecord, takeRecord;
} g_seen;

static void* poll_thread(void* arg)
{
	EventRecord record;

	// the queue holds a key down: a mask of other kinds does not take it
	g_seen.wrongKind = _HIClassicOSEvent(mDownMask | mUpMask, &record, false);
	g_seen.peek = _HIClassicOSEvent(keyDownMask, &g_seen.peekRecord, false);
	g_seen.peekAgain = _HIClassicOSEvent(keyDownMask, &record, false);
	g_seen.take = _HIClassicOSEvent(keyDownMask, &g_seen.takeRecord, true);
	g_seen.takeAgain = _HIClassicOSEvent(keyDownMask, &record, true);
	return NULL;
}

int main(void)
{
	EventRecord record;
	pthread_t thread;

	// the events of the queue that a classic program sees are those for its classic windows
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1a", true, documentProc, (WindowRef) -1, true, 0);
	CHECK(window != NULL);
	SelectWindow(window);
	drain();
	CHECK(PostEvent(keyDown, 0x00000061) == noErr);

	CHECK(pthread_create(&thread, NULL, poll_thread, NULL) == 0);
	pthread_join(thread, NULL);
	CHECK(!g_seen.wrongKind);
	CHECK(g_seen.peek && g_seen.peekRecord.what == keyDown && g_seen.peekRecord.message == 0x61);
	CHECK(g_seen.peekAgain); // asking without removing leaves the event
	CHECK(g_seen.take && g_seen.takeRecord.what == keyDown && g_seen.takeRecord.message == 0x61);
	CHECK(!g_seen.takeAgain); // taking it removed it

	// the main thread asks the same way and is served from the same queue
	CHECK(PostEvent(mouseDown, 0) == noErr);
	CHECK(_HIClassicOSEvent(mDownMask, &record, false) && record.what == mouseDown);
	CHECK(_HIClassicOSEvent(mDownMask, &record, true) && record.what == mouseDown);
	CHECK(!_HIClassicOSEvent(mDownMask, &record, true));
	drain();

	printf(g_failures ? "FAILED %d checks\n" : "PASS classic_os_event_queue_thread\n", g_failures);
	return g_failures != 0;
}
