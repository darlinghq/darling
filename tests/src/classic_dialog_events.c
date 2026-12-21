// Copyright (C) 2026 Lubos Dolezel
//
// The events of a dialog window and of the menu bar for a program of the classic Event Manager (32-bit only). A
// program that polls WaitNextEvent gets the mouse-down in a dialog window made by the Dialog Manager (NewDialog), as it
// does for a window of NewWindow, and not a Carbon handler's reaction in its place. (Inside Macintosh: Macintosh Toolbox
// Essentials, Event Manager and Dialog Manager: IsDialogEvent, DialogSelect; Window Manager: FindWindow, MenuSelect.)
//   1. a click in the strip that carries the menu bar of the dialog's window is a mouseDown, FindWindow says inMenuBar
//      for its point, and MenuSelect with the point tracks the menus and makes the choice;
//   2. a click in the content is a mouseDown, FindWindow says inContent, IsDialogEvent takes it and DialogSelect gives
//      the item hit (a push button).
// Needs a window system (X11 or Wayland). The input is posted with CGEventPost(), the tracking of MenuSelect and of the
// button is fed by a second thread.
#include <Carbon/Carbon.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS classic_dialog_events (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	printf("FAIL: timed out\n");
	_exit(1);
}

// The number the window system gave the dialog's window: the window under the pointer of the events posted
static int g_windowNumber;

static int windowNumberOf(int width)
{
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
	int number = 0;

	for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++)
	{
		CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
		CFNumberRef pidNumber = CFDictionaryGetValue(info, kCGWindowOwnerPID);
		CFDictionaryRef boundsDict = CFDictionaryGetValue(info, kCGWindowBounds);
		CFNumberRef numberRef = CFDictionaryGetValue(info, kCGWindowNumber);
		int pid = 0;
		CGRect bounds;

		if (!pidNumber || !boundsDict || !numberRef)
			continue;
		CFNumberGetValue(pidNumber, kCFNumberIntType, &pid);
		if (pid == getpid() && CGRectMakeWithDictionaryRepresentation(boundsDict, &bounds) && (int) bounds.size.width == width)
			CFNumberGetValue(numberRef, kCFNumberIntType, &number);
	}
	if (list)
		CFRelease(list);
	return number;
}

static void mouse(CGEventType type, int x, int y)
{
	CGEventRef event = CGEventCreateMouseEvent(NULL, type, CGPointMake(x, y), kCGMouseButtonLeft);

	CGEventSetIntegerValueField(event, kCGMouseEventWindowUnderMousePointer, g_windowNumber);

	CGEventPost(kCGSessionEventTap, event);
	CFRelease(event);
}

struct Script
{
	int moves[4][3];   // type, x, y
	int count;
};

// Posts the events of a script, a moment apart, while the main thread is inside a tracking call
static void* runScript(void* arg)
{
	struct Script* script = arg;

	for (int i = 0; i < script->count; i++)
	{
		usleep(400000);
		mouse((CGEventType) script->moves[i][0], script->moves[i][1], script->moves[i][2]);
	}
	return NULL;
}

static void playScript(struct Script* script, pthread_t* thread)
{
	pthread_create(thread, NULL, runScript, script);
}

static bool nextMouseDown(EventRecord* record)
{
	for (int i = 0; i < 80; i++)
	{
		if (WaitNextEvent(everyEvent, record, 6, NULL) && record->what == mouseDown)
			return true;
	}
	return false;
}

static void pump(int ticks)
{
	EventRecord record;

	for (int i = 0; i < ticks; i++)
		WaitNextEvent(everyEvent, &record, 6, NULL);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP: no window system\n");
		return 0;
	}
	signal(SIGALRM, on_alarm);
	alarm(90);

	MenuHandle file = NewMenu(128, "\pFile");

	AppendMenu(file, "\pOpen/O;New/N");
	InsertMenu(file, 0);
	DrawMenuBar();

	// A dialog with one push button, item 1 at (20, 20) to (100, 40) of its content
	Handle items = NewHandle(2 + 4 + 8 + 2 + 4);
	unsigned char* p = (unsigned char*) *items;

	memset(p, 0, GetHandleSize(items));
	p[1] = 0;                   // item count - 1
	p[7] = 20;                  // top (after the 4 bytes of the placeholder)
	p[9] = 20;                  // left
	p[11] = 40;                 // bottom
	p[13] = 100;                // right
	p[14] = 4;                  // a push button (ctrlItem + btnCtrl)
	p[15] = 4;                  // length of the title
	memcpy(p + 16, "Push", 4);

	Rect bounds = { 200, 200, 400, 520 };
	DialogRef dialog = NewDialog(NULL, &bounds, "\pTest", true, documentProc, (WindowRef) -1, false, 0, items);

	CHECK(dialog != NULL);
	if (!dialog)
		return 1;
	WindowRef window = GetDialogWindow(dialog);

	SelectWindow(window);
	pump(30);

	Rect content, structure;

	GetWindowBounds(window, kWindowContentRgn, &content);
	GetWindowBounds(window, kWindowStructureRgn, &structure);

	g_windowNumber = windowNumberOf(content.right - content.left);
	CHECK(g_windowNumber != 0);

	// 1. The menu bar of the window: the strip between the title bar and the content
	Point inStrip = { content.top - 11, content.left + 20 };
	WindowRef found = NULL;

	CHECK(content.top > structure.top);
	CHECK(FindWindow(inStrip, &found) == inMenuBar);

	EventRecord record;

	mouse(kCGEventLeftMouseDown, inStrip.h, inStrip.v);
	if (!nextMouseDown(&record))
	{
		printf("FAIL: the click in the menu bar did not come from WaitNextEvent\n");
		return 1;
	}
	CHECK(record.what == mouseDown && FindWindow(record.where, &found) == inMenuBar);

	// Drag to the first item and release: the tracking of MenuSelect runs while the second thread feeds it
	struct Script menuScript = { { { kCGEventLeftMouseDragged, content.left + 22, content.top + 4 },
		{ kCGEventLeftMouseDragged, content.left + 30, content.top + 12 },
		{ kCGEventLeftMouseUp, content.left + 30, content.top + 12 } }, 3 };
	pthread_t thread;

	playScript(&menuScript, &thread);

	long choice = MenuSelect(record.where);

	pthread_join(thread, NULL);
	CHECK(((choice >> 16) & 0xffff) == 128 && (choice & 0xffff) == 1);
	HiliteMenu(0);
	pump(10);

	// 2. A click in the content, on the button
	Point onButton = { content.top + 30, content.left + 60 };

	mouse(kCGEventLeftMouseDown, onButton.h, onButton.v);
	if (!nextMouseDown(&record))
	{
		printf("FAIL: the click in the content did not come from WaitNextEvent\n");
		return 1;
	}
	CHECK(record.what == mouseDown && FindWindow(record.where, &found) == inContent && found == window);
	CHECK(IsDialogEvent(&record));

	struct Script buttonScript = { { { kCGEventLeftMouseUp, onButton.h, onButton.v } }, 1 };
	DialogRef hitDialog = NULL;
	DialogItemIndex hit = 0;

	playScript(&buttonScript, &thread);
	CHECK(DialogSelect(&record, &hitDialog, &hit));
	pthread_join(thread, NULL);
	CHECK(hitDialog == dialog && hit == 1);

	DisposeDialog(dialog);
	if (g_failures)
	{
		printf("FAIL: %d checks failed\n", g_failures);
		return 1;
	}
	printf("PASS classic_dialog_events\n");
	return 0;
}
#endif
