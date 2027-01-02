// Copyright (C) 2026 Lubos Dolezel
//
// The floating windows of a program are in front of its document windows, also for a program that makes its windows with
// the classic Window Manager and shows a floating window (a tool bar) before any document. The program shows a floating
// window "floating-tools", then the documents "floating-first" and "floating-second", all made with NewCWindow(), prints
// READY, and keeps them for 20 seconds. NewCWindow() is a 32-bit call, so it is an i386 program. carbon_floating_over_documents.sh asks the Wayland protocol log and sway how they
// are related and stacked, carbon_floating_over_documents_x11.sh asks the X11 window manager.
// Contract: Mac OS X Human Interface Guidelines and the Window Manager reference (window class kFloatingWindowClass:
// floating windows are above document windows).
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
	static const struct {
		const unsigned char *title;
		Rect bounds;
		short procID;
	} windows[] = {
		{ "\016floating-tools", { 60, 60, 110, 460 }, floatProc },
		{ "\016floating-first", { 160, 60, 460, 460 }, documentProc },
		{ "\017floating-second", { 200, 120, 500, 520 }, documentProc },
	};

	WindowRef window = NULL;
	for (int i = 0; i < 3; i++) {
		window = NewCWindow(NULL, &windows[i].bounds, windows[i].title, true, windows[i].procID, (WindowRef) -1, true, 0);
		if (window == NULL) {
			printf("FAIL: NewCWindow %d\n", i);
			return 1;
		}
		spin(20);
	}
	// The floating window does not become the active one, and the document shown last is that
	if (ActiveNonFloatingWindow() != window || !IsWindowActive(window)) {
		printf("FAIL: the second document is not the active window\n");
		return 1;
	}
	printf("READY\n");
	spin(400);
	printf("DONE\n");
	return 0;
}
