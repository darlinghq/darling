/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The control record fixture: a PEF application of InterfaceLib that uses its ControlHandles, edit record, list record and dialog items as the
   records they are (Inside Macintosh: Macintosh Toolbox Essentials, "The Control Record", "The Dialog Record", "The Item List Resource"; Text, "The
   Edit Record"; More Macintosh Toolbox, "The List Record"), with a window and a dialog in storage of its own, and whose event filter gets
   the update events of the dialog and of the window behind it. BlockMoveData stands for the program's own loads and stores. The calls are
   fxcr_calls, whose results and data check_ctlrecord_pef.sh checks by their numbers there; the same script gives the resource fork (DLOG 128, DITL
   128). */
#ifndef FIXTURE_CTLRECORD_H
#define FIXTURE_CTLRECORD_H

#include "fixture_script.h"

enum { CR_CONTROL = 40 };  /* the control record up to its title */

/* The user area of the data; the check script has the same offsets */
enum {
	CR_THEPORT = 202,
	CR_RECT_A = 208, CR_RECT_1 = 216, CR_RECT_2 = 224, CR_RECT_N = 232, CR_TITLE = 240,
	CR_A = 248, CR_D = 408,                   /* the storage of a window and a dialog */
	CR_FIRST = 580, CR_FIRST2 = 620, CR_FIRST3 = 660, CR_SECOND = 700, CR_SECOND2 = 740, CR_EDIT = 780,  /* control records */
	CR_M1 = 820, CR_M2 = 824, CR_M3 = 828,    /* master pointers */
	CR_LIST = 832, CR_LIST2 = 836, CR_LIST3 = 840, CR_FOUND = 844,
	CR_ONE = 848, CR_ZERO = 852, CR_REFCON = 856,
	CR_BASE = 860, CR_VECTORS = 864, CR_UPDATES = 872, CR_CALLS = 876, CR_UPDATED = 880, /* 8 longs */
	CR_TE = 912, CR_TE2 = 1000, CR_LISTREC = 1088, CR_RGB = 1104, CR_RGB2 = 1112, CR_DIALOG = 1120, CR_ITEMS = 1292, CR_KIND = 1352,
	CR_HANDLE = 1356, CR_BOX = 1360, CR_HANDLE2 = 1368, CR_BUTTON = 1372, CR_EVENT = 1412, CR_EVENT2 = 1428, CR_HIT = 1444, CR_WIDE = 1448,
	CR_TEXT = 1456, CR_VIEW = 1464, CR_CELLS = 1472, CR_LVIEW = 1480, CR_KIND2 = 1488, CR_P = 1492,
};

/* FUNCTION Filter(dialog, VAR event, VAR itemHit): notes the message of each update event, and ends the dialog with item 9 at the first null event
   after two of them, or at the 200th call */
static const uint32_t fxcr_words[] = {
	0xA0C40000u,                                    /* lhz r6,0(r4): what */
	0x2C060006u,                                    /* cmpwi r6,6: updateEvt */
	0x40820028u,                                    /* bne count */
	0x80E20000u | (FS_USER_AT + CR_UPDATES),        /* lwz r7,UPDATES(r2) */
	0x2C070008u,                                    /* cmpwi r7,8 */
	0x4080001Cu,                                    /* bge count */
	0x54E8103Au,                                    /* slwi r8,r7,2 */
	0x7D081214u,                                    /* add r8,r8,r2 */
	0x81240002u,                                    /* lwz r9,2(r4): message */
	0x91280000u | (FS_USER_AT + CR_UPDATED),        /* stw r9,UPDATED(r8) */
	0x38E70001u,                                    /* addi r7,r7,1 */
	0x90E20000u | (FS_USER_AT + CR_UPDATES),        /* stw r7,UPDATES(r2) */
	0x80E20000u | (FS_USER_AT + CR_CALLS),          /* count: lwz r7,CALLS(r2) */
	0x38E70001u,                                    /* addi r7,r7,1 */
	0x90E20000u | (FS_USER_AT + CR_CALLS),          /* stw r7,CALLS(r2) */
	0x2C0700C8u,                                    /* cmpwi r7,200 */
	0x40800018u,                                    /* bge done */
	0x2C060000u,                                    /* cmpwi r6,0: a null event */
	0x40820020u,                                    /* bne more */
	0x81020000u | (FS_USER_AT + CR_UPDATES),        /* lwz r8,UPDATES(r2) */
	0x2C080002u,                                    /* cmpwi r8,2 */
	0x41800014u,                                    /* blt more */
	0x39000009u,                                    /* done: li r8,9 */
	0xB1050000u,                                    /* sth r8,0(r5) */
	0x38600001u,                                    /* li r3,1 */
	0x4E800020u,                                    /* blr */
	0x38600000u,                                    /* more: li r3,0 */
	0x4E800020u,                                    /* blr */
};

static const struct fs_routines fxcr_routines = {
	.words = fxcr_words, .nwords = sizeof fxcr_words / sizeof fxcr_words[0], .count = 1, .entry = { 0 },
	.vectors_at = CR_VECTORS, .base_at = CR_BASE,
};

#define COPY(from, to, length) { "BlockMoveData", { from, to, IMM(length) } }

static const struct fs_call fxcr_calls[] = {
	/* 0 */ { "InitGraf", { PTR(CR_THEPORT) } },
	/* 1 */ { "InitWindows", { { 0 } } },
	/* 2 */ { "TEInit", { { 0 } } },
	/* 3 */ { "InitDialogs", { IMM(0) } },
	/* 4 */ { "NewCWindow", { PTR(CR_A), PTR(CR_RECT_A), PTR(CR_TITLE), IMM(1), IMM(0), IMM(-1), IMM(1), IMM(0) } },
	/* 5 a check box */ { "NewControl", { PTR(CR_A), PTR(CR_RECT_1), PTR(CR_TITLE), IMM(1), IMM(0), IMM(0), IMM(1), IMM(1), IMM(0x12345678) } },
	/* 6 a scroll bar */ { "NewControl", { PTR(CR_A), PTR(CR_RECT_2), PTR(CR_TITLE), IMM(1), IMM(5), IMM(0), IMM(10), IMM(16), IMM(7) } },
	/* 7 the ControlHandle is a handle */ COPY(RES(5), PTR(CR_M1), 4),
	/* 8 */ COPY(LD32(CR_M1), PTR(CR_FIRST), CR_CONTROL),
	/* 9 */ COPY(RES(6), PTR(CR_M2), 4),
	/* 10 */ COPY(LD32(CR_M2), PTR(CR_SECOND), CR_CONTROL),
	/* 11 the window's list of controls */ COPY(PTR(CR_A + 140), PTR(CR_LIST), 4),
	/* the program writes contrlRect, contrlVis, contrlValue and contrlRfCon */
	/* 12 */ COPY(LD32(CR_M1), PTR(CR_EDIT), CR_CONTROL),
	/* 13 */ COPY(PTR(CR_RECT_N), PTR(CR_EDIT + 8), 8),
	/* 14 */ COPY(PTR(CR_ZERO), PTR(CR_EDIT + 16), 1),
	/* 15 */ COPY(PTR(CR_ONE), PTR(CR_EDIT + 18), 2),
	/* 16 */ COPY(PTR(CR_REFCON), PTR(CR_EDIT + 36), 4),
	/* 17 */ COPY(PTR(CR_EDIT), LD32(CR_M1), CR_CONTROL),
	/* 18 */ { "GetControlValue", { RES(5) } },
	/* 19 */ { "GetControlReference", { RES(5) } },
	/* 20 a hidden control is in no part */ { "FindControl", { IMM(75 << 16 | 25), PTR(CR_A), PTR(CR_FOUND) } },
	/* 21 */ { "ShowControl", { RES(5) } },
	/* 22 */ COPY(LD32(CR_M1), PTR(CR_FIRST2), CR_CONTROL),
	/* 23 */ { "FindControl", { IMM(75 << 16 | 25), PTR(CR_A), PTR(CR_FOUND) } },
	/* and the Control Manager's changes show in the records */
	/* 24 */ { "MoveControl", { RES(5), IMM(30), IMM(80) } },
	/* 25 */ { "SetControlValue", { RES(5), IMM(0) } },
	/* 26 */ { "HiliteControl", { RES(5), IMM(255) } },
	/* 27 */ { "HideControl", { RES(5) } },
	/* 28 */ COPY(LD32(CR_M1), PTR(CR_FIRST3), CR_CONTROL),
	/* 29 */ { "SetControlMaximum", { RES(6), IMM(3) } },
	/* 30 */ COPY(LD32(CR_M2), PTR(CR_SECOND2), CR_CONTROL),
	/* 31 */ { "DisposeControl", { RES(6) } },
	/* 32 */ COPY(PTR(CR_A + 140), PTR(CR_LIST2), 4),
	/* 33 */ { "DisposeControl", { RES(5) } },
	/* 34 */ COPY(PTR(CR_A + 140), PTR(CR_LIST3), 4),
	/* a text: inPort is the window */
	/* 35 */ { "SetPort", { PTR(CR_A) } },
	/* 36 */ { "TENew", { PTR(CR_VIEW), PTR(CR_VIEW) } },
	/* 37 */ COPY(RES(36), PTR(CR_M3), 4),
	/* 38 */ COPY(LD32(CR_M3), PTR(CR_TE), 86),
	/* 39 */ { "PaintRect", { PTR(CR_WIDE) } },
	/* 40 */ { "GetCPixel", { IMM(150), IMM(50), PTR(CR_RGB) } },
	/* 41 the text is drawn in its window, whose background replaces the black */ { "TEUpdate", { PTR(CR_WIDE), RES(36) } },
	/* 42 */ { "GetCPixel", { IMM(150), IMM(50), PTR(CR_RGB2) } },
	/* 43 */ { "TEDispose", { RES(36) } },
	/* a list */
	/* 44 */ { "LNew", { PTR(CR_LVIEW), PTR(CR_CELLS), IMM(16 << 16 | 60), IMM(0), PTR(CR_A), IMM(1), IMM(0), IMM(0), IMM(0) } },
	/* 45 */ COPY(RES(44), PTR(CR_M3), 4),
	/* 46 */ COPY(LD32(CR_M3), PTR(CR_LISTREC), 12),
	/* 47 */ { "LDispose", { RES(44) } },
	/* a dialog with a button and an edit text item */
	/* 48 */ { "GetNewDialog", { IMM(128), PTR(CR_D), IMM(-1) } },
	/* 49 */ COPY(PTR(CR_D), PTR(CR_DIALOG), 170),
	/* 50 */ COPY(LD32(CR_D + 160), PTR(CR_M3), 4),
	/* 51 */ COPY(LD32(CR_M3), PTR(CR_TE2), 86),
	/* 52 */ COPY(LD32(CR_D + 156), PTR(CR_M3), 4),
	/* 53 */ COPY(LD32(CR_M3), PTR(CR_ITEMS), 36),
	/* 54 */ { "GetDialogItem", { PTR(CR_D), IMM(1), PTR(CR_KIND), PTR(CR_HANDLE), PTR(CR_BOX) } },
	/* 55 */ { "GetDialogItem", { PTR(CR_D), IMM(2), PTR(CR_KIND2), PTR(CR_HANDLE2), PTR(CR_BOX) } },
	/* 56 */ COPY(LD32(CR_HANDLE), PTR(CR_M3), 4),
	/* 57 */ COPY(LD32(CR_M3), PTR(CR_BUTTON), CR_CONTROL),
	/* 58 */ { "SetPort", { PTR(CR_A) } },
	/* 59 */ { "InvalRect", { PTR(CR_WIDE) } },
	/* 60 */ { "ModalDialog", { PTR(CR_VECTORS), PTR(CR_HIT) } },
	/* 61 the window behind that nobody updated */ { "GetNextEvent", { IMM(64), PTR(CR_EVENT) } },
	/* 62 */ { "BeginUpdate", { PTR(CR_A) } },
	/* 63 */ { "EndUpdate", { PTR(CR_A) } },
	/* 64 */ { "GetNextEvent", { IMM(64), PTR(CR_EVENT2) } },
	/* 65 */ { "DisposeDialog", { PTR(CR_D) } },
	/* storage from NewPtr: CloseWindow leaves the block, DisposeWindow releases it */
	/* 66 */ { "NewPtr", { IMM(156) } },
	/* 67 */ { "NewWindow", { RES(66), PTR(CR_RECT_A), PTR(CR_TITLE), IMM(1), IMM(0), IMM(-1), IMM(1), IMM(0) } },
	/* 68 */ { "CloseWindow", { RES(66) } },
	/* 69 */ { "GetPtrSize", { RES(66) } },
	/* 70 */ { "NewWindow", { RES(66), PTR(CR_RECT_A), PTR(CR_TITLE), IMM(1), IMM(0), IMM(-1), IMM(1), IMM(0) } },
	/* 71 */ { "DisposeWindow", { RES(66) } },
	/* 72 */ { "MemError", { { 0 } } },
	/* 73 */ { "GetPtrSize", { RES(66) } },
	/* 74 */ { "MemError", { { 0 } } },
	/* 75 */ { "NewPtr", { IMM(170) } },
	/* 76 */ { "GetNewDialog", { IMM(128), RES(75), IMM(-1) } },
	/* 77 */ { "DisposeDialog", { RES(75) } },
	/* 78 */ { "GetPtrSize", { RES(75) } },
	/* 79 */ { "CloseWindow", { PTR(CR_A) } },
	/* 80 */ { "FrontWindow", { { 0 } } },
};

static void fxcr_rect(uint8_t *p, int top, int left, int bottom, int right)
{
	fx_put32(p, (uint32_t)top << 16 | (uint32_t)left);
	fx_put32(p + 4, (uint32_t)bottom << 16 | (uint32_t)right);
}

static size_t fx_ctlrecord(uint8_t *b, size_t cap)
{
	uint8_t *data, *user;
	size_t len;

	fs_routines = &fxcr_routines;
	len = fs_build(b, cap, fxcr_calls, sizeof fxcr_calls / sizeof fxcr_calls[0], &data);
	fs_routines = NULL;
	if (len == 0)
		return 0;
	user = data + FS_USER_AT;
	fxcr_rect(user + CR_RECT_A, 60, 60, 260, 360);
	fxcr_rect(user + CR_RECT_1, 10, 12, 30, 90);
	fxcr_rect(user + CR_RECT_2, 40, 12, 56, 200);
	fxcr_rect(user + CR_RECT_N, 65, 15, 85, 95);
	memcpy(user + CR_TITLE, "\006Record", 7);
	user[CR_ONE + 1] = 1;
	fx_put32(user + CR_REFCON, 0x0BADCAFEu);
	fxcr_rect(user + CR_WIDE, 0, 0, 100, 200);
	fxcr_rect(user + CR_VIEW, 0, 0, 100, 200);
	fxcr_rect(user + CR_LVIEW, 110, 10, 150, 70);
	fxcr_rect(user + CR_CELLS, 0, 0, 2, 1);
	return len;
}

#undef COPY
#endif
