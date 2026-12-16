/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The menu bar height fixture: a PEF application calls InitGraf, hides the menu bar the way a classic program does, with
   LMSetMBarHeight(0), and asks GetMBarHeight; it then shows the bar again with LMSetMBarHeight(20) and asks again. It writes the two
   answers (a word each, 8 bytes) to file 1 with StdCLib's write and returns 0 if write wrote all of them. The global MBarHeight is
   the height of the menu bar, 0 while it is hidden (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager):
   tests/ppc-cfm/check_mbar_pef.sh checks that the first answer is 0 and the second is the height of a shown bar. Built like
   fixture_screenmode.h. */
#ifndef FIXTURE_MBAR_H
#define FIXTURE_MBAR_H

#include "fixture_toolbox.h"

enum {
	FXB_IMPORTS = 4,        /* InitGraf, LMSetMBarHeight and GetMBarHeight from InterfaceLib, then StdCLib's write */
	FXB_INITGRAF = 0, FXB_SETHEIGHT = 1, FXB_GETHEIGHT = 2, FXB_WRITE = 3,
	FXB_QD_AT = 24,                         /* the QuickDraw globals, 206 bytes (thePort at their end) */
	FXB_THEPORT_AT = FXB_QD_AT + 202,
	FXB_OUT_AT = FXB_QD_AT + 208,
	FXB_OUT_LEN = 8,
	FXB_DATA_LEN = FXB_OUT_AT + FXB_OUT_LEN,
};

static const char *const fxb_names[FXB_IMPORTS] = { "InitGraf", "LMSetMBarHeight", "GetMBarHeight", "write" };

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_mbar(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));

	fxt_data_ptr(&a, 3, FXB_THEPORT_AT);                /* InitGraf(&qd.thePort) */
	fxt_call(&a, FXB_INITGRAF);
	fxt_li(&a, 3, 0);                                   /* LMSetMBarHeight(0) */
	fxt_call(&a, FXB_SETHEIGHT);
	fxt_call(&a, FXB_GETHEIGHT);                        /* first = GetMBarHeight() */
	fxt_store_r3(&a, FXB_OUT_AT);
	fxt_li(&a, 3, 20);                                  /* LMSetMBarHeight(20) */
	fxt_call(&a, FXB_SETHEIGHT);
	fxt_call(&a, FXB_GETHEIGHT);                        /* second = GetMBarHeight() */
	fxt_store_r3(&a, FXB_OUT_AT + 4);
	fxt_li(&a, 3, 1);                                   /* write(1, &out, 8) */
	fxt_data_ptr(&a, 4, FXB_OUT_AT);
	fxt_li(&a, 5, FXB_OUT_LEN);
	fxt_call(&a, FXB_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXB_OUT_LEN));   /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXT_MAX, a.w, a.n, FXB_DATA_LEN, fxb_names, FXB_IMPORTS, &data);
	if (len == 0)
		return 0;
	memset(data + FXB_OUT_AT, 0xEE, FXB_OUT_LEN);
	return len;
}

#endif
