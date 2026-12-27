/* SPDX-License-Identifier: GPL-3.0-only */
/* x86_64 multi-dylib fixture (0x9 S_MOD_INIT_FUNC_POINTERS): exports global
 * data, init-order recorder, and cross-dylib arithmetic via libSystem. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int dmath64_seed = 100;
static int g_order[8];
static int g_order_len = 0;
static int g_align_ok = 0;

static int check_sp_align16(void)
{
#if defined(__x86_64__)
	__attribute__((aligned(16))) volatile uint64_t slot[2] = { 0, 0 };
	uintptr_t p = (uintptr_t)slot;
	__asm__ volatile("" : "+r"(p));
	return (p & 15ull) == 0;
#else
	return 1;
#endif
}

void dmath64_record(int tag)
{
	if (g_order_len < 8)
		g_order[g_order_len++] = tag;
}

__attribute__((constructor)) static void dmath64_init(void)
{
	g_align_ok = check_sp_align16();
	dmath64_seed = 123;
	dmath64_record(1);
}

int dmath64_order_len(void) { return g_order_len; }
int dmath64_order_at(int i) { return (i >= 0 && i < g_order_len) ? g_order[i] : -1; }
int dmath64_align_ok(void) { return g_align_ok; }

int dmath64_add(int a, int b)
{
	char *buf = (char *)malloc(32);
	int sum = a + b + dmath64_seed;
	if (!buf)
		return -1;
	snprintf(buf, 32, "%d", sum);
	int parsed = (int)strtol(buf, 0, 10);
	free(buf);
	return parsed;
}
