/* SPDX-License-Identifier: GPL-3.0-only */
/* The first-Toolbox-call fixture: a PEF application whose main makes one classic Toolbox call, TickCount from
   InterfaceLib (Inside Macintosh: Events; it takes no arguments and returns the time since startup in ticks), then
   writes FXF_MESSAGE to file 1 with StdCLib's write and returns 0 if write wrote all of it and r2 came back unchanged.
   Which image provides TickCount is for the launcher to find: it has to load the images of the InterfaceLib group
   (cfm_libmap.c) with dlopen, and a group that does not load makes the launch fail before main runs.
   Built like fixture_toolbox.h, with fx_import_app's container, loader and relocations. */
#ifndef FIXTURE_FIRST_H
#define FIXTURE_FIRST_H

#include "fixture.h"

#define FXF_MESSAGE "first Toolbox call done\n"

enum {
	FXF_MAX = 1024,
	FXF_IMPORTS = 2,       /* TickCount from InterfaceLib, then StdCLib's write */
	FXF_SLOT_TICKCOUNT = 8, FXF_SLOT_WRITE = 12,  /* the TOC slots of the imports */
	FXF_MESSAGE_AT = 16,
	FXF_MESSAGE_LEN = sizeof FXF_MESSAGE - 1,
	FXF_DATA_LEN = FXF_MESSAGE_AT + 32,
};

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_toolbox_first(uint8_t *b)
{
	static const char *const names[FXF_IMPORTS] = { "TickCount", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));
	fx_emit(&a, fx_x(FX_XO_OR, 2, 31, 2));                 /* mr r31, r2 */
	fx_call(&a, FXF_SLOT_TICKCOUNT);                       /* TickCount() */
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));                /* write(1, message, length) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXF_MESSAGE_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, FXF_MESSAGE_LEN));
	fx_call(&a, FXF_SLOT_WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXF_MESSAGE_LEN));  /* 0 if write wrote it all */
	fx_emit(&a, 0x7C02F800);                               /* cmpw r2, r31 */
	fx_emit(&a, 0x41820008);                               /* beq .+8 */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 1));                 /* r2 did not come back */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXF_MAX, a.w, a.n, FXF_DATA_LEN, names, FXF_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXF_MESSAGE_AT, FXF_MESSAGE, FXF_MESSAGE_LEN);
	return len;
}

#endif
