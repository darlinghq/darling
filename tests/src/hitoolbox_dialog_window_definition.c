// Copyright (C) 2026 Lubos Dolezel
//
// A dialog made with a window definition ID that the classic environment's window definition functions answer for (a 'WDEF' of the
// program, procID 16 times the resource ID plus the variation code) is made, as NewWindow() makes such a window (Macintosh Toolbox
// Essentials, Dialog Manager, NewDialog: procID is a window definition ID; Window Manager, "Defining Your Own Windows"): the dialog
// exists, and the definition function gets its new message with the variation code before the dialog is shown. The environment's
// resolver is the SPI that the classic launcher sets. 32-bit only.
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
typedef SInt32 (*DefProc)(SInt16 varCode, WindowRef window, SInt16 message, SInt32 param);
typedef Boolean (*Resolver)(SInt16 procID, DefProc* proc, WindowClass* cls, WindowAttributes* attributes);
extern void _HISetClassicWindowDefinitions(Resolver resolver);

enum { kWdefProcID = 200 * 16 + 4, kNew = 3 };

static int g_newMessages, g_variation = -1, g_resolved;

static SInt32 definition(SInt16 varCode, WindowRef window, SInt16 message, SInt32 param)
{
	if (message == kNew)
	{
		g_newMessages++;
		g_variation = varCode;
	}
	return 0;
}

static Boolean resolver(SInt16 procID, DefProc* proc, WindowClass* cls, WindowAttributes* attributes)
{
	if (procID != kWdefProcID)
		return false;
	g_resolved++;
	*proc = definition;
	*cls = kDocumentWindowClass;
	*attributes = 0;
	return true;
}

static void put16(unsigned char* p, unsigned v) { p[0] = v >> 8; p[1] = v; }

int main(void)
{
	static unsigned char ditl[64];
	Rect bounds = { 100, 100, 220, 280 };
	Handle items;
	size_t n = 2;

	memset(ditl, 0, sizeof ditl);
	put16(ditl + n + 4, 10); put16(ditl + n + 6, 10); put16(ditl + n + 8, 30); put16(ditl + n + 10, 90);
	ditl[n + 12] = kButtonDialogItem; ditl[n + 13] = 2; memcpy(ditl + n + 14, "OK", 2);
	n += 16;
	put16(ditl, 0);
	items = NewHandle((Size) n);
	memcpy(*items, ditl, n);

	InitCursor();

	// without the environment's definitions the ID is unknown and no dialog is made (what NewWindow() does too)
	CHECK(NewDialog(NULL, &bounds, (ConstStr255Param) "\0", false, kWdefProcID, (WindowRef) -1, false, 0, items) == NULL);

	_HISetClassicWindowDefinitions(resolver);
	DialogRef dialog = NewDialog(NULL, &bounds, (ConstStr255Param) "\0", false, kWdefProcID, (WindowRef) -1, false, 0, items);

	CHECK(dialog != NULL);
	CHECK(g_resolved >= 1);
	CHECK(g_newMessages == 1 && g_variation == 4);
	// an ID that the environment does not answer for is still refused
	CHECK(NewDialog(NULL, &bounds, (ConstStr255Param) "\0", false, 3300, (WindowRef) -1, false, 0, NewHandleClear(2)) == NULL);
	if (dialog)
		DisposeDialog(dialog);
	_HISetClassicWindowDefinitions(NULL);
	if (g_failures)
		return 1;
	printf("PASSED\n");
	return 0;
}
#endif
