/* SPDX-License-Identifier: GPL-3.0-only */
/* Transitive x86_64 multi-dylib fixture (linked with -Wl,-init_offsets so
 * ld64 emits 0x16 S_INIT_FUNC_OFFSETS): calls into libdmath64 and libSystem. */
#include <stdint.h>
#include <stdio.h>

extern int dmath64_seed;
extern void dmath64_record(int tag);
extern int dmath64_add(int a, int b);

static int g_extra_align_ok = 0;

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

__attribute__((constructor)) static void dextra64_init(void)
{
	g_extra_align_ok = check_sp_align16();
	dmath64_record(2);
}

int dextra64_align_ok(void) { return g_extra_align_ok; }

int dextra64_compute(int a, int b)
{
	char tmp[32];
	int v = dmath64_add(a, b) * 2 + dmath64_seed;
	snprintf(tmp, sizeof tmp, "%d", v);
	return v;
}
