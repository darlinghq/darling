// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures, made, closed;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static void definition(short message, Boolean selected, Rect* rect, Cell cell, short offset, short length, ListHandle list)
{
	if (message == lInitMsg)
		made++;
	else if (message == lCloseMsg)
		closed++;
}

int main(void)
{
	const Rect bounds = { 50, 50, 210, 280 }, box = { 10, 10, 110, 150 };
	const ListBounds cells = { 0, 0, 2, 1 };
	WindowRef window = NULL;
	ListDefUPP upp = NewListDefUPP(definition);
	ListDefSpec spec = { kListDefUserProcType, { upp } };

	CHECK(RegisterListDefinition(12001, NULL) != noErr);
	CHECK(RegisterListDefinition(12001, &spec) == noErr);
	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr);
	if (window)
	{
		ListHandle list = LNew(&box, &cells, (Point) { 16, 95 }, 12001, window, false, false, false, false);

		CHECK(list && made == 1);
		if (list)
			LDispose(list);
		CHECK(closed == 1);
		DisposeWindow(window);
	}
	DisposeListDefUPP(upp);
	if (!failures)
		puts("PASS carbon_cb_lists");
	return failures != 0;
}
