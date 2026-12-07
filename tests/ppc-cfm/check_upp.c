/* SPDX-License-Identifier: GPL-3.0-only */
/* The reverse thunks of LaunchCFMApp (cfm_upp.c) against a fake host: the six words, checked against the
   toolchain's assembler (GUESS U1), one thunk per vector, NULL, the pool, the cache flush and creation from several
   threads (GUESS U2).
   Exits 77 (ctest SKIP_RETURN_CODE) if every check passed but the assembler was not found. */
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

/* ---- the assembler, the oracle ---- */

static const uint32_t oracle_vectors[] = { 0x30001234u, 0x80012345u, 0x0000ABCDu, 0xFFFF8000u, 0x00010000u, 0x7FFF0008u };
enum { ORACLE_N = sizeof oracle_vectors / sizeof oracle_vectors[0] };

/* The assembler of the ppc toolchain: $DARLING_PPC_TOOLCHAIN/bin/powerpc-apple-darwin8-as, else the one on PATH */
static const char *find_as(char *buf, size_t cap)
{
	const char *tc = getenv("DARLING_PPC_TOOLCHAIN");

	if (tc != NULL && *tc != 0) {
		snprintf(buf, cap, "%s/bin/powerpc-apple-darwin8-as", tc);
		return access(buf, X_OK) == 0 ? buf : NULL;
	}
	return "powerpc-apple-darwin8-as";
}

/* The bytes of the __text section of a 32-bit big-endian Mach-O object: its section table is the only part read */
static int text_of(const uint8_t *o, size_t len, const uint8_t **text, uint32_t *size)
{
	uint32_t ncmds, off = 28, c;

	if (len < 28 || be32(o) != 0xFEEDFACEu)
		return 0;
	ncmds = be32(o + 16);
	for (c = 0; c < ncmds && off + 8 <= len; c++) {
		uint32_t cmd = be32(o + off), cmdsize = be32(o + off + 4), n, s;

		if (cmd == 1 && off + 56 <= len) {  /* LC_SEGMENT */
			n = be32(o + off + 48);
			for (s = 0; s < n && off + 56 + (s + 1) * 68 <= len; s++) {
				const uint8_t *sec = o + off + 56 + s * 68;

				if (strncmp((const char *)sec, "__text", 16) == 0 && be32(sec + 40) + (size_t)be32(sec + 36) <= len) {
					*text = o + be32(sec + 40);
					*size = be32(sec + 36);
					return 1;
				}
			}
		}
		if (cmdsize < 8)
			return 0;
		off += cmdsize;
	}
	return 0;
}

/* Assembles the thunk text of every oracle vector; 1 and the bytes in out (ORACLE_N * 24) on success, 0 if there is
   no assembler, -1 if it failed */
static int assemble(uint8_t *out)
{
	char as[PATH_MAX], dir[PATH_MAX], src[PATH_MAX + 8], obj[PATH_MAX + 8];
	uint8_t object[4096];
	const uint8_t *text;
	uint32_t size;
	FILE *f;
	size_t n, i;
	pid_t pid;
	int status = 0, rc = -1;
	const char *tmp = getenv("TMPDIR");
	char *argv[5];

	if (snprintf(dir, sizeof dir, "%s/cfm_upp_XXXXXX", tmp != NULL && *tmp != 0 ? tmp : "/tmp") >= (int)sizeof dir
		|| mkdtemp(dir) == NULL)
		return -1;
	snprintf(src, sizeof src, "%s/t.s", dir);
	snprintf(obj, sizeof obj, "%s/t.o", dir);
	f = fopen(src, "w");
	if (f == NULL)
		goto out;
	fputs("\t.text\n", f);
	for (i = 0; i < ORACLE_N; i++)
		fprintf(f, "\tlis r12,hi16(0x%08x)\n\tori r12,r12,lo16(0x%08x)\n\tlwz r0,0(r12)\n\tlwz r2,4(r12)\n\tmtctr r0\n\tbctr\n",
			oracle_vectors[i], oracle_vectors[i]);
	if (fclose(f) != 0)
		goto out;
	argv[0] = (char *)(uintptr_t)find_as(as, sizeof as);
	if (argv[0] == NULL) {
		rc = 0;
		goto out;
	}
	argv[1] = "-o"; argv[2] = obj; argv[3] = src; argv[4] = NULL;
	if (posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ) != 0) {
		rc = 0;  /* not on PATH */
		goto out;
	}
	if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
		goto out;
	f = fopen(obj, "rb");
	if (f == NULL)
		goto out;
	n = fread(object, 1, sizeof object, f);
	fclose(f);
	if (text_of(object, n, &text, &size) && size == ORACLE_N * CFM_THUNK_SIZE) {
		memcpy(out, text, size);
		rc = 1;
	}
out:
	unlink(src);
	unlink(obj);
	rmdir(dir);
	return rc;
}

static int skipped;

static void test_oracle(void)
{
	uint8_t asm_bytes[ORACLE_N * CFM_THUNK_SIZE];
	struct fake f;
	struct cfm_host h;
	struct cfm_upp u;
	unsigned i;
	int got = assemble(asm_bytes);

	if (got == 0) {
		printf("SKIP: no powerpc-apple-darwin8-as (set DARLING_PPC_TOOLCHAIN to the toolchain directory); thunk words not checked against the assembler\n");
		skipped = 1;
		return;
	}
	CHECK("the assembler ran and produced six thunks", got == 1);
	if (got != 1)
		return;
	memset(&f, 0, sizeof f);
	memset(arena, 0, sizeof arena);
	h = host_of(&f);
	CHECK("init", cfm_upp_init(&u, &h));
	for (i = 0; i < ORACLE_N; i++) {
		uint32_t thunk = 0;

		CHECK("thunk made", cfm_upp_thunk(&u, oracle_vectors[i], &thunk) && thunk != 0);
		CHECK("the guest bytes are what as produced", thunk != 0
			&& memcmp(at(thunk), asm_bytes + i * CFM_THUNK_SIZE, CFM_THUNK_SIZE) == 0);
	}
	cfm_upp_destroy(&u);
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

static void test_many(void)
{
	enum { N = 1000 };
	static uint32_t thunks[N];
	struct fake f;
	struct cfm_host h;
	struct cfm_upp u;
	unsigned i, j, distinct = 1, same = 0, words_ok = 1, in_pages = 1;

	memset(&f, 0, sizeof f);
	memset(arena, 0, sizeof arena);
	h = host_of(&f);
	CHECK("init", cfm_upp_init(&u, &h));
	for (i = 0; i < N; i++) {
		uint32_t v = 0x30000000u + 8 * i;

		if (!cfm_upp_thunk(&u, v, &thunks[i]))
			distinct = 0;
		else if (!same_words(thunks[i], v))
			words_ok = 0;
		else if (thunks[i] < GUEST_BASE || thunks[i] + CFM_THUNK_SIZE > GUEST_BASE + f.pages_mapped * CFM_PAGE_SIZE
			|| thunks[i] / CFM_PAGE_SIZE != (thunks[i] + CFM_THUNK_SIZE - 1) / CFM_PAGE_SIZE)
			in_pages = 0;
	}
	CHECK("1000 vectors made", distinct);
	for (i = 0; i < N; i += 7)
		for (j = i + 1; j < N; j++)
			if (thunks[i] == thunks[j])
				distinct = 0;
	CHECK("their thunks are distinct", distinct);
	CHECK("every thunk holds its own vector's words", words_ok);
	CHECK("no thunk straddles a page, none outside the mapped pages", in_pages);
	CHECK("more than one page was needed and used", f.pages_mapped >= 5 && f.pages_mapped <= 7);
	CHECK("a flush per thunk", f.flushes == N);
	for (i = 0; i < N; i++) {
		uint32_t again = 0;

		same += cfm_upp_thunk(&u, 0x30000000u + 8 * i, &again) && again == thunks[i];
	}
	CHECK("asking again gives the same thunks and flushes nothing", same == N && f.flushes == N);
	cfm_upp_destroy(&u);
}

static void test_host_failure(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_upp u;
	uint32_t t = 0xDEADBEEFu, again = 0;

	memset(&f, 0, sizeof f);
	memset(arena, 0, sizeof arena);
	h = host_of(&f);
	CHECK("init", cfm_upp_init(&u, &h));
	f.fail_map = 1;
	CHECK("no memory: failure", !cfm_upp_thunk(&u, 0x30001000u, &t));
	CHECK("no memory: nothing cached, nothing flushed", u.count == 0 && f.flushes == 0);
	f.fail_map = 0;
	f.fail_protect = 1;
	CHECK("protect fails: failure", !cfm_upp_thunk(&u, 0x30001000u, &t));
	CHECK("protect fails: nothing cached, nothing flushed", u.count == 0 && f.flushes == 0);
	f.fail_protect = 0;
	CHECK("the host recovers", cfm_upp_thunk(&u, 0x30001000u, &t) && t != 0 && same_words(t, 0x30001000u));
	CHECK("and the vector is cached once", cfm_upp_thunk(&u, 0x30001000u, &again) && again == t && u.count == 1);
	CHECK("the page that protect failed on is not the one in use", f.prot_of_page[0] == 0
		&& f.prot_of_page[1] == (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC) && t >= GUEST_BASE + CFM_PAGE_SIZE);
	cfm_upp_destroy(&u);
}

/* a page that is full and a host that cannot give another: the thunks already made must stay as they are */
static void test_full_page_failure(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_upp u;
	uint32_t t = 0, per_page = CFM_PAGE_SIZE / CFM_THUNK_SIZE, i, first = 0, again = 0;

	memset(&f, 0, sizeof f);
	memset(arena, 0, sizeof arena);
	h = host_of(&f);
	CHECK("init", cfm_upp_init(&u, &h));
	for (i = 0; i < per_page; i++)
		cfm_upp_thunk(&u, 0x30003000u + 8 * i, i == 0 ? &first : &t);
	f.fail_map = 1;
	CHECK("the page is full and map fails: failure", !cfm_upp_thunk(&u, 0x30004000u, &t));
	CHECK("nothing was cached for it", u.count == per_page);
	CHECK("the thunks already made are untouched", same_words(first, 0x30003000u)
		&& cfm_upp_thunk(&u, 0x30003000u, &again) && again == first);
	f.fail_map = 0;
	f.fail_protect = 1;
	CHECK("the page is full and protect fails: failure", !cfm_upp_thunk(&u, 0x30004000u, &t));
	CHECK("the thunks already made are still untouched", same_words(first, 0x30003000u) && u.count == per_page);
	f.fail_protect = 0;
	CHECK("recovery lands on a fresh page", cfm_upp_thunk(&u, 0x30004000u, &t) && t >= GUEST_BASE + 2 * CFM_PAGE_SIZE
		&& same_words(t, 0x30004000u) && same_words(first, 0x30003000u));
	cfm_upp_destroy(&u);
}

/* ---- threads ---- */

static struct { struct cfm_upp *u; uint32_t results[THREADS][SHARED_VECTORS]; atomic_int go; int failed[THREADS]; } shared;

static void *worker(void *arg)
{
	size_t me = (size_t)(uintptr_t)arg;
	unsigned i;

	while (!atomic_load(&shared.go))
		sched_yield();
	for (i = 0; i < SHARED_VECTORS; i++) {  /* every thread asks for every vector, from a different start */
		unsigned v = (i + 13 * (unsigned)me) % SHARED_VECTORS;

		if (!cfm_upp_thunk(shared.u, 0x30002000u + 8 * v, &shared.results[me][v]))
			shared.failed[me] = 1;
	}
	return NULL;
}

static void test_threads(void)
{
	struct fake f;
	struct cfm_host h;
	struct cfm_upp u;
	pthread_t t[THREADS];
	unsigned i, v, agree = 1, failed = 0;

	memset(&f, 0, sizeof f);
	memset(arena, 0, sizeof arena);
	memset(&shared, 0, sizeof shared);
	h = host_of(&f);
	CHECK("init", cfm_upp_init(&u, &h));
	shared.u = &u;
	for (i = 0; i < THREADS; i++)
		pthread_create(&t[i], NULL, worker, (void *)(uintptr_t)i);
	atomic_store(&shared.go, 1);
	for (i = 0; i < THREADS; i++)
		pthread_join(t[i], NULL);
	for (i = 0; i < THREADS; i++)
		failed |= shared.failed[i];
	for (v = 0; v < SHARED_VECTORS; v++)
		for (i = 1; i < THREADS; i++)
			agree &= shared.results[i][v] == shared.results[0][v];
	CHECK("no thread failed", !failed);
	CHECK("threads creating the same vectors got one thunk each", agree);
	CHECK("one thunk and one flush per vector", u.count == SHARED_VECTORS && f.flushes == SHARED_VECTORS);
	CHECK("the host was never entered by two threads at once", !f.overlap);
	for (v = 0; v < SHARED_VECTORS; v++)
		CHECK("a thunk holds its vector's words", same_words(shared.results[0][v], 0x30002000u + 8 * v));
	cfm_upp_destroy(&u);
}

int main(void)
{
	test_words();
	test_oracle();
	test_identity_and_pool();
	test_init();
	test_null();
	test_many();
	test_host_failure();
	test_full_page_failure();
	test_threads();
	printf("%d checks, %d failed\n", checks, failures);
	if (failures)
		return 1;
	return skipped ? 77 : 0;
}
