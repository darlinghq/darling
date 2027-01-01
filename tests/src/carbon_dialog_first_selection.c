// Copyright (C) 2026 Lubos Dolezel
//
// The text of a dialog's first edit text item is not selected when the dialog is shown: the insertion point is before it, so a
// typed character is added there. SelectDialogItemText() selects, and a typed character then replaces the selection.
// Observed on Mac OS X 10.14.4 (i386) with NewDialog, GetNewDialog and Alert. Needs a window system. The classic Dialog Manager
// is 32-bit only. The 68k side is tests/m68k-classic/dlgsel1.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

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
// A button and an edit text item, in native byte order as NewDialog takes them
static Handle items(void)
{
	static const struct { short top, left, bottom, right; unsigned char type, length; char text[6]; } list[] = {
		{ 100, 200, 120, 260, kButtonDialogItem, 2, "OK" },
		{ 40, 10, 56, 200, kEditTextDialogItem, 5, "hello" },
	};
	unsigned char bytes[64] = { 0 };
	size_t n = 2;
	Handle h;

	*(short*) bytes = 1;
	for (int i = 0; i < 2; i++)
	{
		n += 4;
		memcpy(bytes + n, &list[i].top, 8);
		n += 8;
		bytes[n++] = list[i].type;
		bytes[n++] = list[i].length;
		memcpy(bytes + n, list[i].text, list[i].length);
		n += (list[i].length + 1) & ~1;
	}
	PtrToHand(bytes, &h, (long) n);
	return h;
}

static DialogRef shown(void)
{
	Rect bounds = { 100, 100, 240, 380 };
	DialogRef d = NewDialog(NULL, &bounds, (ConstStr255Param) "\0", true, dBoxProc, (WindowRef) -1, false, 0, items());

	DrawDialog(d);
	SelectWindow(GetDialogWindow(d));
	return d;
}

static void type(void)
{
	EventRecord e = { keyDown, 'z' | (6 << 8), 0, { 0, 0 }, 0 };
	DialogRef hit = NULL;
	DialogItemIndex item = 0;

	CHECK(DialogSelect(&e, &hit, &item) && item == 2);
}

static int textIs(DialogRef d, const char* expected)
{
	DialogItemType itemType;
	Handle h;
	Rect r;
	Str255 text;

	GetDialogItem(d, 2, &itemType, &h, &r);
	GetDialogItemText(h, text);
	if (text[0] == strlen(expected) && memcmp(text + 1, expected, text[0]) == 0)
		return 1;
	printf("text \"%.*s\", expected \"%s\"\n", text[0], text + 1, expected);
	return 0;
}

static int g_calls, g_selStart = -1, g_selEnd = -1;

// ends the dialog on the third call
static Boolean filter(DialogRef d, EventRecord* event, DialogItemIndex* hit)
{
	if (++g_calls < 3)
		return false;
	TEHandle te = GetDialogTextEditHandle(d);
	g_selStart = (*te)->selStart;
	g_selEnd = (*te)->selEnd;
	*hit = 1;
	return true;
}

int main(void)
{
	alarm(60);
	InitCursor();

	DialogRef d = shown();
	type();
	CHECK(textIs(d, "zhello"));
	DisposeDialog(d);

	d = shown();
	SelectDialogItemText(d, 2, 1, 3);
	type();
	CHECK(textIs(d, "hzlo"));
	DisposeDialog(d);

	d = shown();
	ModalFilterUPP upp = NewModalFilterUPP(filter);
	DialogItemIndex hit = 0;
	ModalDialog(upp, &hit);
	CHECK(hit == 1 && g_selStart == 0 && g_selEnd == 0);
	DisposeModalFilterUPP(upp);
	DisposeDialog(d);

	if (g_failures)
		return 1;
	printf("PASSED\n");
	return 0;
}
#endif
