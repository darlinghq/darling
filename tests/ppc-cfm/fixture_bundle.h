/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The bundle fixture: a PEF application that asks Core Foundation (through CarbonLib) for the URL of its main bundle, as
   CFBundleCopyBundleURL(CFBundleGetMainBundle()), turns the URL into a file system path with CFURLGetFileSystemRepresentation, and
   writes the 1024 bytes of the path buffer to file 1 with StdCLib's write. For a program that is not in a bundle the main bundle is
   the folder that holds the program. Checked by tests/ppc-cfm/check_bundle_pef.sh. Built like fixture_carbonlib.h. */
#ifndef FIXTURE_BUNDLE_H
#define FIXTURE_BUNDLE_H

#include "fixture.h"

static const char *const fxbu_names[] = {
	"CFBundleGetMainBundle", "CFBundleCopyBundleURL", "CFURLGetFileSystemRepresentation", "write",
};

enum {
	FXBU_MAX = FX_MAX,
	FXBU_IMPORTS = sizeof fxbu_names / sizeof fxbu_names[0],
	FXBU_SLOT_MAIN = 8, FXBU_SLOT_URL = 12, FXBU_SLOT_PATH = 16, FXBU_SLOT_WRITE = 20,
	FXBU_BUF_AT = 8 + 4 * FXBU_IMPORTS + 8, FXBU_BUF_LEN = 1024,
	FXBU_DATA_LEN = FXBU_BUF_AT + FXBU_BUF_LEN + 8,
};

static void fxbu_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_bundle(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));

	fx_call(&a, FXBU_SLOT_MAIN);                             /* r3 = CFBundleGetMainBundle() */
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_call(&a, FXBU_SLOT_URL);                              /* r3 = CFBundleCopyBundleURL(r3) */
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fxbu_li(&a, 4, 1);                                       /* CFURLGetFileSystemRepresentation(url, true, buffer, 1024) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXBU_BUF_AT));
	fxbu_li(&a, 6, FXBU_BUF_LEN);
	fx_call(&a, FXBU_SLOT_PATH);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));

	fxbu_li(&a, 3, 1);                                       /* write(1, buffer, 1024) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXBU_BUF_AT));
	fxbu_li(&a, 5, FXBU_BUF_LEN);
	fx_call(&a, FXBU_SLOT_WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXBU_BUF_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	return fx_import_app_from(b, FXBU_MAX, "CarbonLib", a.w, a.n, FXBU_DATA_LEN, fxbu_names, FXBU_IMPORTS, &data);
}

#endif
