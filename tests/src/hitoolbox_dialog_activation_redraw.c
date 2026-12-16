// Copyright (C) 2026 Lubos Dolezel
//
// What a dialog's items draw outside the controls survives a change of the window's activation and the redrawing of a control (Dialog Manager and
// Control Manager references): a user item is drawn by the program's procedure when the window is updated, and a control that changes (HiliteControl)
// or is drawn because the window became active or inactive is drawn alone, the rest of the window stays as it is. The user item here paints black; the
// dialog is made inactive and active again and its button is dimmed, then the pixel of the user item is read back. Needs a window system. The classic
// Dialog Manager is 32-bit only.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the classic Dialog Manager is 32-bit only)\n");
	return 0;
}
#else
static void put16(unsigned char* p, unsigned v) { p[0] = v >> 8; p[1] = v; }

static size_t item(unsigned char* p, int top, int left, int bottom, int right, int type, const char* text)
{
	size_t len = strlen(text);

	memset(p, 0, 4);
	put16(p + 4, top); put16(p + 6, left); put16(p + 8, bottom); put16(p + 10, right);
	p[12] = type;
	p[13] = len;
	memcpy(p + 14, text, len);
	return (14 + len + 1) & ~1;
}

static Rect g_userBox = { 40, 20, 80, 100 };

static pascal void userProc(DialogRef dialog, DialogItemIndex index)
{
	GrafPtr saved;

	GetPort(&saved);
	SetPort(GetDialogPort(dialog));
	ForeColor(blackColor);
	PaintRect(&g_userBox);
	SetPort(saved);
}

static void pump(double seconds)
{
	EventTimeout deadline = seconds;
	double end = (double) GetCurrentEventTime() + deadline;

	while ((double) GetCurrentEventTime() < end)
	{
		EventRef event = NULL;

		if (ReceiveNextEvent(0, NULL, 0.05, true, &event) == noErr && event)
		{
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
	}
}

static int isBlack(DialogRef dialog, short h, short v)
{
	GrafPtr saved;
	RGBColor color;

	GetPort(&saved);
	SetPort(GetDialogPort(dialog));
	GetCPixel(h, v, &color);
	SetPort(saved);
	return color.red == 0 && color.green == 0 && color.blue == 0;
}

int main(void)
{
	static unsigned char ditl[128];
	size_t n = 2;
	Rect bounds = { 100, 100, 220, 280 }, other = { 260, 100, 340, 280 };
	Handle items;
	DialogRef dialog, second;
	short type;
	Handle button, proc;
	Rect box;

	n += item(ditl + n, 90, 20, 110, 100, kButtonDialogItem, "OK");		// 1
	n += item(ditl + n, 40, 20, 80, 100, userItem, "");						// 2
	put16(ditl, 1);
	items = NewHandle((Size) n);
	memcpy(*items, ditl, n);

	InitCursor();
	dialog = NewDialog(NULL, &bounds, (ConstStr255Param) "\0", false, 5, (WindowRef) -1, false, 0, items);
	second = NewDialog(NULL, &other, (ConstStr255Param) "\0", false, 5, (WindowRef) -1, false, 0, NewHandleClear(2));
	CHECK(dialog != NULL);
	if (!dialog)
		return 1;
	GetDialogItem(dialog, 2, &type, &proc, &box);
	SetDialogItem(dialog, 2, type, (Handle) userProc, &box);
	ShowWindow(GetDialogWindow(dialog));
	SelectWindow(GetDialogWindow(dialog));
	pump(1.0);
	CHECK(isBlack(dialog, 60, 50));

	// the window becomes inactive and active again, then its button is dimmed
	if (second)
	{
		ShowWindow(GetDialogWindow(second));
		SelectWindow(GetDialogWindow(second));
		pump(0.5);
		SelectWindow(GetDialogWindow(dialog));
		pump(0.5);
	}
	GetDialogItem(dialog, 1, &type, &button, &box);
	HiliteControl((ControlRef) button, 255);
	pump(1.0);
	CHECK(isBlack(dialog, 60, 50));
	DisposeDialog(dialog);
	if (second)
		DisposeDialog(second);
	if (g_failures)
		return 1;
	printf("PASSED\n");
	return 0;
}
#endif
