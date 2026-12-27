/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The remembered depth fixture: a PEF application that wants a screen of 8 bits. It calls InitGraf, reads the depth of the main device (its pixel
   map's pixelSize: Imaging With QuickDraw, "Graphics Devices"), calls SetDepth(GetMainDevice(), 8, 1, 1), reads the depth again, puts the
   first one back with SetDepth, as programs do when they quit, reads it a third time, and writes the record (FXDK_REC_LEN bytes: the three
   depths, then the results of the two SetDepth calls, 16 bits each) to file 1 with StdCLib's write. It returns 0 if write wrote all of it.
   tests/ppc-cfm/check_depthkeep_pef.sh launches it repeatedly. Built like fixture_screenmode.h. */
#ifndef FIXTURE_DEPTHKEEP_H
#define FIXTURE_DEPTHKEEP_H

#include "fixture_toolbox.h"

enum {
	FXDK_IMPORTS = 4,        /* InitGraf, GetMainDevice and SetDepth from InterfaceLib, then StdCLib's write */
	FXDK_INITGRAF = 0, FXDK_MAINDEVICE = 1, FXDK_SETDEPTH = 2, FXDK_WRITE = 3,
	FXDK_QD_AT = 32,                         /* the QuickDraw globals, 206 bytes */
	FXDK_THEPORT_AT = FXDK_QD_AT + 202,
	FXDK_REC_AT = FXDK_QD_AT + 208,
	FXDK_REC_LEN = 10,
	FXDK_DATA_LEN = FXDK_REC_AT + 16,
	FXDK_GD_PMAP = 22, FXDK_PM_PIXELSIZE = 32,
	FXDK_WANTED = 8,
	FXDK_OP_LHZ = 40, FXDK_OP_STH = 44,
};

static const char *const fxdk_names[FXDK_IMPORTS] = { "InitGraf", "GetMainDevice", "SetDepth", "write" };

/* The depth of the main device goes to the record's field at `at` */
static void fxdk_read_depth(struct fx_asm *a, int at)
{
	fxt_call(a, FXDK_MAINDEVICE);
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 3, 0));               /* **device */
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 3, FXDK_GD_PMAP));
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 3, 0));               /* **gdPMap */
	fx_emit(a, fx_d(FXDK_OP_LHZ, 0, 3, FXDK_PM_PIXELSIZE));
	fxt_data_ptr(a, 4, FXDK_REC_AT);
	fx_emit(a, fx_d(FXDK_OP_STH, 0, 4, at));
}

/* SetDepth(GetMainDevice(), the depth, 1, 1), the depth being FXDK_WANTED or the first field of the record; its result goes to `at` */
static void fxdk_set_depth(struct fx_asm *a, int wanted, int at)
{
	fxt_call(a, FXDK_MAINDEVICE);
	if (wanted) {
		fxt_li(a, 4, FXDK_WANTED);
	} else {
		fxt_data_ptr(a, 4, FXDK_REC_AT);
		fx_emit(a, fx_d(FXDK_OP_LHZ, 4, 4, 0));
	}
	fxt_li(a, 5, 1);
	fxt_li(a, 6, 1);
	fxt_call(a, FXDK_SETDEPTH);
	fxt_data_ptr(a, 4, FXDK_REC_AT);
	fx_emit(a, fx_d(FXDK_OP_STH, 3, 4, at));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_depthkeep(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));

	fxt_data_ptr(&a, 3, FXDK_THEPORT_AT);                /* InitGraf(&qd.thePort) */
	fxt_call(&a, FXDK_INITGRAF);
	fxdk_read_depth(&a, 0);
	fxdk_set_depth(&a, 1, 6);
	fxdk_read_depth(&a, 2);
	fxdk_set_depth(&a, 0, 8);
	fxdk_read_depth(&a, 4);
	fxt_li(&a, 3, 1);                                   /* write(1, the record, FXDK_REC_LEN) */
	fxt_data_ptr(&a, 4, FXDK_REC_AT);
	fxt_li(&a, 5, FXDK_REC_LEN);
	fxt_call(&a, FXDK_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXDK_REC_LEN));   /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXT_MAX, a.w, a.n, FXDK_DATA_LEN, fxdk_names, FXDK_IMPORTS, &data);
	if (len == 0)
		return 0;
	memset(data + FXDK_REC_AT, 0xEE, FXDK_REC_LEN);
	return len;
}

#endif
