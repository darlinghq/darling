// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-only
// The name that the trap trace gives a trap word: a selector-dispatched trap (_SoundDispatch 0xA800) is named by the selector in D0, not by
// the first routine that has the word. Selector values are those of the Sound Manager interfaces (Sound.h inline words).
#include <stdio.h>
#include <string.h>

#include "classic_trapcall.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

static int is(const char *got, const char *want)
{
	return got != NULL && strcmp(got, want) == 0;
}

int main(void)
{
	uint32_t d[8] = { 0 };
	const char *name;

	d[0] = 0x000C0008u;
	CHECK(is(classic_trapcall_name(0xA800, d), "SndSoundManagerVersion"));
	// a selector that no routine has does not take another routine's name
	d[0] = 0x7FFF0008u;
	name = classic_trapcall_name(0xA800, d);
	CHECK(name == NULL || (strcmp(name, "SndSoundManagerVersion") != 0 && strcmp(name, "SndGetSysBeepState") != 0));
	// a trap that is not dispatched keeps the name of its word
	d[0] = 0;
	CHECK(is(classic_trapcall_name(0xA11E, d), "NewPtr"));
	CHECK(classic_trapcall_name(0xA11E, d) != NULL);
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
