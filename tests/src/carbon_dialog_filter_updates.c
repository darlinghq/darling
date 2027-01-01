// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// The update events that ModalDialog() gives an event filter function (Inside Macintosh: Macintosh Toolbox Essentials, Dialog Manager, "Writing an
// Event Filter Function for Alert and Modal Dialog Boxes"): those of the dialog, and those of the program's windows behind it, which the function is to
// update. What the checks marked "observed" expect is what Mac OS X 10.14.4 (i386) does. Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kLeaveIt, kUpdateIt, kUpdateItAndEnd };
enum { kFrameItem = 1, kEndItem = 7, kUpdatedItem = 5 };

static WindowRef g_behind, g_standard;
static DialogRef g_dialog;
static int g_mode, g_phase;
static UInt32 g_start;
static int g_updatesBehind[2], g_updatesOfDialog[2], g_otherUpdates, g_handlerCalls, g_handlerCallsLate, g_itemsDrawn;
static Boolean g_dialogDirty[2];

static Boolean needsUpdate(WindowRef window)
{
	RgnHandle region = NewRgn();
	Boolean needs;

	GetWindowRegion(window, kWindowUpdateRgn, region);
	needs = !EmptyRgn(region);
	DisposeRgn(region);
	return needs;
}

static void update(WindowRef window)
{
	SetPortWindowPort(window);
	BeginUpdate(window);
	EndUpdate(window);
}

static Boolean filter(DialogRef dialog, EventRecord* event, DialogItemIndex* itemHit)
{
	if (event->what == updateEvt)
	{
		WindowRef window = (WindowRef) event->message;

		if (window == g_behind)
		{
			g_updatesBehind[g_phase]++;
			if (g_mode != kLeaveIt)
				update(window);
			if (g_mode == kUpdateItAndEnd)
			{
				*itemHit = kUpdatedItem;
				return true;
			}
		}
		else if (window == GetDialogWindow(dialog))
		{
			g_dialogDirty[g_phase] = needsUpdate(window);
			g_updatesOfDialog[g_phase]++;
		}
		else
			g_otherUpdates++;
	}
	if (event->what != nullEvent)
		return false;

	UInt32 ticks = TickCount() - g_start;

	if (g_phase == 0 && ticks > 60)
	{
		Rect part = { 0, 0, 50, 50 };

		// The dialog was updated after the filter function said that it did not handle the event
		CHECK(!needsUpdate(GetDialogWindow(dialog)));
		CHECK(needsUpdate(g_behind) == (g_mode == kLeaveIt));	// observed: the Dialog Manager does not make it valid
		g_phase = 1;
		InvalWindowRect(g_behind, &part);
		InvalWindowRect(g_standard, &part);
		InvalWindowRect(GetDialogWindow(dialog), &part);
	}
	else if (g_phase == 1 && ticks > 120)
	{
		*itemHit = kEndItem;
		return true;
	}
	return false;
}

static void drawItem(DialogRef dialog, DialogItemIndex item)
{
	g_itemsDrawn++;
}

static OSStatus updateHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	g_handlerCalls++;
	if (g_updatesBehind[g_phase] > 0)
		g_handlerCallsLate++;
	return eventNotHandledErr;
}

// The number of update events that WaitNextEvent() gives for the window in half a second, each answered with an update
static int updatesFromEventManager(WindowRef window)
{
	UInt32 start = TickCount();
	EventRecord event;
	int count = 0;

	while (TickCount() - start < 30)
	{
		if (!WaitNextEvent(everyEvent, &event, 3, NULL) || event.what != updateEvt)
			continue;
		if ((WindowRef) event.message == window)
			count++;
		update((WindowRef) event.message);
	}
	return count;
}

static void run(int mode)
{
	const Rect behindBounds = { 60, 20, 200, 220 }, standardBounds = { 60, 240, 200, 440 }, dialogBounds = { 220, 100, 360, 400 };
	const Rect item = { 10, 10, 60, 100 };
	const EventTypeSpec updates = { kEventClassWindow, kEventWindowUpdate };
	// the count less one, then a user item: its handle, its rectangle, its type and the length of its data
	Handle items = NewHandleClear(2 + 4 + 8 + 2);
	DialogItemIndex hit = 0;
	const int phases = mode == kUpdateItAndEnd ? 1 : 2;

	g_mode = mode;
	g_phase = 0;
	g_otherUpdates = g_handlerCalls = g_handlerCallsLate = g_itemsDrawn = 0;
	for (int i = 0; i < 2; i++)
		g_updatesBehind[i] = g_updatesOfDialog[i] = g_dialogDirty[i] = 0;

	g_behind = NewCWindow(NULL, &behindBounds, (ConstStr255Param) "\006Behind", true, documentProc, (WindowRef) -1, true, 0);
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &standardBounds, &g_standard) == noErr);
	ShowWindow(g_standard);
	InstallWindowEventHandler(g_behind, NewEventHandlerUPP(updateHandler), 1, &updates, NULL, NULL);
	g_dialog = NewDialog(NULL, &dialogBounds, (ConstStr255Param) "\006Dialog", true, dBoxProc, (WindowRef) -1, false, 0, items);
	CHECK(g_behind && g_standard && g_dialog);
	if (!g_behind || !g_standard || !g_dialog)
		return;
	SetDialogItem(g_dialog, kFrameItem, kUserDialogItem, (Handle) NewUserItemUPP(drawItem), &item);

	g_start = TickCount();
	ModalDialog(NewModalFilterUPP(filter), &hit);
	CHECK(hit == (mode == kUpdateItAndEnd ? kUpdatedItem : kEndItem));
	for (int i = 0; i < phases; i++)
	{
		CHECK(g_updatesBehind[i] == 1);
		CHECK(mode == kUpdateItAndEnd || (g_updatesOfDialog[i] == 1 && g_dialogDirty[i]));
	}
	CHECK(mode == kUpdateItAndEnd || g_itemsDrawn == 2);
	CHECK(g_otherUpdates == 0);								// observed: a window with the standard handler is not the function's
	CHECK(g_handlerCalls >= phases && g_handlerCallsLate == 0);	// observed: the handlers of a window come first

	// Update events come for a window until the program updated it (Macintosh Toolbox Essentials, Window Manager, "BeginUpdate"), also when
	// they were left alone while the dialog ran. (10.14.4 does not ask again, and leaves the window as it is.)
	CHECK(updatesFromEventManager(g_behind) == (mode == kLeaveIt));
	CHECK(!needsUpdate(g_behind));

	DisposeDialog(g_dialog);
	DisposeWindow(g_standard);
	DisposeWindow(g_behind);
}

int main(void)
{
	EventRecord event;

	for (int i = 0; i < 10; i++)
		WaitNextEvent(everyEvent, &event, 2, NULL);
	for (int mode = kLeaveIt; mode <= kUpdateItAndEnd; mode++)
		run(mode);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
