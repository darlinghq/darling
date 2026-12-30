/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The application files fixture: a PowerPC program without high-level events reads the documents it was opened with (Inside Macintosh
   volume II, "The Segment Loader": CountAppFiles, GetAppFiles, ClrAppFiles; AppFile is vRefNum, fType, versNum, fName). For two files it
   opens each by its working directory and name (HOpen), reads 8 bytes (FSRead, FSClose), then clears the first (ClrAppFiles) and reads
   its record again. It writes to file 1 with StdCLib's write, big-endian: message (2 bytes), count (2), then per file the HOpen
   result (4), the 8 bytes and the AppFile record (72), then the record of the cleared first file (72): 244 bytes. It returns 0 if write
   wrote all of it. tests/ppc-cfm/check_appfiles_pef.sh checks the values. Built like fixture_drvq.h. */
#ifndef FIXTURE_APPFILES_H
#define FIXTURE_APPFILES_H

#include "fixture.h"

enum {
	FXAF_MAX = 2048,
	FXAF_IMPORTS = 7,       /* CountAppFiles, GetAppFiles, ClrAppFiles, HOpen, FSRead, FSClose from InterfaceLib, then write */
	FXAF_SLOTS_AT = 8,
	FXAF_REF_AT = 40, FXAF_LEN_AT = 44,
	FXAF_OUT_AT = 48, FXAF_FILE_LEN = 4 + 8 + 72, FXAF_OUT_LEN = 4 + 2 * FXAF_FILE_LEN + 72,
	FXAF_DATA_LEN = FXAF_OUT_AT + FXAF_OUT_LEN,
	FXAF_OP_LHA = 42,
	FXAF_I_COUNT = 0, FXAF_I_GET, FXAF_I_CLR, FXAF_I_HOPEN, FXAF_I_FSREAD, FXAF_I_FSCLOSE, FXAF_I_WRITE,
};

static void fxaf_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXAF_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxaf_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* GetAppFiles(index, data + at) */
static void fxaf_get(struct fx_asm *a, int index, int at)
{
	fxaf_li(a, 3, index);
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 2, at));
	fxaf_call(a, FXAF_I_GET);
}

static size_t fx_appfiles(uint8_t *b)
{
	static const char *const names[FXAF_IMPORTS] = { "CountAppFiles", "GetAppFiles", "ClrAppFiles", "HOpen", "FSRead", "FSClose", "write" };
	struct fx_asm a;
	uint8_t *data;
	int i;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXAF_OUT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXAF_OUT_AT + 2));
	fxaf_call(&a, FXAF_I_COUNT);
	for (i = 0; i < 2; i++) {
		int file = FXAF_OUT_AT + 4 + i * FXAF_FILE_LEN, record = file + 12;

		fxaf_get(&a, i + 1, record);
		/* HOpen(vRefNum, 0, fName, fsRdPerm, &refNum) */
		fx_emit(&a, fx_d(FXAF_OP_LHA, 3, 2, record));
		fxaf_li(&a, 4, 0);
		fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, record + 8));
		fxaf_li(&a, 6, 1);
		fx_emit(&a, fx_d(FX_OP_ADDI, 7, 2, FXAF_REF_AT));
		fxaf_call(&a, FXAF_I_HOPEN);
		fx_emit(&a, fx_d(FX_OP_STW, 3, 2, file));
		/* FSRead(refNum, &count, buffer) with count 8, then FSClose(refNum) */
		fxaf_li(&a, 5, 8);
		fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXAF_LEN_AT));
		fx_emit(&a, fx_d(FXAF_OP_LHA, 3, 2, FXAF_REF_AT));
		fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXAF_LEN_AT));
		fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, file + 4));
		fxaf_call(&a, FXAF_I_FSREAD);
		fx_emit(&a, fx_d(FXAF_OP_LHA, 3, 2, FXAF_REF_AT));
		fxaf_call(&a, FXAF_I_FSCLOSE);
	}
	fxaf_li(&a, 3, 1);
	fxaf_call(&a, FXAF_I_CLR);
	fxaf_get(&a, 1, FXAF_OUT_AT + 4 + 2 * FXAF_FILE_LEN);
	fxaf_li(&a, 3, 1);
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXAF_OUT_AT));
	fxaf_li(&a, 5, FXAF_OUT_LEN);
	fxaf_call(&a, FXAF_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXAF_OUT_LEN));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);
	return fx_import_app(b, FXAF_MAX, a.w, a.n, FXAF_DATA_LEN, names, FXAF_IMPORTS, &data);
}

#endif
