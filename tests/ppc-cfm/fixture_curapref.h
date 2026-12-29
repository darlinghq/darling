/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The CurApRefNum fixture: a PEF application reads the low-memory global CurApRefNum (0x900) as the inline LMGetCurApRefNum of the
   Universal Interfaces does, and asks PBGetFCBInfo about that reference number (Inside Macintosh: Files, "CurApRefNum", PBGetFCBInfo).
   It writes 38 bytes to file 1: the reference number and the result of the call (halfwords), then the 34 bytes of the name buffer.
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_curapref_pef.sh checks the values. */
#ifndef FIXTURE_CURAPREF_H
#define FIXTURE_CURAPREF_H

#include "fixture.h"

enum {
	FXCUR_MAX = 1024,
	FXCUR_IMPORTS = 2,       /* PBGetFCBInfoSync from InterfaceLib, then StdCLib's write */
	FXCUR_SLOTS_AT = 8,
	FXCUR_PB_AT = 24,        /* the FCBPBRec, 64 bytes */
	FXCUR_OUT_AT = 96, FXCUR_OUT_LEN = 38,
	FXCUR_DATA_LEN = FXCUR_OUT_AT + FXCUR_OUT_LEN,
	FXCUR_OP_LHZ = 40, FXCUR_OP_STH = 44,
};

static void fxcur_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXCUR_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_curapref(uint8_t *b)
{
	static const char *const names[FXCUR_IMPORTS] = { "PBGetFCBInfoSync", "write" };
	struct fx_asm a;
	uint8_t *data;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FXCUR_OP_LHZ, 4, 0, 0x900));             /* CurApRefNum */
	fx_emit(&a, fx_d(FXCUR_OP_STH, 4, 2, FXCUR_OUT_AT));
	fx_emit(&a, fx_d(FXCUR_OP_STH, 4, 2, FXCUR_PB_AT + 24));    /* ioRefNum */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXCUR_OUT_AT + 4));
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXCUR_PB_AT + 18));     /* ioNamePtr */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXCUR_PB_AT));
	fxcur_call(&a, 0);
	fx_emit(&a, fx_d(FXCUR_OP_STH, 3, 2, FXCUR_OUT_AT + 2));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));                 /* write(1, out, 38) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXCUR_OUT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, FXCUR_OUT_LEN));
	fxcur_call(&a, 1);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXCUR_OUT_LEN));       /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	return fx_import_app(b, FXCUR_MAX, a.w, a.n, FXCUR_DATA_LEN, names, FXCUR_IMPORTS, &data);
}

#endif
