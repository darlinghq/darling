/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* A PEF application calls a variadic routine, which stores the parameter registers in its caller's parameter area, from a frame
   whose area has 4 words only, and with more than 8 words of parameters from an ordinary frame. check_shortframe_pef.sh checks
   the saved words and the two strings. */
#ifndef FIXTURE_SHORTFRAME_H
#define FIXTURE_SHORTFRAME_H

#include "fixture_script.h"

/* The user area of the data */
enum { SF_LONG_FORMAT = 0, SF_SHORT_FORMAT = 32, SF_LONG = 64, SF_SHORT = 128, SF_SAVED = 192 };

static const struct fs_call fxsf_calls[] = {
	/* 0 */ { "CFStringCreateWithCString", { IMM(0), PTR(SF_LONG_FORMAT), IMM(0) } },
	/* 1 */ { "CFStringCreateWithCString", { IMM(0), PTR(SF_SHORT_FORMAT), IMM(0) } },
	/* 2 */ { "CFStringCreateWithFormat", { IMM(0), IMM(0), RES(0), IMM(1), IMM(2), IMM(3), IMM(4), IMM(5), IMM(6), IMM(7) } },
	/* 3 */ { "CFStringGetCString", { RES(2), PTR(SF_LONG), IMM(64), IMM(0) } },
	/* 4 */ { "CFStringCreateWithFormat", { IMM(0), IMM(0), RES(1), IMM(11), IMM(12), IMM(13), IMM(14), IMM(15) } },
	/* 5 */ { "CFStringGetCString", { RES(4), PTR(SF_SHORT), IMM(64), IMM(0) } },
};

static size_t fx_shortframe(uint8_t *b, size_t cap)
{
	uint8_t *data;
	size_t len;

	fs_short_call = 4;
	fs_short_at = SF_SAVED;
	len = fs_build(b, cap, fxsf_calls, sizeof fxsf_calls / sizeof fxsf_calls[0], &data);
	if (len == 0)
		return 0;
	memcpy(data + FS_USER_AT + SF_LONG_FORMAT, "%d %d %d %d %d %d %d", 21);
	memcpy(data + FS_USER_AT + SF_SHORT_FORMAT, "%d %d %d %d %d", 15);
	return len;
}

#endif
