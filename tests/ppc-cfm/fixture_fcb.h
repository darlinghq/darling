/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The file control block fixture: a PEF application reads the file control block of an open file straight from the table that FCBSPtr points to
   (Inside Macintosh: Files, "File Control Blocks": the first word of the table is its length, and the block of an open fork is at the fork's
   reference number) and compares it with what PBGetFCBInfo reports, and follows the pointer of the block to a volume control block of the queue
   VCBQHdr heads (Inside Macintosh: Files, "Volume Control Blocks"). Its main calls, from InterfaceLib, FSMakeFSSpec(0, 0, "fcbdata.bin"),
   FSpOpenDF (read permission), PBGetFCBInfoSync, LMGetFCBSPtr, LMGetVCBQHdr and FSClose, and writes the 48 bytes of results to file 1 with
   StdCLib's write (words of the guest's big-endian order):
     0 the reference number       1 fcbFlNm of the table's block   2 ioFCBFlNm of PBGetFCBInfo   3 fcbEOF            4 ioFCBEOF
     5 fcbVPtr                    6 the first VCB of the queue     7 fcbDirID                      8 ioFCBParID
     9 the Pascal name in the block (the length and 3 characters)  10 the table's length (first halfword)
     11 fcbFlNm of the block after FSClose
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_fcb_pef.sh checks the values. Built like fixture_window.h. */
#ifndef FIXTURE_FCB_H
#define FIXTURE_FCB_H

#include "fixture.h"

enum {
	FXQ_MAX = 2048,
	FXQ_IMPORTS = 7,       /* FSMakeFSSpec, FSpOpenDF, PBGetFCBInfoSync, LMGetFCBSPtr, LMGetVCBQHdr, FSClose from InterfaceLib, then StdCLib's write */
	FXQ_SLOTS_AT = 8,
	FXQ_NAME_AT = 48,      /* "fcbdata.bin", a pascal string */
	FXQ_SPEC_AT = 64,      /* the FSSpec, 70 bytes */
	FXQ_REF_AT = 136,      /* the reference number, a short */
	FXQ_PB_AT = 140,       /* the FCBPBRec, 64 bytes */
	FXQ_PBNAME_AT = 208,   /* its name buffer, 34 bytes */
	FXQ_OUT_AT = 248, FXQ_OUT_LEN = 48,
	FXQ_DATA_LEN = FXQ_OUT_AT + FXQ_OUT_LEN,
	FXQ_OP_LHZ = 40, FXQ_OP_STH = 44,
};

enum { FXQ_I_MAKESPEC, FXQ_I_OPENDF, FXQ_I_GETFCB, FXQ_I_FCBS, FXQ_I_VCBQ, FXQ_I_CLOSE, FXQ_I_WRITE };

static void fxq_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXQ_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxq_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

static void fxq_store(struct fx_asm *a, unsigned r, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_STW, r, 2, FXQ_OUT_AT + 4 * (int)index));
}

/* out[index] = the word at offset of the file control block, which r30 is the address of */
static void fxq_fcb_word(struct fx_asm *a, int offset, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 30, offset));
	fxq_store(a, 5, index);
}

/* out[index] = the word at offset of the FCBPBRec */
static void fxq_pb_word(struct fx_asm *a, int offset, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 2, FXQ_PB_AT + offset));
	fxq_store(a, 5, index);
}

/* r30 = LMGetFCBSPtr() + the reference number in the short at FXQ_REF_AT */
static void fxq_find_block(struct fx_asm *a)
{
	fxq_call(a, FXQ_I_FCBS);
	fx_emit(a, fx_d(FXQ_OP_LHZ, 4, 2, FXQ_REF_AT));
	fx_emit(a, fx_x(266, 30, 3, 4));                        /* add r30, r3, r4 */
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_fcb(uint8_t *b)
{
	static const char *const names[FXQ_IMPORTS] = { "FSMakeFSSpec", "FSpOpenDF", "PBGetFCBInfoSync", "LMGetFCBSPtr", "LMGetVCBQHdr",
		"FSClose", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 30, 1, 60));
	fxq_li(&a, 3, 0);                                       /* FSMakeFSSpec(0, 0, name, &spec) */
	fxq_li(&a, 4, 0);
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXQ_NAME_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 6, 2, FXQ_SPEC_AT));
	fxq_call(&a, FXQ_I_MAKESPEC);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXQ_SPEC_AT));       /* FSpOpenDF(&spec, fsRdPerm, &ref) */
	fxq_li(&a, 4, 1);
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXQ_REF_AT));
	fxq_call(&a, FXQ_I_OPENDF);
	fx_emit(&a, fx_d(FXQ_OP_LHZ, 4, 2, FXQ_REF_AT));        /* PBGetFCBInfoSync(&pb) with the name buffer and the reference number */
	fx_emit(&a, fx_d(FXQ_OP_STH, 4, 2, FXQ_PB_AT + 24));    /* ioRefNum */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXQ_PBNAME_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXQ_PB_AT + 18));     /* ioNamePtr */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXQ_PB_AT));
	fxq_call(&a, FXQ_I_GETFCB);
	fxq_find_block(&a);
	fxq_store(&a, 4, 0);
	fxq_fcb_word(&a, 0, 1);                                 /* fcbFlNm */
	fxq_pb_word(&a, 32, 2);                                 /* ioFCBFlNm */
	fxq_fcb_word(&a, 8, 3);                                 /* fcbEOF */
	fxq_pb_word(&a, 40, 4);                                 /* ioFCBEOF */
	fxq_fcb_word(&a, 20, 5);                                /* fcbVPtr */
	fxq_call(&a, FXQ_I_VCBQ);
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 3, 2));                  /* qHead */
	fxq_store(&a, 5, 6);
	fxq_fcb_word(&a, 58, 7);                                /* fcbDirID */
	fxq_pb_word(&a, 58, 8);                                 /* ioFCBParID */
	fxq_fcb_word(&a, 62, 9);                                /* the name: length and 3 characters */
	fxq_call(&a, FXQ_I_FCBS);
	fx_emit(&a, fx_d(FXQ_OP_LHZ, 5, 3, 0));                 /* the table's length */
	fxq_store(&a, 5, 10);
	fx_emit(&a, fx_d(FXQ_OP_LHZ, 3, 2, FXQ_REF_AT));        /* FSClose(ref) */
	fxq_call(&a, FXQ_I_CLOSE);
	fxq_find_block(&a);
	fxq_fcb_word(&a, 0, 11);                                /* fcbFlNm after the close */
	fxq_li(&a, 3, 1);                                       /* write(1, out, 48) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXQ_OUT_AT));
	fxq_li(&a, 5, FXQ_OUT_LEN);
	fxq_call(&a, FXQ_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXQ_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXQ_MAX, a.w, a.n, FXQ_DATA_LEN, names, FXQ_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXQ_NAME_AT, "\013fcbdata.bin", 12);
	return len;
}

#endif
