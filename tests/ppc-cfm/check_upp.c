/* SPDX-License-Identifier: GPL-3.0-only */
/* The reverse thunks of LaunchCFMApp (cfm_upp.c) against a fake host: the six words,
   one thunk per vector, NULL, the pool and the cache flush (GUESS U2). */
#define _POSIX_C_SOURCE 200809L
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "cfm_test.h"
#include "cfm_upp.h"

extern char **environ;

enum { ARENA_PAGES = 16, FLUSH_MAX = 4096, THREADS = 8, SHARED_VECTORS = 100 };

static uint8_t arena[ARENA_PAGES * CFM_PAGE_SIZE] __attribute__((aligned(CFM_PAGE_SIZE)));

struct fake {
	unsigned pages_mapped, protects, flushes;
	int fail_map, fail_protect;
	unsigned prot_of_page[ARENA_PAGES];
	struct { uint32_t address, length; int written; } flush[FLUSH_MAX];
	atomic_int in_host;  /* host calls running at once: the lock must keep it at 1 */
	int overlap;
};

/* a guest address is the offset into the arena plus a base that is no host address */
#define GUEST_BASE 0x30000000u

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint8_t *at(uint32_t guest)
{
	return arena + (guest - GUEST_BASE);
}

static void enter(struct fake *f)
{
	if (atomic_fetch_add(&f->in_host, 1) != 0)
		f->overlap = 1;
	sched_yield();
}

static void leave(struct fake *f)
{
	atomic_fetch_sub(&f->in_host, 1);
}

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct fake *f = ctx;
	int ok = !f->fail_map && length == CFM_PAGE_SIZE && f->pages_mapped < ARENA_PAGES;

	enter(f);
	if (ok) {
		*host = arena + f->pages_mapped * CFM_PAGE_SIZE;
		*address = GUEST_BASE + f->pages_mapped * CFM_PAGE_SIZE;
		f->pages_mapped++;
	}
	leave(f);
	return ok;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	struct fake *f = ctx;
	size_t page = (size_t)(host - arena) / CFM_PAGE_SIZE;

	enter(f);
	f->protects++;
	if (!f->fail_protect && length == CFM_PAGE_SIZE)
		f->prot_of_page[page] = prot;
	leave(f);
	return !f->fail_protect && length == CFM_PAGE_SIZE;
}

/* The bytes must already be there when the guest is told to run them: a flush before the store flushes nothing */
static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	struct fake *f = ctx;
	unsigned k = f->flushes++;

	enter(f);
	if (k < FLUSH_MAX) {
		f->flush[k].address = address;
		f->flush[k].length = length;
		f->flush[k].written = length == CFM_THUNK_SIZE && be32(at(address)) >> 16 == 0x3D80
			&& be32(at(address + 20)) == 0x4E800420u;  /* the first and last word of a thunk */
	}
	leave(f);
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

static uint32_t be32_at(uint32_t guest, unsigned word)
{
	return be32(at(guest) + 4 * word);
}

/* What the words must be, from the instruction formats: D form lis (addis rD,0,hi) and ori, lwz, XFX mtctr, XL bctr */
static void hand_words(uint32_t tvect, uint32_t w[6])
{
	w[0] = 0x3D800000u + (tvect >> 16);
	w[1] = 0x618C0000u + (tvect & 0xFFFFu);
	w[2] = 0x800C0000u;
	w[3] = 0x804C0004u;
	w[4] = 0x7C0903A6u;
	w[5] = 0x4E800420u;
}

static int same_words(uint32_t guest, uint32_t tvect)
{
	uint32_t w[6];
	unsigned i;

	hand_words(tvect, w);
	for (i = 0; i < 6; i++)
		if (be32_at(guest, i) != w[i])
			return 0;
	return 1;
}

/* ---- the thunk ---- */

static void test_words(void)
{
	static const uint32_t vectors[] = { 0x30001234u, 0x80012345u, 0xFFFF8000u, 0x00000008u };
	unsigned i;

	for (i = 0; i < sizeof vectors / sizeof vectors[0]; i++) {
		uint32_t w[6], h[6];

		cfm_thunk_words(vectors[i], w);
		hand_words(vectors[i], h);
		CHECK("cfm_thunk_words equals the hand encoding", memcmp(w, h, sizeof w) == 0);
	}
}

static void test_identity_and_pool(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_upp u;
	uint32_t a = 0, b = 0, a2 = 0;

	memset(&f, 0, sizeof f);
	memset(arena, 0, sizeof arena);
	h = host_of(&f);
	CHECK("init", cfm_upp_init(&u, &h));
	CHECK("first thunk", cfm_upp_thunk(&u, 0x30001000u, &a) && a != 0);
	CHECK("second vector, another thunk", cfm_upp_thunk(&u, 0x30001008u, &b) && b != 0 && b != a);
	CHECK("the same vector gives the same thunk", cfm_upp_thunk(&u, 0x30001000u, &a2) && a2 == a);
	CHECK("a thunk is word aligned", a % 4 == 0 && b % 4 == 0);
	CHECK("the thunk holds the words of its vector", same_words(a, 0x30001000u) && same_words(b, 0x30001008u));
	CHECK("one page, made readable, writable and executable", f.pages_mapped == 1 && f.protects == 1
		&& f.prot_of_page[0] == (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC));
	CHECK("a flush for each new thunk, over exactly its bytes", f.flushes == 2 && f.flush[0].address == a
		&& f.flush[0].length == CFM_THUNK_SIZE && f.flush[1].address == b && f.flush[1].length == CFM_THUNK_SIZE);
	CHECK("each flush came after the bytes were stored", f.flush[0].written && f.flush[1].written);
	cfm_upp_destroy(&u);
}

static void test_init(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_upp u;

	memset(&f, 0, sizeof f);
	h = host_of(&f);
	h.flush = NULL;
	CHECK("a host without flush is refused: code is written at run time", !cfm_upp_init(&u, &h));
}

static void test_null(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_upp u;
	uint32_t t = 0xDEADBEEFu;

	memset(&f, 0, sizeof f);
	h = host_of(&f);
	CHECK("init", cfm_upp_init(&u, &h));
	CHECK("NULL gives success", cfm_upp_thunk(&u, 0, &t));
	CHECK("NULL gives NULL", t == 0);
	CHECK("NULL touches neither memory nor cache", f.pages_mapped == 0 && f.flushes == 0 && u.count == 0);
	cfm_upp_destroy(&u);
}

int main(void)
{
	test_words();
	test_identity_and_pool();
	test_init();
	test_null();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
