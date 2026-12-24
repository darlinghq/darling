// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-only
// The processor-cache traps that 68K code of a PowerPC program reaches through classic_trapcall ("Inside Macintosh: Memory", Manipulating the
// Processor Caches, pp. 4-28 to 4-33): _HWPriv (0xA198, the selector in D0.W) serves its cache selectors 0 to 3 and 9 with D0 = 0, and refuses
// any other selector with a message naming it; _FlushCodeCache (0xA0BD) leaves the registers as they are. The 68K engine of the process is an
// interpreter with its caches off, so there is nothing to flush.
#include <stdio.h>
#include <string.h>

#include "classic_trapcall.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

static int call(uint16_t word, uint32_t d[8], uint32_t a[8], char *why, size_t cap)
{
	const struct classic_trapcall_env env = { 0 };  // none of these traps reaches a routine of the process
	uint32_t popped = 1;
	int ok = classic_trapcall(&env, word, d, a, 0, &popped, why, cap);

	CHECK(popped == 0);  // register-based: nothing on the stack
	return ok;
}

int main(void)
{
	static const unsigned cache_selectors[] = { 0, 1, 2, 3, 9 };
	uint32_t d[8], a[8];
	char why[200];
	unsigned i;

	for (i = 0; i < sizeof cache_selectors / sizeof cache_selectors[0]; i++) {
		memset(d, 0, sizeof d);
		memset(a, 0, sizeof a);
		d[0] = 0xABCD0000u | cache_selectors[i];  // the selector is the low word
		a[0] = 0x1000;
		a[1] = 0x200;
		CHECK(call(0xA198, d, a, why, sizeof why) == 1);
		CHECK(d[0] == 0);
		CHECK(a[0] == 0x1000 && a[1] == 0x200);
	}
	memset(d, 0, sizeof d);
	d[0] = 4;
	why[0] = 0;
	CHECK(call(0xA198, d, a, why, sizeof why) == 0);
	CHECK(strstr(why, "_HWPriv selector 4") != NULL);
	CHECK(d[0] == 4);

	memset(d, 0, sizeof d);
	d[0] = 5;
	d[1] = 6;
	a[0] = 7;
	CHECK(call(0xA0BD, d, a, why, sizeof why) == 1);
	CHECK(d[0] == 5 && d[1] == 6 && a[0] == 7);
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
