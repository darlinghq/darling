/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Lubos Dolezel */
/* The font menu fixture: a PEF application of InterfaceLib fills a menu with AppendResMenu and the type 'FONT' (Inside Macintosh: Macintosh
   Toolbox Essentials, "Adding Fonts to a Menu") and asks for the font that its 'STR ' 128 names. It writes to file 1 with StdCLib's write:
   a header (the magic 'FLS1', the number of items, GetFNum of the name, GetFontName of that number: 72 bytes), then for each item its
   GetFNum and its text (66 bytes). tests/m68k-classic/common/check_fontlist.py checks it; the 68K fixture fontlist1 writes the same. The
   'STR ' and the two font families of its own are in the resource fork that check_fontlist_pef.sh makes. Built like fixture_menus.h. */
#ifndef FIXTURE_FONTLIST_H
#define FIXTURE_FONTLIST_H

#include "fixture_toolbox.h"

enum { FXFL_INITGRAF, FXFL_INITFONTS, FXFL_NEWMENU, FXFL_APPENDRES, FXFL_COUNT, FXFL_GETRESOURCE, FXFL_GETFNUM, FXFL_GETFONTNAME, FXFL_GETTEXT,
	FXFL_WRITE, FXFL_IMPORTS };

static const char *const fxfl_names[FXFL_IMPORTS] = { "InitGraf", "InitFonts", "NewMenu", "AppendResMenu", "CountMItems", "GetResource", "GetFNum",
	"GetFontName", "GetMenuItemText", "write" };

enum {
	FXFL_QD_AT = 64,                         /* the QuickDraw globals, 206 bytes (thePort at their end) */
	FXFL_THEPORT_AT = FXFL_QD_AT + 202,
	FXFL_TITLE_AT = 276,
	FXFL_MENU_AT = 284,
	FXFL_HEADER_AT = 288, FXFL_HEADER_LEN = 72,   /* magic, count, number, name; the name has room for a Str255 */
	FXFL_ENTRY_AT = 560, FXFL_ENTRY_LEN = 66,     /* number, text (the same) */
	FXFL_DATA_LEN = FXFL_ENTRY_AT + 2 + 256 + 6,
};

static void fxfl_call(struct fx_asm *a, unsigned slot)
{
	fx_call(a, FXT_SLOTS_AT + 4 * slot);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* write(1, data + at, length) */
static void fxfl_write(struct fx_asm *a, int at, int length)
{
	fxt_li(a, 3, 1); fxt_data_ptr(a, 4, at); fxt_li(a, 5, length);
	fxfl_call(a, FXFL_WRITE);
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_fontlist(uint8_t *b)
{
	enum { STH = 44, CMPW_R31_R30 = 0x7C1FF000, BGT = 0x41810000, B = 0x48000000 };
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	unsigned loop, out;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -96));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 92));
	fx_emit(&a, fx_d(FX_OP_STW, 30, 1, 88));

	fxt_data_ptr(&a, 3, FXFL_THEPORT_AT);
	fxfl_call(&a, FXFL_INITGRAF);
	fxfl_call(&a, FXFL_INITFONTS);
	fxt_li(&a, 3, 200); fxt_data_ptr(&a, 4, FXFL_TITLE_AT);          /* menu = NewMenu(200, "\pFont") */
	fxfl_call(&a, FXFL_NEWMENU);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXFL_MENU_AT));
	fx_emit(&a, fx_d(FX_OP_ADDIS, 4, 0, 0x464F));                   /* AppendResMenu(menu, 'FONT') */
	fx_emit(&a, fx_d(FX_OP_ORI, 4, 4, 0x4E54));
	fxfl_call(&a, FXFL_APPENDRES);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXFL_MENU_AT));               /* r30 = CountMItems(menu) */
	fxfl_call(&a, FXFL_COUNT);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 30, 3));
	fx_emit(&a, fx_d(STH, 30, 2, FXFL_HEADER_AT + 4));

	fx_emit(&a, fx_d(FX_OP_ADDIS, 3, 0, 0x5354));                   /* GetFNum(*GetResource('STR ', 128), &number) */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 0x5220));
	fxt_li(&a, 4, 128);
	fxfl_call(&a, FXFL_GETRESOURCE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 3, 0));
	fxt_data_ptr(&a, 4, FXFL_HEADER_AT + 6);
	fxfl_call(&a, FXFL_GETFNUM);
	fx_emit(&a, fx_d(42, 3, 2, FXFL_HEADER_AT + 6));                /* lha: GetFontName(number, name) */
	fxt_data_ptr(&a, 4, FXFL_HEADER_AT + 8);
	fxfl_call(&a, FXFL_GETFONTNAME);
	fxfl_write(&a, FXFL_HEADER_AT, FXFL_HEADER_LEN);

	fxt_li(&a, 31, 1);                                              /* for (r31 = 1; r31 <= r30; r31++) */
	loop = fx_emit(&a, CMPW_R31_R30);
	out = fx_emit(&a, BGT);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXFL_MENU_AT));               /* GetMenuItemText(menu, r31, text) */
	fx_emit(&a, fx_x(FX_XO_OR, 31, 4, 31));
	fxt_data_ptr(&a, 5, FXFL_ENTRY_AT + 2);
	fxfl_call(&a, FXFL_GETTEXT);
	fxt_data_ptr(&a, 3, FXFL_ENTRY_AT + 2); fxt_data_ptr(&a, 4, FXFL_ENTRY_AT); /* GetFNum(text, &number) */
	fxfl_call(&a, FXFL_GETFNUM);
	fxfl_write(&a, FXFL_ENTRY_AT, FXFL_ENTRY_LEN);
	fx_emit(&a, fx_d(FX_OP_ADDI, 31, 31, 1));
	fx_branch_to(&a, fx_emit(&a, B), loop, 0x03FFFFFC);
	fx_branch_to(&a, out, a.n, 0xFFFC);

	fxt_li(&a, 3, 0);
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 1, 88));
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 92));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 96));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FX_MAX, a.w, a.n, FXFL_DATA_LEN, fxfl_names, FXFL_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXFL_TITLE_AT, "\x04" "Font", 5);
	memcpy(data + FXFL_HEADER_AT, "FLS1", 4);
	return len;
}

#endif
