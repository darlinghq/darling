/* SPDX-License-Identifier: GPL-3.0-only */
/* malloc, calloc, realloc and free under a fixed pseudo-random load. The program checks its own invariants and prints a
 * checksum, so the host's allocator and ours give the same output. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t seed = 88172645463325252ull;
static uint64_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; }
static int bad;
/* the compiler assumes malloc and calloc leave errno alone and folds the errno read after them to the earlier 0, so the
 * impossible requests go through volatile function pointers */
static void *(*volatile malloc_v)(size_t) = malloc;
static void *(*volatile calloc_v)(size_t, size_t) = calloc;
static void *(*volatile realloc_v)(void *, size_t) = realloc;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct slot { unsigned char *p; size_t n; unsigned char tag; };
static void fill(struct slot *s) { for (size_t i = 0; i < s->n; i++) s->p[i] = (unsigned char)(s->tag + i); }
static int verify(const struct slot *s, size_t upto)
{
	for (size_t i = 0; i < upto; i++) if (s->p[i] != (unsigned char)(s->tag + i)) return 0;
	return 1;
}

int main(void)
{
	/* every size from 0 to 600 and the class edges: 16-aligned, writable end to end, distinct */
	static const size_t edges[] = { 1, 15, 16, 17, 127, 128, 129, 160, 161, 255, 256, 257, 1000, 4095, 4096, 4097, 65536, 100000, 131071, 131072, 131073, 262144, 1000000 };
	void *seen[700]; int ns = 0;
	for (size_t n = 0; n <= 600; n++) {
		unsigned char *p = malloc(n);
		CHECK(p != NULL, "malloc(%zu)", n);
		CHECK(((uintptr_t)p & 15) == 0, "alignment of malloc(%zu)", n);
		memset(p, 0xa5, n);
		for (int i = 0; i < ns; i++) CHECK(seen[i] != p, "live blocks overlap");
		if (ns < 700 && n % 3 == 0) seen[ns++] = p; else free(p);
	}
	for (int i = 0; i < ns; i++) free(seen[i]);
	for (size_t i = 0; i < sizeof edges / sizeof *edges; i++) {
		unsigned char *p = malloc(edges[i]);
		CHECK(p && ((uintptr_t)p & 15) == 0, "edge %zu", edges[i]);
		if (p) { p[0] = 1; p[edges[i] - 1] = 2; CHECK(p[0] == (edges[i] == 1 ? 2 : 1) && p[edges[i] - 1] == 2, "edge ends %zu", edges[i]); }
		free(p);
	}
	/* calloc returns zeroed memory, also when the block was dirtied and freed first; overflow of n*m fails */
	for (int round = 0; round < 3; round++)
		for (size_t n = 1; n < 5000; n = n * 3 + 1) {
			unsigned char *d = malloc(n);
			memset(d, 0xff, n);
			free(d);
			unsigned char *z = calloc(n, 1);
			int zero = 1;
			for (size_t i = 0; i < n; i++) if (z[i]) zero = 0;
			CHECK(zero, "calloc(%zu) not zeroed", n);
			free(z);
		}
	errno = 0;
	CHECK(calloc_v((size_t)1 << 40, (size_t)1 << 40) == NULL && errno == ENOMEM, "calloc overflow");
	/* a huge request fails with ENOMEM and leaves the heap usable */
	errno = 0;
	CHECK(malloc_v((size_t)-1) == NULL && errno == ENOMEM, "malloc(SIZE_MAX)");
	errno = 0;
	CHECK(malloc_v((size_t)1 << 62) == NULL && errno == ENOMEM, "malloc(2^62)");
	errno = 0;
	CHECK(malloc_v(((size_t)1 << 63) + 100) == NULL && errno == ENOMEM, "malloc(2^63+100)");
	void *again = malloc(64);
	CHECK(again != NULL, "heap works after a failed request");
	free(again);
	/* realloc grows and shrinks and keeps the prefix; realloc(NULL, n) is malloc; failure keeps the old block */
	for (size_t n = 1; n < 300000; n = n * 2 + 1) {
		struct slot s = { malloc(n), n, (unsigned char)n };
		fill(&s);
		size_t m = n * 3 + 7;
		unsigned char *q = realloc(s.p, m);
		CHECK(q && ((uintptr_t)q & 15) == 0, "realloc grow %zu -> %zu", n, m);
		s.p = q;
		CHECK(verify(&s, n), "grow keeps contents %zu", n);
		memset(q + n, 0x11, m - n);
		q = realloc(s.p, n / 2 + 1);
		s.p = q;
		CHECK(q && verify(&s, n / 2 + 1), "shrink keeps contents %zu", n);
		void *keep = realloc_v(s.p, (size_t)-1);
		CHECK(keep == NULL && verify(&s, n / 2 + 1), "failed realloc keeps the block %zu", n);
		free(s.p);
	}
	unsigned char *r0 = realloc(NULL, 33);
	CHECK(r0 != NULL, "realloc(NULL)");
	free(r0);
	free(NULL);
	/* random mix: 400 live slots, 60000 operations, contents checked at every step */
	struct slot slots[400];
	memset(slots, 0, sizeof slots);
	uint64_t sum = 0;
	for (int op = 0; op < 60000; op++) {
		struct slot *s = &slots[rnd() % 400];
		uint64_t k = rnd() % 10;
		if (s->p && !verify(s, s->n)) { CHECK(0, "slot corrupted at op %d", op); break; }
		if (s->p && k < 4) { sum += s->n; free(s->p); s->p = NULL; }
		else if (s->p && k < 7) {
			size_t m = rnd() % (k == 5 ? 20000 : 300) + 1;
			unsigned char *q = realloc(s->p, m);
			CHECK(q != NULL, "realloc %zu", m);
			s->p = q;
			size_t keep = s->n < m ? s->n : m;
			s->n = m;
			if (!verify(s, keep)) { CHECK(0, "realloc lost data at op %d", op); break; }
			s->tag = (unsigned char)rnd();
			fill(s);
		} else if (!s->p) {
			s->n = rnd() % (k == 9 ? 150000 : 2000) + 1;
			s->p = k == 8 ? calloc(1, s->n) : malloc(s->n);
			CHECK(s->p && ((uintptr_t)s->p & 15) == 0, "alloc %zu", s->n);
			if (k == 8) for (size_t i = 0; i < s->n; i++) if (s->p[i]) { CHECK(0, "calloc dirty"); break; }
			s->tag = (unsigned char)rnd();
			fill(s);
		}
	}
	for (int i = 0; i < 400; i++) if (slots[i].p) { CHECK(verify(&slots[i], slots[i].n), "final slot %d", i); sum += slots[i].n; free(slots[i].p); }
	/* freed memory is reused: a long loop of one size must not grow the heap by the iteration count */
	for (int i = 0; i < 200000; i++) { unsigned char *p = malloc(1000); p[0] = 1; free(p); }
	for (int i = 0; i < 2000; i++) { unsigned char *p = malloc(300000); p[299999] = 1; free(p); }
	printf("stress done: %d failures, checksum %llu\n", bad, (unsigned long long)sum);
	return bad ? 1 : 0;
}
