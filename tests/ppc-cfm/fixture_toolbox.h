/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic-Toolbox fixture: a PEF application as a classic Mac OS program calls the Menu, Window, File, Desk and
   Standard File managers, built like fixture_classic.h (same references; the PowerPC words are our own encodings of
   the D, X and XL forms, from fixture.h's small assembler). Its main calls, from InterfaceLib, EnableItem,
   DisableItem, CheckItem, CountMItems, InvalRect, ValidRect, OpenDeskAcc, StandardGetFile, StandardPutFile and
   GetVRefNum, then writes the 208 bytes of results (data +96) to file 1 with StdCLib's write and returns 0 if write
   returned 208. Results: +0 the count CountMItems returned, +4 what OpenDeskAcc returned, +8 what GetVRefNum returned,
   +12 the short it stored, +16 and +112 the two StandardFileReply records (88 bytes each), with 8 guard bytes after
   each. Everything from +16 is pre-filled with 0xEE, so a reply that is not written, or one written too long, shows.
   The container, loader and relocations are fx_import_app's (fixture.h), shared with fixture_classic.h. */
#ifndef FIXTURE_TOOLBOX_H
#define FIXTURE_TOOLBOX_H

#include "fixture.h"

enum {
	FXT_MAX = 2048,
	FXT_IMPORTS = 11,       /* ten from InterfaceLib, then StdCLib's write */
	FXT_WRITE = 10,
	FXT_SLOTS_AT = 8,       /* the TOC slots of the imports */
	FXT_RECT_AT = 56, FXT_TYPES_AT = 64, FXT_PROMPT_AT = 72, FXT_NAME_AT = 80,
	FXT_OUT_AT = 96, FXT_OUT_LEN = 208,
	FXT_AT_COUNT = 0, FXT_AT_DESK = 4, FXT_AT_VREFRES = 8, FXT_AT_VREF = 12, FXT_AT_REPLY1 = 16, FXT_AT_REPLY2 = 112,
	FXT_REPLY_LEN = 88,
	FXT_DATA_LEN = FXT_OUT_AT + FXT_OUT_LEN,
	FXT_MENU = 0x5A5A, FXT_REFNUM = 7,
};

/* the imports, in the order of the symbol table */
static const char *const fxt_names[FXT_IMPORTS] = { "EnableItem", "DisableItem", "CheckItem", "CountMItems",
	"InvalRect", "ValidRect", "OpenDeskAcc", "StandardGetFile", "StandardPutFile", "GetVRefNum", "write" };

/* Word indexes in the code that a mutant patches: the bctrl of each import's call, and the instructions that set up
   one argument */
static unsigned fxt_bctrl[FXT_IMPORTS], fxt_arg_rect, fxt_arg_vref_out, fxt_arg_reply1;

static void fxt_li(struct fx_asm *a, unsigned reg, int imm)
{
	fx_emit(a, fx_d(FX_OP_ADDI, reg, 0, imm));
}

static unsigned fxt_data_ptr(struct fx_asm *a, unsigned reg, int offset)
{
	return fx_emit(a, fx_d(FX_OP_ADDI, reg, 2, offset));
}

/* The call to import slot with r2 restored after it (RT chapter 2) */
static void fxt_call(struct fx_asm *a, unsigned slot)
{
	fx_call(a, FXT_SLOTS_AT + 4 * slot);
	fxt_bctrl[slot] = a->n - 1;
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* stw r3, offset(r2) */
static void fxt_store_r3(struct fx_asm *a, int offset)
{
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, offset));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_toolbox(uint8_t *b)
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

	fxt_li(&a, 3, FXT_MENU); fxt_li(&a, 4, 3);                 /* EnableItem(menu, 3) */
	fxt_call(&a, 0);
	fxt_li(&a, 3, FXT_MENU); fxt_li(&a, 4, 5);                 /* DisableItem(menu, 5) */
	fxt_call(&a, 1);
	fxt_li(&a, 3, FXT_MENU); fxt_li(&a, 4, 2); fxt_li(&a, 5, 1);  /* CheckItem(menu, 2, TRUE) */
	fxt_call(&a, 2);
	fxt_li(&a, 3, FXT_MENU);                                   /* count = CountMItems(menu) */
	fxt_call(&a, 3);
	fxt_store_r3(&a, FXT_OUT_AT + FXT_AT_COUNT);
	fxt_arg_rect = fxt_data_ptr(&a, 3, FXT_RECT_AT);           /* InvalRect(&rect) */
	fxt_call(&a, 4);
	fxt_data_ptr(&a, 3, FXT_RECT_AT);                          /* ValidRect(&rect) */
	fxt_call(&a, 5);
	fxt_data_ptr(&a, 3, FXT_PROMPT_AT);                        /* OpenDeskAcc(name) */
	fxt_call(&a, 6);
	fxt_store_r3(&a, FXT_OUT_AT + FXT_AT_DESK);
	fxt_li(&a, 3, 0); fxt_li(&a, 4, 1); fxt_data_ptr(&a, 5, FXT_TYPES_AT);  /* StandardGetFile(NIL, 1, types, &reply) */
	fxt_arg_reply1 = fxt_data_ptr(&a, 6, FXT_OUT_AT + FXT_AT_REPLY1);
	fxt_call(&a, 7);
	fxt_data_ptr(&a, 3, FXT_PROMPT_AT); fxt_data_ptr(&a, 4, FXT_NAME_AT);  /* StandardPutFile(prompt, name, &reply) */
	fxt_data_ptr(&a, 5, FXT_OUT_AT + FXT_AT_REPLY2);
	fxt_call(&a, 8);
	fxt_li(&a, 3, FXT_REFNUM);                                 /* err = GetVRefNum(refNum, &vRefNum) */
	fxt_arg_vref_out = fxt_data_ptr(&a, 4, FXT_OUT_AT + FXT_AT_VREF);
	fxt_call(&a, 9);
	fxt_store_r3(&a, FXT_OUT_AT + FXT_AT_VREFRES);
	fxt_li(&a, 3, 1); fxt_data_ptr(&a, 4, FXT_OUT_AT); fxt_li(&a, 5, FXT_OUT_LEN);  /* write(1, results, 208) */
	fxt_call(&a, FXT_WRITE);

	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXT_OUT_LEN));   /* xori r3, r3, 208: 0 if write wrote it all */
	fx_emit(&a, 0x7C02F800);                            /* cmpw r2, r31 */
	fx_emit(&a, 0x41820008);                            /* beq .+8 */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 1));              /* ori r3, r3, 1: r2 did not come back */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXT_MAX, a.w, a.n, FXT_DATA_LEN, fxt_names, FXT_IMPORTS, &data);
	if (len == 0)
		return 0;
	fx_put32(data + FXT_RECT_AT, 0x000A0014u); fx_put32(data + FXT_RECT_AT + 4, 0x001E0028u);  /* top 10, left 20, bottom 30, right 40 */
	memcpy(data + FXT_TYPES_AT, "TEXT", 4);
	memcpy(data + FXT_PROMPT_AT, "\x04" "Save", 5);
	memcpy(data + FXT_NAME_AT, "\x05" "Draft", 6);
	memset(data + FXT_OUT_AT + FXT_AT_VREF, 0x77, 4);   /* the short, and the 2 bytes after it that nothing writes */
	memset(data + FXT_OUT_AT + FXT_AT_REPLY1, 0xEE, FXT_OUT_LEN - FXT_AT_REPLY1);
	return len;
}

#endif
