/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"

static Boolean comparator(EventRef event, void* data)
{
	return event == data;
}

static void timerCallback(EventLoopTimerRef timer, void* data)
{
	(*(unsigned*) data)++;
}

static void idleCallback(EventLoopTimerRef timer, EventLoopIdleTimerMessage message, void* data)
{
	unsigned* messages = data;
	if (message >= kEventLoopIdleTimerStarted && message <= kEventLoopIdleTimerStopped)
		messages[message]++;
}

int main(void)
{
	EventRef original = NULL;
	CHECK(MacCreateEvent(NULL, 'tst1', 42, 2.5, 0, &original) == noErr);
	CHECK(original && GetEventClass(original) == 'tst1');
	for (UInt32 i = 0; i < 80; i++)
		CHECK(SetEventParameter(original, 'ts00' + i, typeUInt32, sizeof(i), &i) == noErr);

	EventRef copy = CopyEventAs(NULL, original, 'tst2', 17);
	CHECK(copy && copy != original && GetEventClass(copy) == 'tst2' && GetEventKind(copy) == 17);
	CHECK(GetEventTime(copy) == GetEventTime(original));
	ReleaseEvent(original);
	for (UInt32 i = 0; i < 80; i++)
	{
		UInt32 value = 0;
		CHECK(GetEventParameter(copy, 'ts00' + i, typeUInt32, NULL, sizeof(value), NULL, &value) == noErr);
		CHECK(value == i);
	}
	EventComparatorUPP compare = NewEventComparatorUPP(comparator);
	CHECK(InvokeEventComparatorUPP(copy, copy, compare));
	CHECK(!InvokeEventComparatorUPP(copy, NULL, compare));
	DisposeEventComparatorUPP(compare);
	ReleaseEvent(copy);

	unsigned timerCalls = 0, messages[4] = { 0 };
	EventLoopTimerUPP timer = NewEventLoopTimerUPP(timerCallback);
	InvokeEventLoopTimerUPP(NULL, &timerCalls, timer);
	CHECK(timerCalls == 1);
	DisposeEventLoopTimerUPP(timer);
	EventLoopIdleTimerUPP idle = NewEventLoopIdleTimerUPP(idleCallback);
	InvokeEventLoopIdleTimerUPP(NULL, kEventLoopIdleTimerStopped, messages, idle);
	CHECK(messages[kEventLoopIdleTimerStopped] == 1);
	EventLoopTimerRef installed = NULL;
	CHECK(InstallEventLoopIdleTimer(GetCurrentEventLoop(), 0.01, 0.02, idle, messages, &installed) == noErr);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.10, false);
	CHECK(messages[kEventLoopIdleTimerStarted] >= 1);
	CHECK(RemoveEventLoopTimer(installed) == noErr);
	DisposeEventLoopIdleTimerUPP(idle);

	Rect bounds = { 0, 0, 70, 90 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowCompositingAttribute, &bounds, &window) == noErr);
	CHECK(InstallStandardEventHandler(GetWindowEventTarget(window)) == noErr);
	DisposeWindow(window);
	return 0;
}
