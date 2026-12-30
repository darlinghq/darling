// Copyright (C) 2026 Lubos Dolezel
//
// A dialog's TextEdit record (textH of the DialogRecord) holds the text of the current edit text item as soon as the dialog is made,
// and what a program puts into it with TESetText() before ModalDialog() stays in it (Inside Macintosh: Macintosh Toolbox
// Essentials, Dialog Manager, "The Dialog Record"). Needs a window system. The classic Dialog Manager is 32-bit only.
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
// A button and an edit text item, in native byte order as NewDialog takes them
static Handle items(const char* edit)
{
	unsigned char bytes[64] = { 0 };
	const Rect rects[2] = { { 100, 200, 120, 260 }, { 40, 10, 56, 200 } };
	const unsigned char types[2] = { kButtonDialogItem, kEditTextDialogItem };
	const char* texts[2] = { "OK", edit };
	size_t n = 2;
	Handle h;

	*(short*) bytes = 1;
	for (int i = 0; i < 2; i++)
	{
		unsigned char length = (unsigned char) strlen(texts[i]);

		n += 4;
		memcpy(bytes + n, &rects[i], 8);
		n += 8;
		bytes[n++] = types[i];
		bytes[n++] = length;
		memcpy(bytes + n, texts[i], length);
		n += (length + 1) & ~1;
	}
	PtrToHand(bytes, &h, (long) n);
	return h;
}

static int recordIs(TEHandle te, const char* expected)
{
	size_t n = strlen(expected);

	if (te && (size_t) (*te)->teLength == n && memcmp(*(*te)->hText, expected, n) == 0)
		return 1;
	printf("record \"%.*s\", expected \"%s\"\n", te ? (*te)->teLength : 0, te ? *(*te)->hText : "", expected);
	return 0;
}

static int g_calls, g_active;
static TEHandle g_te;

// ends the dialog on the third call
static Boolean filter(DialogRef d, EventRecord* event, DialogItemIndex* hit)
{
	if (++g_calls < 3)
		return false;
	g_active = (*g_te)->active;
	*hit = 1;
	return true;
}

int main(void)
{
	Rect bounds = { 100, 100, 240, 380 };
	DialogRef d = NewDialog(NULL, &bounds, (ConstStr255Param) "\0", true, dBoxProc, (WindowRef) -1, false, 0, items("hello"));
	DialogItemIndex hit = 0;
	ModalFilterUPP upp = NewModalFilterUPP(filter);

	g_te = GetDialogTextEditHandle(d);
	CHECK(g_te != NULL);
	CHECK(recordIs(g_te, "hello"));
	TESetText("the program's text", 18, g_te);
	ModalDialog(upp, &hit);
	CHECK(hit == 1);
	CHECK(recordIs(g_te, "the program's text"));
	CHECK(g_active != 0);
	DisposeDialog(d);
	DisposeModalFilterUPP(upp);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
