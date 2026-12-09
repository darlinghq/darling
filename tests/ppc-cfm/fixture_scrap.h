/* SPDX-License-Identifier: GPL-3.0-only */
/* The Scrap Manager fixture: a PEF application as a classic Mac OS program calls ZeroScrap, PutScrap, GetScrap (twice), SystemEdit and
   Delay from InterfaceLib, built like fixture_toolbox.h, whose assembler helpers it reuses. Its main clears the scrap, puts the five
   bytes "hello" in it as 'TEXT', makes a handle (a master pointer that holds the address of a 16-byte buffer) and gets 'TEXT' into it,
   gets 'PICT' too, which the scrap does not have, asks SystemEdit about editing command 3 and waits one tick, then writes the 44
   bytes of results (data +64) to file 1 with StdCLib's write and returns 0 if write returned 44. Results: +0 ZeroScrap's, +4
   PutScrap's, +8 GetScrap's length, +12 its offset (pre-filled with 0xEE), +16 GetScrap's answer for 'PICT', +20 SystemEdit's, +24 the
   finalTicks of Delay, +28 the buffer of the handle. All of it is pre-filled with 0xEE. */
#ifndef FIXTURE_SCRAP_H
#define FIXTURE_SCRAP_H

#include "fixture_toolbox.h"

enum {
	FXS_IMPORTS = 6,        /* five from InterfaceLib, then StdCLib's write */
	FXS_WRITE = 5,
	FXS_HELLO_AT = 40, FXS_HANDLE_AT = 48, FXS_OUT_AT = 64, FXS_OUT_LEN = 44,
	FXS_AT_ZERO = 0, FXS_AT_PUT = 4, FXS_AT_LENGTH = 8, FXS_AT_OFFSET = 12, FXS_AT_PICT = 16, FXS_AT_EDIT = 20, FXS_AT_FINAL = 24,
	FXS_AT_BUFFER = 28, FXS_BUFFER_LEN = 16,
	FXS_DATA_LEN = FXS_OUT_AT + FXS_OUT_LEN,
	FXS_TEXT = 0x54455854u, FXS_PICT = 0x50494354u,
};

static const char *const fxs_names[FXS_IMPORTS] = { "ZeroScrap", "PutScrap", "GetScrap", "SystemEdit", "Delay", "write" };

/* Word indexes in the code that a mutant patches: the bctrl of each import's call, and the instruction that sets up GetScrap's offset */
static unsigned fxs_bctrl[FXS_IMPORTS], fxs_arg_offset;

/* lis r4, hi16 ; ori r4, r4, lo16 */
static void fxs_load_type(struct fx_asm *a, uint32_t type)
{
	fx_emit(a, fx_d(FX_OP_ADDIS, 4, 0, (int)(type >> 16)));
	fx_emit(a, fx_d(FX_OP_ORI, 4, 4, (int)(type & 0xFFFFu)));
}

static void fxs_call(struct fx_asm *a, unsigned slot)
{
	fxt_call(a, slot);
	fxs_bctrl[slot] = fxt_bctrl[slot];
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_scrap(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));
	fx_emit(&a, fx_x(FX_XO_OR, 2, 31, 2));  /* mr r31, r2 */

	fxs_call(&a, 0);                                           /* ZeroScrap() */
	fxt_store_r3(&a, FXS_OUT_AT + FXS_AT_ZERO);
	fxt_li(&a, 3, 5); fxs_load_type(&a, FXS_TEXT);             /* PutScrap(5, 'TEXT', "hello") */
	fxt_data_ptr(&a, 5, FXS_HELLO_AT);
	fxs_call(&a, 1);
	fxt_store_r3(&a, FXS_OUT_AT + FXS_AT_PUT);
	fxt_data_ptr(&a, 4, FXS_OUT_AT + FXS_AT_BUFFER);           /* *handle = buffer */
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXS_HANDLE_AT));
	fxt_data_ptr(&a, 3, FXS_HANDLE_AT); fxs_load_type(&a, FXS_TEXT);  /* length = GetScrap(handle, 'TEXT', &offset) */
	fxs_arg_offset = fxt_data_ptr(&a, 5, FXS_OUT_AT + FXS_AT_OFFSET);
	fxs_call(&a, 2);
	fxt_store_r3(&a, FXS_OUT_AT + FXS_AT_LENGTH);
	fxt_data_ptr(&a, 3, FXS_HANDLE_AT); fxs_load_type(&a, FXS_PICT);  /* GetScrap(handle, 'PICT', &offset) */
	fxt_data_ptr(&a, 5, FXS_OUT_AT + FXS_AT_OFFSET);
	fxs_call(&a, 2);
	fxt_store_r3(&a, FXS_OUT_AT + FXS_AT_PICT);
	fxt_li(&a, 3, 3);                                          /* SystemEdit(3) */
	fxs_call(&a, 3);
	fxt_store_r3(&a, FXS_OUT_AT + FXS_AT_EDIT);
	fxt_li(&a, 3, 1); fxt_data_ptr(&a, 4, FXS_OUT_AT + FXS_AT_FINAL);  /* Delay(1, &finalTicks) */
	fxs_call(&a, 4);
	fxt_li(&a, 3, 1); fxt_data_ptr(&a, 4, FXS_OUT_AT); fxt_li(&a, 5, FXS_OUT_LEN);  /* write(1, results, 44) */
	fxs_call(&a, FXS_WRITE);

	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXS_OUT_LEN));   /* xori r3, r3, 44: 0 if write wrote it all */
	fx_emit(&a, 0x7C02F800);                            /* cmpw r2, r31 */
	fx_emit(&a, 0x41820008);                            /* beq .+8 */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 1));              /* ori r3, r3, 1: r2 did not come back */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXT_MAX, a.w, a.n, FXS_DATA_LEN, fxs_names, FXS_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXS_HELLO_AT, "hello", 5);
	memset(data + FXS_OUT_AT, 0xEE, FXS_OUT_LEN);  /* a result that is not stored shows */
	return len;
}

#endif
