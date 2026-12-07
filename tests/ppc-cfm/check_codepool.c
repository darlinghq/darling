/* SPDX-License-Identifier: GPL-3.0-only */
/* The code pool of LaunchCFMApp (cfm_codepool.c) against a fake host: words stored big endian and flushed once stored, pieces of
   different sizes sharing a page, a fresh page when one does not fit, and the host's refusals. */
#include "cfm_codepool.h"
#include "cfm_test.h"

enum { PAGES = 4, GUEST_BASE = 0x30000000 };

static uint8_t arena[PAGES * CFM_PAGE_SIZE];

struct fake {
	unsigned mapped, protects, flushes;
	int fail_map, fail_protect;
	uint32_t flush_address, flush_length;
	uint32_t first_word;
};

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;

	if (f->fail_map || length != CFM_PAGE_SIZE || f->mapped == PAGES)
		return 0;
	*host = arena + f->mapped * CFM_PAGE_SIZE;
	*address = GUEST_BASE + f->mapped++ * CFM_PAGE_SIZE;
	return 1;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	struct fake *f = ctx;

	(void)host; (void)length;
	f->protects++;
	return !f->fail_protect && prot == (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC);
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;
	const uint8_t *p = arena + (address - GUEST_BASE);

	f->flushes++;
	f->flush_address = address;
	f->flush_length = length;
	f->first_word = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static struct cfm_host host_of(struct fake *f)
{
	struct cfm_host h;

	memset(&h, 0, sizeof h);
	h.ctx = f;
	h.map = fake_map;
	h.protect = fake_protect;
	h.flush = fake_flush;
	return h;
}

int main(void)
{
	static const uint32_t a[3] = { 0x11223344, 0x55667788, 0x99AABBCC }, b[2] = { 0xDEADBEEF, 0x0BADF00D };
	static uint32_t big[CFM_PAGE_SIZE / 4 + 1];
	struct fake f = { 0 };
	struct cfm_host h = host_of(&f);
	struct cfm_codepool p;
	uint32_t at = 0, at2 = 0, at3 = 0;
	unsigned i;

	memset(arena, 0, sizeof arena);
	cfm_codepool_init(&p, &h);
	CHECK("a first piece", cfm_codepool_put(&p, a, 3, &at));
	CHECK("is at the start of a mapped page, which was made executable", at == GUEST_BASE && f.mapped == 1 && f.protects == 1);
	CHECK("its words are big endian", memcmp(arena, "\x11\x22\x33\x44\x55\x66\x77\x88\x99\xAA\xBB\xCC", 12) == 0);
	CHECK("flushed once, whole, and after the store", f.flushes == 1 && f.flush_address == at && f.flush_length == 12
		&& f.first_word == a[0]);
	CHECK("a second piece of another size follows it", cfm_codepool_put(&p, b, 2, &at2) && at2 == at + 12 && f.mapped == 1);
	CHECK("flushed over its own range", f.flushes == 2 && f.flush_address == at2 && f.flush_length == 8 && f.first_word == b[0]);

	/* fill the page exactly, then one word more goes to a new page */
	for (i = 0; i < CFM_PAGE_SIZE / 4; i++)
		big[i] = 0x01010101u * (i & 0xFF);
	CHECK("a piece that fills the rest of the page", cfm_codepool_put(&p, big, (CFM_PAGE_SIZE - 20) / 4, &at3)
		&& at3 == at2 + 8 && f.mapped == 1);
	CHECK("one that does not fit goes to a new page", cfm_codepool_put(&p, a, 1, &at3) && at3 == GUEST_BASE + CFM_PAGE_SIZE
		&& f.mapped == 2 && f.protects == 2);

	CHECK("a piece longer than a page is refused", !cfm_codepool_put(&p, big, CFM_PAGE_SIZE / 4 + 1, &at3));
	CHECK("so is one whose size in bytes would wrap", !cfm_codepool_put(&p, big, 0x40000001u, &at3));
	CHECK("and an empty one", !cfm_codepool_put(&p, big, 0, &at3) && f.mapped == 2);
	f.fail_map = 1;
	CHECK("no memory: refused, nothing changed", !cfm_codepool_put(&p, big, CFM_PAGE_SIZE / 4, &at3) && f.mapped == 2);
	f.fail_map = 0;
	f.fail_protect = 1;
	CHECK("a page that cannot be made executable is refused", !cfm_codepool_put(&p, big, CFM_PAGE_SIZE / 4, &at3));
	f.fail_protect = 0;
	CHECK("and the pool goes on in the page it had", cfm_codepool_put(&p, b, 2, &at3)
		&& at3 == GUEST_BASE + CFM_PAGE_SIZE + 4);
	{
		struct fake f2 = { 0 };
		struct cfm_host h2 = host_of(&f2);
		struct cfm_codepool p2;

		cfm_codepool_init(&p2, &h2);
		CHECK("a piece of exactly one page fits, and is flushed whole", cfm_codepool_put(&p2, big, CFM_PAGE_SIZE / 4, &at3)
			&& at3 == GUEST_BASE && f2.flush_length == CFM_PAGE_SIZE);
	}
	h.flush = NULL;
	CHECK("a host without flush is refused", !cfm_codepool_put(&p, b, 2, &at3));
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
