/* SPDX-License-Identifier: GPL-3.0-only */
/* One case matrix for the host probe and the guest: both must print the same bytes. The includer provides <stdio.h>, <stdlib.h>,
 * <string.h> and <malloc/malloc.h> (the host's from the SDK, the guest's from the private libc headers) and an errno accessor __error(). */
#ifndef LIBSYSTEM_ZONE_CASES_H
#define LIBSYSTEM_ZONE_CASES_H

static int zc_static;
static const char zc_lit[] = "literal";

static int zc_ok(const unsigned char *p, size_t n, unsigned char v)
{
	for (size_t i = 0; i < n; i++)
		if (p[i] != v) return 0;
	return 1;
}

static void zc_zone(const char *tag, malloc_zone_t *z)
{
	static const size_t sizes[] = { 0, 1, 15, 16, 17, 100, 127, 128, 129, 1000, 5000, 70000, 131072, 131073, 300000 };
	for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; i++) {
		size_t n = sizes[i];
		unsigned char *p = malloc_zone_malloc(z, n);
		size_t sz = p ? malloc_size(p) : 0;
		if (p) memset(p, 0xa5, n);
		/* the exact size is only comparable below the page-rounded range */
		printf("%s malloc %zu: ok=%d size=%zu\n", tag, n, p != 0 && sz >= n, n <= 131072 ? sz : 0);
		malloc_zone_free(z, p);
	}
	/* calloc returns zeroes even from a dirtied recycled block */
	for (unsigned i = 0; i < 9; i++) {
		size_t n = sizes[i + 3] ? sizes[i + 3] : 1;
		unsigned char *d = malloc_zone_malloc(z, n);
		memset(d, 0xff, n);
		malloc_zone_free(z, d);
		unsigned char *c = malloc_zone_calloc(z, n, 1);
		printf("%s calloc %zu: ok=%d zero=%d\n", tag, n, c != 0, c && zc_ok(c, n, 0));
		malloc_zone_free(z, c);
	}
	void *c0 = malloc_zone_calloc(z, 0, 5), *c1 = malloc_zone_calloc(z, 5, 0), *c2 = malloc_zone_calloc(z, 7, 9);
	printf("%s calloc edge: %d %d %d\n", tag, c0 != 0, c1 != 0, c2 && zc_ok(c2, 63, 0));
	malloc_zone_free(z, c0);
	malloc_zone_free(z, c1);
	malloc_zone_free(z, c2);
	*__error() = 0;
	void *ov = malloc_zone_calloc(z, (size_t)-1, 2);
	printf("%s calloc overflow: null=%d errno=%d\n", tag, ov == 0, *__error());
	printf("%s malloc huge: null=%d\n", tag, malloc_zone_malloc(z, (size_t)-1) == 0);
	malloc_zone_free(z, 0);

	/* realloc keeps the content across growth and shrink */
	static const size_t steps[] = { 1, 17, 100, 1000, 5000, 140000, 400000, 3000, 20, 1 };
	unsigned char *r = malloc_zone_realloc(z, 0, 8);
	memset(r, 0x5a, 8);
	size_t have = 8;
	for (unsigned i = 0; i < sizeof steps / sizeof *steps; i++) {
		size_t n = steps[i];
		r = malloc_zone_realloc(z, r, n);
		size_t keep = n < have ? n : have;
		printf("%s realloc %zu -> %zu: ok=%d keep=%d\n", tag, have, n, r != 0, r && zc_ok(r, keep, 0x5a));
		memset(r, 0x5a, n);
		have = n;
	}
	r = malloc_zone_realloc(z, r, 0);
	printf("%s realloc to 0: nonnull=%d\n", tag, r != 0);
	malloc_zone_free(z, r);

	/* memalign: alignments below a pointer or not a power of two give NULL and leave errno alone */
	static const size_t aligns[] = { 0, 1, 2, 3, 4, 5, 7, 8, 16, 24, 32, 48, 64, 4096, 16384, 65536, 1048576 };
	static const size_t asizes[] = { 0, 100, 20000 };
	for (unsigned i = 0; i < sizeof aligns / sizeof *aligns; i++)
		for (unsigned j = 0; j < 3; j++) {
			if (j == 0 && aligns[i] >= 32768) continue; /* the host's free crashes on such a block */
			*__error() = 0;
			unsigned char *m = malloc_zone_memalign(z, aligns[i], asizes[j]);
			int al = m && aligns[i] && ((size_t)m & (aligns[i] - 1)) == 0;
			if (m && asizes[j]) memset(m, 1, asizes[j]);
			printf("%s memalign %zu/%zu: nonnull=%d aligned=%d errno=%d\n", tag, aligns[i], asizes[j], m != 0, al, *__error());
			malloc_zone_free(z, m);
		}
	/* batch_malloc: all requested blocks, each the size class of the request */
	void *res[5];
	static const size_t bs[] = { 24, 0, 300 };
	for (unsigned j = 0; j < 3; j++) {
		unsigned got = malloc_zone_batch_malloc(z, bs[j], res, 5);
		int same = 1;
		for (unsigned i = 0; i < got; i++) same &= malloc_size(res[i]) == malloc_good_size(bs[j]);
		printf("%s batch %zu: got=%u same=%d\n", tag, bs[j], got, same);
		for (unsigned i = 0; i < got; i++) malloc_zone_free(z, res[i]);
	}
	printf("%s batch none: %u\n", tag, malloc_zone_batch_malloc(z, 24, res, 0));
	printf("%s batch huge: %u\n", tag, malloc_zone_batch_malloc(z, (size_t)-1, res, 2));

	/* the blocks of the zone are its own: from_ptr and the size slot see them */
	void *b = malloc_zone_malloc(z, 40), *big = malloc_zone_malloc(z, 300000), *al = malloc_zone_memalign(z, 4096, 10);
	printf("%s own: %d %d %d slot=%d\n", tag, malloc_zone_from_ptr(b) != 0, malloc_zone_from_ptr(big) != 0, malloc_zone_from_ptr(al) != 0,
	       z->size(z, b) == malloc_size(b));
	malloc_zone_free(z, b);
	malloc_zone_free(z, big);
	malloc_zone_free(z, al);
}

/* a zone built by the caller (as CFAllocator does): the entry points must call through its slots */
static int zc_calls[4];
static void *zc_malloc(malloc_zone_t *z, size_t n) { (void)z; zc_calls[0]++; return malloc(n); }
static void *zc_calloc(malloc_zone_t *z, size_t n, size_t m) { (void)z; zc_calls[1]++; return calloc(n, m); }
static void zc_free(malloc_zone_t *z, void *p) { (void)z; zc_calls[2]++; free(p); }
static void *zc_realloc(malloc_zone_t *z, void *p, size_t n) { (void)z; zc_calls[3]++; return realloc(p, n); }

static void zc_custom(void)
{
	malloc_zone_t z;
	memset(&z, 0, sizeof z);
	z.malloc = zc_malloc;
	z.calloc = zc_calloc;
	z.free = zc_free;
	z.realloc = zc_realloc;
	void *p = malloc_zone_malloc(&z, 10);
	void *q = malloc_zone_calloc(&z, 2, 8);
	p = malloc_zone_realloc(&z, p, 40);
	malloc_zone_free(&z, p);
	malloc_zone_free(&z, q);
	printf("custom zone: %d %d %d %d\n", zc_calls[0], zc_calls[1], zc_calls[2], zc_calls[3]);
}

/* sixteen threads race the first use of the default zone each must see it fully filled in, and the same one */
#define ZC_THREADS 16
static volatile int zc_go;
static malloc_zone_t *zc_seen[ZC_THREADS];
static int zc_filled[ZC_THREADS];

static int zc_is_filled(malloc_zone_t *z)
{
	return z && z->version == 10 && z->size && z->malloc && z->calloc && z->valloc && z->free && z->realloc && z->destroy && z->zone_name &&
	       z->batch_malloc && z->memalign && z->free_definite_size;
}

static void *zc_race_thread(void *arg)
{
	long i = (long)arg;
	while (!zc_go) { }
	malloc_zone_t *z = malloc_default_zone();
	zc_seen[i] = z;
	zc_filled[i] = zc_is_filled(z);
	return 0;
}

/* from_ptr as the first call into zones must fill the default zone in: its own process (-DZC_FIRST), nothing may have touched a zone before */
static void zc_first(void)
{
	void *b = malloc(40);
	malloc_zone_t *z = malloc_zone_from_ptr(b);
	printf("first from_ptr: nonnull=%d filled=%d same=%d\n", z != 0, zc_is_filled(z), z == malloc_default_zone());
	free(b);
}

/* must run before anything else touches a zone */
static void zc_race(void)
{
	pthread_t t[ZC_THREADS];
	int made = 0, filled = 0, same = 1;
	for (long i = 0; i < ZC_THREADS; i++) made += pthread_create(&t[i], 0, zc_race_thread, (void *)i) == 0;
	zc_go = 1;
	for (int i = 0; i < made; i++) pthread_join(t[i], 0);
	for (int i = 0; i < ZC_THREADS; i++) {
		filled += zc_filled[i];
		same &= zc_seen[i] == zc_seen[0];
	}
	printf("default race: threads=%d filled=%d same=%d\n", made, filled, same);
}

/* Entry-point validation: a counting zone sees only the requests the platform lets through. Bad alignments and sizes of 2^64 - 2^15
 * and up return NULL without calling the slot and leave errno alone; the boundary is the first size the slot does not see. */
static int zc_slot;
static void *zc_cmalloc(malloc_zone_t *z, size_t n) { (void)z; zc_slot++; return malloc(n); }
static void *zc_crealloc(malloc_zone_t *z, void *p, size_t n) { (void)z; zc_slot++; return realloc(p, n); }
static void *zc_cmemalign(malloc_zone_t *z, size_t a, size_t n)
{
	(void)z;
	zc_slot++;
	void *p = 0;
	return posix_memalign(&p, a, n) ? 0 : p;
}

static void zc_validate(void)
{
	malloc_zone_t z;
	memset(&z, 0, sizeof z);
	z.version = 10;
	z.malloc = zc_cmalloc;
	z.realloc = zc_crealloc;
	z.memalign = zc_cmemalign;
	static const size_t aligns[] = { 0, 1, 3, 4, 7, 8, 16, 24, 48, 64 };
	for (unsigned i = 0; i < sizeof aligns / sizeof *aligns; i++) {
		zc_slot = 0;
		*__error() = 0;
		void *p = malloc_zone_memalign(&z, aligns[i], 10);
		printf("validate memalign %zu: slot=%d nonnull=%d errno=%d\n", aligns[i], zc_slot, p != 0, *__error());
		free(p);
	}
	static const size_t huge[] = { (size_t)-1, (size_t)-1 - 15, (size_t)-1 - 0x4000, (size_t)-1 - 0x7fff, (size_t)-1 - 0x8000, (size_t)-1 - 0x8001,
		(size_t)1 << 63, (size_t)1 << 50 };
	for (unsigned i = 0; i < sizeof huge / sizeof *huge; i++) {
		zc_slot = 0;
		*__error() = 0;
		void *p = malloc_zone_malloc(&z, huge[i]);
		int slot_m = zc_slot;
		int err_m = slot_m ? -1 : *__error(); /* errno after a slot's failure is the allocator's business */
		void *q = malloc(8);
		zc_slot = 0;
		*__error() = 0;
		void *r = malloc_zone_realloc(&z, q, huge[i]);
		int slot_r = zc_slot, err_r = slot_r ? -1 : *__error();
		printf("validate %zx: malloc slot=%d null=%d errno=%d; realloc slot=%d null=%d errno=%d\n", huge[i], slot_m, p == 0, err_m, slot_r, r == 0, err_r);
		free(p);
		free(r ? r : q);
	}
	malloc_zone_t *d = malloc_default_zone();
	void *q = malloc(16);
	*__error() = 0;
	void *r = malloc_zone_realloc(d, q, (size_t)-1);
	printf("validate default realloc max: null=%d errno=%d\n", r == 0, *__error());
	*__error() = 0;
	r = malloc_zone_malloc(d, (size_t)-1);
	printf("validate default malloc max: null=%d errno=%d\n", r == 0, *__error());
	free(q);
}

/* from_ptr and the size slot read a header that a concurrent free of a mapped block unmaps: the check and the read must be one step.
 * A thread allocates and frees a block of each kind while the main thread asks about it, barrier-started, 2000 rounds. */
static void *volatile zc_shared;
static volatile int zc_rgo, zc_rdone, zc_rkind;
static void *zc_churn(void *arg)
{
	(void)arg;
	while (!zc_rgo) { }
	for (int i = 0; i < 2000; i++) {
		void *p = zc_rkind ? malloc_zone_memalign(malloc_default_zone(), 4096, 10) : malloc(300000);
		zc_shared = p;
		free(p);
	}
	zc_rdone = 1;
	return 0;
}

static void zc_race_free(void)
{
	malloc_zone_t *d = malloc_default_zone();
	static const char *const what[] = { "from_ptr big", "from_ptr aligned", "size big", "size aligned" };
	for (int k = 0; k < 4; k++) {
		pthread_t t;
		zc_rgo = zc_rdone = 0;
		zc_rkind = k & 1;
		zc_shared = malloc(16);
		int made = pthread_create(&t, 0, zc_churn, 0) == 0;
		zc_rgo = 1;
		while (made && !zc_rdone) {
			if (k < 2) malloc_zone_from_ptr(zc_shared);
			else d->size(d, zc_shared);
		}
		if (made) pthread_join(t, 0);
		printf("race free %s: made=%d survived\n", what[k], made);
	}
}

/* slots a caller left NULL or a version too old to have them: the entry points return NULL / 0 instead of calling through */
static void *zc_memalign(malloc_zone_t *z, size_t a, size_t n) { (void)z; (void)a; return malloc(n); }

static void zc_null_slots(void)
{
	malloc_zone_t z;
	void *res[3];
	memset(&z, 0, sizeof z);
	z.version = 6;
	z.malloc = zc_malloc;
	printf("null slots v6: memalign=%d batch=%u\n", malloc_zone_memalign(&z, 16, 10) == 0, malloc_zone_batch_malloc(&z, 10, res, 3));
	z.memalign = zc_memalign;
	void *p = malloc_zone_memalign(&z, 16, 10);
	printf("memalign slot v6: %d\n", p != 0);
	free(p);
	z.version = 5;
	p = malloc_zone_memalign(&z, 16, 10);
	printf("memalign slot v5: %d\n", p != 0);
	free(p);
	z.version = 4;
	printf("memalign slot v4: %d\n", malloc_zone_memalign(&z, 16, 10) == 0);
}

/* from_ptr must not fault or be fooled near unmapped pages: a fake header (the heap's state word) sits at the end of the last mapped page */
static void zc_fake_headers(void)
{
	size_t pg = 16384;
	unsigned char *base = mmap(0, 2 * pg, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	munmap(base + pg, pg);
	unsigned char *end = base + pg;
	unsigned long magic = 0x5553454455534544ul;
	memcpy(end - 15, &magic, 8);
	printf("from_ptr pages: misaligned=%d at_end=%d beyond=%d page8=%d\n", malloc_zone_from_ptr(end - 7) != 0, malloc_zone_from_ptr(end) != 0,
	       malloc_zone_from_ptr(end + 16) != 0, malloc_zone_from_ptr(base + 8) != 0);
	munmap(base, pg);
}

/* pointers whose 16 bytes before them are unreadable or not a path: after a PROT_NONE page, after an unmapped page, in page zero, and in a buffer of
 * non-NUL bytes that ends at an unmapped page. Every answer is 0, and nothing may fault, also when libSystem remaps paths (launch --vchroot). */
static void zc_wild_pointers(void)
{
	size_t pg = 4 * 4096; /* the macOS arm64 page */
	unsigned char *b = mmap(0, 4 * pg, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	memset(b, 'A', 4 * pg);
	mprotect(b + pg, pg, PROT_NONE); /* page 1 */
	munmap(b + 3 * pg, pg);          /* page 3 */
	unsigned char *none = b + pg + 32, *after_none = b + 2 * pg + 16, *unterminated = b + 2 * pg + 64, *after_unmapped = b + 3 * pg + 16;
	printf("wild from_ptr: none=%d after_none=%d unterminated=%d after_unmapped=%d zero=%d\n", malloc_zone_from_ptr(none) != 0,
	       malloc_zone_from_ptr(after_none) != 0, malloc_zone_from_ptr(unterminated) != 0, malloc_zone_from_ptr(after_unmapped) != 0,
	       malloc_zone_from_ptr((void *)0x20) != 0);
	printf("wild size: none=%zu after_none=%zu unterminated=%zu after_unmapped=%zu zero=%zu\n", malloc_size(none), malloc_size(after_none),
	       malloc_size(unterminated), malloc_size(after_unmapped), malloc_size((void *)0x20));
	munmap(b, 3 * pg);
}

static void zc_cases(void)
{
	malloc_zone_t *d = malloc_default_zone();
	printf("default: stable=%d name=%s version=%u\n", d == malloc_default_zone(), d->zone_name, d->version);
	printf("default slots: %d %d %d %d %d %d %d %d\n", d->size != 0, d->malloc != 0, d->calloc != 0, d->valloc != 0, d->free != 0,
	       d->realloc != 0, d->memalign != 0, d->destroy != 0);
	zc_zone("dz", d);
	void *vp = d->valloc(d, 10);
	printf("valloc slot: aligned=%d\n", vp && ((size_t)vp & 16383) == 0);
	free(vp);
	zc_custom();
	zc_validate();
	zc_race_free();

	/* from_ptr: our blocks belong to the default zone, nothing else belongs to any zone */
	int local = 0;
	void *h = malloc(40), *hb = malloc(300000), *hc = calloc(3, 9), *hv = valloc(20), *ha = malloc_zone_memalign(d, 1024, 5), *hr = realloc(malloc(8), 90);
	printf("from_ptr heap: %d %d %d %d %d %d\n", malloc_zone_from_ptr(h) == d, malloc_zone_from_ptr(hb) == d, malloc_zone_from_ptr(hc) == d,
	       malloc_zone_from_ptr(hv) == d, malloc_zone_from_ptr(ha) == d, malloc_zone_from_ptr(hr) == d);
	printf("from_ptr other: stack=%d static=%d lit=%d text=%d null=%d low=%d page=%d\n", malloc_zone_from_ptr(&local) != 0,
	       malloc_zone_from_ptr(&zc_static) != 0, malloc_zone_from_ptr(zc_lit) != 0, malloc_zone_from_ptr((void *)zc_cases) != 0,
	       malloc_zone_from_ptr(0) != 0, malloc_zone_from_ptr((void *)16) != 0, malloc_zone_from_ptr((void *)0x1000) != 0);
	printf("from_ptr odd: misaligned=%d interior=%d huge=%d\n", malloc_zone_from_ptr((char *)h + 1) != 0, malloc_zone_from_ptr((char *)h + 16) != 0,
	       malloc_zone_from_ptr((void *)-16) != 0);
	*__error() = 77;
	malloc_zone_from_ptr(&local);
	malloc_zone_from_ptr(h);
	printf("from_ptr errno: %d\n", *__error());
	{
		size_t mmlen = 1; /* rounded up to a page by mmap and munmap */
		void *mm = mmap(0, mmlen, 3, 0x1002, -1, 0); /* memory malloc did not hand out: stands in for another allocator's block */
		printf("malloc_size other: stack=%zu static=%zu lit=%zu text=%zu null=%zu low=%zu mmap=%zu mmap+16=%zu\n", malloc_size(&local),
		       malloc_size(&zc_static), malloc_size(zc_lit), malloc_size((void *)zc_cases), malloc_size(0), malloc_size((void *)16),
		       malloc_size(mm), malloc_size((char *)mm + 16));
		printf("malloc_size odd: misaligned=%zu interior16=%zu interior1=%zu huge=%zu\n", malloc_size((char *)h + 1),
		       malloc_size((char *)h + 16), malloc_size((char *)h + 1), malloc_size((void *)-16));
		munmap(mm, mmlen);
	}
	printf("size slot: heap=%d foreign=%zu null=%zu\n", d->size(d, h) == malloc_size(h), d->size(d, &local), d->size(d, 0));
	free(h);
	free(hb);
	free(hc);
	free(hv);
	free(ha);
	free(hr);
	void *f = malloc(40);
	free(f);
	printf("from_ptr freed: %d\n", malloc_zone_from_ptr(f) != 0);

	zc_null_slots();
	zc_fake_headers();
	zc_wild_pointers();

	/* good_size is what malloc hands out up to 128 KiB */
	static const size_t gs[] = { 0, 1, 15, 16, 17, 32, 33, 100, 112, 113, 127, 128, 129, 160, 161, 1000, 1024, 1025, 4096, 4097, 5000, 16384, 16385,
		65537, 100000, 114688, 114689, 131072, 131073, 147457, 200000, 262144, 262145, 500000, 1000000, 1 << 24, (1 << 24) + 1 };
	for (unsigned i = 0; i < sizeof gs / sizeof *gs; i++) {
		size_t g = malloc_good_size(gs[i]);
		void *p = malloc(gs[i]);
		printf("good %zu: %zu %d\n", gs[i], g, gs[i] <= 131072 ? malloc_size(p) == g : malloc_size(p) >= gs[i]);
		free(p);
	}
	/* above 128 KiB the block holds 16 bytes less than good_size when n is within a page of the last one; a request of good_size always fits */
	static const size_t gr[] = { 131073, 140000, 147440, 147441, 147456, 147457, 163840, 163841, 300000 };
	for (unsigned i = 0; i < sizeof gr / sizeof *gr; i++) {
		size_t g = malloc_good_size(gr[i]);
		void *p = malloc(g);
		printf("good fit %zu: %zu %d\n", gr[i], g, malloc_size(p) >= g);
		free(p);
	}
	printf("good max: %zu %zu %zu\n", malloc_good_size((size_t)-1), malloc_good_size((size_t)-16384), malloc_good_size(((size_t)1 << 62) + 1));
}

#endif
