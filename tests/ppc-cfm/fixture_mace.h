/* SPDX-License-Identifier: GPL-3.0-only */
/* The MACE fixture: a PEF application that imports Exp1to3 and Exp1to6 from InterfaceLib (Sound Manager, "Sound Manager
   Reference" of Inside Macintosh: Sound: expand cnt packets of 2 bytes (3:1) or 1 byte (6:1) to 6 bytes each, with two
   128-byte state blocks, a channel count and the channel). Without the two names in an image of the InterfaceLib group
   the application does not start, since an import that does not resolve stops the launch. Its main calls
     Exp1to3(in, out, 4, NULL, NULL, 1, 1)                       24 bytes
     Exp1to3 twice for 2 packets each, the same block as inState and outState    24 bytes
     Exp1to6(in, out, 4, NULL, NULL, 1, 1)                       24 bytes
   on the same 8 input bytes and writes the 72 bytes of the three outputs to file 1 with StdCLib's write. It returns 0 if
   write wrote all of them. What the output must be is checked by tests/ppc-cfm/check_mace_pef.sh: the first two blocks
   are the same (the state block continues the stream) and the output is not the untouched, zeroed data section.
   Built like fixture_first.h, with fx_import_app's container, loader and relocations. */
#ifndef FIXTURE_MACE_H
#define FIXTURE_MACE_H

#include "fixture.h"

enum {
	FXM_MAX = 2048,
	FXM_IMPORTS = 3,       /* Exp1to3 and Exp1to6 from InterfaceLib, then StdCLib's write */
	FXM_SLOT_EXP3 = 8, FXM_SLOT_EXP6 = 12, FXM_SLOT_WRITE = 16,  /* the TOC slots of the imports */
	FXM_IN_AT = 32, FXM_IN_LEN = 8,
	FXM_STATE_AT = 48, FXM_STATE_LEN = 128,
	FXM_OUT_AT = 176, FXM_OUT_LEN = 72,
	FXM_DATA_LEN = FXM_OUT_AT + FXM_OUT_LEN + 8,
};

static void fxm_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* Exp1to3 or Exp1to6 (inBuffer = in + in_skip, outBuffer = out_at, cnt, inState, outState, 1 channel, channel 1); the state
   blocks are both state_at, or NULL if state_at is 0 */
static void fxm_expand(struct fx_asm *a, unsigned slot, int in_skip, int out_at, int cnt, int state_at)
{
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 2, FXM_IN_AT + in_skip));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 2, out_at));
	fxm_li(a, 5, cnt);
	if (state_at) {
		fx_emit(a, fx_d(FX_OP_ADDI, 6, 2, state_at));
		fx_emit(a, fx_d(FX_OP_ADDI, 7, 2, state_at));
	} else {
		fxm_li(a, 6, 0);
		fxm_li(a, 7, 0);
	}
	fxm_li(a, 8, 1);
	fxm_li(a, 9, 1);
	fx_call(a, slot);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_mace(uint8_t *b)
{
	static const char *const names[FXM_IMPORTS] = { "Exp1to3", "Exp1to6", "write" };
	static const uint8_t input[FXM_IN_LEN] = { 0x13, 0xA7, 0x5C, 0xE1, 0x3B, 0x90, 0xC8, 0x27 };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fxm_expand(&a, FXM_SLOT_EXP3, 0, FXM_OUT_AT, 4, 0);
	fxm_expand(&a, FXM_SLOT_EXP3, 0, FXM_OUT_AT + 24, 2, FXM_STATE_AT);
	fxm_expand(&a, FXM_SLOT_EXP3, 4, FXM_OUT_AT + 24 + 12, 2, FXM_STATE_AT);
	fxm_expand(&a, FXM_SLOT_EXP6, 0, FXM_OUT_AT + 48, 4, 0);
	fxm_li(&a, 3, 1);                                      /* write(1, outputs, 72) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXM_OUT_AT));
	fxm_li(&a, 5, FXM_OUT_LEN);
	fx_call(&a, FXM_SLOT_WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXM_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXM_MAX, a.w, a.n, FXM_DATA_LEN, names, FXM_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXM_IN_AT, input, FXM_IN_LEN);
	return len;
}

#endif
