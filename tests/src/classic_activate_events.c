// Copyright (C) 2026 Lubos Dolezel
//
// Guest test (i386): a program that selects windows before it asks for events gets at most one activate or deactivate
// event for each of them, the latest one. The expected sequences were observed on macOS 26.7.3 (black box, with
// CreateNewWindow() windows). Classic windows are used here: their activation does not depend on when the window
// manager reports the input focus.
// Build: clang -arch i386 classic_activate_events.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static WindowRef windows[3];
static int failures;

static int number(long message)
{
	for (int i = 0; i < 3; i++)
		if ((long) windows[i] == message)
			return i + 1;
	return 0;
}

// Reads all events and compares the activate events with the expected ones: "+2" is the activation of the second window
static void expect(const char* step, const char* expected)
{
	EventRecord event;
	char got[200] = "";
	int quiet = 0;

	while (quiet < 10)
	{
		if (!WaitNextEvent(everyEvent, &event, 3, NULL))
		{
			quiet++;
			continue;
		}
		if (event.what == activateEvt && number(event.message) && strlen(got) < sizeof(got) - 8)
			snprintf(got + strlen(got), 8, "%s%c%d", got[0] ? " " : "", (event.modifiers & activeFlag) ? '+' : '-',
				number(event.message));
	}
	if (strcmp(got, expected))
	{
		printf("FAIL %s: got \"%s\", expected \"%s\"\n", step, got, expected);
		failures++;
	}
}

static void run(void)
{
	for (int i = 0; i < 3; i++)
	{
		Rect bounds = { 100 + 60 * i, 100 + 60 * i, 250 + 60 * i, 350 + 60 * i };

		windows[i] = NewCWindow(NULL, &bounds, "\pw", false, documentProc, (WindowRef) -1, false, 0);
		if (!windows[i])
		{
			printf("FAIL no window\n");
			failures++;
			return;
		}
		ShowWindow(windows[i]);
		SelectWindow(windows[i]);
	}
	expect("three windows shown", "-1 -2 +3");
	SelectWindow(windows[0]);
	expect("select 1", "-3 +1");
	SelectWindow(windows[1]);
	SelectWindow(windows[2]);
	expect("select 2, 3", "-1 -2 +3");
	SelectWindow(windows[0]);
	SelectWindow(windows[2]);
	expect("select 1 and the active one again", "-1 +3");
	SelectWindow(windows[1]);
	SelectWindow(windows[0]);
	SelectWindow(windows[1]);
	expect("select 2, 1, 2", "-3 -1 +2");

}

int main(void)
{
	ProcessSerialNumber process = { 0, kCurrentProcess };

	TransformProcessType(&process, kProcessTransformToForegroundApplication);
	SetFrontProcess(&process);
	run();
	printf("%s classic_activate_events\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
