/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The own-file fixture: a PEF application, started from a MacBinary file, asks for its own file's information and forks, reads a file beside
   it and adds a resource to itself if it is not there yet; it writes the record of tests/m68k-classic/macbin1/macbin1.inc (44 bytes, but the
   magic 'MBN2') to file 1 with StdCLib's write. tests/ppc-cfm/check_macbinary_pef.sh runs it twice. Built like fixture_fcb.h. */
#ifndef FIXTURE_OWN_H
#define FIXTURE_OWN_H

#include "fixture.h"

enum {
	FXOWN_MAX = FX_MAX,
	FXOWN_IMPORTS = 14,
	FXOWN_SLOTS_AT = 8,
	FXOWN_NAME_AT = 72,       /* "beside" and the empty name, pascal strings */
	FXOWN_EMPTY_AT = 80,
	FXOWN_SPEC_AT = 84,       /* an FSSpec, 70 bytes */
	FXOWN_REF_AT = 156,       /* a reference number, a short */
	FXOWN_COUNT_AT = 160,     /* a byte count, a long */
	FXOWN_PB_AT = 164,        /* an HParamBlockRec, 128 bytes */
	FXOWN_OUT_AT = 296, FXOWN_OUT_LEN = 44,
	FXOWN_DATA_LEN = FXOWN_OUT_AT + FXOWN_OUT_LEN,
	FXOWN_OP_LHZ = 40, FXOWN_OP_STH = 44,
};

enum { FXOWN_I_APNAME, FXOWN_I_GETFINFO, FXOWN_I_MAKESPEC, FXOWN_I_OPENDF, FXOWN_I_OPENRF, FXOWN_I_SETFPOS, FXOWN_I_READ, FXOWN_I_CLOSE, FXOWN_I_GET1,
	FXOWN_I_NEWHANDLE, FXOWN_I_ADD, FXOWN_I_RESERROR, FXOWN_I_CURRES, FXOWN_I_UPDATE };

static void fxown_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXOWN_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxown_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

static void fxown_addr(struct fx_asm *a, unsigned rt, int at)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 2, at));
}

static void fxown_sth(struct fx_asm *a, unsigned r, int out)
{
	fx_emit(a, fx_d(FXOWN_OP_STH, r, 2, FXOWN_OUT_AT + out));
}

/* open the file named r31 ("name" a pascal string) with FSpOpenDF or FSpOpenRF, read 4 bytes at position into out + data; out + err is the
   result of the last call */
static void fxown_read4(struct fx_asm *a, unsigned open, int position, int err, int data)
{
	fxown_li(a, 3, 0);                                        /* FSMakeFSSpec(0, 0, name, &spec) */
	fxown_li(a, 4, 0);
	fx_emit(a, fx_x(FX_XO_OR, 31, 5, 31));                  /* mr r5, r31 */
	fxown_addr(a, 6, FXOWN_SPEC_AT);
	fxown_call(a, FXOWN_I_MAKESPEC);
	fxown_li(a, 3, 0);
	fx_emit(a, fx_d(FXOWN_OP_STH, 3, 2, FXOWN_REF_AT));
	fxown_addr(a, 3, FXOWN_SPEC_AT);                            /* FSpOpenDF/RF(&spec, fsRdPerm, &ref) */
	fxown_li(a, 4, 1);
	fxown_addr(a, 5, FXOWN_REF_AT);
	fxown_call(a, open);
	fx_emit(a, fx_d(FXOWN_OP_LHZ, 3, 2, FXOWN_REF_AT));         /* SetFPos(ref, fsFromStart, position) */
	fxown_li(a, 4, 1);
	fxown_li(a, 5, position);
	fxown_call(a, FXOWN_I_SETFPOS);
	fxown_li(a, 3, 4);
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, FXOWN_COUNT_AT));
	fx_emit(a, fx_d(FXOWN_OP_LHZ, 3, 2, FXOWN_REF_AT));         /* FSRead(ref, &count, out + data) */
	fxown_addr(a, 4, FXOWN_COUNT_AT);
	fxown_addr(a, 5, FXOWN_OUT_AT + data);
	fxown_call(a, FXOWN_I_READ);
	fxown_sth(a, 3, err);
	fx_emit(a, fx_d(FXOWN_OP_LHZ, 3, 2, FXOWN_REF_AT));
	fxown_call(a, FXOWN_I_CLOSE);
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_macbin(uint8_t *b)
{
	static const char *const names[FXOWN_IMPORTS + 1] = { "LMGetCurApName", "PBHGetFInfoSync", "FSMakeFSSpec", "FSpOpenDF", "FSpOpenRF",
		"SetFPos", "FSRead", "FSClose", "Get1Resource", "NewHandle", "AddResource", "ResError", "CurResFile", "UpdateResFile", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	unsigned had, done;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -80));
	fx_emit(&a, fx_d(FX_OP_STW, 30, 1, 72));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 76));
	fxown_call(&a, FXOWN_I_APNAME);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 30, 3));                  /* r30 = the program's name */
	fx_emit(&a, fx_d(FX_OP_STW, 30, 2, FXOWN_PB_AT + 18));    /* PBHGetFInfoSync with ioNamePtr, directory 0 */
	fxown_addr(&a, 3, FXOWN_PB_AT);
	fxown_call(&a, FXOWN_I_GETFINFO);
	fxown_sth(&a, 3, 4);
	{
		static const int fields[4][2] = { { 32, 6 }, { 36, 10 }, { 54, 14 }, { 64, 18 } };

		for (unsigned i = 0; i < 4; i++) {
			fx_emit(&a, fx_d(FX_OP_LWZ, 5, 2, FXOWN_PB_AT + fields[i][0]));
			fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXOWN_OUT_AT + fields[i][1]));
		}
	}
	fx_emit(&a, fx_x(FX_XO_OR, 30, 31, 30));                /* mr r31, r30 */
	fxown_read4(&a, FXOWN_I_OPENDF, 4, 22, 24);
	fxown_read4(&a, FXOWN_I_OPENRF, 0, 28, 30);
	fxown_addr(&a, 31, FXOWN_NAME_AT);
	fxown_read4(&a, FXOWN_I_OPENDF, 0, 34, 36);

	/* Get1Resource('STR ', 200) */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 3, 0, 0x5354));
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 0x5220));
	fxown_li(&a, 4, 200);
	fxown_call(&a, FXOWN_I_GET1);
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	had = a.n;
	fx_emit(&a, 0);                                         /* bne: it is there */
	fxown_li(&a, 3, 4);                                       /* h = NewHandle(4), "\003one" */
	fxown_call(&a, FXOWN_I_NEWHANDLE);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 30, 3));
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 30, 0));
	fx_emit(&a, fx_d(FX_OP_ADDIS, 5, 0, 0x036F));
	fx_emit(&a, fx_d(FX_OP_ORI, 5, 5, 0x6E65));
	fx_emit(&a, fx_d(FX_OP_STW, 5, 4, 0));
	fx_emit(&a, fx_x(FX_XO_OR, 30, 3, 30));                 /* AddResource(h, 'STR ', 200, "") */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 4, 0, 0x5354));
	fx_emit(&a, fx_d(FX_OP_ORI, 4, 4, 0x5220));
	fxown_li(&a, 5, 200);
	fxown_addr(&a, 6, FXOWN_EMPTY_AT);
	fxown_call(&a, FXOWN_I_ADD);
	fxown_call(&a, FXOWN_I_CURRES);                             /* UpdateResFile(CurResFile()) */
	fxown_call(&a, FXOWN_I_UPDATE);
	fxown_call(&a, FXOWN_I_RESERROR);
	fxown_sth(&a, 3, 42);
	done = a.n;
	fx_emit(&a, 0);                                         /* b: past the other branch */
	a.w[had] = 0x40820000u | (uint32_t)((a.n - had) * 4);
	fxown_li(&a, 3, 1);
	fxown_sth(&a, 3, 40);
	a.w[done] = 0x48000000u | (uint32_t)((a.n - done) * 4);

	fxown_li(&a, 3, 1);                                       /* write(1, out, 44) */
	fxown_addr(&a, 4, FXOWN_OUT_AT);
	fxown_li(&a, 5, FXOWN_OUT_LEN);
	fxown_call(&a, FXOWN_IMPORTS);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXOWN_OUT_LEN));
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 1, 72));
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 80));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXOWN_MAX, a.w, a.n, FXOWN_DATA_LEN, names, FXOWN_IMPORTS + 1, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXOWN_NAME_AT, "\006beside", 7);
	memcpy(data + FXOWN_OUT_AT, "MBN2", 4);
	return len;
}

#endif
