// Copyright (C) 2026 Lubos Dolezel
//
// The window path calls of the Window Manager: which clicks ask for the path menu, and the default menu
// of a window that has no file (Window Manager Reference).
#include <Carbon/Carbon.h>
#include <stdio.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	Rect bounds = { 200, 200, 400, 500 };
	WindowRef window = NULL;
	EventRecord event = { mouseDown, 0, 0, { 190, 350 }, cmdKey };
	SInt32 result = 1234;

	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &window) == noErr);
	ShowWindow(window);
	CHECK(IsWindowPathSelectClick(window, &event));
	event.modifiers = 0;
	CHECK(!IsWindowPathSelectClick(window, &event));
	event.modifiers = cmdKey;
	event.where.v = 300;
	CHECK(!IsWindowPathSelectClick(window, &event));
	event.where.v = 190;
	event.what = keyDown;
	CHECK(!IsWindowPathSelectClick(window, &event));
	CHECK(!IsWindowPathSelectClick(NULL, &event));
	CHECK(WindowPathSelect(window, NULL, &result) == errWindowDoesNotHaveProxy && result == 0);
	CHECK(WindowPathSelect(NULL, NULL, NULL) == errInvalidWindowPtr);
	DisposeWindow(window);
	printf(g_failures ? "FAIL carbon_window_path\n" : "PASS carbon_window_path\n");
	return g_failures != 0;
}
