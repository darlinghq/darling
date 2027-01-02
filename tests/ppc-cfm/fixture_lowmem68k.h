/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Lubos Dolezel */
/* The fixture of the startup globals in 68K code of a PowerPC application: a PEF application of InterfaceLib reads the global timing variables
   with the LMGet calls, then calls a 68K routine of its own through a routine descriptor with the address of a record. The routine reads
   TimeDBRA, TimeSCCDB, TimeSCSIDB, ScrVRes and ScrHRes from low memory into the record, one word each, and last 1000000 divided by TimeDBRA.
   The fixture writes the three LMGet results (long words) and the record to file 1 with StdCLib's write and returns 0 if write wrote it
   all. Built like fixture_sane68k.h. */
#ifndef FIXTURE_LOWMEM68K_H
#define FIXTURE_LOWMEM68K_H

#include "fixture_toolbox.h"

enum { FXLM_DBRA, FXLM_SCC, FXLM_SCSI, FXLM_NEWDESC, FXLM_CALL, FXLM_WRITE, FXLM_IMPORTS };
static const char *const fxlm_names[FXLM_IMPORTS] = { "LMGetTimeDBRA", "LMGetTimeSCCDB", "LMGetTimeSCSIDB", "NewRoutineDescriptor",
	"CallUniversalProc", "write" };
enum { FXLM_OUT_AT = 64, FXLM_RECORD_AT = FXLM_OUT_AT + 12, FXLM_OUT_LEN = 24, FXLM_CODE_AT = 96, FXLM_DATA_LEN = 160,
	FXLM_PROCINFO = 0xC0 /* Pascal, no result, one parameter of 4 bytes */ };

static size_t fx_lowmem68k(uint8_t *b)
{
	static const uint16_t code[] = {
		0x206F, 0x0004,                         /* movea.l 4(sp),a0: the record */
		0x30F8, 0x0D00, 0x30F8, 0x0D02, 0x30F8, 0x0DA6,  /* move.w TimeDBRA,(a0)+; TimeSCCDB; TimeSCSIDB */
		0x30F8, 0x0102, 0x30F8, 0x0104,         /* move.w ScrVRes,(a0)+; ScrHRes */
		0x203C, 0x000F, 0x4240, 0x80F8, 0x0D00, 0x30C0,  /* move.l #1000000,d0; divu.w TimeDBRA,d0; move.w d0,(a0)+ */
		0x205F, 0x588F, 0x4ED0,                 /* movea.l (sp)+,a0; addq.l #4,sp; jmp (a0) */
	};
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	unsigned i;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -96));
	for (i = 0; i < 3; i++) {
		fxt_call(&a, FXLM_DBRA + i);
		fxt_store_r3(&a, FXLM_OUT_AT + 4 * i);
	}
	fxt_data_ptr(&a, 3, FXLM_CODE_AT);               /* upp = NewRoutineDescriptor(code, procInfo, kM68kISA) */
	fxt_li(&a, 4, FXLM_PROCINFO);
	fxt_li(&a, 5, 0);
	fxt_call(&a, FXLM_NEWDESC);
	fxt_li(&a, 4, FXLM_PROCINFO);                    /* CallUniversalProc(upp, procInfo, &record) */
	fxt_data_ptr(&a, 5, FXLM_RECORD_AT);
	fxt_call(&a, FXLM_CALL);
	fxt_li(&a, 3, 1);                                /* write(1, the results and the record, 24) */
	fxt_data_ptr(&a, 4, FXLM_OUT_AT);
	fxt_li(&a, 5, FXLM_OUT_LEN);
	fxt_call(&a, FXLM_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXLM_OUT_LEN));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 96));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FX_MAX, a.w, a.n, FXLM_DATA_LEN, fxlm_names, FXLM_IMPORTS, &data);
	if (len == 0)
		return 0;
	for (i = 0; i < sizeof code / sizeof code[0]; i++) {
		data[FXLM_CODE_AT + 2 * i] = (uint8_t)(code[i] >> 8);
		data[FXLM_CODE_AT + 2 * i + 1] = (uint8_t)code[i];
	}
	return len;
}

#endif
