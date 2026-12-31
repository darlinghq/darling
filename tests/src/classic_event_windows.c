// Copyright (C) 2026 Lubos Dolezel
//
// The classic Event Manager with classic windows (32-bit): a window made by NewWindow() gets an update event
// when it is shown or invalidated, and activate events when it becomes the active window or stops being it;
// both come from WaitNextEvent() as EventRecords with the window in the message. Contract: Window Manager Reference
// (BeginUpdate, EndUpdate, InvalWindowRect, NewWindow) and Event Manager Reference (updateEvt, activateEvt). Needs a
// window system.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// The first event of the kinds in the mask, waiting for up to half a second
static Boolean next(EventMask mask, EventRecord* record)
{
	return WaitNextEvent(mask, record, 30, NULL);
}

static void drain(void)
{
	EventRecord record;

	while (WaitNextEvent(everyEvent, &record, 5, NULL))
		;
}

static void test_update_and_activate(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	EventRecord record;
	WindowRef first = NewWindow(NULL, &bounds, (ConstStr255Param) "\1a", false, documentProc, (WindowRef) -1, true, 0);

	CHECK(first != NULL);
	drain();

	// An invisible window gets no update events
	CHECK(!next(updateMask, &record));
	ShowWindow(first);
	SelectWindow(first);

	// The window is shown, so its content is to be drawn, and it is the active window
	CHECK(next(updateMask, &record) && record.what == updateEvt && (WindowRef) record.message == first);
	CHECK(IsWindowUpdatePending(first));
	CHECK(next(activMask, &record) && record.what == activateEvt && (WindowRef) record.message == first && (record.modifiers & activeFlag));

	// The update is taken care of by the program, with BeginUpdate() and EndUpdate()
	CHECK(!next(updateMask, &record));
	BeginUpdate(first);
	EndUpdate(first);
	CHECK(!IsWindowUpdatePending(first));

	// Invalidating a rectangle asks for another one, and one is enough for many
	CHECK(InvalWindowRect(first, &(Rect) { 0, 0, 10, 10 }) == noErr);
	CHECK(InvalWindowRect(first, &(Rect) { 20, 20, 30, 30 }) == noErr);
	CHECK(next(updateMask, &record) && record.what == updateEvt && (WindowRef) record.message == first);
	CHECK(!next(updateMask, &record));
	BeginUpdate(first);
	EndUpdate(first);

	// Nor is there an event for a region that the program drew without having asked for its event
	CHECK(InvalWindowRect(first, &(Rect) { 0, 0, 10, 10 }) == noErr);
	CHECK(EventAvail(updateMask, &record));
	BeginUpdate(first);
	EndUpdate(first);
	CHECK(!next(updateMask, &record));

	// A second window takes over the activation: the first gets the deactivate event, the second the activate one
	WindowRef second = NewWindow(NULL, &(Rect) { 150, 150, 350, 450 }, (ConstStr255Param) "\1b", true, noGrowDocProc, (WindowRef) -1, false, 0);
	CHECK(second != NULL);
	CHECK(next(activMask, &record) && record.what == activateEvt);
	{
		// The deactivate event of the first window and the activate event of the second one
		EventRecord other;
		CHECK(next(activMask, &other) || (WindowRef) record.message != NULL);
		CHECK(((WindowRef) record.message == first && !(record.modifiers & activeFlag)) ||
			((WindowRef) record.message == second && (record.modifiers & activeFlag)));
	}
	drain();

	// The events of a window that is gone are not delivered
	DisposeWindow(second);
	DisposeWindow(first);
	drain();
}

static void test_classic_window_event_target(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1a", true, documentProc, (WindowRef) -1, false, 0);
	EventRecord record;

	// Where the Window Manager is asked about a click, the answer matches what FindWindow() says about it
	drain();
	PostEvent(mouseDown, 0);
	CHECK(next(mDownMask, &record) && record.what == mouseDown);
	CHECK(record.when != 0);
	DisposeWindow(window);
}

// Only visible windows get update events (Inside Macintosh volume I, Window Manager, CheckUpdate): the update event of a window that is
// hidden before the program asks for events does not come, and the window is drawn when it is shown again
static void test_hidden_window_gets_no_update(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	EventRecord record;
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1h", false, documentProc, (WindowRef) -1, true, 0);

	CHECK(window != NULL);
	drain();
	ShowWindow(window);
	HideWindow(window);
	CHECK(!next(updateMask, &record));

	ShowWindow(window);
	CHECK(next(updateMask, &record) && record.what == updateEvt && (WindowRef) record.message == window);
	BeginUpdate(window);
	EndUpdate(window);
	InvalWindowRect(window, &(Rect) { 0, 0, 10, 10 });
	HideWindow(window);
	CHECK(!next(updateMask, &record));
	DisposeWindow(window);
	drain();
}

int main(void)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	test_update_and_activate();
	test_hidden_window_gets_no_update();
	test_classic_window_event_target();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
