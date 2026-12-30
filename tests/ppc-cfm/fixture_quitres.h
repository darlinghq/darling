/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The quit fixture: a PEF application that creates the resource file quitres.out beside itself, adds a resource to it, changes
   the resource's bytes without saying so, and ends without closing or updating the file, by ExitToShell, by returning from main,
   or by an illegal instruction. check_quit_res_pef.sh looks at the file: a quit writes it, with the bytes the handle had last, and
   a crash writes nothing (Inside Macintosh: Processes, ExitToShell; volume I, "The Resource Manager"). */
#ifndef FIXTURE_QUITRES_H
#define FIXTURE_QUITRES_H

#include "fixture.h"

enum { FXQR_EXIT, FXQR_RETURN, FXQR_CRASH };

enum { FXQR_I_CREATE, FXQR_I_OPEN, FXQR_I_NEWHANDLE, FXQR_I_ADD, FXQR_I_EXIT, FXQR_IMPORTS };

enum { FXQR_SLOTS_AT = 8, FXQR_NAME_AT = 40, FXQR_EMPTY_AT = 56, FXQR_DATA_LEN = 64 };

static void fxqr_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXQR_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* stores the long 'value' in the block of the handle in r31 */
static void fxqr_fill(struct fx_asm *a, uint32_t value)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 31, 0));
	fx_emit(a, fx_d(FX_OP_ADDIS, 5, 0, (int)(value >> 16)));
	fx_emit(a, fx_d(FX_OP_ORI, 5, 5, (int)(value & 0xffff)));
	fx_emit(a, fx_d(FX_OP_STW, 5, 4, 0));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_quitres(uint8_t *b, int ending)
{
	/* the last name is imported from StdCLib (fx_import_app); it is not called */
	static const char *const names[FXQR_IMPORTS + 1] = { "CreateResFile", "OpenResFile", "NewHandle", "AddResource", "ExitToShell", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -80));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXQR_NAME_AT));       /* CreateResFile(name) */
	fxqr_call(&a, FXQR_I_CREATE);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXQR_NAME_AT));       /* OpenResFile(name) */
	fxqr_call(&a, FXQR_I_OPEN);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 4));                 /* h = NewHandle(4) */
	fxqr_call(&a, FXQR_I_NEWHANDLE);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 31, 3));                 /* mr r31, r3 */
	fxqr_fill(&a, 0x11111111u);
	fx_emit(&a, fx_x(FX_XO_OR, 31, 3, 31));                /* AddResource(h, 'TST1', 128, "") */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 4, 0, 0x5453));
	fx_emit(&a, fx_d(FX_OP_ORI, 4, 4, 0x5431));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, 128));
	fx_emit(&a, fx_d(FX_OP_ADDI, 6, 2, FXQR_EMPTY_AT));
	fxqr_call(&a, FXQR_I_ADD);
	fxqr_fill(&a, 0x12345678u);
	if (ending == FXQR_EXIT)
		fxqr_call(&a, FXQR_I_EXIT);
	else if (ending == FXQR_CRASH)
		fx_emit(&a, 0);                                     /* an illegal instruction */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 0));
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 80));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FX_MAX, a.w, a.n, FXQR_DATA_LEN, names, FXQR_IMPORTS + 1, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXQR_NAME_AT, "\013quitres.out", 12);
	return len;
}

#endif
