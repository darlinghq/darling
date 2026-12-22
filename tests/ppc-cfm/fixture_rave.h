/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The QuickDraw 3D RAVE fixture: a PEF application that imports the RAVE functions from the CFM library "QuickDraw(TM) 3D
   Accelerator" (the (TM) is the Mac Roman byte 0xAA), so that the launch stops if RAVE.framework is not behind that name or
   lacks one of them. It calls
     QADeviceGetFirstEngine(NULL)                       an engine (not NULL)
     QAEngineGestalt(engine, kQAGestalt_Revision, &v)   kQANoErr (0) and 1
     QAEngineGestalt(engine, kQAGestalt_ASCIINameLength, &v)   kQANoErr and a nonzero length
     QAEngineGestalt(engine, 999, &v)                   kQAGestaltUnknown (6)
   and writes the six results, a big-endian word each, to file 1 with StdCLib's write. The other imports are only looked
   up. Checked by tests/ppc-cfm/check_rave_pef.sh. Built like fixture_quesa.h. */
#ifndef FIXTURE_RAVE_H
#define FIXTURE_RAVE_H

#include "fixture.h"

/* The names that are called come first, in this order; write (StdCLib) is the last import */
static const char *const fxqa_names[] = {
	"QADeviceGetFirstEngine", "QAEngineGestalt",
	/* only looked up */
	"QADeviceGetNextEngine", "QAEngineCheckDevice", "QAEngineEnable", "QAEngineDisable", "QADrawContextNew",
	"QADrawContextDelete", "QATextureNew", "QATextureDetach", "QATextureDelete", "QABitmapNew", "QABitmapDetach",
	"QABitmapDelete", "QAColorTableNew", "QAColorTableDelete", "QAAccessTexture", "QAAccessTextureEnd",
	"QAAccessBitmap", "QAAccessBitmapEnd",
	"write",
};

enum {
	FXQA_MAX = FX_MAX,
	FXQA_IMPORTS = sizeof fxqa_names / sizeof fxqa_names[0],
	FXQA_SLOT_FIRST = 8, FXQA_SLOT_GESTALT = 12,
	FXQA_SLOT_WRITE = 8 + 4 * (FXQA_IMPORTS - 1),
	FXQA_VALUE_AT = 8 + 4 * FXQA_IMPORTS + 8,           /* a word for the gestalt answers */
	FXQA_OUT_AT = FXQA_VALUE_AT + 12, FXQA_OUT_LEN = 24,
	FXQA_DATA_LEN = FXQA_OUT_AT + FXQA_OUT_LEN + 8,
};

static void fxqa_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

static void fxqa_data(struct fx_asm *a, unsigned rt, int at)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 2, at));
}

/* Calls the import of slot and stores r3 at out (r2 + out) */
static void fxqa_call_store(struct fx_asm *a, unsigned slot, int out)
{
	fx_call(a, slot);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, out));
}

/* QAEngineGestalt(engine saved at out, selector, &value), the status at out + 4 and the value read at out + 8 */
static void fxqa_gestalt(struct fx_asm *a, int selector, int out)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 2, FXQA_OUT_AT));
	fxqa_li(a, 4, selector);
	fxqa_data(a, 5, FXQA_VALUE_AT);
	fxqa_call_store(a, FXQA_SLOT_GESTALT, out);
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 2, FXQA_VALUE_AT));
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, out + 4));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_rave(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));

	fxqa_li(&a, 3, 0);                                                    /* QADeviceGetFirstEngine(NULL) */
	fxqa_call_store(&a, FXQA_SLOT_FIRST, FXQA_OUT_AT);
	/* the result words: 0 engine, 1 and 2 revision (status, value), 3 and 4 name length (status, value), 5 unknown selector status;
	   the gestalt helper writes a status at out and the value at out + 4, so the words are laid out 1,2 / 3,4 and the last
	   status at 5 (its value is not kept) */
	fxqa_gestalt(&a, 4, FXQA_OUT_AT + 4);
	fxqa_gestalt(&a, 5, FXQA_OUT_AT + 12);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXQA_OUT_AT));
	fxqa_li(&a, 4, 999);
	fxqa_data(&a, 5, FXQA_VALUE_AT);
	fxqa_call_store(&a, FXQA_SLOT_GESTALT, FXQA_OUT_AT + 20);

	fxqa_li(&a, 3, 1);                                                    /* write(1, results, 24) */
	fxqa_data(&a, 4, FXQA_OUT_AT);
	fxqa_li(&a, 5, FXQA_OUT_LEN);
	fx_call(&a, FXQA_SLOT_WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXQA_OUT_LEN));                    /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app_from(b, FXQA_MAX, "QuickDraw\252 3D Accelerator", a.w, a.n, FXQA_DATA_LEN, fxqa_names, FXQA_IMPORTS, &data);
	return len;
}

#endif
