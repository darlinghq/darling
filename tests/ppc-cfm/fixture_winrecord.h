/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The window record fixture: a PEF application of InterfaceLib that gives NewWindow, NewCWindow, GetNewWindow, NewDialog and GetNewDialog storage of
   its own, and uses the storage as the window, as a classic program does (Inside Macintosh: Macintosh Toolbox Essentials, "The Window Record" and
   "The Dialog Record"; Imaging With QuickDraw, "GrafPort"). BlockMoveData stands for the program's own loads and stores: it copies the fields into
   the results and values into the fields. The calls are fxwr_calls, whose results and data check_winrecord_pef.sh checks by their numbers there; the
   same script gives the resource fork (WIND 128, DLOG 128, DITL 128). Two routines of the application are called by the Toolbox: a user item
   procedure and an event filter. */
#ifndef FIXTURE_WINRECORD_H
#define FIXTURE_WINRECORD_H

#include "fixture_script.h"

/* The user area of the data; the check script has the same offsets */
enum {
	WR_THEPORT = 202,       /* qd.thePort, the end of the QuickDraw globals at 0 */
	WR_RECT_A = 208, WR_RECT_B = 216, WR_RECT_N = 224, WR_RECT_D = 232, WR_TITLE = 240,
	WR_A = 248, WR_B = 408, WR_D = 568,     /* the storage of two windows and a dialog: 156, 156 and 170 bytes */
	WR_SNAP_A = 740, WR_SNAP_B = 896, WR_SNAP_D = 1052,
	WR_BASE = 1224, WR_VECTORS = 1228,      /* the address of this area; two transition vectors */
	WR_PORT = 1244, WR_FOUND = 1248, WR_LIST = 1252, WR_PEN = 1256, WR_RGB1 = 1260, WR_RGB2 = 1266, WR_RGB3 = 1272,
	WR_EVENT = 1280, WR_EVENT2 = 1296,      /* an update event for the dialog, and events that the application gets */
	WR_ITEMS = 1328, WR_ITEMS_LEN = 32,     /* an item list: a button and a user item */
	WR_ITEMS_HANDLE = 1364, WR_HIT = 1368, WR_KIND = 1370, WR_HANDLE = 1372, WR_BOX = 1376, WR_NEXT = 1384, WR_SAW = 1388,
	WR_SAW_FILTER = 1392, WR_SAW_MESSAGE = 1396, WR_FILTERED = 1400, WR_REFCON = 1404, WR_KIND20 = 1408, WR_PENLOC = 1412,
	WR_SMALL = 1416, WR_LARGE = 1424, WR_AT = 1432, WR_SELECTED = 1440, WR_CLOSED = 1444, WR_PORT2 = 1452, WR_GDH = 1456,
	WR_COPIED = 1464, WR_SNAP_N1 = 1472, WR_SNAP_N2 = 1628,  /* where the copy goes; the record of the window without storage, twice */
};

#define FXWR_RESULT(n) PTR(FS_USER_LEN + 4 * (n))

/* PROCEDURE UserItem(dialog, itemNo) stores dialog and the low-memory global WindowList; FUNCTION Filter(dialog, VAR event, VAR itemHit) stores dialog and the message of an
   event that has one (an activate event of a window behind or of the dialog), writes 0x55AA into the refCon field of the dialog's record, and ends the dialog once it has
   such an event, or at the 200th call */
static const uint32_t fxwr_words[] = {
	0x90620000u | (FS_USER_AT + WR_SAW),            /* stw r3,SAW(r2) */
	0x800009D6u,                                    /* lwz r0,WindowList(0) */
	0x90020000u | (FS_USER_AT + WR_LIST),           /* stw r0,LIST(r2) */
	FX_BLR,
	0x90620000u | (FS_USER_AT + WR_SAW_FILTER),     /* 4: stw r3,SAW_FILTER(r2) */
	0x80E40002u,                                    /* lwz r7,2(r4) */
	0x2C070000u,                                    /* cmpwi r7,0 */
	0x41820008u,                                    /* beq .+8: a null event */
	0x90E20000u | (FS_USER_AT + WR_SAW_MESSAGE),    /* stw r7,SAW_MESSAGE(r2) */
	0x390055AAu,                                    /* li r8,0x55AA */
	0x91030098u,                                    /* stw r8,152(r3): refCon */
	0x80E20000u | (FS_USER_AT + WR_FILTERED),       /* lwz r7,FILTERED(r2) */
	0x38E70001u,                                    /* addi r7,r7,1 */
	0x90E20000u | (FS_USER_AT + WR_FILTERED),       /* stw r7,FILTERED(r2) */
	0x2C0700C8u,                                    /* cmpwi r7,200 */
	0x40800014u,                                    /* bge .+20: done */
	0x81020000u | (FS_USER_AT + WR_SAW_MESSAGE),    /* lwz r8,SAW_MESSAGE(r2) */
	0x2C080000u,                                    /* cmpwi r8,0 */
	0x41820018u,                                    /* beq .+24: not yet */
	0x60000000u,
	0x39000001u,                                    /* done: li r8,1 */
	0xB1050000u,                                    /* sth r8,0(r5) */
	0x38600001u,                                    /* li r3,1 */
	FX_BLR,
	0x38600000u,                                    /* not yet: li r3,0 */
	FX_BLR,
};

static const struct fs_routines fxwr_routines = {
	.words = fxwr_words, .nwords = sizeof fxwr_words / sizeof fxwr_words[0], .count = 2, .entry = { 0, 4 },
	.vectors_at = WR_VECTORS, .base_at = WR_BASE,
};

#define COPY(from, to, length) { "BlockMoveData", { from, to, IMM(length) } }

static const struct fs_call fxwr_calls[] = {
	/* 0 */ { "InitGraf", { PTR(WR_THEPORT) } },
	/* 1 */ { "InitWindows", { { 0 } } },
	/* 2 */ { "InitDialogs", { IMM(0) } },
	/* 3 */ { "NewCWindow", { PTR(WR_A), PTR(WR_RECT_A), PTR(WR_TITLE), IMM(1), IMM(0), IMM(-1), IMM(1), IMM(0x1234) } },
	/* 4 */ { "FrontWindow", { { 0 } } },
	/* 5 */ { "LMGetWindowList", { { 0 } } },
	/* 6 */ { "GetWRefCon", { PTR(WR_A) } },
	/* 7 */ { "SetPort", { PTR(WR_A) } },
	/* 8 */ { "GetPort", { PTR(WR_PORT) } },
	/* 9 */ { "GetGWorld", { PTR(WR_PORT2), PTR(WR_GDH) } },
	/* 10 */ COPY(PTR(WR_A), PTR(WR_SNAP_A), 156),
	/* 11 the refCon is the storage */ { "NewWindow", { PTR(WR_B), PTR(WR_RECT_B), PTR(WR_TITLE), IMM(1), IMM(0), IMM(-1), IMM(1), PTR(WR_B) } },
	/* 12 */ { "GetWRefCon", { PTR(WR_B) } },
	/* 13 */ COPY(PTR(WR_B), PTR(WR_SNAP_B), 156),
	/* 14 a window without storage */ { "NewCWindow", { IMM(0), PTR(WR_RECT_N), PTR(WR_TITLE), IMM(1), IMM(0), IMM(-1), IMM(1), IMM(0) } },
	/* 15 */ { "FrontWindow", { { 0 } } },
	/* 16 */ COPY(RES(14), PTR(WR_SNAP_N1), 156),
	/* 17 */ { "SetWTitle", { PTR(WR_A), PTR(WR_TITLE) } },
	/* 18 */ { "FindWindow", { IMM(250 << 16 | 100), PTR(WR_FOUND) } },
	/* the program writes fields */
	/* 19 */ COPY(PTR(WR_REFCON), PTR(WR_A + 152), 4),
	/* 20 */ COPY(PTR(WR_KIND20), PTR(WR_A + 108), 2),
	/* 21 */ { "GetWRefCon", { PTR(WR_A) } },
	/* 22 */ COPY(PTR(WR_PENLOC), PTR(WR_A + 48), 4),
	/* 23 */ { "GetPen", { PTR(WR_PEN) } },
	/* 24 */ { "MoveTo", { IMM(30), IMM(40) } },
	/* 25 */ COPY(PTR(WR_A + 48), PTR(WR_AT), 4),
	/* 26 the contents of the clipping region, through the handle in the record */
	{ "SetRectRgn", { LD32(WR_A + 28), IMM(0), IMM(0), IMM(10), IMM(10) } },
	/* 27 */ { "PaintRect", { PTR(WR_LARGE) } },
	/* 28 */ { "GetCPixel", { IMM(5), IMM(5), PTR(WR_RGB1) } },
	/* 29 */ { "GetCPixel", { IMM(65), IMM(65), PTR(WR_RGB2) } },
	/* 30 */ { "SetRectRgn", { LD32(WR_A + 28), IMM(0), IMM(0), IMM(200), IMM(100) } },
	/* 31 a copy within the window, named by the portBits of the record */
	{ "CopyBits", { PTR(WR_A + 2), PTR(WR_A + 2), PTR(WR_SMALL), PTR(WR_COPIED), IMM(0), IMM(0) } },
	/* 32 */ { "GetCPixel", { IMM(65), IMM(65), PTR(WR_RGB3) } },
	/* events */
	/* 33 */ { "InvalRect", { PTR(WR_SMALL) } },
	/* 34 */ { "GetNextEvent", { IMM(64), PTR(WR_EVENT2) } },
	/* 35 */ { "BeginUpdate", { PTR(WR_A) } },
	/* 36 */ { "EndUpdate", { PTR(WR_A) } },
	/* 37 */ { "CloseWindow", { PTR(WR_B) } },
	/* 38 the storage of a closed window is the program's */ COPY(PTR(WR_B + 152), PTR(WR_CLOSED), 4),
	/* 39 */ COPY(RES(14), PTR(WR_SNAP_N2), 156),
	/* 40 */ { "DisposeWindow", { RES(14) } },
	/* 41 */ { "FrontWindow", { { 0 } } },
	/* 42 */ { "GetNewWindow", { IMM(128), PTR(WR_B), IMM(-1) } },
	/* 43 */ { "GetWRefCon", { PTR(WR_B) } },
	/* 44 */ { "DisposeWindow", { PTR(WR_B) } },
	/* 45 */ { "FrontWindow", { { 0 } } },
	/* dialogs */
	/* 46 */ { "PtrToHand", { PTR(WR_ITEMS), PTR(WR_ITEMS_HANDLE), IMM(WR_ITEMS_LEN) } },
	/* 47 */ { "NewDialog", { PTR(WR_D), PTR(WR_RECT_D), PTR(WR_TITLE), IMM(0), IMM(1), IMM(-1), IMM(0), IMM(7), LD32(WR_ITEMS_HANDLE) } },
	/* 48 */ { "SetDialogItem", { PTR(WR_D), IMM(2), IMM(0), PTR(WR_VECTORS), PTR(WR_SMALL) } },
	/* 49 */ { "ShowWindow", { PTR(WR_D) } },
	/* 50 */ { "FrontWindow", { { 0 } } },
	/* 51 */ COPY(PTR(WR_D), PTR(WR_SNAP_D), 170),
	/* 52 */ { "GetDialogItem", { PTR(WR_D), IMM(1), PTR(WR_KIND), PTR(WR_HANDLE), PTR(WR_BOX) } },
	/* 53 */ COPY(FXWR_RESULT(47), PTR(WR_EVENT + 2), 4),
	/* 54 */ { "IsDialogEvent", { PTR(WR_EVENT) } },
	/* 55 */ { "DrawDialog", { PTR(WR_D) } },
	/* 56 */ { "SetPort", { PTR(WR_D) } },
	/* 57 */ { "InvalRect", { PTR(WR_SMALL) } },
	/* 58 */ { "ModalDialog", { PTR(WR_VECTORS + 8), PTR(WR_HIT) } },
	/* 59 */ { "GetWRefCon", { PTR(WR_D) } },
	/* 60 */ { "CloseDialog", { PTR(WR_D) } },
	/* 61 */ { "FrontWindow", { { 0 } } },
	/* 62 */ { "GetNewDialog", { IMM(128), PTR(WR_D), IMM(-1) } },
	/* 63 */ { "GetWRefCon", { PTR(WR_D) } },
	/* 64 */ { "DisposeDialog", { PTR(WR_D) } },
	/* 65 */ COPY(PTR(WR_A + 108), PTR(WR_SELECTED), 2),
	/* 66 */ { "CloseWindow", { PTR(WR_A) } },
	/* 67 */ { "FrontWindow", { { 0 } } },
	/* 68 */ { "LMGetWindowList", { { 0 } } },
};

static void fxwr_rect(uint8_t *p, int top, int left, int bottom, int right)
{
	fx_put32(p, (uint32_t)top << 16 | (uint32_t)left);
	fx_put32(p + 4, (uint32_t)bottom << 16 | (uint32_t)right);
}

static size_t fx_winrecord(uint8_t *b, size_t cap)
{
	uint8_t *data, *user;
	size_t len;

	fs_routines = &fxwr_routines;
	len = fs_build(b, cap, fxwr_calls, sizeof fxwr_calls / sizeof fxwr_calls[0], &data);
	fs_routines = NULL;
	if (len == 0)
		return 0;
	user = data + FS_USER_AT;
	fxwr_rect(user + WR_RECT_A, 60, 60, 160, 260);
	fxwr_rect(user + WR_RECT_B, 200, 60, 300, 260);
	fxwr_rect(user + WR_RECT_N, 340, 60, 400, 200);
	fxwr_rect(user + WR_RECT_D, 60, 300, 200, 500);
	memcpy(user + WR_TITLE, "\006Record", 7);
	fx_put32(user + WR_REFCON, 0x0BADCAFEu);
	user[WR_KIND20 + 1] = 20;
	fx_put32(user + WR_PENLOC, 10u << 16 | 20u);
	fxwr_rect(user + WR_SMALL, 0, 0, 10, 10);
	fxwr_rect(user + WR_COPIED, 60, 60, 70, 70);
	fxwr_rect(user + WR_LARGE, 0, 0, 100, 200);
	user[WR_EVENT + 1] = 6;                    /* updateEvt */
	/* the item list: two items, a button and a user item, disabled */
	user[WR_ITEMS + 1] = 1;
	fxwr_rect(user + WR_ITEMS + 6, 100, 20, 120, 90);
	user[WR_ITEMS + 14] = 4;
	user[WR_ITEMS + 15] = 2;
	memcpy(user + WR_ITEMS + 16, "OK", 2);
	fxwr_rect(user + WR_ITEMS + 22, 0, 0, 10, 10);
	user[WR_ITEMS + 30] = 0x80;
	return len;
}

#undef COPY
#endif
