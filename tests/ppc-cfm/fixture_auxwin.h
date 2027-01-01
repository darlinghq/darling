/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The GetAuxWin fixture: a PEF application calls GetAuxWin(NIL, &awHndl) from InterfaceLib (Imaging With QuickDraw, "Color Window Manager": the
   Boolean is FALSE when the window has no auxiliary window record of its own, and awHndl is then the handle of the default record, whose awCTable is
   the handle of a window color table) and writes the 24 bytes of results to file 1 with StdCLib's write (words of the guest's big-endian order):
     0 the result (the Boolean in the low byte)   1 awHndl   2 the master pointer of awHndl   3 awCTable (offset 8 of the record)
     4 ctSize of that table (a halfword at offset 6)   5 the part code of its last entry (a halfword at offset 104)
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_auxwin_pef.sh checks the values. Built like fixture_drvq.h. */
#ifndef FIXTURE_AUXWIN_H
#define FIXTURE_AUXWIN_H

#include "fixture.h"

enum {
	FXAW_MAX = 2048,
	FXAW_IMPORTS = 2,       /* GetAuxWin from InterfaceLib, then StdCLib's write */
	FXAW_SLOTS_AT = 8,
	FXAW_PLACE_AT = 24,     /* the VAR parameter, 4 bytes */
	FXAW_OUT_AT = 28, FXAW_OUT_LEN = 24,
	FXAW_DATA_LEN = FXAW_OUT_AT + FXAW_OUT_LEN,
	FXAW_OP_LHZ = 40,
};

enum { FXAW_I_AUXWIN, FXAW_I_WRITE };

static void fxaw_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXAW_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxaw_out(struct fx_asm *a, unsigned rs, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_STW, rs, 2, FXAW_OUT_AT + 4 * (int)index));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_auxwin(uint8_t *b)
{
	static const char *const names[FXAW_IMPORTS] = { "GetAuxWin", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 30, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 0));                  /* the window: NIL */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXAW_PLACE_AT));
	fxaw_call(&a, FXAW_I_AUXWIN);
	fxaw_out(&a, 3, 0);
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 2, FXAW_PLACE_AT));       /* r30 = awHndl */
	fxaw_out(&a, 30, 1);
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 30, 0));                 /* r30 = the record */
	fxaw_out(&a, 30, 2);
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 30, 8));                 /* r30 = awCTable */
	fxaw_out(&a, 30, 3);
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 30, 0));                 /* r30 = the table */
	fx_emit(&a, fx_d(FXAW_OP_LHZ, 5, 30, 6));
	fxaw_out(&a, 5, 4);
	fx_emit(&a, fx_d(FXAW_OP_LHZ, 5, 30, 104));
	fxaw_out(&a, 5, 5);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));                  /* write(1, out, 24) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXAW_OUT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, FXAW_OUT_LEN));
	fxaw_call(&a, FXAW_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXAW_OUT_LEN));        /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXAW_MAX, a.w, a.n, FXAW_DATA_LEN, names, FXAW_IMPORTS, &data);
	(void)data;
	return len;
}

#endif
