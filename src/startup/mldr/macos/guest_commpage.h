/* SPDX-License-Identifier: GPL-3.0-only */
/* The commpage an emulated x86_64 or i386 guest reads: where it is and what its constant fields hold. Offsets and bits
 * are those of darling-xnu's osfmk/i386/cpu_capabilities.h. Header only, so that every harness build has it. */
#ifndef MACMLDR_GUEST_COMMPAGE_H
#define MACMLDR_GUEST_COMMPAGE_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/sysctl.h>
#include "gmem.h"

#define GUEST_COMMPAGE32      0xffff0000ull     /* i386: inside the window, at its own address */
#define GUEST_COMMPAGE64      0x7fffffe00000ull /* x86_64: outside the window */
#define GUEST_COMMPAGE64_SLOT 0xfffe00000ull    /* its place in the window; emu/fex/macos/patches/0001 redirects here */
#define GUEST_COMMPAGE_SLOT_LEN (4 * GMEM_PAGE) /* a multiple of every host page size */

/* CPUID as the guest sees it: leaf 1 ebx, ecx, edx, leaf 7 ebx, leaf 0x80000001 edx */
struct guest_commpage_cpu { uint32_t leaf1_ebx, leaf1_ecx, leaf1_edx, leaf7_ebx, ext1_edx; };
struct guest_commpage_host { uint32_t ncpus, active, physical; uint64_t memsize; };

static inline int guest_commpage_read_host(struct guest_commpage_host *h)
{
	const char *name[3] = { "hw.logicalcpu_max", "hw.activecpu", "hw.physicalcpu_max" };
	uint32_t *out[3] = { &h->ncpus, &h->active, &h->physical };
	for (int i = 0; i < 3; i++) {
		size_t n = sizeof *out[i];
		if (sysctlbyname(name[i], out[i], &n, NULL, 0) != 0 || n != sizeof *out[i]) return -1;
	}
	size_t n = sizeof h->memsize;
	return sysctlbyname("hw.memsize", &h->memsize, &n, NULL, 0) != 0 || n != sizeof h->memsize ? -1 : 0;
}

static inline void guest_commpage_put(uint8_t *page, unsigned off, uint64_t v, unsigned n)
{
	memcpy(page + off, &v, n); /* little endian, as the guest */
}

/* page: 4 KiB of zeros. */
static inline void guest_commpage_fill(uint8_t *page, bool is32, const struct guest_commpage_cpu *cpu,
				       const struct guest_commpage_host *host)
{
	/* capability bit = CPUID bit */
	static const struct { uint32_t cap; uint8_t reg, bit; } map[] = {
		{ 0x1, 2, 23 }, { 0x2, 2, 25 }, { 0x4, 2, 26 },                           /* MMX SSE SSE2 */
		{ 0x8, 1, 0 }, { 0x100, 1, 9 }, { 0x400, 1, 19 }, { 0x800, 1, 20 },      /* SSE3 SSSE3 SSE4.1 SSE4.2 */
		{ 0x1000, 1, 25 }, { 0x01000000, 1, 28 }, { 0x02000000, 1, 30 },          /* AES AVX1 RDRAND */
		{ 0x04000000, 1, 29 }, { 0x10000000, 1, 12 }, { 0x08000000, 3, 9 },       /* F16C FMA ENFSTRG */
		{ 0x20000000, 3, 5 }, { 0x40000000, 3, 3 }, { 0x80000000, 3, 8 },         /* AVX2 BMI1 BMI2 */
		{ 0x200, 4, 29 },                                                        /* 64-bit processor */
	};
	const uint32_t reg[5] = { cpu->leaf1_ebx, cpu->leaf1_ecx, cpu->leaf1_edx, cpu->leaf7_ebx, cpu->ext1_edx };
	const uint32_t ncpus = host->ncpus > 0xff ? 0xff : host->ncpus;
	const uint32_t line = ((cpu->leaf1_ebx >> 8) & 0xff) * 8; /* CLFLUSH line size */
	/* kIsTranslated, and 0x80: kFastThreadLocalStorage */
	uint64_t caps = 0x4000000000000000ull | 0x80u | (uint64_t)ncpus << 16 | (ncpus == 1 ? 0x8000u : 0);
	caps |= line == 128 ? 0x40u : line == 32 ? 0x10u : 0x20u;
	for (unsigned i = 0; i < sizeof map / sizeof *map; i++)
		if (reg[map[i].reg] >> map[i].bit & 1) caps |= map[i].cap;
	if (cpu->leaf7_ebx >> 18 & 1) caps |= 0x800000000ull; /* RDSEED */
	if (cpu->leaf7_ebx >> 19 & 1) caps |= 0x400000000ull; /* ADX */

	memcpy(page, is32 ? "commpage 32-bit" : "commpage 64-bit", 16);
	guest_commpage_put(page, 0x10, caps, 8);
	guest_commpage_put(page, 0x1e, 14, 2);            /* version */
	guest_commpage_put(page, 0x20, caps, 4);          /* its third byte is NCPUS */
	guest_commpage_put(page, 0x26, line, 2);
	guest_commpage_put(page, 0x34, host->active, 1);
	guest_commpage_put(page, 0x35, host->physical, 1);
	guest_commpage_put(page, 0x36, ncpus, 1);         /* logical */
	guest_commpage_put(page, 0x38, host->memsize, 8);
	guest_commpage_put(page, 0x4d, 12, 1);            /* kernel page shift */
	guest_commpage_put(page, 0x4e, 12, 1);            /* user page shift */
	/* 0x88, approximate time supported: 0 */
}

#endif
