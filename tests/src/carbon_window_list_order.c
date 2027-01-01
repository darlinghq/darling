// Copyright (C) 2026 Lubos Dolezel
//
// The windows of a program are stacked on the screen as the Window Manager's window list has them: SelectWindow and
// BringToFront put a window in front, also in front of the first window the program showed, SendBehind puts it behind
// (Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager"). The program only goes through the stages and names the
// color the screen has to show where the two windows overlap; tests/carbon-window-list-order.sh looks at the screen.
// i386 only (NewWindow); needs a window system.

#include <Carbon/Carbon.h>
#include <stdio.h>

#ifndef __LP64__
static WindowRef windows[3];
static const RGBColor colors[3] = {{0xffff, 0, 0}, {0, 0xffff, 0}, {0, 0, 0xffff}};

static void paint(void)
{
	for (int i = 0; i < 3; i++) {
		Rect r;
		if (!windows[i])
			continue;
		SetPortWindowPort(windows[i]);
		GetPortBounds(GetWindowPort(windows[i]), &r);
		RGBForeColor(&colors[i]);
		PaintRect(&r);
		QDFlushPortBuffer(GetWindowPort(windows[i]), NULL);
	}
}

static void hold(const char* stage, const char* color)
{
	printf("STAGE %s %s\n", stage, color);
	UInt32 end = TickCount() + 4 * 60;
	while (TickCount() < end) {
		EventRecord event;
		if (WaitNextEvent(everyEvent, &event, 10, NULL) && event.what == updateEvt) {
			BeginUpdate((WindowRef) event.message);
			EndUpdate((WindowRef) event.message);
		}
		paint();
	}
}

static WindowRef newWindow(const char* title, short left, short top, short width, short height)
{
	Rect bounds = {top, left, (short) (top + height), (short) (left + width)};
	Str255 name;
	CopyCStringToPascal(title, name);
	return NewWindow(NULL, &bounds, name, true, documentProc, (WindowRef) -1, false, 0);
}
#endif

int main(void)
{
#ifndef __LP64__
	setvbuf(stdout, NULL, _IONBF, 0);
	windows[0] = newWindow("first", 100, 120, 300, 200);
	hold("one-window", "red");
	windows[1] = newWindow("second", 150, 170, 100, 80);
	hold("new-window-in-front", "green");
	SelectWindow(windows[0]);
	hold("select-first", "red");
	SelectWindow(windows[1]);
	hold("select-second", "green");
	SelectWindow(windows[0]);
	BringToFront(windows[1]);
	hold("bring-second-to-front", "green");
	SendBehind(windows[1], windows[0]);
	hold("send-second-behind", "red");
	SelectWindow(windows[1]);
	windows[2] = newWindow("third", 180, 180, 100, 80);
	SelectWindow(windows[1]);
	hold("select-second-over-third", "green");
	BringToFront(windows[2]);
	hold("third-to-front", "blue");
	SelectWindow(windows[0]);
	hold("first-over-both", "red");
#endif
	printf("DONE\n");
	return 0;
}
