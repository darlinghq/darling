/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The window list fixture: a PEF application of InterfaceLib with windows in storage of its own and in the Window Manager's, shown and hidden,
   one of them with the negative windowKind of a desk accessory, and a floating window. It takes the head of the list from LMGetWindowList and
   follows nextWindow of the records (Inside Macintosh: Macintosh Toolbox Essentials, "The Window Record"), after BringToFront, SendBehind,
   ShowWindow and HideWindow. BlockMoveData stands for the program's own loads. check_winlist_pef.sh checks the calls by their numbers. */
#ifndef FIXTURE_WINLIST_H
#define FIXTURE_WINLIST_H

#include "fixture_script.h"

/* The user area of the data; the check script has the same offsets */
enum { WL_THEPORT = 202, WL_RECT = 208, WL_KIND = 216, WL_FLOAT = 220, WL_A = 248, WL_H = 404, WL_WALKS = 576, WL_WALK = 172 };

/* A walk of five windows from the head that call h gave. Each record is copied up to nextWindow, 4 bytes below the one before, so that nextWindow
   of window k stays at WL_LINK(i, k) */
#define WL_AT(i, k) (WL_WALKS + WL_WALK * (i) + 16 - 4 * (k))
#define WL_LINK(i, k) (WL_AT(i, k) + 144)
#define WL_STEP(i, k, from) { "BlockMoveData", { from, PTR(WL_AT(i, k)), IMM(148) } }
#define WL_FOLLOW(i, h) WL_STEP(i, 0, RES(h)), WL_STEP(i, 1, LD32(WL_LINK(i, 0))), WL_STEP(i, 2, LD32(WL_LINK(i, 1))), \
	WL_STEP(i, 3, LD32(WL_LINK(i, 2))), WL_STEP(i, 4, LD32(WL_LINK(i, 3)))
#define WL_NEW(storage, shown) { "NewCWindow", { storage, PTR(WL_RECT), PTR(WL_THEPORT + 4), IMM(shown), IMM(0), IMM(-1), IMM(1), IMM(0) } }

static const struct fs_call fxwl_calls[] = {
	/* 0 */ { "InitGraf", { PTR(WL_THEPORT) } },
	/* 1 */ { "InitWindows", { { 0 } } },
	/* 2 */ WL_NEW(PTR(WL_A), 1),
	/* 3 */ WL_NEW(IMM(0), 1),
	/* 4 */ WL_NEW(PTR(WL_H), 0),
	/* 5 */ WL_NEW(IMM(0), 0),
	/* 6 a floating window */ { "CreateNewWindow", { IMM(5), IMM(0), PTR(WL_RECT), PTR(WL_FLOAT) } },
	/* 7 */ { "ShowWindow", { LD32(WL_FLOAT) } },
	/* 8 a desk accessory's */ { "SetWindowKind", { RES(5), IMM(-5) } },
	/* 9 */ { "LMGetWindowList", { { 0 } } },
	/* 10 */ WL_FOLLOW(0, 9),
	/* the floating window is hidden: the list begins with hidden windows */
	/* 15 */ { "HideWindow", { LD32(WL_FLOAT) } },
	/* 16 */ { "BringToFront", { PTR(WL_H) } },
	/* 17 */ { "SetPort", { PTR(WL_H) } },
	/* 18 */ { "HiliteWindow", { PTR(WL_H), IMM(1) } },
	/* 19 */ { "LMGetWindowList", { { 0 } } },
	/* 20 */ WL_FOLLOW(1, 19),
	/* 25 */ { "FrontWindow", { { 0 } } },
	/* 26 */ { "SendBehind", { PTR(WL_H), IMM(0) } },
	/* 27 */ { "LMGetWindowList", { { 0 } } },
	/* 28 */ WL_FOLLOW(2, 27),
	/* 33 */ { "ShowWindow", { PTR(WL_H) } },
	/* 34 */ { "SelectWindow", { PTR(WL_H) } },
	/* 35 */ { "LMGetWindowList", { { 0 } } },
	/* 36 */ WL_FOLLOW(3, 35),
	/* 41 */ { "FrontWindow", { { 0 } } },
	/* 42 */ { "HideWindow", { PTR(WL_H) } },
	/* 43 */ { "LMGetWindowList", { { 0 } } },
	/* 44 */ WL_FOLLOW(4, 43),
	/* 49 */ { "CloseWindow", { PTR(WL_H) } },
	/* 50 */ { "CloseWindow", { PTR(WL_A) } },
	/* 51 */ { "DisposeWindow", { RES(3) } },
	/* 52 */ { "DisposeWindow", { RES(5) } },
	/* 53 */ { "DisposeWindow", { LD32(WL_FLOAT) } },
	/* 54 */ { "LMGetWindowList", { { 0 } } },
};

static size_t fx_winlist(uint8_t *b, size_t cap)
{
	uint8_t *data;
	size_t len = fs_build(b, cap, fxwl_calls, sizeof fxwl_calls / sizeof fxwl_calls[0], &data);

	if (len == 0)
		return 0;
	fx_put32(data + FS_USER_AT + WL_RECT, 60u << 16 | 60u);
	fx_put32(data + FS_USER_AT + WL_RECT + 4, 160u << 16 | 260u);
	return len;
}

#endif
