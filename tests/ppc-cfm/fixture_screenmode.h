/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The screen mode fixture: a PEF application calls InitGraf with QuickDraw globals in its data, as a classic program does, then writes the
   bounds of qd.screenBits (8 bytes: top, left, bottom, right) to file 1 with StdCLib's write and returns 0 if write wrote all of them. The
   screen is the classic screen (640 by 480 for a PowerPC application unless the user's defaults say otherwise) when the application's SIZE resource does not set
   acceptSuspendResumeEvents, or when it has none, and the main display otherwise: tests/ppc-cfm/check_screen_mode_pef.sh gives it each
   SIZE resource in a sidecar resource file. The QuickDraw globals end with thePort; screenBits is 122 bytes before it (Imaging With
   QuickDraw, Table 2-1). Built like fixture_alert.h. */
#ifndef FIXTURE_SCREENMODE_H
#define FIXTURE_SCREENMODE_H

#include "fixture_toolbox.h"

enum {
	FXS_IMPORTS = 2,        /* InitGraf from InterfaceLib, then StdCLib's write */
	FXS_INITGRAF = 0, FXS_WRITE = 1,
	FXS_QD_AT = 16,                         /* the QuickDraw globals, 206 bytes */
	FXS_THEPORT_AT = FXS_QD_AT + 202,
	FXS_BOUNDS_AT = FXS_THEPORT_AT - 122 + 6,
	FXS_BOUNDS_LEN = 8,
	FXS_DATA_LEN = FXS_QD_AT + 208,
};

static const char *const fxs_names[FXS_IMPORTS] = { "InitGraf", "write" };

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_screenmode(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));

	fxt_data_ptr(&a, 3, FXS_THEPORT_AT);                /* InitGraf(&qd.thePort) */
	fxt_call(&a, FXS_INITGRAF);
	fxt_li(&a, 3, 1);                                   /* write(1, &qd.screenBits.bounds, 8) */
	fxt_data_ptr(&a, 4, FXS_BOUNDS_AT);
	fxt_li(&a, 5, FXS_BOUNDS_LEN);
	fxt_call(&a, FXS_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXS_BOUNDS_LEN));  /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXT_MAX, a.w, a.n, FXS_DATA_LEN, fxs_names, FXS_IMPORTS, &data);
	if (len == 0)
		return 0;
	memset(data + FXS_BOUNDS_AT, 0xEE, FXS_BOUNDS_LEN);
	return len;
}

#endif
