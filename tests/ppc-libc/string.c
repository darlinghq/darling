/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * memmove, memcpy, memcmp, memset, bzero and memset_pattern4/8/16 of the ppc slice (libsystem_platform), against byte-wise
 * references: every length from 0 to 300 and a set of longer ones up to 4200, every alignment of the source and the
 * destination modulo 8 (modulo 32 for the fills, whose zero fill clears 32-byte cache blocks), copies that overlap in
 * either direction by any distance up to 40 bytes and by a few larger ones, and the bytes around the destination left
 * as they were. memcmp: equal areas, and areas with a difference at each place, followed by others of the opposite sign,
 * at every alignment, and areas that end at the end of a page that nothing follows. Prints PASS at the end.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <unistd.h>

#define AREA 9000
#define GUARD 64

static unsigned char buf[AREA], ref[AREA];
static unsigned failures;
static uint32_t state = 0x2545f491u;

static uint32_t next_random(void)
{
	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;
	return state;
}

/* memcmp is one of the functions under test */
static int same(const unsigned char* a, const unsigned char* b, size_t n)
{
	for (size_t i = 0; i < n; i++)
		if (a[i] != b[i])
			return 0;
	return 1;
}

static void scramble(void)
{
	for (size_t i = 0; i < AREA; i++)
		buf[i] = (unsigned char)next_random();
	memcpy(ref, buf, AREA);
}

static void fail(const char* what, size_t n, long a, long b)
{
	if (failures++ < 20)
		printf("FAIL %s: length %lu, %ld, %ld\n", what, (unsigned long)n, a, b);
}

/* the reference: through a temporary, so that overlap does not matter */
static void ref_move(size_t dst, size_t src, size_t n)
{
	static unsigned char tmp[AREA];
	for (size_t i = 0; i < n; i++)
		tmp[i] = ref[src + i];
	for (size_t i = 0; i < n; i++)
		ref[dst + i] = tmp[i];
}

static void check_move(size_t n, size_t src, size_t dst, int use_memcpy)
{
	scramble();
	ref_move(dst, src, n);
	void* r = use_memcpy ? memcpy(buf + dst, buf + src, n) : memmove(buf + dst, buf + src, n);
	if (r != buf + dst)
		fail(use_memcpy ? "memcpy return value" : "memmove return value", n, (long)src, (long)dst);
	if (!same(buf, ref, AREA))
		fail(use_memcpy ? "memcpy" : "memmove", n, (long)src, (long)dst);
}

static void check_fills(size_t n, size_t at)
{
	unsigned char pattern[16];
	for (int c = 0; c < 256; c += 51) {
		scramble();
		for (size_t i = 0; i < n; i++)
			ref[at + i] = (unsigned char)c;
		if (memset(buf + at, c == 255 ? -1 : c, n) != buf + at)
			fail("memset return value", n, (long)at, c);
		if (!same(buf, ref, AREA))
			fail("memset", n, (long)at, c);
	}
	scramble();
	for (size_t i = 0; i < n; i++)
		ref[at + i] = 0;
	bzero(buf + at, n);
	if (!same(buf, ref, AREA))
		fail("bzero", n, (long)at, 0);

	for (size_t i = 0; i < sizeof(pattern); i++)
		pattern[i] = (unsigned char)next_random();
	for (size_t size = 4; size <= 16; size *= 2) {
		scramble();
		for (size_t i = 0; i < n; i++)
			ref[at + i] = pattern[i % size];
		if (size == 4)
			memset_pattern4(buf + at, pattern, n);
		else if (size == 8)
			memset_pattern8(buf + at, pattern, n);
		else
			memset_pattern16(buf + at, pattern, n);
		if (!same(buf, ref, AREA))
			fail("memset_pattern", n, (long)at, (long)size);
	}
}

static int sign(int v)
{
	return (v > 0) - (v < 0);
}

static void check_compare(size_t n, size_t s, size_t d)
{
	unsigned char *a = buf + GUARD + s, *b = buf + GUARD + 4400 + d;
	scramble();
	for (size_t i = 0; i < n; i++)
		b[i] = a[i];
	/* what is around them differs, and is no part of the comparison */
	b[n] = (unsigned char)~a[n];
	b[-1] = (unsigned char)~a[-1];
	if (memcmp(a, b, n) != 0 || bcmp(a, b, n) != 0)
		fail("memcmp of equal areas", n, (long)s, (long)d);
	for (size_t at = 0; at < n; at += n > 300 ? 97 : 1) {
		unsigned char old = b[at], last = b[n - 1];
		/* the bytes are compared as unsigned ones, and the first difference counts */
		b[at] = (unsigned char)(old ^ 0x80);
		if (at < n - 1)
			b[n - 1] = old >= 0x80 ? 0xff : 0;
		int expected = old >= 0x80 ? 1 : -1;
		if (sign(memcmp(a, b, n)) != expected || sign(memcmp(b, a, n)) != -expected || bcmp(a, b, n) == 0)
			fail("memcmp", n, (long)at, (long)(s * 8 + d));
		b[n - 1] = last;
		b[at] = old;
	}
}

/* Areas that end where the memory ends: nothing after them may be read. */
static void check_compare_at_end(void)
{
	size_t page = (size_t)getpagesize();
	unsigned char* m = mmap(NULL, 4 * page, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (m == MAP_FAILED || munmap(m + page, page) != 0 || munmap(m + 3 * page, page) != 0) {
		fail("mmap", 0, 0, 0);
		return;
	}
	memset(m, 7, page);
	memset(m + 2 * page, 7, page);
	for (size_t n = 0; n <= 100; n++)
		if (memcmp(m + page - n, m + 3 * page - n, n) != 0)
			fail("memcmp at the end of memory", n, 0, 0);
}

static const size_t long_lengths[] = { 301, 511, 512, 513, 1000, 1023, 1024, 1025, 2047, 4095, 4096, 4097, 4200 };

int main(void)
{
	/* copies that do not overlap, both directions */
	for (size_t n = 0; n <= 300; n++)
		for (size_t s = 0; s < 8; s++)
			for (size_t d = 0; d < 8; d++) {
				check_move(n, GUARD + s, GUARD + 4400 + d, 0);
				check_move(n, GUARD + 4400 + s, GUARD + d, 1);
			}
	for (size_t k = 0; k < sizeof(long_lengths) / sizeof(long_lengths[0]); k++)
		for (size_t s = 0; s < 8; s++)
			for (size_t d = 0; d < 8; d++) {
				check_move(long_lengths[k], GUARD + s, GUARD + 4400 + d, 0);
				check_move(long_lengths[k], GUARD + 4400 + s, GUARD + d, 1);
			}

	/* overlapping copies: the destination below and above the source */
	for (size_t n = 0; n <= 300; n++)
		for (size_t s = 0; s < 8; s++)
			for (long dist = -40; dist <= 40; dist++)
				check_move(n, GUARD + 100 + s, (size_t)((long)(GUARD + 100 + s) + dist), 0);
	static const long far[] = { -2049, -1024, -257, -64, -33, 33, 64, 257, 1024, 2049 };
	for (size_t k = 0; k < sizeof(long_lengths) / sizeof(long_lengths[0]); k++)
		for (size_t s = 0; s < 8; s++)
			for (size_t f = 0; f < sizeof(far) / sizeof(far[0]); f++)
				check_move(long_lengths[k], GUARD + 2200 + s, (size_t)((long)(GUARD + 2200 + s) + far[f]), 0);

	/* fills */
	for (size_t n = 0; n <= 300; n++)
		for (size_t at = 0; at < 32; at++)
			check_fills(n, GUARD + at);
	for (size_t k = 0; k < sizeof(long_lengths) / sizeof(long_lengths[0]); k++)
		for (size_t at = 0; at < 32; at++)
			check_fills(long_lengths[k], GUARD + at);

	/* comparisons */
	for (size_t s = 0; s < 8; s++)
		for (size_t d = 0; d < 8; d++) {
			for (size_t n = 0; n <= 100; n++)
				check_compare(n, s, d);
			for (size_t k = 0; k < sizeof(long_lengths) / sizeof(long_lengths[0]); k++)
				check_compare(long_lengths[k], s, d);
		}
	check_compare_at_end();

	if (failures != 0) {
		printf("%u failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
