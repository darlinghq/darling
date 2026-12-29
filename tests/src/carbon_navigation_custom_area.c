// Copyright (C) 2026 Lubos Dolezel
//
// Navigation Services: the custom area of a Save dialog. The program asks for its size (kNavCBCustomize), adds a
// dialog item list and a pop-up menu at kNavCBStart and looks at the controls the dialog gives it; a harness
// (carbon_dialog_user.py, keys: Return) accepts the dialog. Values that come from black-box observation of macOS
// 10.14.4 i386: kNavCBCustomize is sent until the size is left alone, then kNavCBAdjustRect, then kNavCBStart;
// kNavCtlGetFirstControlID gives 0 (the number of items before the program one) and NavDialogGetWindow the window
// of the callback record.
//
//   carbon_navigation_custom_area
//
// Lines the harness reads: DIALOG_READY 1, PASS carbon_navigation_custom_area / FAIL ...
// 32-bit only; needs a window system.
#include <Carbon/Carbon.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_navigation_custom_area (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_events[16], g_eventCount;

static void on_alarm(int sig)
{
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(1);
}

static void navEvent(NavEventCallbackMessage message, NavCBRecPtr parameters, void* userData)
{
	if (message != kNavCBEvent && g_eventCount < 16)
		g_events[g_eventCount++] = (int) message;
	if (message == kNavCBCustomize && parameters->customRect.right == 0)
	{
		parameters->customRect.right = 300;
		parameters->customRect.bottom = 60;
	}
	if (message == kNavCBStart)
	{
		// one static text item, as a dialog item list in memory
		struct { short count; long handle; Rect box; UInt8 type, length; char text[4]; } __attribute__((packed)) list =
			{ 0, 0, { 10, 10, 26, 110 }, kStaticTextDialogItem, 4, { "T" "ype" } };
		Handle items = NewHandle(sizeof(list));
		UInt16 first = 999;
		DialogRef dialog;
		ControlRef text = NULL, popup = NULL;
		MenuRef menu = NULL;
		Rect box = { 30, 10, 50, 150 }, bounds;
		CFStringRef string = NULL;

		memcpy(*items, &list, sizeof(list));
		CHECK(parameters->window != NULL && NavDialogGetWindow(parameters->context) == parameters->window);
		CHECK(NavCustomControl(parameters->context, kNavCtlAddControlList, items) == noErr);
		CHECK(NavCustomControl(parameters->context, kNavCtlGetFirstControlID, &first) == noErr && first == 0);
		dialog = GetDialogFromWindow(parameters->window);
		CHECK(dialog != NULL && CountDITL(dialog) == 1);
		CHECK(GetDialogItemAsControl(dialog, first + 1, &text) == noErr && text);
		GetControlBounds(text, &bounds);
		CHECK(bounds.top == 10 && bounds.left == 10);
		CHECK(CreateNewMenu(200, 0, &menu) == noErr);
		AppendMenuItemTextWithCFString(menu, CFSTR("PICT"), 0, 0, NULL);
		AppendMenuItemTextWithCFString(menu, CFSTR("JPEG"), 0, 0, NULL);
		CHECK(CreatePopupButtonControl(parameters->window, &box, NULL, -12345, false, 0, 0, 0, &popup) == noErr);
		SetControlPopupMenuHandle(popup, menu);
		SetControlMaximum(popup, 2);
		SetControlValue(popup, 2);
		CHECK(NavCustomControl(parameters->context, kNavCtlAddControl, popup) == noErr);
		CHECK(GetControlValue(popup) == 2);
		printf("DIALOG_READY 1\n");
		fflush(stdout);
	}
}

int main(void)
{
	NavDialogCreationOptions options;
	NavDialogRef dialog = NULL;

	signal(SIGALRM, on_alarm);
	alarm(60);
	NavGetDefaultDialogCreationOptions(&options);
	options.modality = kWindowModalityAppModal;
	options.saveFileName = CFSTR("Untitled");
	CHECK(NavCreatePutFileDialog(&options, 'TEXT', 'ttxt', NewNavEventUPP(navEvent), NULL, &dialog) == noErr);
	CHECK(NavDialogGetWindow(dialog) == NULL);
	CHECK(NavDialogRun(dialog) == noErr);
	CHECK(NavDialogGetUserAction(dialog) == kNavUserActionSaveAs);
	CHECK(g_eventCount == 6 && g_events[0] == kNavCBCustomize && g_events[1] == kNavCBCustomize
		&& g_events[2] == kNavCBAdjustRect && g_events[3] == kNavCBStart && g_events[4] == kNavCBUserAction
		&& g_events[5] == kNavCBTerminate);
	NavDialogDispose(dialog);
	printf(g_failures ? "FAIL carbon_navigation_custom_area\n" : "PASS carbon_navigation_custom_area\n");
	return g_failures != 0;
}

#endif
