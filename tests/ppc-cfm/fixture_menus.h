/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The MenuInfo record fixture: a PEF application of InterfaceLib reads and writes the record behind its MenuHandles, as a classic program
   does (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "The Menu Record" and "The Menu List"), puts a MenuHandle into a
   popup control, goes through the menu bar list and disposes of its menus. It writes what it saw (MENU_WORDS words) to file 1 with
   StdCLib's write and returns 0 if write wrote all of them; tests/ppc-cfm/check_menus_pef.sh checks them. Its MENU 129 and MBAR 128 are
   in the resource fork that the script makes. Built like fixture_mbar.h. */
#ifndef FIXTURE_MENUS_H
#define FIXTURE_MENUS_H

#include "fixture_toolbox.h"

enum {
	FXMN_INITGRAF, FXMN_NEWMENU, FXMN_APPENDMENU, FXMN_CALCSIZE, FXMN_HGETSTATE, FXMN_MEMERROR, FXMN_ISENABLED, FXMN_GETTITLE, FXMN_INSERT,
	FXMN_GETHANDLE, FXMN_GETBAR, FXMN_SETBAR, FXMN_COUNT, FXMN_GETNEWMBAR, FXMN_NEWWINDOW, FXMN_NEWCONTROL, FXMN_SETDATA, FXMN_GETDATA,
	FXMN_DISPOSEMENU, FXMN_DISPOSEHANDLE, FXMN_INITFONTS, FXMN_CUP, FXMN_WRITE, FXMN_IMPORTS
};

static const char *const fxmn_names[FXMN_IMPORTS] = { "InitGraf", "NewMenu", "AppendMenu", "CalcMenuSize", "HGetState", "MemError",
	"IsMenuItemEnabled", "GetMenuTitle", "InsertMenu", "GetMenuHandle", "GetMenuBar", "SetMenuBar", "CountMItems", "GetNewMBar",
	"NewWindow", "NewControl", "SetControlPopupMenuHandle", "GetControlPopupMenuHandle", "DisposeMenu", "DisposeHandle", "InitFonts", "CallUniversalProc", "write" };

enum {
	FXMN_WORDS = 24,
	FXMN_QD_AT = 128,                        /* the QuickDraw globals, 206 bytes (thePort at their end) */
	FXMN_THEPORT_AT = FXMN_QD_AT + 202,
	FXMN_EDIT_AT = 340, FXMN_ITEMS_AT = 348, FXMN_BOUNDS_AT = 360, FXMN_EMPTY_AT = 368, FXMN_TITLE_AT = 372,
	FXMN_MENU_AT = 632, FXMN_MENU2_AT = 636, FXMN_CONTROL_AT = 640, FXMN_GOT_AT = 644, FXMN_SIZE_AT = 648,
	FXMN_OUT_AT = 652,
	FXMN_CODE_AT = FXMN_OUT_AT + 4 * FXMN_WORDS,  /* a 68K routine */
	FXMN_DATA_LEN = FXMN_CODE_AT + 16,
};

static void fxmn_call(struct fx_asm *a, unsigned slot)
{
	fx_call(a, FXT_SLOTS_AT + 4 * slot);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxmn_out(struct fx_asm *a, unsigned reg, int word)
{
	fx_emit(a, fx_d(FX_OP_STW, reg, 2, FXMN_OUT_AT + 4 * word));
}

/* reg = the 32-bit constant */
static void fxmn_li32(struct fx_asm *a, unsigned reg, uint32_t value)
{
	fx_emit(a, fx_d(FX_OP_ADDIS, reg, 0, (int)(value >> 16)));
	fx_emit(a, fx_d(FX_OP_ORI, reg, reg, (int)(value & 0xFFFF)));  /* ori has the source in the first field, the same register here */
}

/* reg = the record of the menu whose handle is at data offset at */
static void fxmn_record(struct fx_asm *a, unsigned reg, int at)
{
	fx_emit(a, fx_d(FX_OP_LWZ, reg, 2, at));
	fx_emit(a, fx_d(FX_OP_LWZ, reg, reg, 0));
}

/* r3 = the handle at data offset at */
static void fxmn_handle(struct fx_asm *a, int at)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 2, at));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_menus(uint8_t *b)
{
	enum { LBZ = 34, STB = 38 };
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	int i;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -96));

	fxt_data_ptr(&a, 3, FXMN_THEPORT_AT);
	fxmn_call(&a, FXMN_INITGRAF);
	fxmn_call(&a, FXMN_INITFONTS);

	fxt_li(&a, 3, 128); fxt_data_ptr(&a, 4, FXMN_EDIT_AT);           /* menu = NewMenu(128, "\pEdit") */
	fxmn_call(&a, FXMN_NEWMENU);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXMN_MENU_AT));
	fxmn_out(&a, 3, 0);
	fxmn_handle(&a, FXMN_MENU_AT); fxt_data_ptr(&a, 4, FXMN_ITEMS_AT); /* AppendMenu(menu, "\pOne;Two") */
	fxmn_call(&a, FXMN_APPENDMENU);
	fxmn_record(&a, 4, FXMN_MENU_AT);
	for (i = 0; i < 2; i++) {                                       /* menuID and width; enableFlags */
		fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, i ? 10 : 0));
		fxmn_out(&a, 5, 1 + i);
	}
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, 14));                         /* the title */
	fxmn_out(&a, 5, 3);
	fxmn_handle(&a, FXMN_MENU_AT);                                    /* CalcMenuSize(menu): menuWidth and menuHeight */
	fxmn_call(&a, FXMN_CALCSIZE);
	fxmn_record(&a, 4, FXMN_MENU_AT);
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, 2));
	fxmn_out(&a, 5, 4);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 4, 6));                          /* HGetState(menuProc); MemError() */
	fxmn_out(&a, 3, 5);
	fxmn_call(&a, FXMN_HGETSTATE);
	fxmn_call(&a, FXMN_MEMERROR);
	fxmn_out(&a, 3, 6);

	fxmn_record(&a, 4, FXMN_MENU_AT);                                 /* disable item 2 in the record */
	fxmn_li32(&a, 5, 0xFFFFFFFBu);
	fx_emit(&a, fx_d(FX_OP_STW, 5, 4, 10));
	for (i = 1; i <= 2; i++) {
		fxmn_handle(&a, FXMN_MENU_AT); fxt_li(&a, 4, i);
		fxmn_call(&a, FXMN_ISENABLED);
		fxmn_out(&a, 3, 6 + i);                                   /* words 7 and 8 */
	}
	fxmn_record(&a, 4, FXMN_MENU_AT);                                 /* "Edit" -> "Edin" in the record */
	fxt_li(&a, 5, 'n');
	fx_emit(&a, fx_d(STB, 5, 4, 18));
	fxmn_handle(&a, FXMN_MENU_AT); fxt_data_ptr(&a, 4, FXMN_TITLE_AT); /* GetMenuTitle */
	fxmn_call(&a, FXMN_GETTITLE);
	fx_emit(&a, fx_d(LBZ, 5, 2, FXMN_TITLE_AT + 4));
	fxmn_out(&a, 5, 9);

	fxmn_handle(&a, FXMN_MENU_AT); fxt_li(&a, 4, 0);                  /* InsertMenu(menu, 0); GetMenuHandle(128) */
	fxmn_call(&a, FXMN_INSERT);
	fxt_li(&a, 3, 128);
	fxmn_call(&a, FXMN_GETHANDLE);
	fxmn_out(&a, 3, 10);

	fxmn_call(&a, FXMN_GETBAR);                                       /* the MenuHandle of the list's first record */
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXMN_GOT_AT));
	fxmn_record(&a, 4, FXMN_GOT_AT);
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, 6));
	fxmn_out(&a, 5, 11);
	fxmn_handle(&a, FXMN_GOT_AT);
	fxmn_call(&a, FXMN_SETBAR);
	fxmn_handle(&a, FXMN_MENU_AT);
	fxmn_call(&a, FXMN_COUNT);
	fxmn_out(&a, 3, 12);
	/* the same from 68K code, which reaches the Menu Manager by its trap: CallUniversalProc(code, procInfo, menu) */
	fxt_data_ptr(&a, 3, FXMN_CODE_AT); fxt_li(&a, 4, 0xF1);         /* C convention, long result, one long */
	fxmn_handle(&a, FXMN_MENU_AT);
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 5, 0));                          /* mr r5, r3 */
	fxt_data_ptr(&a, 3, FXMN_CODE_AT);
	fxmn_call(&a, FXMN_CUP);
	fxmn_out(&a, 3, 20);

	fxt_li(&a, 3, 128);                                             /* GetNewMBar(128): its menu is MENU 129 */
	fxmn_call(&a, FXMN_GETNEWMBAR);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXMN_GOT_AT));
	fxmn_record(&a, 4, FXMN_GOT_AT);
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, 6));
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXMN_MENU2_AT));
	fxmn_out(&a, 5, 13);
	fxmn_handle(&a, FXMN_MENU2_AT);
	fxmn_call(&a, FXMN_COUNT);
	fxmn_out(&a, 3, 14);

	/* a window with a popup control of MENU 129, which is given the first menu */
	fxt_li(&a, 3, 0); fxt_data_ptr(&a, 4, FXMN_BOUNDS_AT); fxt_data_ptr(&a, 5, FXMN_EMPTY_AT); fxt_li(&a, 6, 1);
	fxt_li(&a, 7, 2); fxt_li(&a, 8, -1); fxt_li(&a, 9, 0); fxt_li(&a, 10, 0);
	fxmn_call(&a, FXMN_NEWWINDOW);
	fxt_data_ptr(&a, 4, FXMN_BOUNDS_AT); fxt_data_ptr(&a, 5, FXMN_EMPTY_AT); fxt_li(&a, 6, 1); fxt_li(&a, 7, 0);
	fxt_li(&a, 8, 129); fxt_li(&a, 9, 0); fxt_li(&a, 10, 1008);     /* popupMenuProc */
	fxt_li(&a, 0, 0); fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 56));       /* refCon, the ninth parameter */
	fxmn_call(&a, FXMN_NEWCONTROL);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXMN_CONTROL_AT));
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 2, FXMN_MENU_AT));              /* SetControlPopupMenuHandle(control, menu), and get it back */
	fxmn_call(&a, FXMN_SETDATA);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXMN_CONTROL_AT));
	fxmn_call(&a, FXMN_GETDATA);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXMN_GOT_AT));
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 2, FXMN_GOT_AT));
	fxmn_out(&a, 5, 17);

	fxt_li(&a, 3, 128);                                             /* DeleteMenu is not needed: DisposeMenu(menu) */
	fxmn_handle(&a, FXMN_MENU_AT);
	fxmn_call(&a, FXMN_DISPOSEMENU);
	fxmn_handle(&a, FXMN_MENU2_AT);                                   /* the other menu still works */
	fxmn_call(&a, FXMN_COUNT);
	fxmn_out(&a, 3, 18);
	fxmn_handle(&a, FXMN_MENU2_AT);                                   /* DisposeHandle of a MenuHandle */
	fxmn_call(&a, FXMN_DISPOSEHANDLE);
	fxmn_handle(&a, FXMN_MENU2_AT);
	fxmn_call(&a, FXMN_COUNT);
	fxmn_out(&a, 3, 19);

	fxt_li(&a, 3, 1); fxt_data_ptr(&a, 4, FXMN_OUT_AT); fxt_li(&a, 5, 4 * FXMN_WORDS);
	fxmn_call(&a, FXMN_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, 4 * FXMN_WORDS));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 96));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FX_MAX, a.w, a.n, FXMN_DATA_LEN, fxmn_names, FXMN_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXMN_EDIT_AT, "\x04" "Edit", 5);
	memcpy(data + FXMN_ITEMS_AT, "\x07" "One;Two", 8);
	fx_put32(data + FXMN_BOUNDS_AT, 0x00640064u); fx_put32(data + FXMN_BOUNDS_AT + 4, 0x007800E6u);  /* top 100, left 100, 120, 230 */
	{
		/* subq.w #2,sp; move.l 6(sp),-(sp); _CountMItems; moveq #0,d0; move.w (sp)+,d0; rts */
		static const uint16_t count_items[] = { 0x554F, 0x2F2F, 0x0006, 0xA950, 0x7000, 0x301F, 0x4E75 };

		for (i = 0; i < (int)(sizeof count_items / sizeof count_items[0]); i++) {
			data[FXMN_CODE_AT + 2 * i] = (uint8_t)(count_items[i] >> 8);
			data[FXMN_CODE_AT + 2 * i + 1] = (uint8_t)count_items[i];
		}
	}
	return len;
}

#endif
