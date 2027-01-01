/* SPDX-License-Identifier: GPL-3.0-only */
/* The commpage an emulated x86_64 or i386 guest reads: where it is and what its constant fields hold. Offsets and bits
 * are those of darling-xnu's osfmk/i386/cpu_capabilities.h. Header only, so that every harness build has it. */
#ifndef MACMLDR_GUEST_COMMPAGE_H
#define MACMLDR_GUEST_COMMPAGE_H

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/mach_vm.h>
#include "gmem.h"
#include "guest_zone.h"
#include "host/ha_clock.h"

/* The host clocks a refresh reads; guest_commpage_test replaces them. */
#ifndef GUEST_COMMPAGE_ABSOLUTE
#define GUEST_COMMPAGE_ABSOLUTE() mach_absolute_time()
#define GUEST_COMMPAGE_CONTINUOUS() mach_continuous_time()
#define GUEST_COMMPAGE_BOOTTIME() ha_clock_boottime_usec()
#define GUEST_COMMPAGE_TICKS() ha_clock_ticks()
#define GUEST_COMMPAGE_TOD(tv) guest_tod(tv)
#endif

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

/* The guest's absolute time is the host's in nanoseconds (timebase 1/1). The guest computes it from its time stamp
 * counter (host ticks << tsc_scale) as (((tsc - tsc_base) << shift) * scale >> 32) + ns_base. */
struct guest_commpage_clock { uint64_t freq, tsc_base, ns_base; uint32_t scale, shift, tsc_scale; };

static inline void guest_commpage_clock_init(struct guest_commpage_clock *c, uint64_t freq, uint32_t tsc_scale, uint64_t ticks)
{
	c->freq = freq;
	c->tsc_scale = tsc_scale;
	c->shift = 0;
	while ((freq << tsc_scale << c->shift) <= 1000000000ull) c->shift++; /* so that scale fits 32 bits */
	c->scale = (uint32_t)((1000000000ull << 32) / (freq << tsc_scale << c->shift));
	c->tsc_base = ticks << tsc_scale;
	c->ns_base = (uint64_t)((unsigned __int128)ticks * 1000000000u / freq);
}

/* What the guest reads at host time `ticks`, which must not be before the init: for gettimeofday's third argument.
 * A deadline is converted by its difference from the present, not by this. */
static inline uint64_t guest_commpage_ns(const struct guest_commpage_clock *c, uint64_t ticks)
{
	const uint64_t d = ((ticks << c->tsc_scale) - c->tsc_base) << c->shift;
	return (uint64_t)((unsigned __int128)d * c->scale >> 32) + c->ns_base;
}

static inline void guest_commpage_put_clock(uint8_t *page, const struct guest_commpage_clock *c)
{
	guest_commpage_put(page, 0x50, c->tsc_base, 8);
	guest_commpage_put(page, 0x58, c->scale, 4);
	guest_commpage_put(page, 0x5c, c->shift, 4);
	guest_commpage_put(page, 0x60, c->ns_base, 8);
	guest_commpage_put(page, 0x68, 1, 4); /* generation: 0 makes the guest wait for ever */
}

/* Continuous time minus absolute time grows when the host wakes: rewritten when it grew by 1 ms or more, and it never
 * shrinks. The boot time also moves when the host's clock is set, so it is compared at every refresh. `page` is
 * writable. */
static inline void guest_commpage_set_times(uint8_t *page, const struct guest_commpage_clock *c, uint64_t asleep_ticks,
					    uint64_t boottime_usec)
{
	uint64_t *cont = (uint64_t *)(page + 0xc0), *boot = (uint64_t *)(page + 0xc8);
	const uint64_t ns = (uint64_t)((unsigned __int128)asleep_ticks * 1000000000u / c->freq);
	uint64_t old = __atomic_load_n(cont, __ATOMIC_RELAXED);
	while (ns >= old + 1000000 && !__atomic_compare_exchange_n(cont, &old, ns, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
	if (__atomic_load_n(boot, __ATOMIC_RELAXED) != boottime_usec) __atomic_store_n(boot, boottime_usec, __ATOMIC_RELAXED);
}

/* A preemption between the two clock reads would look like host sleep, and the value never goes back: the continuous
 * reading counts only between two absolute readings at most 20 us apart. After 8 tries the old value stays until the
 * next refresh. Whether it wrote. */
static inline bool guest_commpage_refresh(uint8_t *page, const struct guest_commpage_clock *c)
{
	for (int i = 0; i < 8; i++) {
		const uint64_t a = GUEST_COMMPAGE_ABSOLUTE(), continuous = GUEST_COMMPAGE_CONTINUOUS(), b = GUEST_COMMPAGE_ABSOLUTE();
		if (b - a <= c->freq / 50000) {
			guest_commpage_set_times(page, c, continuous - a, GUEST_COMMPAGE_BOOTTIME());
			return true;
		}
	}
	return false;
}

/* At start there is no old value to keep: the guest must not begin with none. False after 10000 refreshes. */
static inline bool guest_commpage_first_times(uint8_t *page, const struct guest_commpage_clock *c)
{
	for (int i = 0; i < 10000; i++)
		if (guest_commpage_refresh(page, c)) return true;
	return false;
}

/* The two words of the host commpage that this header relies on, against the documented calls. NULL, or why not. */
static inline const char *guest_commpage_check_host(uint64_t freq)
{
	const uint64_t slack = freq / 10000;
	const uint64_t a = GUEST_COMMPAGE_ABSOLUTE(), t = GUEST_COMMPAGE_TICKS(), b = GUEST_COMMPAGE_ABSOLUTE();
	if (t + slack < a || t > b + slack) return "the commpage clock does not match mach_absolute_time";
	for (int i = 0; i < 10; i++) { /* again: the host's clock may be set in between */
		struct timeval tv = { 0, 0 };
		size_t n = sizeof tv;
		int name[2] = { CTL_KERN, KERN_BOOTTIME };
		if (sysctl(name, 2, &tv, &n, NULL, 0) == 0 && GUEST_COMMPAGE_BOOTTIME() == (uint64_t)tv.tv_sec * 1000000 + (uint64_t)tv.tv_usec)
			return NULL;
	}
	return "the commpage boot time does not match kern.boottime";
}

/* The time of day and the guest's absolute time of one moment: as in the refresh, tick readings on both sides at most
 * 20 us apart. After 1000 tries the last pair stands. 0 or an errno. */
static inline int guest_commpage_gettimeofday(const struct guest_commpage_clock *c, struct timeval *tv, uint64_t *ns)
{
	for (int i = 0;; i++) {
		const uint64_t a = GUEST_COMMPAGE_TICKS();
		if (GUEST_COMMPAGE_TOD(tv)) return errno;
		if (GUEST_COMMPAGE_TICKS() - a <= c->freq / 50000 || i == 999) {
			*ns = guest_commpage_ns(c, a);
			return 0;
		}
	}
}

/* A second, writable mapping of the host pages at `page`, which stays readable when `page` is made read-only.
 * NULL on failure. */
static inline uint8_t *guest_commpage_alias(void *page, size_t len)
{
	mach_vm_address_t at = 0;
	vm_prot_t cur, max;
	if (mach_vm_remap(mach_task_self(), &at, len, 0, VM_FLAGS_ANYWHERE, mach_task_self(), (mach_vm_address_t)page, FALSE,
			  &cur, &max, VM_INHERIT_NONE) != KERN_SUCCESS)
		return NULL;
	if (mach_vm_protect(mach_task_self(), at, len, FALSE, VM_PROT_READ | VM_PROT_WRITE) != KERN_SUCCESS) {
		mach_vm_deallocate(mach_task_self(), at, len);
		return NULL;
	}
	return (uint8_t *)at;
}

#endif
