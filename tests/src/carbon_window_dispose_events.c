// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Lubos Dolezel
//
// A program without an autorelease pool of its own that makes windows, draws into them, takes its events and disposes of
// them does not keep their pictures: the memory it holds does not grow by a window's pixels (400 x 300 x 4 bytes) for each.
// Needs a window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <mach/mach.h>
#include <stdio.h>
#include <stdlib.h>

enum { WARM_UP = 20, MEASURED = 60, LIMIT = 12 * 1024 * 1024 };

static long long resident_memory(void)
{
	struct mach_task_basic_info info;
	mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;

	if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t) &info, &count) != KERN_SUCCESS)
		return -1;
	return (long long) info.resident_size;
}

static void events(UInt32 ticks)
{
	EventRecord event;
	UInt32 end = TickCount() + ticks;

	do
		WaitNextEvent(everyEvent, &event, 1, NULL);
	while (TickCount() < end);
}

static void one_window(void)
{
	Rect bounds = { 100, 100, 400, 500 }, part = { 10, 10, 200, 300 };
	WindowRef window = NULL;

	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &window) != noErr)
	{
		printf("FAIL: no window\n");
		exit(1);
	}
	ShowWindow(window);
	SetPortWindowPort(window);
	PaintRect(&part);
	QDFlushPortBuffer(GetWindowPort(window), NULL);
	events(4);
	DisposeWindow(window);
	events(4);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP: no window system\n");
		return 77;
	}
	for (int i = 0; i < WARM_UP; i++)
		one_window();
	const long long before = resident_memory();
	for (int i = 0; i < MEASURED; i++)
		one_window();
	events(60);
	const long long growth = resident_memory() - before;

	printf("%lld KB for %d windows\n", growth / 1024, (int) MEASURED);
	if (before < 0 || growth > LIMIT)
	{
		printf("FAIL: carbon_window_dispose_events\n");
		return 1;
	}
	printf("PASS: carbon_window_dispose_events\n");
	return 0;
}
