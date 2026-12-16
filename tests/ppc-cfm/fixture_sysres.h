/* SPDX-License-Identifier: GPL-3.0-only */
/* The System resources fixture: a PEF application as a classic Mac OS program asks the Resource Manager for the resources of the System file (Darling's
   ClassicSystem.rsrc, which the classic launcher puts after the application's own file in the resource chain): the dialog templates of the Standard
   File Package, DLOG -3999 (SFPutFile, putDlgID) and DLOG -4000 (SFGetFile, getDlgID), whose rectangles a program reads to centre the dialog before it
   calls the package (Inside Macintosh: Files, "Standard File Package"), and the pattern list PAT# 0. From InterfaceLib it calls GetResource and
   Get1Resource and writes 40 bytes to file 1 with StdCLib's write (words of the guest's big-endian order):
     0, 1 the rectangle of DLOG -3999: top and left, bottom and right      2, 3 the same for DLOG -4000
     4 the handle of GetResource('DLOG', -3998), which is no resource at all: 0
     5 the handle of a second GetResource('DLOG', -3999) xor the first one: 0 for the same handle
     6 the handle of Get1Resource('DLOG', -3999): only the current resource file is searched
     7 the handle of Get1Resource('PAT#', 0)
     8 the handle of GetResource('PAT#', 0)
     9 the first word of the data of that handle: the count of patterns and the first byte of the first pattern
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_sysres_pef.sh checks the values. Built like fixture_wincoords.h. */
#ifndef FIXTURE_SYSRES_H
#define FIXTURE_SYSRES_H

#include "fixture.h"

enum {
	FXR_MAX = 2048,
	FXR_IMPORTS = 3,       /* GetResource and Get1Resource from InterfaceLib, then StdCLib's write */
	FXR_SLOTS_AT = 8,
	FXR_OUT_AT = 48, FXR_OUT_LEN = 40,
	FXR_DATA_LEN = FXR_OUT_AT + FXR_OUT_LEN,
};

enum { FXR_I_GETRESOURCE, FXR_I_GET1RESOURCE, FXR_I_WRITE, FXR_XO_XOR = 316 };

static void fxr_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXR_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* r3 = GetResource or Get1Resource (import) of the type whose halves are hi and lo, and id */
static void fxr_get(struct fx_asm *a, unsigned import, unsigned hi, unsigned lo, int id)
{
	fx_emit(a, fx_d(FX_OP_ADDIS, 3, 0, (int)hi));
	fx_emit(a, fx_d(FX_OP_ORI, 3, 3, lo));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 0, id));
	fxr_call(a, import);
}

/* r3 = GetResource('DLOG', id) */
static void fxr_get_dlog(struct fx_asm *a, int id)
{
	fxr_get(a, FXR_I_GETRESOURCE, 0x444C, 0x4F47, id);
}

/* out[index] and out[index + 1] = the first and the last four bytes of the rectangle in the handle r3 */
static void fxr_store_rect(struct fx_asm *a, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 3, 0));                   /* the master pointer */
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 4, 0));
	fx_emit(a, fx_d(FX_OP_STW, 5, 2, FXR_OUT_AT + 4 * (int)index));
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 4, 4));
	fx_emit(a, fx_d(FX_OP_STW, 5, 2, FXR_OUT_AT + 4 * (int)index + 4));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_sysres(uint8_t *b)
{
	static const char *const names[FXR_IMPORTS] = { "GetResource", "Get1Resource", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));
	fxr_get_dlog(&a, -3999);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 31, 3));                 /* mr r31, r3 */
	fxr_store_rect(&a, 0);
	fxr_get_dlog(&a, -4000);
	fxr_store_rect(&a, 2);
	fxr_get_dlog(&a, -3998);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXR_OUT_AT + 16));
	fxr_get_dlog(&a, -3999);
	fx_emit(&a, fx_x(FXR_XO_XOR, 3, 3, 31));                /* xor r3, r3, r31 */
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXR_OUT_AT + 20));
	fxr_get(&a, FXR_I_GET1RESOURCE, 0x444C, 0x4F47, -3999);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXR_OUT_AT + 24));
	fxr_get(&a, FXR_I_GET1RESOURCE, 0x5041, 0x5423, 0);    /* 'PAT#' */
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXR_OUT_AT + 28));
	fxr_get(&a, FXR_I_GETRESOURCE, 0x5041, 0x5423, 0);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXR_OUT_AT + 32));
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 0));                  /* the master pointer */
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, 0));
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXR_OUT_AT + 36));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));                /* write(1, out, 40) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXR_OUT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, FXR_OUT_LEN));
	fxr_call(&a, FXR_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXR_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXR_MAX, a.w, a.n, FXR_DATA_LEN, names, FXR_IMPORTS, &data);
	if (len == 0)
		return 0;
	memset(data + FXR_OUT_AT, 0xEE, FXR_OUT_LEN);
	return len;
}

#endif
