/* SPDX-License-Identifier: GPL-3.0-only */
/* The Standard File fixture: a PEF application as a classic Mac OS program asks the user for files through InterfaceLib's StandardPutFile,
   StandardGetFile, SFGetFile and SFPutFile, built like fixture_scrap.h (whose assembler helpers it reuses). Its main writes the line
   "DIALOG_READY n" to file 1 (StdCLib's write) before dialog n, so that a harness can answer it, calls the routine with prompts, a default name and
   the type list {'TEXT'} (no file filter or hook), then writes the line "RESULT" and the 328 bytes of the four replies and returns 0 if write wrote
   them all. The dialogs: 1 StandardPutFile("Save as:", "sf2draft", &reply), 2 StandardGetFile(NIL, 1, types, &reply), 3 SFGetFile(where,
   "Open", NIL, -1, types, NIL, &sfreply), 4 SFPutFile(where, "Name:", "second", NIL, &sfreply). The replies are at +0 (88 bytes), +88
   (88), +176 (74, 2 pad) and +252 (74, 2 pad), pre-filled with 0xEE so that a reply that is not written shows. */
#ifndef FIXTURE_STDFILE_H
#define FIXTURE_STDFILE_H

#include "fixture_toolbox.h"

enum {
	FXD_IMPORTS = 5,        /* four from InterfaceLib, then StdCLib's write */
	FXD_WRITE = 4,
	FXD_TYPES_AT = 40, FXD_PROMPT_AT = 56, FXD_NAME_AT = 72, FXD_NAME2_AT = 88, FXD_MARK_AT = 96, FXD_RESULT_MARK_AT = 160,
	FXD_OUT_AT = 168, FXD_OUT_LEN = 328,
	FXD_MARK_LEN = 15, FXD_RESULT_MARK_LEN = 7,
	FXD_REPLY1 = 0, FXD_REPLY2 = 88, FXD_REPLY3 = 176, FXD_REPLY4 = 252,
	FXD_DATA_LEN = FXD_OUT_AT + FXD_OUT_LEN,
	FXD_WHERE = 80,
};

static const char *const fxd_names[FXD_IMPORTS] = { "StandardPutFile", "StandardGetFile", "SFGetFile", "SFPutFile", "write" };

/* write(1, data + at, length) */
static void fxd_write(struct fx_asm *a, int at, int length)
{
	fxt_li(a, 3, 1);
	fxt_data_ptr(a, 4, at);
	fxt_li(a, 5, length);
	fxt_call(a, FXD_WRITE);
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_stdfile(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	unsigned i;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));
	fx_emit(&a, fx_x(FX_XO_OR, 2, 31, 2));  /* mr r31, r2 */

	fxd_write(&a, FXD_MARK_AT + 0 * 16, FXD_MARK_LEN);          /* dialog 1: StandardPutFile(prompt, name, &reply) */
	fxt_data_ptr(&a, 3, FXD_PROMPT_AT); fxt_data_ptr(&a, 4, FXD_NAME_AT); fxt_data_ptr(&a, 5, FXD_OUT_AT + FXD_REPLY1);
	fxt_call(&a, 0);
	fxd_write(&a, FXD_MARK_AT + 1 * 16, FXD_MARK_LEN);          /* dialog 2: StandardGetFile(NIL, 1, types, &reply) */
	fxt_li(&a, 3, 0); fxt_li(&a, 4, 1); fxt_data_ptr(&a, 5, FXD_TYPES_AT); fxt_data_ptr(&a, 6, FXD_OUT_AT + FXD_REPLY2);
	fxt_call(&a, 1);
	fxd_write(&a, FXD_MARK_AT + 2 * 16, FXD_MARK_LEN);          /* dialog 3: SFGetFile(where, prompt, NIL, -1, types, NIL, &reply) */
	fxt_li(&a, 3, FXD_WHERE); fxt_data_ptr(&a, 4, FXD_PROMPT_AT); fxt_li(&a, 5, 0); fxt_li(&a, 6, -1);
	fxt_data_ptr(&a, 7, FXD_TYPES_AT); fxt_li(&a, 8, 0); fxt_data_ptr(&a, 9, FXD_OUT_AT + FXD_REPLY3);
	fxt_call(&a, 2);
	fxd_write(&a, FXD_MARK_AT + 3 * 16, FXD_MARK_LEN);          /* dialog 4: SFPutFile(where, prompt, name, NIL, &reply) */
	fxt_li(&a, 3, FXD_WHERE); fxt_data_ptr(&a, 4, FXD_PROMPT_AT); fxt_data_ptr(&a, 5, FXD_NAME2_AT); fxt_li(&a, 6, 0);
	fxt_data_ptr(&a, 7, FXD_OUT_AT + FXD_REPLY4);
	fxt_call(&a, 3);
	fxd_write(&a, FXD_RESULT_MARK_AT, FXD_RESULT_MARK_LEN);
	fxd_write(&a, FXD_OUT_AT, FXD_OUT_LEN);                      /* write(1, replies, 328) */

	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXD_OUT_LEN));   /* xori r3, r3, 328: 0 if write wrote it all */
	fx_emit(&a, 0x7C02F800);                            /* cmpw r2, r31 */
	fx_emit(&a, 0x41820008);                            /* beq .+8 */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 1));              /* ori r3, r3, 1: r2 did not come back */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXT_MAX, a.w, a.n, FXD_DATA_LEN, fxd_names, FXD_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXD_TYPES_AT, "TEXT", 4);
	memcpy(data + FXD_PROMPT_AT, "\x08" "Save as:", 9);
	memcpy(data + FXD_NAME_AT, "\x08" "sf2draft", 9);
	memcpy(data + FXD_NAME2_AT, "\x06" "second", 7);
	for (i = 0; i < 4; i++)
		memcpy(data + FXD_MARK_AT + 16 * i, (char[16]){ 'D', 'I', 'A', 'L', 'O', 'G', '_', 'R', 'E', 'A', 'D', 'Y', ' ', (char)('1' + i), '\n', 0 }, 16);
	memcpy(data + FXD_RESULT_MARK_AT, "RESULT\n", 7);
	memset(data + FXD_OUT_AT, 0xEE, FXD_OUT_LEN);
	return len;
}

#endif
