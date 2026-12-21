/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Window Manager update-family import fixture: a PEF application that imports the classic update-region and low-level routines
   from InterfaceLib. An unresolved name stops the launch before main runs. Main calls CheckUpdate with no windows, writes a message
   through StdCLib and returns whether write wrote all of it. Built with fx_import_app's container, loader and relocations. */
#ifndef FIXTURE_WINDOW_UPDATE_H
#define FIXTURE_WINDOW_UPDATE_H

#include "fixture.h"

#define FXWU_MESSAGE "window update imports done\n"

enum {
	FXWU_MAX = 2048,
	FXWU_IMPORTS = 15,
	FXWU_SLOT_CHECK = 8,
	FXWU_SLOT_WRITE = 8 + 4 * (FXWU_IMPORTS - 1),
	FXWU_EVENT_AT = 72,
	FXWU_MESSAGE_AT = 96,
	FXWU_MESSAGE_LEN = sizeof FXWU_MESSAGE - 1,
	FXWU_DATA_LEN = FXWU_MESSAGE_AT + 32,
};

static size_t fx_window_update(uint8_t *b)
{
	static const char *const names[FXWU_IMPORTS] = {
		"CheckUpdate", "BeginUpdate", "EndUpdate", "InvalRect", "InvalRgn", "ValidRect", "ValidRgn",
		"CalcVis", "CalcVisBehind", "PaintOne", "PaintBehind", "ClipAbove", "SaveOld", "DrawNew", "write"
	};
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXWU_EVENT_AT));
	fx_call(&a, FXWU_SLOT_CHECK);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXWU_MESSAGE_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, FXWU_MESSAGE_LEN));
	fx_call(&a, FXWU_SLOT_WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXWU_MESSAGE_LEN));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXWU_MAX, a.w, a.n, FXWU_DATA_LEN, names, FXWU_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXWU_MESSAGE_AT, FXWU_MESSAGE, FXWU_MESSAGE_LEN);
	return len;
}

#endif
