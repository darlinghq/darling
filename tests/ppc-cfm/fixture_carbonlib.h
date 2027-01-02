/* SPDX-License-Identifier: GPL-3.0-only */
/* The CarbonLib fixture: a PEF application that imports, from CarbonLib, Toolbox calls of the Drag Manager, the Notification
   Manager, Appearance Manager, Dialog Manager, text utilities and operating-system utilities (the import table lists them
   all, so that the launch stops
   if any of them is missing from the images of the CarbonLib group), and calls five of them with arguments whose results the
   documentation gives:
     VisibleLength("ab  ", 4)                                 2 (the trailing spaces are not visible)
     CompareString("\pabc", "\pabd", NULL)                    -1
     Dequeue(element, header) with an empty queue              qErr (-1)
     NMRemove(request) with a qType that is not nmType         nmTypErr (-299)
     CountDragItems(0, &count)                                 badDragRefErr (-1850)
     ApplyThemeBackground(99, &rect, active, 8, true)         paramErr (-50): 99 is no theme background kind
     AppendDialogItemList(NULL, 128, appendDITLBottom)        paramErr (-50)
   It also imports the image well accessors, SetControlSupervisor, GetFormatOrder and __inf (MathLib's INFINITY), which a
   Carbon program imports from CarbonLib, and writes the seven results, a big-endian word each, to file 1 with StdCLib's write. The results of the calls that return
   a short are checked in their low 16 bits. Checked by tests/ppc-cfm/check_carbonlib_pef.sh. Built like fixture_mace.h. */
#ifndef FIXTURE_CARBONLIB_H
#define FIXTURE_CARBONLIB_H

#include "fixture.h"

/* The names that are called come first, in this order; write (StdCLib) is the last import */
static const char *const fxcl_names[] = {
	"VisibleLength", "CompareString", "Dequeue", "NMRemove", "CountDragItems", "ApplyThemeBackground", "AppendDialogItemList",
	/* Drag Manager */
	"NewDrag", "DisposeDrag", "AddDragItemFlavor", "SetDragItemFlavorData", "GetFlavorData", "GetFlavorDataSize",
	"GetFlavorFlags", "GetDragItemReferenceNumber", "SetDragSendProc", "SetDragImage", "TrackDrag", "GetDragMouse",
	"GetDragModifiers", "GetDropLocation", "InstallTrackingHandler", "RemoveTrackingHandler", "InstallReceiveHandler",
	"RemoveReceiveHandler",
	/* text */
	"TruncText", "PixelToChar", "DrawJustified", "StyledLineBreak", "FindWordBreaks", "DateString", "TimeString",
	/* the rest */
	"NMInstall", "Enqueue", "ReadLocation", "LMGetSysMap", "LMSetResLoad", "LMGetTheMenu", "Debugger", "FollowFinderAlias",
	"UnregisterComponent", "GetCCursor", "SetCCursor", "DisposeCCursor", "CreateNewPort", "DisposePort",
	"DrawThemeButton", "AutoSizeDialog", "AutoSleepControl",
	"GetQDGlobalsThePort", "CalcVisBehind", "PaintOne", "GetColor",
	/* Control Manager, QuickDraw text and MathLib names of CarbonLib */
	"SetImageWellContentInfo", "GetImageWellContentInfo", "SetImageWellTransform", "SetControlSupervisor", "GetFormatOrder", "__inf",
	"write",
};

enum {
	FXCL_MAX = FX_MAX,
	FXCL_IMPORTS = sizeof fxcl_names / sizeof fxcl_names[0],
	FXCL_SLOT_VISIBLE = 8, FXCL_SLOT_COMPARE = 12, FXCL_SLOT_DEQUEUE = 16, FXCL_SLOT_NMREMOVE = 20, FXCL_SLOT_COUNT = 24,
	FXCL_SLOT_THEMEBG = 28, FXCL_SLOT_APPENDDITL = 32,
	FXCL_SLOT_WRITE = 8 + 4 * (FXCL_IMPORTS - 1),
	FXCL_TEXT_AT = 8 + 4 * FXCL_IMPORTS + 8,          /* "ab  " */
	FXCL_S1_AT = FXCL_TEXT_AT + 8,                     /* "\pabc" */
	FXCL_S2_AT = FXCL_S1_AT + 8,                       /* "\pabd" */
	FXCL_QELEM_AT = FXCL_S2_AT + 8,                    /* 12 zero bytes */
	FXCL_QHDR_AT = FXCL_QELEM_AT + 16,                 /* 12 zero bytes: an empty queue */
	FXCL_NMREC_AT = FXCL_QHDR_AT + 16,                 /* 40 zero bytes: qType 0 */
	FXCL_COUNT_AT = FXCL_NMREC_AT + 40,
	FXCL_RECT_AT = FXCL_COUNT_AT + 8,                  /* 8 zero bytes: a rectangle */
	FXCL_OUT_AT = FXCL_RECT_AT + 8, FXCL_OUT_LEN = 28,
	FXCL_DATA_LEN = FXCL_OUT_AT + FXCL_OUT_LEN + 8,
};

static void fxcl_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

static void fxcl_data(struct fx_asm *a, unsigned rt, int at)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 2, at));
}

/* Calls the import of slot and stores r3 at out (r2 + out) */
static void fxcl_call_store(struct fx_asm *a, unsigned slot, int out)
{
	fx_call(a, slot);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, out));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_carbonlib(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));

	fxcl_data(&a, 3, FXCL_TEXT_AT);                          /* VisibleLength(text, 4) */
	fxcl_li(&a, 4, 4);
	fxcl_call_store(&a, FXCL_SLOT_VISIBLE, FXCL_OUT_AT);
	fxcl_data(&a, 3, FXCL_S1_AT);                            /* CompareString(s1, s2, NULL) */
	fxcl_data(&a, 4, FXCL_S2_AT);
	fxcl_li(&a, 5, 0);
	fxcl_call_store(&a, FXCL_SLOT_COMPARE, FXCL_OUT_AT + 4);
	fxcl_data(&a, 3, FXCL_QELEM_AT);                         /* Dequeue(element, header) */
	fxcl_data(&a, 4, FXCL_QHDR_AT);
	fxcl_call_store(&a, FXCL_SLOT_DEQUEUE, FXCL_OUT_AT + 8);
	fxcl_data(&a, 3, FXCL_NMREC_AT);                         /* NMRemove(request) */
	fxcl_call_store(&a, FXCL_SLOT_NMREMOVE, FXCL_OUT_AT + 12);
	fxcl_li(&a, 3, 0);                                      /* CountDragItems(0, &count) */
	fxcl_data(&a, 4, FXCL_COUNT_AT);
	fxcl_call_store(&a, FXCL_SLOT_COUNT, FXCL_OUT_AT + 16);
	fxcl_li(&a, 3, 99);                                     /* ApplyThemeBackground(99, &rect, kThemeStateActive, 8, true) */
	fxcl_data(&a, 4, FXCL_RECT_AT);
	fxcl_li(&a, 5, 1);
	fxcl_li(&a, 6, 8);
	fxcl_li(&a, 7, 1);
	fxcl_call_store(&a, FXCL_SLOT_THEMEBG, FXCL_OUT_AT + 20);
	fxcl_li(&a, 3, 0);                                      /* AppendDialogItemList(NULL, 128, appendDITLBottom) */
	fxcl_li(&a, 4, 128);
	fxcl_li(&a, 5, 2);
	fxcl_call_store(&a, FXCL_SLOT_APPENDDITL, FXCL_OUT_AT + 24);

	fxcl_li(&a, 3, 1);                                      /* write(1, results, 28) */
	fxcl_data(&a, 4, FXCL_OUT_AT);
	fxcl_li(&a, 5, FXCL_OUT_LEN);
	fx_call(&a, FXCL_SLOT_WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXCL_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app_from(b, FXCL_MAX, "CarbonLib", a.w, a.n, FXCL_DATA_LEN, fxcl_names, FXCL_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXCL_TEXT_AT, "ab  ", 4);
	memcpy(data + FXCL_S1_AT, "\003abc", 4);
	memcpy(data + FXCL_S2_AT, "\003abd", 4);
	return len;
}

#endif
