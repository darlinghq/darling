/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The volume size fixtures: a PEF application calls PBXGetVolInfoSync for the first volume (ioVolIndex 1) and writes, to file 1 with StdCLib's write,
   the 82 bytes of the parameter block at offset 48: ioVAlBlkSiz first, ioVTotalBytes last. The call is imported from CarbonLib (volsize-carbon) or from
   InterfaceLib (volsize-classic), which is what tells LaunchCFMApp the two kinds of program apart. It returns 0 if write wrote all of it.
   tests/ppc-cfm/check_volsize_pef.sh checks the values. Built like fixture_drvq.h. */
#ifndef FIXTURE_VOLSIZE_H
#define FIXTURE_VOLSIZE_H

#include "fixture.h"

enum {
	FXVS_MAX = 2048,
	FXVS_SLOTS_AT = 8,
	FXVS_PB_AT = 24,        /* the XVolumeParam, 138 bytes */
	FXVS_PBNAME_AT = 168,   /* its name buffer, 34 bytes */
	FXVS_DATA_LEN = 208,
	FXVS_OP_STH = 44,
};

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_volsize(uint8_t *b, const char *library)
{
	static const char *const names[] = { "PBXGetVolInfoSync", "write" };
	struct fx_asm a;
	uint8_t *data;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 0, 1));                  /* ioVolIndex 1 */
	fx_emit(&a, fx_d(FXVS_OP_STH, 4, 2, FXVS_PB_AT + 28));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXVS_PBNAME_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXVS_PB_AT + 18));     /* ioNamePtr */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXVS_PB_AT));
	fx_call(&a, FXVS_SLOTS_AT);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));                  /* write(1, pb + 48, 82) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXVS_PB_AT + 48));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, 82));
	fx_call(&a, FXVS_SLOTS_AT + 4);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, 82));                  /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	return fx_import_app_from(b, FXVS_MAX, library, a.w, a.n, FXVS_DATA_LEN, names, 2, &data);
}

#endif
