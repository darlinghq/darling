/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Lubos Dolezel */
/* The C forms of InterfaceLib's Toolbox calls (cfm_c_forms.c, GUESS T30): a PEF application makes each kind of them, with a C string, with four
   C strings, with a buffer for a C string, with the addresses of points and with a ninth parameter, next to the calls they are forms of.
   check_cforms_pef.sh checks the results. */
#ifndef FIXTURE_CFORMS_H
#define FIXTURE_CFORMS_H

#include "fixture_script.h"

/* The user area of the data */
enum { CF_THEPORT = 202, CF_RECT = 208, CF_P = 216, CF_Q = 220, CF_SUM = 224, CF_MADE = 228, CF_TYPE = 236, CF_ITEM = 240, CF_BOX = 244,
	CF_ITEMS = 252, CF_FONT = 256, CF_DITL = 264, CF_LONG = 300, CF_MONACO = 620, CF_ABC = 628, CF_PABC = 632, CF_MENU = 640, CF_TWO_ITEMS = 648,
	CF_NEW_ITEM = 660, CF_TITLE = 668, CF_TEXT = 680, CF_GOT_FONT = 700, CF_GOT_ITEM = 956, CF_GOT_ITEM1 = 1212, CF_GOT_CONTROL = 1232,
	CF_GOT_TEXT = 1252, CF_GOT_DIALOG = 1272, CF_GOT_LONG = 1292, CF_PMONACO = 1550, CF_FONT2 = 1558,
	CF_GOT_FONT2 = 1560 };

static const struct fs_call fxcf_calls[] = {
	/* 0 */ { "InitGraf", { PTR(CF_THEPORT) } },
	/* 1 */ { "InitFonts", { { 0 } } },
	/* 2 */ { "InitWindows", { { 0 } } },
	/* 3 */ { "InitMenus", { { 0 } } },
	/* 4 */ { "TEInit", { { 0 } } },
	/* 5 */ { "InitDialogs", { IMM(0) } },
	/* 6 */ { "getfnum", { PTR(CF_MONACO), PTR(CF_FONT) } },
	/* 7 */ { "getfontname", { LD16(CF_FONT), PTR(CF_GOT_FONT) } },
	/* 8 */ { "equalpt", { PTR(CF_P), PTR(CF_Q) } },
	/* 9 */ { "equalpt", { PTR(CF_P), PTR(CF_P) } },
	/* 10 */ { "addpt", { PTR(CF_P), PTR(CF_SUM) } },
	/* 11 */ { "pt2rect", { PTR(CF_P), PTR(CF_Q), PTR(CF_MADE) } },
	/* 12 */ { "ptinrect", { PTR(CF_P), PTR(CF_MADE) } },
	/* 13 */ { "newmenu", { IMM(200), PTR(CF_MENU) } },
	/* 14 */ { "appendmenu", { RES(13), PTR(CF_TWO_ITEMS) } },
	/* 15 */ { "setmenuitemtext", { RES(13), IMM(1), PTR(CF_NEW_ITEM) } },
	/* 16 */ { "getmenuitemtext", { RES(13), IMM(2), PTR(CF_GOT_ITEM) } },
	/* 17 */ { "GetMenuItemText", { RES(13), IMM(1), PTR(CF_GOT_ITEM1) } },
	/* 18 */ { "PtrToHand", { PTR(CF_DITL), PTR(CF_ITEMS), IMM(26) } },
	/* 19 */ { "paramtext", { PTR(CF_ABC), PTR(CF_TEXT), IMM(0), PTR(CF_ABC) } },
	/* 20 */ { "newdialog", { IMM(0), PTR(CF_RECT), PTR(CF_TITLE), IMM(0), IMM(0), IMM(-1), IMM(1), IMM(0), LD32(CF_ITEMS) } },
	/* 21 */ { "GetDialogItem", { RES(20), IMM(1), PTR(CF_TYPE), PTR(CF_ITEM), PTR(CF_BOX) } },
	/* 22 */ { "setdialogitemtext", { LD32(CF_ITEM), PTR(CF_TEXT) } },
	/* 23 */ { "getdialogitemtext", { LD32(CF_ITEM), PTR(CF_GOT_TEXT) } },
	/* 24 */ { "GetWTitle", { RES(20), PTR(CF_GOT_DIALOG) } },
	/* 25 */ { "newcontrol", { RES(20), PTR(CF_RECT), PTR(CF_TITLE), IMM(0), IMM(0), IMM(0), IMM(1), IMM(0), IMM(0x1234567) } },
	/* 26 */ { "GetControlReference", { RES(25) } },
	/* 27 */ { "getcontroltitle", { RES(25), PTR(CF_GOT_CONTROL) } },
	/* 28 */ { "setdialogitemtext", { LD32(CF_ITEM), PTR(CF_LONG) } },
	/* 29 */ { "getdialogitemtext", { LD32(CF_ITEM), PTR(CF_GOT_LONG) } },
	/* 30 */ { "SetPort", { RES(20) } },
	/* 31 */ { "stringwidth", { PTR(CF_ABC) } },
	/* 32 */ { "StringWidth", { PTR(CF_PABC) } },
	/* 33 */ { "GetDrvQHdr", { { 0 } } },
	/* 34 */ { "LMGetDrvQHdr", { { 0 } } },
	/* 35 */ { "DisposeDialog", { RES(20) } },
	/* 36 */ { "GetFNum", { PTR(CF_PMONACO), PTR(CF_FONT2) } },
	/* 37 */ { "GetFontName", { LD16(CF_FONT2), PTR(CF_GOT_FONT2) } },
};

static size_t fx_cforms(uint8_t *b, size_t cap)
{
	/* an item list with one item: no handle, its box, static text that is disabled (4 + 128), no text */
	static const uint8_t items[26] = { 0, 0, 0, 0, 0, 0, 0, 10, 0, 10, 0, 30, 0, 110, 136, 0 };
	uint8_t *data, *user;
	size_t len = fs_build(b, cap, fxcf_calls, sizeof fxcf_calls / sizeof fxcf_calls[0], &data);

	if (len == 0)
		return 0;
	user = data + FS_USER_AT;
	fx_put32(user + CF_RECT, 60u << 16 | 60u);
	fx_put32(user + CF_RECT + 4, 160u << 16 | 260u);
	fx_put32(user + CF_P, 5u << 16 | 7u);
	fx_put32(user + CF_Q, 20u << 16 | 3u);
	fx_put32(user + CF_SUM, 100u << 16 | 200u);
	memcpy(user + CF_DITL, items, sizeof items);
	memset(user + CF_LONG, 'x', 300);
	memcpy(user + CF_MONACO, "Monaco", 7);
	memcpy(user + CF_PMONACO, "\6Monaco", 7);
	memcpy(user + CF_ABC, "abc", 4);
	memcpy(user + CF_PABC, "\3abc", 4);
	memcpy(user + CF_MENU, "File", 5);
	memcpy(user + CF_TWO_ITEMS, "One;Two", 8);
	memcpy(user + CF_NEW_ITEM, "Uno", 4);
	memcpy(user + CF_TITLE, "Title", 6);
	memcpy(user + CF_TEXT, "some text", 10);
	return len;
}

#endif
