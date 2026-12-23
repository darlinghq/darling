// Copyright (C) 2026 Lubos Dolezel
//
// A movable modal dialog and a sheet are in front of every window of the program, the floating windows too: the dialog belongs
// to the window the user works in, whatever its kind. The program shows a movable modal dialog (kMovableModalWindowClass, title
// "modal-dialog"), then a document window "modal-document" and a floating window "modal-floating" (kFloatingWindowClass), as
// a program does at start-up, checks that the calls succeeded, prints READY, and keeps them for 20 seconds. carbon_modal_parent.sh asks the Wayland
// protocol log whether the dialog was made a child (xdg_toplevel.set_parent) of the floating window;
// carbon_modal_parent_x11.sh asks the X11 window manager whether the dialog is stacked above the floating window.
// Contract: Mac OS X Human Interface Guidelines and the Window Manager reference (window classes kMovableModalWindowClass,
// kSheetWindowClass).
#include <Carbon/Carbon.h>
#include <stdio.h>

static void spin(int n)
{
	for (int i = 0; i < n; i++) {
		EventRef e;
		if (ReceiveNextEvent(0, NULL, 0.05, true, &e) == noErr) {
			SendEventToEventTarget(e, GetEventDispatcherTarget());
			ReleaseEvent(e);
		}
	}
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	Rect r = { 100, 100, 400, 500 }, d = { 150, 150, 300, 450 }, f = { 120, 520, 220, 620 };
	WindowRef w, dialog, palette;
	// the dialog is shown first (as a program does at start-up), then a document window and a floating window over it
	if (CreateNewWindow(kMovableModalWindowClass, kWindowCompositingAttribute | kWindowCloseBoxAttribute | kWindowStandardHandlerAttribute, &d, &dialog) != noErr)
		return 1;
	SetWindowTitleWithCFString(dialog, CFSTR("modal-dialog"));
	ShowWindow(dialog);
	spin(20);
	if (CreateNewWindow(kDocumentWindowClass, kWindowCompositingAttribute | kWindowStandardDocumentAttributes | kWindowStandardHandlerAttribute, &r, &w) != noErr)
		return 1;
	SetWindowTitleWithCFString(w, CFSTR("modal-document"));
	ShowWindow(w);
	spin(20);
	if (CreateNewWindow(kFloatingWindowClass, kWindowCompositingAttribute | kWindowCloseBoxAttribute | kWindowStandardHandlerAttribute, &f, &palette) != noErr)
		return 1;
	SetWindowTitleWithCFString(palette, CFSTR("modal-floating"));
	ShowWindow(palette);
	spin(20);
	printf("READY\n");
	for (int i = 0; i < 400; i++) {
		EventRef e;
		if (ReceiveNextEvent(0, NULL, 0.05, true, &e) == noErr) {
			SendEventToEventTarget(e, GetEventDispatcherTarget());
			ReleaseEvent(e);
		}
	}
	printf("DONE\n");
	return 0;
}
