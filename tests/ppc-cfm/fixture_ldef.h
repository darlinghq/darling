/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The list definition fixture: a PEF application whose list is drawn by 68K code, an 'LDEF' resource of its own (the sidecar resource file, made by
   tests/ppc-cfm/check_ldef_pef.sh from tests/ppc-cfm/ldef_count.s), as the List Manager does for LNew with a theProc that names an 'LDEF' of the
   resource chain (Macintosh Toolbox Essentials, List Manager, "Defining Your Own List"; Inside Macintosh: PowerPC System Software, Mixed Mode
   Manager: the 68K code runs on the 68K emulator, called from PowerPC code). Its main calls, from InterfaceLib, InitGraf(&qd.thePort),
   InitWindows, NewCWindow, LNew (view 10,10 to 90,160, data bounds 0,0 to 0,1, cell size 0, theProc 128, drawn, a vertical scroll bar),
   LAddRow(1, 0), LSetCell of 5 bytes into the cell (0, 0), LDispose and GetResource('LDEF', 128), reads the list record through the ListHandle
   and the counters the definition keeps in its own resource, and writes the 48 bytes of results to file 1 with StdCLib's write (words of the
   guest's big-endian order):
     0 the WindowPtr          1 the list               2 rView top, left        3 rView bottom, right
     4 LAddRow's result       5 dataBounds bottom, right after LAddRow          6 the 'LDEF' resource's handle
     7 to 9 the counters of the definition function: lInitMsg and lDrawMsg counts, lCloseMsg count and the count of the other messages, the
        list that lInitMsg came with
     10, 11 the cell rectangle the definition got with its first lDrawMsg: top, left, then bottom, right
   It returns 0 if write wrote all of it. Built like fixture_cdef.h, with fx_import_app's container, loader and relocations. */
#ifndef FIXTURE_LDEF_H
#define FIXTURE_LDEF_H

#include "fixture.h"

enum {
	FXL_MAX = 2048,
	FXL_IMPORTS = 9,       /* InitGraf, InitWindows, NewCWindow, LNew, LAddRow, LSetCell, LDispose, GetResource from InterfaceLib, then StdCLib's write */
	FXL_SLOTS_AT = 8,
	FXL_QD_AT = 48,        /* the QuickDraw globals record, 206 bytes, thePort in its last four */
	FXL_THEPORT_AT = FXL_QD_AT + 206 - 4,
	FXL_WRECT_AT = 256, FXL_VIEW_AT = 264, FXL_BOUNDS_AT = 272, FXL_WTITLE_AT = 280, FXL_CELL_AT = 288,
	FXL_OUT_AT = 296, FXL_OUT_LEN = 48,
	FXL_DATA_LEN = FXL_OUT_AT + FXL_OUT_LEN,
	FXL_COUNTERS_IN_LDEF = 4,  /* where ldef_count.s keeps its counters, from the start of the resource */
	FXL_BEQ = 0x41820000,      /* bc 12, 2 (beq in cr0), the displacement set by fx_branch_to */
};

enum { FXL_I_INITGRAF, FXL_I_INITWINDOWS, FXL_I_NEWCWINDOW, FXL_I_LNEW, FXL_I_LADDROW, FXL_I_LSETCELL, FXL_I_LDISPOSE, FXL_I_GETRESOURCE,
	FXL_I_WRITE };

static void fxl_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXL_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxl_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* out[index] = the word in register r */
static void fxl_store(struct fx_asm *a, unsigned r, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_STW, r, 2, FXL_OUT_AT + 4 * (int)index));
}

/* out[index] = the word at offset of the block whose handle is in register h */
static void fxl_field(struct fx_asm *a, unsigned h, int offset, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 4, h, 0));
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 4, offset));
	fxl_store(a, 5, index);
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_ldef(uint8_t *b)
{
	static const char *const names[FXL_IMPORTS] = { "InitGraf", "InitWindows", "NewCWindow", "LNew", "LAddRow", "LSetCell", "LDispose",
		"GetResource", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	unsigned no_list, no_resource;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -80));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_STW, 30, 1, 72));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXL_THEPORT_AT));  /* InitGraf(&qd.thePort) */
	fxl_call(&a, FXL_I_INITGRAF);
	fxl_call(&a, FXL_I_INITWINDOWS);
	fxl_li(&a, 3, 0);                                       /* NewCWindow(NULL, &rect, title, true, documentProc, -1, true, 0) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXL_WRECT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXL_WTITLE_AT));
	fxl_li(&a, 6, 1);
	fxl_li(&a, 7, 0);
	fxl_li(&a, 8, -1);
	fxl_li(&a, 9, 1);
	fxl_li(&a, 10, 0);
	fxl_call(&a, FXL_I_NEWCWINDOW);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 31, 3));                 /* mr r31, r3 */
	fxl_store(&a, 31, 0);
	/* LNew(&view, &bounds, cell size 0, 128, window, true, false, false, true): the ninth parameter is on the stack */
	fxl_li(&a, 0, 1);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 56));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXL_VIEW_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXL_BOUNDS_AT));
	fxl_li(&a, 5, 0);
	fxl_li(&a, 6, 128);
	fx_emit(&a, fx_x(FX_XO_OR, 31, 7, 31));                 /* mr r7, r31 */
	fxl_li(&a, 8, 1);
	fxl_li(&a, 9, 0);
	fxl_li(&a, 10, 0);
	fxl_call(&a, FXL_I_LNEW);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 30, 3));                 /* mr r30, r3 */
	fxl_store(&a, 30, 1);
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 30, 0));              /* no list: nothing more to ask of it */
	no_list = fx_emit(&a, FXL_BEQ);
	fxl_field(&a, 30, 0, 2);                                /* rView */
	fxl_field(&a, 30, 4, 3);
	fxl_li(&a, 3, 1);                                       /* LAddRow(1, 0, list) */
	fxl_li(&a, 4, 0);
	fx_emit(&a, fx_x(FX_XO_OR, 30, 5, 30));
	fxl_call(&a, FXL_I_LADDROW);
	fxl_store(&a, 3, 4);
	fxl_field(&a, 30, 76, 5);                               /* dataBounds bottom, right */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXL_CELL_AT));       /* LSetCell(data, 5, (0, 0), list) */
	fxl_li(&a, 4, 5);
	fxl_li(&a, 5, 0);
	fx_emit(&a, fx_x(FX_XO_OR, 30, 6, 30));
	fxl_call(&a, FXL_I_LSETCELL);
	fx_emit(&a, fx_x(FX_XO_OR, 30, 3, 30));                 /* LDispose(list) */
	fxl_call(&a, FXL_I_LDISPOSE);
	fx_branch_to(&a, no_list, a.n, 0xFFFC);
	fx_emit(&a, fx_d(FX_OP_ADDIS, 3, 0, 0x4C44));           /* GetResource('LDEF', 128) */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 0x4546));
	fxl_li(&a, 4, 128);
	fxl_call(&a, FXL_I_GETRESOURCE);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 30, 3));
	fxl_store(&a, 30, 6);
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 30, 0));
	no_resource = fx_emit(&a, FXL_BEQ);                     /* past the counters */
	fxl_field(&a, 30, FXL_COUNTERS_IN_LDEF, 7);
	fxl_field(&a, 30, FXL_COUNTERS_IN_LDEF + 4, 8);
	fxl_field(&a, 30, FXL_COUNTERS_IN_LDEF + 8, 9);
	fxl_field(&a, 30, FXL_COUNTERS_IN_LDEF + 12, 10);
	fxl_field(&a, 30, FXL_COUNTERS_IN_LDEF + 16, 11);
	fx_branch_to(&a, no_resource, a.n, 0xFFFC);
	fxl_li(&a, 3, 1);                                       /* write(1, out, 48) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXL_OUT_AT));
	fxl_li(&a, 5, FXL_OUT_LEN);
	fxl_call(&a, FXL_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXL_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 1, 72));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 80));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXL_MAX, a.w, a.n, FXL_DATA_LEN, names, FXL_IMPORTS, &data);
	if (len == 0)
		return 0;
	data[FXL_WRECT_AT + 1] = 60;  data[FXL_WRECT_AT + 3] = 10;                          /* top 60, left 10 */
	data[FXL_WRECT_AT + 5] = 220; data[FXL_WRECT_AT + 7] = 0xFF;                        /* bottom 220, right 255 */
	data[FXL_VIEW_AT + 1] = 10;   data[FXL_VIEW_AT + 3] = 10;                           /* top 10, left 10 */
	data[FXL_VIEW_AT + 5] = 90;   data[FXL_VIEW_AT + 7] = 160;                          /* bottom 90, right 160 */
	data[FXL_BOUNDS_AT + 7] = 1;                                                       /* 0, 0 to 0, 1: no rows, one column */
	memcpy(data + FXL_WTITLE_AT, "\004List", 5);
	memcpy(data + FXL_CELL_AT, "robot", 5);
	return len;
}

#endif
