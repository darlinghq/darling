/* SPDX-License-Identifier: GPL-3.0-only */
/* The window fixture: a PEF application that uses the WindowPtr that NewCWindow gives it as a GrafPtr and as a CWindowRecord,
   as a classic program does (Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager": a WindowRecord starts with the
   window's GrafPort; Imaging With QuickDraw, the CGrafPort and the pixel map of a port). Its main calls, from InterfaceLib,
   InitGraf(&qd.thePort), InitWindows, NewCWindow (a 400 x 200 document window with a close box and the refCon 0x1234), SetPort(window),
   GetGWorldPixMap(window), FrontWindow, GetCPixel, reads the record's fields with loads from the window pointer and WindowList
   from low memory, writes a red pixel at the local (0, 0) through the base address, rowBytes and bounds of the window's pixel
   map, and writes the 64 bytes of results
   to file 1 with StdCLib's write (words of the guest's big-endian order):
     0 the WindowPtr           1 the pixel map handle    2 its master pointer       3 baseAddr
     4 portRect top, left      5 portRect bottom, right  6 windowKind (16 bits)     7 visible, hilited (two bytes)
     8 goAwayFlag, spare       9 titleHandle             10 refCon                  11 FrontWindow()
     12 WindowList (low memory, 0x9D6)                   13 the RGBColor of GetCPixel(0, 0) after the red pixel was written
        (3 halfwords, then 2 bytes of padding)            15 the first 4 bytes of the title (a pascal string)
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_window_pef.sh checks the values. Built like fixture_mace.h, with
   fx_import_app's container, loader and relocations. */
#ifndef FIXTURE_WINDOW_H
#define FIXTURE_WINDOW_H

#include "fixture.h"

enum {
	FXW_MAX = 2048,
	FXW_IMPORTS = 8,       /* InitGraf, InitWindows, NewCWindow, SetPort, GetGWorldPixMap, FrontWindow, GetCPixel from InterfaceLib, then StdCLib's write */
	FXW_SLOTS_AT = 8,      /* the TOC slots of the imports, one word each */
	FXW_QD_AT = 48,        /* the QuickDraw globals record, 206 bytes, thePort in its last four */
	FXW_THEPORT_AT = FXW_QD_AT + 206 - 4,
	FXW_RECT_AT = 264,     /* top, left, bottom, right of the window */
	FXW_TITLE_AT = 272,    /* the title, a pascal string */
	FXW_OUT_AT = 288, FXW_OUT_LEN = 64,
	FXW_DATA_LEN = FXW_OUT_AT + 64,
	FXW_OP_LHZ = 40, FXW_OP_LHA = 42, FXW_OP_ANDI = 28, FXW_XO_MULLW = 235, FXW_XO_ADD = 266,
	FXW_WINDOW_LIST = 0x9D6,
};

enum { FXW_I_INITGRAF, FXW_I_INITWINDOWS, FXW_I_NEWCWINDOW, FXW_I_SETPORT, FXW_I_PIXMAP, FXW_I_FRONT, FXW_I_GETCPIXEL, FXW_I_WRITE };

static void fxw_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXW_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxw_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* out[index] = the word in register r */
static void fxw_store(struct fx_asm *a, unsigned r, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_STW, r, 2, FXW_OUT_AT + 4 * (int)index));
}

/* r6 = a halfword or word of the window record, then out[index] = r6 */
static void fxw_field(struct fx_asm *a, unsigned op, int offset, unsigned index)
{
	fx_emit(a, fx_d(op, 6, 31, offset));
	fxw_store(a, 6, index);
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_window(uint8_t *b)
{
	static const char *const names[FXW_IMPORTS] = { "InitGraf", "InitWindows", "NewCWindow", "SetPort", "GetGWorldPixMap",
		"FrontWindow", "GetCPixel", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXW_THEPORT_AT));  /* InitGraf(&qd.thePort) */
	fxw_call(&a, FXW_I_INITGRAF);
	fxw_call(&a, FXW_I_INITWINDOWS);
	fxw_li(&a, 3, 0);                                       /* NewCWindow(NULL, &rect, title, true, documentProc, -1, true, 0x1234) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXW_RECT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXW_TITLE_AT));
	fxw_li(&a, 6, 1);
	fxw_li(&a, 7, 0);
	fxw_li(&a, 8, -1);
	fxw_li(&a, 9, 1);
	fxw_li(&a, 10, 0x1234);
	fxw_call(&a, FXW_I_NEWCWINDOW);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 31, 3));                 /* mr r31, r3 */
	fxw_store(&a, 31, 0);
	fx_emit(&a, fx_x(FX_XO_OR, 31, 3, 31));                /* mr r3, r31 */
	fxw_call(&a, FXW_I_SETPORT);                            /* SetPort(window) */
	fx_emit(&a, fx_x(FX_XO_OR, 31, 3, 31));
	fxw_call(&a, FXW_I_PIXMAP);                             /* GetGWorldPixMap(window) */
	fxw_store(&a, 3, 1);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 0));                  /* the master pointer */
	fxw_store(&a, 4, 2);
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, 0));                  /* baseAddr */
	fxw_store(&a, 5, 3);
	fxw_field(&a, FX_OP_LWZ, 16, 4);                        /* portRect */
	fxw_field(&a, FX_OP_LWZ, 20, 5);
	fxw_field(&a, FXW_OP_LHZ, 108, 6);                      /* windowKind */
	fxw_field(&a, FXW_OP_LHZ, 110, 7);                      /* visible, hilited */
	fxw_field(&a, FXW_OP_LHZ, 112, 8);                      /* goAwayFlag, spareFlag */
	fxw_field(&a, FX_OP_LWZ, 134, 9);                       /* titleHandle */
	fxw_field(&a, FX_OP_LWZ, 152, 10);                      /* refCon */
	fx_emit(&a, fx_d(FX_OP_LWZ, 6, 31, 134));               /* titleHandle -> master pointer -> the first 4 bytes of the string */
	fx_emit(&a, fx_d(FX_OP_LWZ, 6, 6, 0));
	fx_emit(&a, fx_d(FX_OP_LWZ, 6, 6, 0));
	fxw_store(&a, 6, 15);
	fxw_call(&a, FXW_I_FRONT);                              /* FrontWindow() */
	fxw_store(&a, 3, 11);
	fx_emit(&a, fx_d(FX_OP_LWZ, 6, 0, FXW_WINDOW_LIST));    /* the low-memory global WindowList */
	fxw_store(&a, 6, 12);
	/* write a red pixel to the local (0, 0) through baseAddr: the pixel at (h, v) is at baseAddr + (v - bounds.top) * rowBytes +
	   (h - bounds.left) * 4 in a 32-bit pixel map (Imaging With QuickDraw, "The PixMap Record"), and bounds need not start at
	   the origin of the port (the window port of a classic program describes the whole screen) */
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 2, FXW_OUT_AT + 8));     /* the pixel map */
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 4, 0));                  /* baseAddr */
	fx_emit(&a, fx_d(FXW_OP_LHZ, 7, 4, 4));                 /* rowBytes without the flag bits */
	fx_emit(&a, fx_d(FXW_OP_ANDI, 7, 7, 0x3FFF));
	fx_emit(&a, fx_d(FXW_OP_LHA, 6, 4, 6));                 /* bounds.top * rowBytes */
	fx_emit(&a, fx_x(FXW_XO_MULLW, 6, 6, 7));
	fx_emit(&a, fx_d(FXW_OP_LHA, 8, 4, 8));                 /* + bounds.left * 4 */
	fx_emit(&a, fx_x(FXW_XO_ADD, 8, 8, 8));
	fx_emit(&a, fx_x(FXW_XO_ADD, 8, 8, 8));
	fx_emit(&a, fx_x(FXW_XO_ADD, 6, 6, 8));
	fx_emit(&a, fx_x(FX_XO_SUBF, 5, 6, 5));                 /* baseAddr minus that is the local (0, 0) */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 11, 0, 0x00FF));
	fx_emit(&a, fx_d(FX_OP_STW, 11, 5, 0));
	fxw_li(&a, 3, 0);                                       /* GetCPixel(0, 0, &rgb) */
	fxw_li(&a, 4, 0);
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXW_OUT_AT + 52));
	fxw_call(&a, FXW_I_GETCPIXEL);
	fxw_li(&a, 3, 1);                                       /* write(1, out, 64) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXW_OUT_AT));
	fxw_li(&a, 5, FXW_OUT_LEN);
	fxw_call(&a, FXW_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXW_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 60));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXW_MAX, a.w, a.n, FXW_DATA_LEN, names, FXW_IMPORTS, &data);
	if (len == 0)
		return 0;
	data[FXW_RECT_AT + 1] = 100; data[FXW_RECT_AT + 3] = 100;                           /* top 100, left 100 */
	data[FXW_RECT_AT + 4] = 1;   data[FXW_RECT_AT + 5] = 44;                            /* bottom 300 */
	data[FXW_RECT_AT + 6] = 1;   data[FXW_RECT_AT + 7] = 0xF4;                          /* right 500 */
	memcpy(data + FXW_TITLE_AT, "\006Window", 7);
	return len;
}

#endif
