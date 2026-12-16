/* SPDX-License-Identifier: GPL-3.0-only */
/* The window coordinates fixture: a PEF application with a window that is not at the top left of the screen, which converts points
   between the screen's (global) and the window's (local) coordinates, as a classic program does when it hit-tests a mouse click
   (Inside Macintosh: Imaging With QuickDraw, "GlobalToLocal" and "LocalToGlobal": the conversion uses the top left of the port's
   bitmap bounds, which for a window is the negated global position of its port rectangle's top left). From InterfaceLib it calls
   InitGraf(&qd.thePort), InitWindows, NewCWindow (a 400 x 200 document window whose content starts at global v 100, h 100),
   SetPort(window), GetGWorldPixMap(window), GlobalToLocal and LocalToGlobal, and writes 32 bytes to file 1 with StdCLib's write
   (words of the guest's big-endian order):
     0 GlobalToLocal of the point v 130, h 150     1 LocalToGlobal of the point v 30, h 50
     2 the top, left of the pixel map's bounds     3 the portRect's top, left
     4 GlobalToLocal of the point v 100, h 100 (the content's own top left)
     5 LocalToGlobal of the point v 0, h 0 (the same, back)
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_wincoords_pef.sh checks the values. Built like fixture_window.h. */
#ifndef FIXTURE_WINCOORDS_H
#define FIXTURE_WINCOORDS_H

#include "fixture.h"

enum {
	FXG_MAX = 2048,
	FXG_IMPORTS = 8,       /* InitGraf, InitWindows, NewCWindow, SetPort, GetGWorldPixMap, GlobalToLocal, LocalToGlobal from InterfaceLib, then StdCLib's write */
	FXG_SLOTS_AT = 8,
	FXG_QD_AT = 48,        /* the QuickDraw globals record, 206 bytes, thePort in its last four */
	FXG_THEPORT_AT = FXG_QD_AT + 206 - 4,
	FXG_RECT_AT = 264,     /* top, left, bottom, right of the window */
	FXG_TITLE_AT = 272,    /* the title, a pascal string */
	FXG_PT_AT = 284,       /* four points, v then h of 16 bits each */
	FXG_OUT_AT = 304, FXG_OUT_LEN = 24,
	FXG_DATA_LEN = FXG_OUT_AT + FXG_OUT_LEN,
};

enum { FXG_I_INITGRAF, FXG_I_INITWINDOWS, FXG_I_NEWCWINDOW, FXG_I_SETPORT, FXG_I_PIXMAP, FXG_I_G2L, FXG_I_L2G, FXG_I_WRITE };

static void fxg_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXG_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxg_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* conversion(&point[n]), then out[index] = the point */
static void fxg_convert(struct fx_asm *a, unsigned import, unsigned point, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 2, FXG_PT_AT + 4 * (int)point));
	fxg_call(a, import);
	fx_emit(a, fx_d(FX_OP_LWZ, 6, 2, FXG_PT_AT + 4 * (int)point));
	fx_emit(a, fx_d(FX_OP_STW, 6, 2, FXG_OUT_AT + 4 * (int)index));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_wincoords(uint8_t *b)
{
	static const char *const names[FXG_IMPORTS] = { "InitGraf", "InitWindows", "NewCWindow", "SetPort", "GetGWorldPixMap",
		"GlobalToLocal", "LocalToGlobal", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXG_THEPORT_AT));
	fxg_call(&a, FXG_I_INITGRAF);
	fxg_call(&a, FXG_I_INITWINDOWS);
	fxg_li(&a, 3, 0);                                       /* NewCWindow(NULL, &rect, title, true, documentProc, -1, true, 0) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXG_RECT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXG_TITLE_AT));
	fxg_li(&a, 6, 1);
	fxg_li(&a, 7, 0);
	fxg_li(&a, 8, -1);
	fxg_li(&a, 9, 1);
	fxg_li(&a, 10, 0);
	fxg_call(&a, FXG_I_NEWCWINDOW);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 31, 3));                 /* mr r31, r3 */
	fxg_call(&a, FXG_I_SETPORT);                            /* SetPort(window) */
	fx_emit(&a, fx_x(FX_XO_OR, 31, 3, 31));                /* mr r3, r31 */
	fxg_call(&a, FXG_I_PIXMAP);                             /* GetGWorldPixMap(window) */
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 0));                  /* the master pointer */
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, 6));                  /* bounds.top, bounds.left (PixMap offset 6) */
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXG_OUT_AT + 8));
	fx_emit(&a, fx_d(FX_OP_LWZ, 6, 31, 16));                /* portRect.top, left */
	fx_emit(&a, fx_d(FX_OP_STW, 6, 2, FXG_OUT_AT + 12));
	fxg_convert(&a, FXG_I_G2L, 0, 0);
	fxg_convert(&a, FXG_I_L2G, 1, 1);
	fxg_convert(&a, FXG_I_G2L, 2, 4);
	fxg_convert(&a, FXG_I_L2G, 3, 5);
	fxg_li(&a, 3, 1);                                       /* write(1, out, 24) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXG_OUT_AT));
	fxg_li(&a, 5, FXG_OUT_LEN);
	fxg_call(&a, FXG_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXG_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXG_MAX, a.w, a.n, FXG_DATA_LEN, names, FXG_IMPORTS, &data);
	if (len == 0)
		return 0;
	data[FXG_RECT_AT + 1] = 100; data[FXG_RECT_AT + 3] = 100;                           /* top 100, left 100 */
	data[FXG_RECT_AT + 4] = 1;   data[FXG_RECT_AT + 5] = 44;                            /* bottom 300 */
	data[FXG_RECT_AT + 6] = 1;   data[FXG_RECT_AT + 7] = 0xF4;                          /* right 500 */
	memcpy(data + FXG_TITLE_AT, "\006Window", 7);
	data[FXG_PT_AT + 1] = 130;      data[FXG_PT_AT + 3] = 150;                          /* global v 130, h 150 */
	data[FXG_PT_AT + 4 + 1] = 30;   data[FXG_PT_AT + 4 + 3] = 50;                       /* local v 30, h 50 */
	data[FXG_PT_AT + 8 + 1] = 100;  data[FXG_PT_AT + 8 + 3] = 100;                      /* global 100, 100 */
	return len;
}

#endif
