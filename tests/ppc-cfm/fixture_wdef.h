/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The window definition fixture: a PEF application whose window is made, drawn and disposed of by 68K code, a 'WDEF' resource of its own
   (the sidecar resource file, made by tests/ppc-cfm/check_wdef_pef.sh from tests/ppc-cfm/wdef1/wdef.s), as the Window Manager does for a
   window whose definition ID names a 'WDEF' of the resource chain (Macintosh Toolbox Essentials, Window Manager, "Defining Your Own
   Windows": the definition ID is 16 times the resource ID plus the variation code; Inside Macintosh: PowerPC System Software, Mixed
   Mode Manager: the 68K code runs on the 68K emulator, called from PowerPC code). Its main calls, from InterfaceLib, InitGraf(&qd.thePort),
   InitWindows, NewCWindow (invisible, definition ID 128 * 16 + 3), ShowWindow, DisposeWindow and GetResource('WDEF', 128), and reads, with
   loads, the counters that the definition function keeps in its own resource (24 bytes at offset 4, tests/m68k-classic/cdef1/cdef1.inc
   CNT_*), and writes the 80 bytes of results to file 1 with StdCLib's write (words of the guest's big-endian order):
     0 the WindowPtr   1 the resource handle   2 the pointer it holds
     14 to 19 the counters: wNew count and the variation code (2 halfwords), wDraw count and two spare halfwords, wCalcRgns count and
        wDispose count (2 halfwords), then four spare bytes
   It returns 0 if write wrote all of it. Built like fixture_cdef.h, whose helpers it uses. */
#ifndef FIXTURE_WDEF_H
#define FIXTURE_WDEF_H

#include "fixture_cdef.h"

enum { FXWD_IMPORTS = 7, FXWD_COUNTERS_IN_RESOURCE = 4, FXWD_COUNTERS_LEN = 24 };

enum { FXWD_I_INITGRAF, FXWD_I_INITWINDOWS, FXWD_I_NEWCWINDOW, FXWD_I_SHOWWINDOW, FXWD_I_DISPOSEWINDOW, FXWD_I_GETRESOURCE, FXWD_I_WRITE };

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_wdef(uint8_t *b)
{
	static const char *const names[FXWD_IMPORTS] = { "InitGraf", "InitWindows", "NewCWindow", "ShowWindow", "DisposeWindow", "GetResource",
		"write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	unsigned i;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -80));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXK_THEPORT_AT));  /* InitGraf(&qd.thePort) */
	fxk_call(&a, FXWD_I_INITGRAF);
	fxk_call(&a, FXWD_I_INITWINDOWS);
	fxk_li(&a, 3, 0);                                       /* NewCWindow(NULL, &rect, title, false, 128 * 16 + 3, -1, true, 0) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXK_WRECT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXK_WTITLE_AT));
	fxk_li(&a, 6, 0);
	fxk_li(&a, 7, 128 * 16 + 3);
	fxk_li(&a, 8, -1);
	fxk_li(&a, 9, 1);
	fxk_li(&a, 10, 0);
	fxk_call(&a, FXWD_I_NEWCWINDOW);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 31, 3));                 /* mr r31, r3 */
	fxk_store(&a, 31, 0);
	fx_emit(&a, fx_x(FX_XO_OR, 31, 3, 31));                 /* ShowWindow(window): the window is drawn */
	fxk_call(&a, FXWD_I_SHOWWINDOW);
	fx_emit(&a, fx_x(FX_XO_OR, 31, 3, 31));                 /* DisposeWindow(window) */
	fxk_call(&a, FXWD_I_DISPOSEWINDOW);
	fx_emit(&a, fx_d(FX_OP_ADDIS, 3, 0, 0x5744));           /* GetResource('WDEF', 128) */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 0x4546));
	fxk_li(&a, 4, 128);
	fxk_call(&a, FXWD_I_GETRESOURCE);
	fxk_store(&a, 3, 1);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 0));                  /* the resource's pointer */
	fxk_store(&a, 4, 2);
	for (i = 0; i < FXWD_COUNTERS_LEN / 4; i++) {            /* its counters, to out[14 ...] */
		fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, FXWD_COUNTERS_IN_RESOURCE + 4 * (int)i));
		fxk_store(&a, 5, 14 + i);
	}
	fxk_li(&a, 3, 1);                                       /* write(1, out, 80) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXK_OUT_AT));
	fxk_li(&a, 5, FXK_OUT_LEN);
	fxk_call(&a, FXWD_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXK_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 80));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXK_MAX, a.w, a.n, FXK_DATA_LEN, names, FXWD_IMPORTS, &data);
	if (len == 0)
		return 0;
	data[FXK_WRECT_AT + 1] = 60;  data[FXK_WRECT_AT + 3] = 10;                          /* top 60, left 10 */
	data[FXK_WRECT_AT + 5] = 220; data[FXK_WRECT_AT + 7] = 0xFF;                        /* bottom 220, right 255 */
	memcpy(data + FXK_WTITLE_AT, "\006Window", 7);
	return len;
}

#endif
