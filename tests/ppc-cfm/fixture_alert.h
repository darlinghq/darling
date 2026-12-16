/* SPDX-License-Identifier: GPL-3.0-only */
/* The alert fixture: a PEF application as a classic Mac OS program shows an alert from resources. From InterfaceLib it calls InitWindows,
   InitDialogs(NIL) and StopAlert(128, NIL), after it has set the main screen to 8 bits (SetDepth, as a game of the era does), so that its windows have
   indexed pixels, which Quartz cannot draw in, which shows ALRT 128 with its DITL (a default button and a static text, tests/m68k-classic/alert1/alert1.r,
   which the harness gives the application as its resource file) and returns the number of the item the user hit, then writes that as a word to
   file 1 with StdCLib's write and returns 0 if write wrote all of it. tests/ppc-cfm/check_alert_pef.sh shows the alert to a window system, checks
   its pixels and presses Return. Built like fixture_stdfile.h. */
#ifndef FIXTURE_ALERT_H
#define FIXTURE_ALERT_H

#include "fixture_toolbox.h"

enum {
	FXA_IMPORTS = 6,        /* five from InterfaceLib, then StdCLib's write */
	FXA_WRITE = 5,
	FXA_OUT_AT = 40, FXA_OUT_LEN = 4,
	FXA_DATA_LEN = FXA_OUT_AT + FXA_OUT_LEN,
};

static const char *const fxa_names[FXA_IMPORTS] = { "GetMainDevice", "SetDepth", "InitWindows", "InitDialogs", "StopAlert", "write" };

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_alert(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));

	fxt_call(&a, 0);                                    /* gd = GetMainDevice() */
	fxt_li(&a, 4, 8); fxt_li(&a, 5, 0); fxt_li(&a, 6, 0);  /* SetDepth(gd, 8, 0, 0) */
	fxt_call(&a, 1);
	fxt_call(&a, 2);                                    /* InitWindows() */
	fxt_li(&a, 3, 0);                                   /* InitDialogs(NIL) */
	fxt_call(&a, 3);
	fxt_li(&a, 3, 128); fxt_li(&a, 4, 0);               /* item = StopAlert(128, NIL) */
	fxt_call(&a, 4);
	fxt_store_r3(&a, FXA_OUT_AT);
	fxt_li(&a, 3, 1);                                   /* write(1, &item, 4) */
	fxt_data_ptr(&a, 4, FXA_OUT_AT);
	fxt_li(&a, 5, FXA_OUT_LEN);
	fxt_call(&a, FXA_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXA_OUT_LEN));   /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXT_MAX, a.w, a.n, FXA_DATA_LEN, fxa_names, FXA_IMPORTS, &data);
	if (len == 0)
		return 0;
	memset(data + FXA_OUT_AT, 0xEE, FXA_OUT_LEN);
	return len;
}

#endif
