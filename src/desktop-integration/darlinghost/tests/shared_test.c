// SPDX-License-Identifier: GPL-3.0-only
// Proof of include/dh_shared.h. Usage: shared_test [MODE...] (cache modes to test, 0 = ordinary memory; default 0 2 4 6 7). In a mode of
// tests/dh_hostile.h an unaligned access or an atomic add would end the process, so a pass there proves the functions use aligned accesses
// only. Every alignment of the shared side 0 to 64 against every alignment of the private side 0 to 16, and the reverse, every length 0 to 64.
#include "dh_shared.h"
#include "dh_hostile.h"
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#define SZ (16ul << 10)
static sigjmp_buf J;
static void sg(int s) { siglongjmp(J, s); }
static volatile uint8_t *SH; // the shared arena; a window of up to 64 bytes lies at SH + 128 + offset, with 8 guard bytes on both sides
static uint8_t pv[512];
static uint8_t pat(unsigned i) { return (uint8_t)(i * 7 + 1) | 1; } // never 0, never the fill values

// One shared offset and one private offset, every length. Returns the first failing step, or 0.
static const char *step(unsigned sa, unsigned pa)
{
	volatile uint8_t *b = SH + 128 + sa;
	for (unsigned n = 0; n <= 64; n++) {
		for (unsigned i = 0; i < n + 16; i++) b[(int)i - 8] = 0xEE;
		for (unsigned i = 0; i < n; i++) b[i] = pat(i);
		memset(pv, 0xEE, sizeof pv);
		dh_shared_out(pv + 64 + pa, (const void *)b, n);
		for (unsigned i = 0; i < sizeof pv; i++) if (pv[i] != ((i >= 64 + pa && i < 64 + pa + n) ? pat(i - 64 - pa) : 0xEE)) return "out";
		for (unsigned i = 0; i < n; i++) pv[64 + pa + i] = pat(i + 3);
		for (unsigned i = 0; i < n + 16; i++) b[(int)i - 8] = 0xEE;
		dh_shared_in((void *)b, pv + 64 + pa, n);
		for (unsigned i = 0; i < n + 16; i++) if (b[(int)i - 8] != ((i >= 8 && i < 8 + n) ? pat(i - 8 + 3) : 0xEE)) return "in";
		dh_shared_zero((void *)b, n);
		for (unsigned i = 0; i < n + 16; i++) if (b[(int)i - 8] != ((i >= 8 && i < 8 + n) ? 0 : 0xEE)) return "zero";
	}
	return 0;
}

static int run(unsigned mode)
{
	char name[64];
	snprintf(name, sizeof name, mode ? "cache mode %u" : "ordinary memory", mode);
	mach_port_t e = dh_hostile_port(DH_HOSTILE_ENTRY);
	mach_vm_address_t a = 0;
	if (e == MACH_PORT_NULL || (mode && dh_hostile_cache(e, SZ, mode, 0)) || mach_vm_map(mach_task_self(), &a, SZ, 0, VM_FLAGS_ANYWHERE, e, 0, 0, 3, 3, VM_INHERIT_NONE)) { printf("FAIL %s: cannot make the memory\n", name); return 1; }
	SH = (volatile uint8_t *)a;
	const char *bad = 0; unsigned sa = 0, pa = 0;
	int s = sigsetjmp(J, 1);
	if (s) { printf("FAIL %s: signal %d at shared offset %u, private offset %u (an unaligned or atomic access)\n", name, s, sa, pa); return 1; }
	for (sa = 0; sa <= 64 && !bad; sa++) for (pa = 0; pa <= 16 && !bad; pa++) bad = step(sa, pa);
	for (pa = 17; pa <= 64 && !bad; pa++) for (sa = 0; sa <= 16 && !bad; sa++) bad = step(sa, pa);
	if (bad) { printf("FAIL %s: dh_shared_%s wrong at shared offset %u, private offset %u\n", name, bad, sa - 1, pa); return 1; }
	printf("ok   %s: out, in and zero, all offsets and lengths 0 to 64\n", name);
	return 0;
}

// The shared bytes end exactly at the end of a mapping with nothing mapped behind it (and another window starts at the start of a mapping with
// nothing before it): a read or write past the end of the n bytes, even of one byte, is a signal here. Ordinary memory; the private side is odd.
static int edge(void)
{
	char *m = mmap(0, 3 * SZ, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (m == MAP_FAILED || munmap(m, SZ) || munmap(m + 2 * SZ, SZ)) { printf("FAIL edge: no mapping\n"); return 1; }
	volatile uint8_t *mid = (volatile uint8_t *)(m + SZ);
	unsigned n = 0, pa = 0, end = 0; const char *bad = 0;
	int s = sigsetjmp(J, 1);
	if (s) { printf("FAIL edge: signal %d, %u bytes, %s of the mapping, private offset %u: an access past the bytes\n", s, n, end ? "at the end" : "at the start", pa); return 1; }
	for (end = 0; end < 2 && !bad; end++) for (pa = 0; pa <= 16 && !bad; pa++) for (n = 0; n <= 64 && !bad; n++) {
		volatile uint8_t *b = end ? mid + SZ - n : mid;
		for (unsigned i = 0; i < n; i++) b[i] = pat(i);
		memset(pv, 0xEE, sizeof pv);
		dh_shared_out(pv + 64 + pa, (const void *)b, n);
		for (unsigned i = 0; i < sizeof pv; i++) if (pv[i] != ((i >= 64 + pa && i < 64 + pa + n) ? pat(i - 64 - pa) : 0xEE)) bad = "out";
		for (unsigned i = 0; i < n; i++) pv[64 + pa + i] = pat(i + 3);
		dh_shared_in((void *)b, pv + 64 + pa, n);
		for (unsigned i = 0; i < n; i++) if (b[i] != pat(i + 3)) bad = "in";
		dh_shared_zero((void *)b, n);
		for (unsigned i = 0; i < n; i++) if (b[i]) bad = "zero";
	}
	if (bad) { printf("FAIL edge: dh_shared_%s wrong at the edge of a mapping\n", bad); return 1; }
	munmap(m + SZ, SZ);
	printf("ok   edge of a mapping: every length 0 to 64, bytes ending at the end or starting at the start of a mapping with nothing behind\n");
	return 0;
}

int main(int argc, char **argv)
{
	unsigned def[] = { 0, 2, 4, 6, 7 }, n = 5, *m = def;
	int bad = 0, cases = 0;
	signal(SIGBUS, sg); signal(SIGILL, sg); signal(SIGSEGV, sg);
	unsigned *arg = argc > 1 ? calloc((size_t)argc, sizeof *arg) : 0;
	if (arg) { for (int i = 1; i < argc; i++) arg[i - 1] = (unsigned)atoi(argv[i]); m = arg; n = (unsigned)argc - 1; }
	for (unsigned i = 0; i < n; i++) { bad += run(m[i]); cases++; }
	bad += edge(); cases++;
	printf("== %d cases, %d failed\n", cases, bad);
	return bad != 0;
}
