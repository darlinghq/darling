// Copyright (C) 2026 Lubos Dolezel
//
// A DialogPtr is a DialogRecord for the program that reads it as one (Inside Macintosh: Macintosh Toolbox Essentials, Dialog Manager,
// "Dialog Records"): after the WindowRecord (156 bytes) come items (a handle), textH (the TextEdit record of the dialog's edit text,
// which a program passes to TEIdle), editField (the number of the edit text item that has the focus, less one, or -1), editOpen
// and aDefItem (the default item). textH is a valid record for a dialog without edit text too. Needs a window system. The classic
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
enum { kWindowKindAt = 108, kItems = 156, kTextH = 160, kEditField = 164, kEditOpen = 166, kDefItem = 168 };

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

static Handle itemList(DialogRef d) { return *(Handle*) ((char*) d + kItems); }
static TEHandle textH(DialogRef d) { return *(TEHandle*) ((char*) d + kTextH); }
static short editField(DialogRef d) { return *(short*) ((char*) d + kEditField); }
static short defItem(DialogRef d) { return *(short*) ((char*) d + kDefItem); }

int main(void)
{
	static unsigned char plain[128], edits[128];
	size_t n = 2, m = 2;
	Rect bounds = { 100, 100, 220, 280 };
	Handle items1, items2;

	n += item(plain + n, 90, 20, 110, 100, kButtonDialogItem, "OK");
	n += item(plain + n, 10, 20, 30, 100, kStaticTextDialogItem, "Text");
	put16(plain, 1);
	items1 = NewHandle((Size) n);
	memcpy(*items1, plain, n);
	m += item(edits + m, 90, 20, 110, 100, kButtonDialogItem, "OK");
	m += item(edits + m, 40, 20, 60, 100, kEditTextDialogItem, "abc");
	put16(edits, 1);
	items2 = NewHandle((Size) m);
	memcpy(*items2, edits, m);

	InitCursor();
	DialogRef plainDialog = NewDialog(NULL, &bounds, (ConstStr255Param) "\0", false, 5, (WindowRef) -1, false, 0, items1);
	DialogRef editDialog = NewDialog(NULL, &bounds, (ConstStr255Param) "\0", false, 5, (WindowRef) -1, false, 0, items2);

	CHECK(plainDialog && editDialog);
	if (!plainDialog || !editDialog)
		return 1;

	// items is the list that NewDialog was given, and windowKind is dialogKind
	CHECK(itemList(plainDialog) == items1 && itemList(editDialog) == items2);
	CHECK(*(short*) ((char*) plainDialog + kWindowKindAt) == kDialogWindowKind);
	CHECK(GetWindowKind(GetDialogWindow(plainDialog)) == kDialogWindowKind);

	// no edit text: the record is there, and a program can idle it
	CHECK(textH(plainDialog) != NULL && *textH(plainDialog) != NULL);
	CHECK(textH(plainDialog) == GetDialogTextEditHandle(plainDialog));
	TEIdle(textH(plainDialog));
	CHECK(editField(plainDialog) == -1);
	CHECK(defItem(plainDialog) == 1);

	// edit text: the same record that GetDialogTextEditHandle gives; the edit text item has the focus
	CHECK(textH(editDialog) != NULL && textH(editDialog) == GetDialogTextEditHandle(editDialog));
	CHECK(editField(editDialog) == 1);
	TEIdle(textH(editDialog));
	SetDialogDefaultItem(editDialog, 2);
	CHECK(defItem(editDialog) == 2);

	DisposeDialog(plainDialog);
	DisposeDialog(editDialog);
	if (g_failures)
		return 1;
	printf("PASSED\n");
	return 0;
}
#endif
