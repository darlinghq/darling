/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The control definition fixture: a PEF application whose control is drawn and hit tested by 68K code, a 'CDEF' resource of its own (the
   sidecar resource file, made by tests/ppc-cfm/check_cdef_pef.sh from tests/m68k-classic/cdef1/cdef.s), as the Control Manager does for a
   control whose definition ID names a 'CDEF' of the resource chain (Macintosh Toolbox Essentials, Control Manager, "Defining Your Own
   Controls"; Inside Macintosh: PowerPC System Software, Mixed Mode Manager: the 68K code runs on the 68K emulator, called from PowerPC
   code). Its main calls, from InterfaceLib, InitGraf(&qd.thePort), InitWindows, NewCWindow, NewControl (definition ID 128 * 16 + 3, value
   7, minimum 3, maximum 9, reference constant the address of the counters the definition writes), FindControl at a point in the control and
   at one outside it, TestControl, SetControlValue, GetControlValue, HiliteControl and DisposeControl, reads the control record through the
   ControlHandle with loads, and writes the 80 bytes of results to file 1 with StdCLib's write (words of the guest's big-endian order):
     0 the WindowPtr          1 the control            2 the record the handle points to   3 contrlRect top, left
     4 contrlRect bottom, right   5 contrlVis, contrlHilite, contrlValue   6 contrlMin, contrlMax   7 contrlRfCon
     8 contrlData             9 FindControl inside     10 FindControl outside              11 TestControl
     12 GetControlValue after SetControlValue(8)       13 contrlValue in the record then
     14 to 19 the counters of the definition function: initCntl count and the variation code (2 halfwords), drawCntl count and the
        contrlHilite at the last one, contrlValue at the last one and testCntl count, dispCntl count and a spare, then two words the
        function leaves alone here (the port and the last test point, which is its parameter)
   It returns 0 if write wrote all of it. Built like fixture_window.h, with fx_import_app's container, loader and relocations. */
#ifndef FIXTURE_CDEF_H
#define FIXTURE_CDEF_H

#include "fixture.h"

enum {
	FXK_MAX = 2048,
	FXK_IMPORTS = 11,      /* InitGraf, InitWindows, NewCWindow, NewControl, FindControl, TestControl, SetControlValue, GetControlValue,
	                          HiliteControl, DisposeControl from InterfaceLib, then StdCLib's write */
	FXK_SLOTS_AT = 8,
	FXK_QD_AT = 56,        /* the QuickDraw globals record, 206 bytes, thePort in its last four */
	FXK_THEPORT_AT = FXK_QD_AT + 206 - 4,
	FXK_WRECT_AT = 264, FXK_CRECT_AT = 272, FXK_WTITLE_AT = 280, FXK_CTITLE_AT = 288,
	FXK_OUT_AT = 296, FXK_OUT_LEN = 80,
	FXK_COUNTERS_AT = FXK_OUT_AT + 56,
	FXK_DATA_LEN = FXK_OUT_AT + FXK_OUT_LEN,
	FXK_OP_LHA = 42,
};

enum { FXK_I_INITGRAF, FXK_I_INITWINDOWS, FXK_I_NEWCWINDOW, FXK_I_NEWCONTROL, FXK_I_FINDCONTROL, FXK_I_TESTCONTROL, FXK_I_SETVALUE,
	FXK_I_GETVALUE, FXK_I_HILITE, FXK_I_DISPOSE, FXK_I_WRITE };

static void fxk_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXK_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxk_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* out[index] = the word in register r */
static void fxk_store(struct fx_asm *a, unsigned r, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_STW, r, 2, FXK_OUT_AT + 4 * (int)index));
}

/* out[index] = the word (or the halfword, op FXK_OP_LHA) at offset of the control record, which r30 is the handle of */
static void fxk_field(struct fx_asm *a, unsigned op, int offset, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 30, 0));
	fx_emit(a, fx_d(op, 5, 4, offset));
	fxk_store(a, 5, index);
}

/* r3 = the control in r30 and the word in r4 for a call of the control calls */
static void fxk_control_and(struct fx_asm *a, unsigned r4_value)
{
	fx_emit(a, fx_x(FX_XO_OR, 30, 3, 30));       /* mr r3, r30 */
	fxk_li(a, 4, (int)r4_value);
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_cdef(uint8_t *b)
{
	static const char *const names[FXK_IMPORTS] = { "InitGraf", "InitWindows", "NewCWindow", "NewControl", "FindControl", "TestControl",
		"SetControlValue", "GetControlValue", "HiliteControl", "DisposeControl", "write" };
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -80));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_STW, 30, 1, 72));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXK_THEPORT_AT));  /* InitGraf(&qd.thePort) */
	fxk_call(&a, FXK_I_INITGRAF);
	fxk_call(&a, FXK_I_INITWINDOWS);
	fxk_li(&a, 3, 0);                                       /* NewCWindow(NULL, &rect, title, true, documentProc, -1, true, 0) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXK_WRECT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXK_WTITLE_AT));
	fxk_li(&a, 6, 1);
	fxk_li(&a, 7, 0);
	fxk_li(&a, 8, -1);
	fxk_li(&a, 9, 1);
	fxk_li(&a, 10, 0);
	fxk_call(&a, FXK_I_NEWCWINDOW);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 31, 3));                 /* mr r31, r3 */
	fxk_store(&a, 31, 0);
	/* NewControl(window, &rect, title, true, 7, 3, 9, 128 * 16 + 3, counters): the ninth parameter is on the stack */
	fx_emit(&a, fx_d(FX_OP_ADDI, 0, 2, FXK_COUNTERS_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 56));
	fx_emit(&a, fx_x(FX_XO_OR, 31, 3, 31));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXK_CRECT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXK_CTITLE_AT));
	fxk_li(&a, 6, 1);
	fxk_li(&a, 7, 7);
	fxk_li(&a, 8, 3);
	fxk_li(&a, 9, 9);
	fxk_li(&a, 10, 128 * 16 + 3);
	fxk_call(&a, FXK_I_NEWCONTROL);
	fx_emit(&a, fx_x(FX_XO_OR, 3, 30, 3));                 /* mr r30, r3 */
	fxk_store(&a, 30, 1);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 30, 0));                 /* the record the handle points to */
	fxk_store(&a, 4, 2);
	fxk_field(&a, FX_OP_LWZ, 8, 3);                         /* contrlRect */
	fxk_field(&a, FX_OP_LWZ, 12, 4);
	fxk_field(&a, FX_OP_LWZ, 16, 5);                        /* contrlVis, contrlHilite, contrlValue */
	fxk_field(&a, FX_OP_LWZ, 20, 6);                        /* contrlMin, contrlMax */
	fxk_field(&a, FX_OP_LWZ, 36, 7);                        /* contrlRfCon */
	fxk_field(&a, FX_OP_LWZ, 28, 8);                        /* contrlData */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 3, 0, 0x0014));           /* FindControl((20, 50), window, &found): the point as a long, v and h */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 0x0032));
	fx_emit(&a, fx_x(FX_XO_OR, 31, 4, 31));                 /* mr r4, r31 */
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 1, 64));                /* found is in our frame */
	fxk_call(&a, FXK_I_FINDCONTROL);
	fxk_store(&a, 3, 9);
	fx_emit(&a, fx_d(FX_OP_ADDIS, 3, 0, 0x0064));           /* a point outside: (100, 100) */
	fx_emit(&a, fx_d(FX_OP_ORI, 3, 3, 0x0064));
	fx_emit(&a, fx_x(FX_XO_OR, 31, 4, 31));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 1, 64));
	fxk_call(&a, FXK_I_FINDCONTROL);
	fxk_store(&a, 3, 10);
	fx_emit(&a, fx_x(FX_XO_OR, 30, 3, 30));                 /* TestControl(control, (20, 50)) */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 4, 0, 0x0014));
	fx_emit(&a, fx_d(FX_OP_ORI, 4, 4, 0x0032));
	fxk_call(&a, FXK_I_TESTCONTROL);
	fxk_store(&a, 3, 11);
	fxk_control_and(&a, 8);                                 /* SetControlValue(control, 8) */
	fxk_call(&a, FXK_I_SETVALUE);
	fx_emit(&a, fx_x(FX_XO_OR, 30, 3, 30));                 /* GetControlValue(control) */
	fxk_call(&a, FXK_I_GETVALUE);
	fxk_store(&a, 3, 12);
	fxk_field(&a, FXK_OP_LHA, 18, 13);                      /* contrlValue in the record */
	fxk_control_and(&a, 5);                                 /* HiliteControl(control, 5) */
	fxk_call(&a, FXK_I_HILITE);
	fx_emit(&a, fx_x(FX_XO_OR, 30, 3, 30));                 /* DisposeControl(control) */
	fxk_call(&a, FXK_I_DISPOSE);
	fxk_li(&a, 3, 1);                                       /* write(1, out, 80) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXK_OUT_AT));
	fxk_li(&a, 5, FXK_OUT_LEN);
	fxk_call(&a, FXK_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXK_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_LWZ, 30, 1, 72));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 80));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXK_MAX, a.w, a.n, FXK_DATA_LEN, names, FXK_IMPORTS, &data);
	if (len == 0)
		return 0;
	data[FXK_WRECT_AT + 1] = 60;  data[FXK_WRECT_AT + 3] = 10;                          /* top 60, left 10 */
	data[FXK_WRECT_AT + 5] = 220; data[FXK_WRECT_AT + 7] = 0xFF;                        /* bottom 220, right 255 */
	data[FXK_CRECT_AT + 1] = 10;  data[FXK_CRECT_AT + 3] = 10;                          /* top 10, left 10 */
	data[FXK_CRECT_AT + 5] = 40;  data[FXK_CRECT_AT + 7] = 90;                          /* bottom 40, right 90 */
	memcpy(data + FXK_WTITLE_AT, "\006Window", 7);
	memcpy(data + FXK_CTITLE_AT, "\002Cd", 3);
	return len;
}

#endif
