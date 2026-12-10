/* SPDX-License-Identifier: GPL-3.0-only */
/* The System file resources fixture: a PEF application as a classic Mac OS program asks the Resource Manager for the dialog templates of the Standard
   File Package, DLOG -3999 (SFPutFile, putDlgID) and DLOG -4000 (SFGetFile, getDlgID), whose rectangles it reads to centre the dialog before it calls
   the package (Inside Macintosh: Files, "Standard File Package"). From InterfaceLib it calls GetResource four times and writes 24 bytes to file 1
   with StdCLib's write (words of the guest's big-endian order):
     0, 1 the rectangle of DLOG -3999: top and left, bottom and right      2, 3 the same for DLOG -4000
     4 the handle of GetResource('DLOG', -3998), which is not a System file resource: 0
     5 the handle of a second GetResource('DLOG', -3999) xor the first one: 0 for the same handle
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_sysres_pef.sh checks the values. Built like fixture_wincoords.h. */
#ifndef FIXTURE_SYSRES_H
#define FIXTURE_SYSRES_H

#include "fixture.h"

enum {
	FXR_MAX = 2048,
	FXR_IMPORTS = 2,       /* GetResource from InterfaceLib, then StdCLib's write */
	FXR_SLOTS_AT = 8,
	FXR_OUT_AT = 48, FXR_OUT_LEN = 24,
	FXR_DATA_LEN = FXR_OUT_AT + FXR_OUT_LEN,
};

enum { FXR_I_GETRESOURCE, FXR_I_WRITE, FXR_XO_XOR = 316 };

static void fxr_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXR_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* r3 = GetResource('DLOG', id) */
static void fxr_get_dlog(struct fx_asm *a, int id)
{
	fx_emit(a, fx_d(FX_OP_ADDIS, 3, 0, 0x444C));
	fx_emit(a, fx_d(FX_OP_ORI, 3, 3, 0x4F47));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 0, id));
	fxr_call(a, FXR_I_GETRESOURCE);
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
	static const char *const names[FXR_IMPORTS] = { "GetResource", "write" };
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
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));                /* write(1, out, 24) */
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
