/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Disk Initialization Package of a 68k application (classic_diskinit.c): no disk needs the package and no drive can be initialized, so
   DIBadMount answers noErr and DIFormat, DIVerify and DIZero nsDrvErr, whatever they are given (GUESS DI1; Inside Macintosh: Files, chapter 5). */
#include <stdio.h>

#include "classic_diskinit.h"

static int failures;

static void expect(const char *what, int got, int want)
{
	if (got != want) {
		printf("FAIL: %s: %d, not %d\n", what, got, want);
		failures++;
	}
}

int main(void)
{
	static unsigned char name[] = { 4, 'D', 'i', 's', 'k' };

	classic_DILoad();
	classic_DIUnload();
	expect("DIBadMount of a disk that mounted", classic_DIBadMount(0x00500064u, 1), 0);
	expect("DIBadMount of a disk that did not mount", classic_DIBadMount(0x00500064u, (int32_t)0xFFC60001u), 0);
	expect("DIFormat", classic_DIFormat(1), -56);
	expect("DIVerify", classic_DIVerify(2), -56);
	expect("DIZero", classic_DIZero(1, name), -56);
	expect("DIZero with no name", classic_DIZero(3, NULL), -56);
	if (failures)
		return 1;
	printf("PASS: classic_diskinit\n");
	return 0;
}
