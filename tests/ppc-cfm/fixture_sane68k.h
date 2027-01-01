/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The fixture of SANE in 68K code of a PowerPC application: a PEF application of InterfaceLib calls a 68K routine of its own through
   the Mixed Mode Manager, as it calls a 68K definition procedure. The routine adds 2 and 3 with _FP68K (Apple Numerics Manual, Part III:
   the source's address, the destination's and the operation word on the stack) and returns the sum as a long. The fixture writes the
   result (one word) to file 1 with StdCLib's write and returns 0 if write wrote it all. Built like fixture_mbar.h. */
#ifndef FIXTURE_SANE68K_H
#define FIXTURE_SANE68K_H

#include "fixture_toolbox.h"

enum { FXSN_NEWDESC, FXSN_CALL, FXSN_WRITE, FXSN_IMPORTS };
static const char *const fxsn_names[FXSN_IMPORTS] = { "NewRoutineDescriptor", "CallUniversalProc", "write" };
enum { FXSN_OUT_AT = 64, FXSN_CODE_AT = 68, FXSN_DATA_LEN = 160, FXSN_PROCINFO = 0x30 /* Pascal, no parameters, a long result */ };

static size_t fx_sane68k(uint8_t *b)
{
	static const uint16_t code[] = {
		0x4FEF, 0xFFF4,                         /* lea -12(sp),sp: an extended x */
		0x487A, 0x002E, 0x486F, 0x0004, 0x3F3C, 0x200E, 0xA9EB,  /* x = three (FOZ2X of an integer) */
		0x487A, 0x0022, 0x486F, 0x0004, 0x3F3C, 0x2000, 0xA9EB,  /* x += two (FOADD of an integer) */
		0x486F, 0x0000, 0x486F, 0x0014, 0x3F3C, 0x2810, 0xA9EB,  /* the result = x (FOX2Z to a long) */
		0x4FEF, 0x000C, 0x4E75,                 /* lea 12(sp),sp; rts */
		0x0003, 0x0002,                         /* three, two */
	};
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	unsigned i;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -96));
	fxt_data_ptr(&a, 3, FXSN_CODE_AT);               /* upp = NewRoutineDescriptor(code, procInfo, kM68kISA) */
	fxt_li(&a, 4, FXSN_PROCINFO);
	fxt_li(&a, 5, 0);
	fxt_call(&a, FXSN_NEWDESC);
	fxt_li(&a, 4, FXSN_PROCINFO);                    /* result = CallUniversalProc(upp, procInfo) */
	fxt_call(&a, FXSN_CALL);
	fxt_store_r3(&a, FXSN_OUT_AT);
	fxt_li(&a, 3, 1);                               /* write(1, &result, 4) */
	fxt_data_ptr(&a, 4, FXSN_OUT_AT);
	fxt_li(&a, 5, 4);
	fxt_call(&a, FXSN_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, 4));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 96));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FX_MAX, a.w, a.n, FXSN_DATA_LEN, fxsn_names, FXSN_IMPORTS, &data);
	if (len == 0)
		return 0;
	for (i = 0; i < sizeof code / sizeof code[0]; i++) {
		data[FXSN_CODE_AT + 2 * i] = (uint8_t)(code[i] >> 8);
		data[FXSN_CODE_AT + 2 * i + 1] = (uint8_t)code[i];
	}
	return len;
}

#endif
