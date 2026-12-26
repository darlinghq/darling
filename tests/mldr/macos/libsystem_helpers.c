/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone -O2 guest test for aligned_alloc, valloc, reallocf, and rand_r
 * in private libSystem.B.dylib, run under dyld + launch. */
#include "mach_guest.h"

typedef unsigned long size_t;
typedef unsigned long uintptr_t;

extern int *__error(void);
extern unsigned long vm_page_size;
extern void *malloc(size_t);
extern void free(void *);
extern void *aligned_alloc(size_t, size_t);
extern void *valloc(size_t);
extern void *reallocf(void *, size_t);
extern int rand_r(unsigned int *);

enum { ENOMEM = 12, EINVAL = 22 };

static int check_aligned_alloc(void)
{
	volatile size_t zero = 0;
	volatile size_t huge = (size_t)1 << 63;

	*__error() = 42;
	unsigned char *p = aligned_alloc(64, 128);
	if (!p || ((uintptr_t)p & 63) != 0 || *__error() != 42) return 0;
	p[0] = 0xa5;
	p[127] = 0x5a;
	free(p);

	*__error() = 42;
	p = aligned_alloc(16384, 16384);
	if (!p || ((uintptr_t)p & 16383) != 0 || *__error() != 42) return 0;
	p[0] = 0x11;
	p[16383] = 0x22;
	free(p);

	*__error() = 42;
	p = aligned_alloc(16, zero);
	if (!p || ((uintptr_t)p & 15) != 0 || *__error() != 42) return 0;
	free(p);

	*__error() = 42;
	p = aligned_alloc(8, 8);
	if (!p || ((uintptr_t)p & 7) != 0 || *__error() != 42) return 0;
	p[0] = 0x3c;
	p[7] = 0xc3;
	free(p);

	*__error() = 42;
	p = aligned_alloc(8, zero);
	if (!p || ((uintptr_t)p & 7) != 0 || *__error() != 42) return 0;
	free(p);

	static const size_t bad_a[11] = { 0, 0, 1, 2, 4, 3, 3, 12, 48, 64, 4 };
	static const size_t bad_s[11] = { 16, 0, 7, 4, 8, 6, 4, 16, 96, 10, 5 };
	for (int i = 0; i < 11; i++) {
		*__error() = 42;
		if (aligned_alloc(bad_a[i], bad_s[i]) != 0 || *__error() != EINVAL) return 0;
	}

	*__error() = 42;
	if (aligned_alloc(16, huge) != 0 || *__error() != ENOMEM) return 0;

	return 1;
}

static int check_valloc(void)
{
	volatile size_t zero = 0;
	volatile size_t huge = (size_t)1 << 63;
	size_t pg = vm_page_size;
	if (pg != 16384) return 0;

	*__error() = 42;
	unsigned char *p = valloc(1);
	if (!p || ((uintptr_t)p % pg) != 0 || *__error() != 42) return 0;
	p[0] = 0x7f;
	free(p);

	*__error() = 42;
	p = valloc(zero);
	if (!p || ((uintptr_t)p % pg) != 0 || *__error() != 42) return 0;
	free(p);

	*__error() = 42;
	p = valloc(pg * 2);
	if (!p || ((uintptr_t)p % pg) != 0 || *__error() != 42) return 0;
	p[0] = 0x33;
	p[pg * 2 - 1] = 0x44;
	free(p);

	*__error() = 42;
	if (valloc(huge) != 0 || *__error() != ENOMEM) return 0;

	return 1;
}

static int check_reallocf(void)
{
	volatile size_t zero = 0;
	volatile size_t huge = (size_t)1 << 63;

	unsigned char *p = reallocf(0, 40);
	if (!p) return 0;
	for (int i = 0; i < 24; i++) p[i] = (unsigned char)(0x10 + i);
	free(p);

	*__error() = 42;
	p = reallocf(0, zero);
	if (!p || *__error() != 42) return 0;
	free(p);

	*__error() = 0;
	if (reallocf(0, huge) != 0 || *__error() != ENOMEM) return 0;

	p = malloc(24);
	if (!p) return 0;
	for (int i = 0; i < 24; i++) p[i] = (unsigned char)(0x20 + i);
	unsigned char *q = reallocf(p, 256);
	if (!q) return 0;
	for (int i = 0; i < 24; i++)
		if (q[i] != (unsigned char)(0x20 + i)) return 0;
	q[255] = 0xee;
	unsigned char *s = reallocf(q, 32);
	if (!s) return 0;
	for (int i = 0; i < 24; i++)
		if (s[i] != (unsigned char)(0x20 + i)) return 0;
	unsigned char *z = reallocf(s, zero);
	if (!z) return 0;
	free(z);

	// On OOM, reallocf must free p and preserve ENOMEM; LIFO free list returns p on next malloc(32).
	p = malloc(32);
	if (!p) return 0;
	p[0] = 0x99;
	*__error() = 0;
	if (reallocf(p, huge) != 0 || *__error() != ENOMEM) return 0;
	unsigned char *r = malloc(32);
	if (r != p) return 0;
	free(r);

	p = malloc(0x30000);
	if (!p) return 0;
	*__error() = 0;
	if (reallocf(p, huge) != 0 || *__error() != ENOMEM) return 0;

	return 1;
}

static int check_rand_r(void)
{
	// Expected sequences verified live against macOS 26.1 libSystem.B.dylib.
	static const unsigned int seeds[4] = { 0u, 1u, 42u, 0xdeadbeefu };
	static const int want[4][3] = {
		{ 520932930, 28925691, 822784415 },
		{ 16807, 282475249, 1622650073 },
		{ 705894, 1126542223, 1579310009 },
		{ 1624420127, 669470178, 1118455013 },
	};
	for (int i = 0; i < 4; i++) {
		unsigned int st = seeds[i];
		for (int j = 0; j < 3; j++)
			if (rand_r(&st) != want[i][j]) return 0;
	}

	// Two independent seeds interleaved must match their standalone sequences.
	unsigned int a = 1u, b = 42u;
	if (rand_r(&a) != want[1][0] || rand_r(&b) != want[2][0]) return 0;
	if (rand_r(&b) != want[2][1] || rand_r(&a) != want[1][1]) return 0;
	if (rand_r(&a) != want[1][2] || rand_r(&b) != want[2][2]) return 0;

	// Boundary seed 0x7fffffff wraps state to 0, then resumes from the seed-0 sequence.
	unsigned int edge = 0x7fffffffu;
	if (rand_r(&edge) != 0 || edge != 0u) return 0;
	if (rand_r(&edge) != 520932930) return 0;

	return 1;
}

int main(void)
{
	int aa = check_aligned_alloc();
	int va = check_valloc();
	int rf = check_reallocf();
	int rr = check_rand_r();
	outn("aligned_alloc_ok", aa);
	outn("valloc_ok", va);
	outn("reallocf_ok", rf);
	outn("rand_r_ok", rr);
	return (aa && va && rf && rr) ? 0 : 1;
}
