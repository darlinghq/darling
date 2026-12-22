/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The drive queue fixture: a PEF application reads the first element of the drive queue that GetDrvQHdr names (Inside Macintosh: Files, "The
   Drive Queue": the queue header is qFlags, qHead, qTail; the element is qLink, qType, dQDrive, dQRefNum, dQFSID, dQDrvSz, dQDrvSz2, with four flag
   bytes before it) and calls PBHGetVInfoSync for the first volume (ioVolIndex 1), whose drive number, driver reference number and file system ID
   the element must repeat. Its main calls, from InterfaceLib, GetDrvQHdr and PBHGetVInfoSync, and writes the 36 bytes of results to file 1 with
   StdCLib's write (words of the guest's big-endian order):
     0 qHead     1 qTail     2 qLink of the first element     3 qType and dQDrive     4 dQRefNum and dQFSID     5 dQDrvSz and dQDrvSz2
     6 the flag bytes     7 ioVDrvInfo and ioVDRefNum of PBHGetVInfoSync     8 ioVFSID and the next halfword
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_drvq_pef.sh checks the values. Built like fixture_fcb.h. */
#ifndef FIXTURE_DRVQ_H
#define FIXTURE_DRVQ_H

#include "fixture.h"

enum {
	FXV_MAX = 2048,
	FXV_IMPORTS = 3,       /* GetDrvQHdr, PBHGetVInfoSync from InterfaceLib, then StdCLib's write */
	FXV_SLOTS_AT = 8,
	FXV_PB_AT = 40,        /* the HParamBlockRec, 128 bytes */
	FXV_PBNAME_AT = 168,   /* its name buffer, 34 bytes */
	FXV_OUT_AT = 208, FXV_OUT_LEN = 36,
	FXV_DATA_LEN = FXV_OUT_AT + FXV_OUT_LEN,
	FXV_OP_STH = 44,
};

enum { FXV_I_DRVQ, FXV_I_VINFO, FXV_I_WRITE };

static void fxv_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXV_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxv_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* out[index] = the word at offset of the memory r30 is the address of */
static void fxv_word(struct fx_asm *a, int offset, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 30, offset));
	fx_emit(a, fx_d(FX_OP_STW, 5, 2, FXV_OUT_AT + 4 * (int)index));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_drvq(uint8_t *b)
{
	static const char *const names[FXV_IMPORTS] = { "GetDrvQHdr", "PBHGetVInfoSync", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 30, 1, 60));
	fx_emit(&a, fx_d(FX_OP_STW, 29, 1, 56));
	fxv_call(&a, FXV_I_DRVQ);
	fx_emit(&a, fx_d(FX_OP_ADDI, 29, 3, 0));                /* r29 = the queue header */
	fx_emit(&a, fx_d(FX_OP_ADDI, 30, 29, 0));
	fxv_word(&a, 2, 0);                                     /* qHead */
	fxv_word(&a, 6, 1);                                     /* qTail */
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 29, 2));                /* r30 = the first element */
	fxv_word(&a, 0, 2);                                     /* qLink */
	fxv_word(&a, 4, 3);                                     /* qType, dQDrive */
	fxv_word(&a, 8, 4);                                     /* dQRefNum, dQFSID */
	fxv_word(&a, 12, 5);                                    /* dQDrvSz, dQDrvSz2 */
	fxv_word(&a, -4, 6);                                    /* the flag bytes */
	fxv_li(&a, 4, 1);                                       /* PBHGetVInfoSync: ioVolIndex 1 */
	fx_emit(&a, fx_d(FXV_OP_STH, 4, 2, FXV_PB_AT + 28));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXV_PBNAME_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXV_PB_AT + 18));     /* ioNamePtr */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXV_PB_AT));
	fxv_call(&a, FXV_I_VINFO);
	fx_emit(&a, fx_d(FX_OP_ADDI, 30, 2, FXV_PB_AT));
	fxv_word(&a, 66, 7);                                    /* ioVDrvInfo, ioVDRefNum */
	fxv_word(&a, 70, 8);                                    /* ioVFSID */
	fxv_li(&a, 3, 1);                                       /* write(1, out, 36) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXV_OUT_AT));
	fxv_li(&a, 5, FXV_OUT_LEN);
	fxv_call(&a, FXV_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXV_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 29, 1, 56));
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXV_MAX, a.w, a.n, FXV_DATA_LEN, names, FXV_IMPORTS, &data);
	(void)data;
	return len;
}

#endif
