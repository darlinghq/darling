// Copyright (C) 2026 Lubos Dolezel
//
// A dialog whose item list is empty: the count of a 'DITL' is the number of items minus one, so a list of the two bytes 0xFFFF holds no
// items, and NewDialog and GetNewDialog make a dialog with no items (the window of such a dialog is used as a plain window by programs).
// Contract: Macintosh Toolbox Essentials, "Dialog Manager": the item list resource. Needs a window system (X11 or Wayland). The classic
// Dialog Manager is 32-bit only.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the classic Dialog Manager is 32-bit only)\n");
	return 0;
}
#else
static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	Handle items = NewHandle(2);
	DialogRef dialog;

	(*items)[0] = (char) 0xFF;
	(*items)[1] = (char) 0xFF;
	dialog = NewDialog(NULL, &bounds, "\pEmpty", false, documentProc, (WindowRef) -1, false, 0, items);
	CHECK(dialog != NULL);
	if (dialog) {
		CHECK(CountDITL(dialog) == 0);
		CHECK(GetDialogWindow(dialog) != NULL);
		DisposeDialog(dialog);
	}
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
