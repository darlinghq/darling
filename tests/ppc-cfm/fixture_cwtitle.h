/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The C forms of InterfaceLib (Universal Interfaces, MacWindows.h: "setwtitle", "getwtitle"): a PEF application sets the titles of a window in
   storage of its own and of one of the Window Manager's from C strings and reads them back. check_cwtitle_pef.sh checks the three buffers. */
#ifndef FIXTURE_CWTITLE_H
#define FIXTURE_CWTITLE_H

#include "fixture_script.h"

/* The user area of the data */
enum { CW_THEPORT = 202, CW_RECT = 208, CW_OWN = 248, CW_ONE = 448, CW_TWO = 464, CW_GOT_OWN = 480, CW_GOT_OTHER = 544, CW_GOT_C = 608 };

#define CW_NEW(storage) { "NewCWindow", { storage, PTR(CW_RECT), PTR(CW_THEPORT + 4), IMM(1), IMM(0), IMM(-1), IMM(1), IMM(0) } }

static const struct fs_call fxcw_calls[] = {
	/* 0 */ { "InitGraf", { PTR(CW_THEPORT) } },
	/* 1 */ { "InitWindows", { { 0 } } },
	/* 2 */ CW_NEW(PTR(CW_OWN)),
	/* 3 */ CW_NEW(IMM(0)),
	/* 4 */ { "setwtitle", { PTR(CW_OWN), PTR(CW_ONE) } },
	/* 5 */ { "setwtitle", { RES(3), PTR(CW_TWO) } },
	/* 6 */ { "GetWTitle", { PTR(CW_OWN), PTR(CW_GOT_OWN) } },
	/* 7 */ { "GetWTitle", { RES(3), PTR(CW_GOT_OTHER) } },
	/* 8 */ { "getwtitle", { PTR(CW_OWN), PTR(CW_GOT_C) } },
	/* 9 */ { "CloseWindow", { PTR(CW_OWN) } },
	/* 10 */ { "DisposeWindow", { RES(3) } },
};

static size_t fx_cwtitle(uint8_t *b, size_t cap)
{
	uint8_t *data;
	size_t len = fs_build(b, cap, fxcw_calls, sizeof fxcw_calls / sizeof fxcw_calls[0], &data);

	if (len == 0)
		return 0;
	fx_put32(data + FS_USER_AT + CW_RECT, 60u << 16 | 60u);
	fx_put32(data + FS_USER_AT + CW_RECT + 4, 160u << 16 | 260u);
	memcpy(data + FS_USER_AT + CW_ONE, "one", 4);
	memcpy(data + FS_USER_AT + CW_TWO, "another", 8);
	return len;
}

#endif
