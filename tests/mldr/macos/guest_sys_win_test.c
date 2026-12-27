/* SPDX-License-Identifier: GPL-3.0-only */
/* guest_sys over a fake gmem: who owns which range after map, unmap, MAP_FIXED and vm_allocate, including the failure
 * paths, and in what order the invalidate hook runs against ownership. The fake is compiled in as gmem_map and
 * gmem_unmap (-Dgmem_map=... see guest_sys_win.sh), so this runs on any host arch and needs no real window. */
#include "guest_sys.h"
#include "gmem.h"
#include "winalloc.h"

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

static int g_fail;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

#define LO 0x300000000ULL
#define HI 0x800000000ULL
#define NPAGES (HI / GMEM_PAGE)
static uint8_t mapped[NPAGES];

/* unmap_mode: 0 works, 1 refuses with nothing changed (GMEM_EINVAL), 2 unmaps and then reports a host error */
static int fail_map, unmap_mode;
/* gmem's own lock: the real one is a leaf under win_lock, so the fakes take it too */
static pthread_mutex_t gmem_mu = PTHREAD_MUTEX_INITIALIZER;

long gmem_map(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off)
{
	(void)prot; (void)flags; (void)fd; (void)off;
	uint64_t p = addr / GMEM_PAGE;
	long ret = (long)addr; /* like gmem_map: the address */
	pthread_mutex_lock(&gmem_mu);
	if (fail_map) ret = GMEM_ENOMEM;
	for (uint64_t i = 0; ret >= 0 && i < len / GMEM_PAGE; i++)
		if (mapped[p + i]) ret = GMEM_EEXIST;
	for (uint64_t i = 0; ret >= 0 && i < len / GMEM_PAGE; i++) mapped[p + i] = 1;
	pthread_mutex_unlock(&gmem_mu);
	return ret;
}

long gmem_unmap(uint64_t addr, uint64_t len)
{
	if (unmap_mode == 1) return GMEM_EINVAL;
	pthread_mutex_lock(&gmem_mu);
	for (uint64_t i = 0; i < len / GMEM_PAGE; i++) mapped[addr / GMEM_PAGE + i] = 0;
	pthread_mutex_unlock(&gmem_mu);
	return unmap_mode == 2 ? -5 : 0;
}

long gmem_check(uint64_t addr, uint64_t len, unsigned access) { (void)addr; (void)len; (void)access; return 0; }
long gmem_pin(uint64_t addr, uint64_t len, unsigned access) { (void)addr; (void)len; (void)access; return 0; }
void gmem_unpin(uint64_t addr, uint64_t len) { (void)addr; (void)len; }

static struct guest_sys gs;
static void on_alarm(int sig)
{
	static const char m[] = "FAIL: the invalidate hook blocked: it was called with win_lock held\n";
	(void)sig;
	(void)!write(2, m, sizeof m - 1);
	_exit(3);
}

/* hook_action runs at the end of the next hook, outside win_lock like the hook itself: another thread's call in the
 * window between the unmap and the final free */
static void (*hook_action)(uint64_t addr, uint64_t len);
static struct { int n; uint64_t addr, len; uint32_t owner; int mapped; } hook_rec;
static void hook(uint64_t addr, uint64_t len)
{
	hook_rec.n++;
	hook_rec.addr = addr;
	hook_rec.len = len;
	alarm(5); /* win_lock is not recursive: a hook called with it held blocks here */
	win_lock();
	hook_rec.owner = win_owner_at(addr);
	win_unlock();
	alarm(0);
	hook_rec.mapped = mapped[addr / GMEM_PAGE];
	void (*act)(uint64_t, uint64_t) = hook_action;
	hook_action = NULL;
	if (act) act(addr, len);
}

/* Called only by hand mutants of guest_sys.c (guest_sys_win.sh), in the window where they release win_lock between
 * two steps that must be one: it plays the other thread, deterministically. */
static int gap_err;
void test_gap(void)
{
	uint64_t at = 0;
	int err = guest_sys_mmap(&gs, 0, GMEM_PAGE, 3, GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &at);
	if (err) gap_err = err;
}

static uint64_t late_at;
static void late_anywhere(uint64_t addr, uint64_t len)
{
	(void)addr; (void)len;
	int err;
	late_at = 0;
	err = guest_sys_mmap(&gs, 0, GMEM_PAGE, 3, GS_MAP_PRIVATE | GS_MAP_ANON, -1, 0, &late_at);
	if (err) late_at = 0;
}
static void late_fixed_alloc(uint64_t addr, uint64_t len) /* a fixed vm_allocate of the range being unmapped */
{
	uint64_t at = 0;
	(void)guest_sys_vm_alloc(&gs, false, addr, len, 0, &at);
	late_at = at;
}

static void *thread_a(void *arg);
static void *thread_b(void *arg);
static void die_test(const char *fmt, ...) { (void)fmt; abort(); }

static uint32_t owner(uint64_t a) { win_lock(); uint32_t o = win_owner_at(a); win_unlock(); return o; }
static size_t nranges(void) { win_lock(); size_t n = win_nranges(); win_unlock(); return n; }

static const uint64_t ANON = GS_MAP_PRIVATE | GS_MAP_ANON;

/* two guest threads: A fixes single pages one after the other, B takes anywhere pages; B must never be handed a page
 * that is mapped already (that is a fixed map whose reservation came after its map) */
#define TPAGES 20000
static long b_errors;
static void *thread_a(void *arg)
{
	(void)arg;
	for (uint64_t i = 0; i < TPAGES; i++) {
		uint64_t at = 0;
		(void)guest_sys_vm_alloc(&gs, false, LO + i * GMEM_PAGE, GMEM_PAGE, 0, &at); /* EEXIST when B got there first */
	}
	return NULL;
}
static void *thread_b(void *arg)
{
	(void)arg;
	for (int i = 0; i < TPAGES; i++) {
		uint64_t at = 0;
		int err = guest_sys_mmap(&gs, 0, GMEM_PAGE, 3, ANON, -1, 0, &at);
		if (err) __atomic_fetch_add(&b_errors, 1, __ATOMIC_RELAXED);
	}
	return NULL;
}

static uint64_t map1(uint64_t len, int *err)
{
	uint64_t at = 0;
	*err = guest_sys_mmap(&gs, 0, len, 3, ANON, -1, 0, &at);
	return at;
}

static void reset(void)
{
	for (uint64_t i = 0; i < NPAGES; i++) mapped[i] = 0;
	fail_map = unmap_mode = 0;
	hook_rec.n = 0;
	CHECK(guest_sys_win_init(&gs, LO, HI) == 0);
}

int main(void)
{
	signal(SIGALRM, on_alarm);
	gs = (struct guest_sys){ .win = 0, .win_size = HI, .use_gmem = true, .allow_shared_fixed = true, .invalidate = hook, .die_fn = die_test };
	int e;

	/* 40 rounds of 1 GiB: an address that is freed is reused (a bump cursor is out of room at round 21) */
	reset();
	for (int i = 0; i < 40; i++) {
		uint64_t at = map1(1ull << 30, &e);
		CHECK(e == 0 && at == LO);
		if (e) break;
		CHECK(guest_sys_munmap(&gs, at, 1ull << 30) == 0);
		CHECK(owner(at) == 0);
	}

	/* a MAP_FIXED page inside the area is never handed out again */
	reset();
	uint64_t fx = LO + 3 * GMEM_PAGE, at = 0;
	CHECK(guest_sys_mmap(&gs, fx, GMEM_PAGE, 3, ANON | GS_MAP_FIXED, -1, 0, &at) == 0 && at == fx);
	CHECK(owner(fx) == WIN_OWNER_GUEST);
	for (int i = 0; i < 2000; i++) {
		at = map1(GMEM_PAGE, &e);
		CHECK(e == 0 && at != fx);
		if (e) break;
	}

	/* a failed map gives the range back; the table is as it was */
	reset();
	at = map1(GMEM_PAGE, &e);
	size_t before = nranges();
	fail_map = 1;
	map1(4 * GMEM_PAGE, &e);
	CHECK(e == ENOMEM && nranges() == before && owner(at + GMEM_PAGE) == 0);
	CHECK(guest_sys_mmap(&gs, LO + 64 * GMEM_PAGE, GMEM_PAGE, 3, ANON | GS_MAP_FIXED, -1, 0, &at) == ENOMEM);
	CHECK(owner(LO + 64 * GMEM_PAGE) == 0); /* unmapped by the replacement, so free again */
	fail_map = 0;

	/* a refused unmap keeps the range: munmap, vm_free, and the fixed replacement that then fails */
	reset();
	at = map1(2 * GMEM_PAGE, &e);
	unmap_mode = 1;
	CHECK(guest_sys_munmap(&gs, at, 2 * GMEM_PAGE) == EINVAL && owner(at) == WIN_OWNER_GUEST && mapped[at / GMEM_PAGE]);
	CHECK(guest_sys_vm_free(&gs, at, 2 * GMEM_PAGE) == EINVAL && owner(at) == WIN_OWNER_GUEST);
	fail_map = 1;
	CHECK(guest_sys_mmap(&gs, at, GMEM_PAGE, 3, ANON | GS_MAP_FIXED, -1, 0, &(uint64_t){ 0 }) != 0);
	CHECK(owner(at) == WIN_OWNER_GUEST); /* the old pages may still be mapped */
	fail_map = unmap_mode = 0;

	/* an unmap that fails after it changed something: the hook still runs, the range stays owned */
	reset();
	at = map1(GMEM_PAGE, &e);
	unmap_mode = 2;
	hook_rec.n = 0;
	CHECK(guest_sys_munmap(&gs, at, GMEM_PAGE) == 5 && hook_rec.n == 1 && owner(at) == WIN_OWNER_GUEST);
	unmap_mode = 0;

	/* the hook runs while the range is already unmapped and still owned (as dying: nobody else can take it); the range
	 * is free afterwards */
	reset();
	at = map1(GMEM_PAGE, &e);
	hook_rec.n = 0;
	CHECK(guest_sys_munmap(&gs, at, GMEM_PAGE) == 0);
	CHECK(hook_rec.n == 1 && hook_rec.addr == at && hook_rec.owner == GS_OWNER_DYING && !hook_rec.mapped);
	CHECK(owner(at) == 0);

	/* a fixed vm_allocate of the range between the unmap and the final free keeps its mapping and its ownership: the
	 * late free releases only what is still dying */
	reset();
	at = map1(GMEM_PAGE, &e);
	hook_action = late_fixed_alloc;
	late_at = 0;
	CHECK(guest_sys_munmap(&gs, at, GMEM_PAGE) == 0);
	CHECK(late_at == at && mapped[at / GMEM_PAGE] && owner(at) == WIN_OWNER_GUEST);
	/* and an anywhere map in the same window never gets the dying range */
	at = map1(GMEM_PAGE, &e);
	hook_action = late_anywhere;
	CHECK(guest_sys_munmap(&gs, at, GMEM_PAGE) == 0);
	CHECK(late_at != 0 && late_at != at && owner(at) == 0);

	/* a guest munmap beats a bridge tag */
	reset();
	win_lock();
	CHECK(win_alloc(GMEM_PAGE, 0, WIN_OWNER_BRIDGE_BASE + 7, &at) == 0);
	win_unlock();
	mapped[at / GMEM_PAGE] = 1;
	CHECK(guest_sys_munmap(&gs, at, GMEM_PAGE) == 0 && owner(at) == 0);

	/* vm_allocate: anywhere and fixed share the allocator with mmap */
	reset();
	uint64_t a1 = 0, a2 = 0;
	CHECK(guest_sys_vm_alloc(&gs, true, 0, 3 * GMEM_PAGE, 0, &a1) == 0 && owner(a1) == WIN_OWNER_GUEST);
	CHECK(guest_sys_vm_alloc(&gs, false, LO + 100 * GMEM_PAGE, GMEM_PAGE, 0, &a2) == 0 && a2 == LO + 100 * GMEM_PAGE);
	CHECK(owner(a2) == WIN_OWNER_GUEST);
	CHECK(guest_sys_vm_alloc(&gs, false, a2, GMEM_PAGE, 0, &at) == EEXIST);
	for (int i = 0; i < 200; i++) {
		at = map1(GMEM_PAGE, &e);
		CHECK(e == 0 && at != a2 && (at < a1 || at >= a1 + 3 * GMEM_PAGE));
		if (e) break;
	}
	CHECK(guest_sys_vm_free(&gs, a2, GMEM_PAGE) == 0 && owner(a2) == 0 && hook_rec.n >= 1);
	before = nranges();
	fail_map = 1;
	CHECK(guest_sys_vm_alloc(&gs, true, 0, GMEM_PAGE, 0, &at) == ENOMEM && nranges() == before);
	fail_map = 0;


	/* alignment: a 1 MiB and an 8 MiB range after an odd-sized one; the skipped gap stays usable */
	reset();
	uint64_t o = 0, al1 = 0, al8 = 0, gap = 0;
	CHECK(guest_sys_vm_alloc(&gs, true, 0, 5 * GMEM_PAGE, 0, &o) == 0 && o == LO);
	CHECK(guest_sys_vm_alloc(&gs, true, 0, GMEM_PAGE, 1ull << 20, &al1) == 0 && (al1 & ((1ull << 20) - 1)) == 0 && al1 > o);
	CHECK(guest_sys_vm_alloc(&gs, true, 0, GMEM_PAGE, 8ull << 20, &al8) == 0 && (al8 & ((8ull << 20) - 1)) == 0 && al8 > al1);
	CHECK(guest_sys_vm_alloc(&gs, true, 0, GMEM_PAGE, 0, &gap) == 0 && gap == o + 5 * GMEM_PAGE);
	/* bad alignments change nothing */
	before = nranges();
	CHECK(guest_sys_vm_alloc(&gs, true, 0, GMEM_PAGE, 3 * GMEM_PAGE, &at) == EINVAL);
	CHECK(guest_sys_vm_alloc(&gs, true, 0, GMEM_PAGE, 1, &at) == EINVAL);
	CHECK(nranges() == before);
	/* an area too small once aligned */
	CHECK(guest_sys_win_init(&gs, LO + GMEM_PAGE, LO + (2ull << 20)) == 0);
	before = nranges();
	CHECK(guest_sys_vm_alloc(&gs, true, 0, 2 * GMEM_PAGE, 4ull << 20, &at) == ENOMEM && nranges() == before);

	/* the invalidate hook runs once after every successful map, with the mapped range, and not for a failed
	 * anywhere map; a fixed map reports its range even when it failed (the old pages may be gone) */
	reset();
	hook_rec.n = 0;
	at = map1(3 * GMEM_PAGE, &e);
	CHECK(e == 0 && hook_rec.n == 1 && hook_rec.addr == at && hook_rec.len == 3 * GMEM_PAGE && hook_rec.mapped);
	hook_rec.n = 0;
	CHECK(guest_sys_vm_alloc(&gs, true, 0, GMEM_PAGE, 0, &a1) == 0);
	CHECK(hook_rec.n == 1 && hook_rec.addr == a1 && hook_rec.len == GMEM_PAGE && hook_rec.mapped);
	hook_rec.n = 0;
	CHECK(guest_sys_vm_alloc(&gs, false, LO + 90 * GMEM_PAGE, 2 * GMEM_PAGE, 0, &a2) == 0);
	CHECK(hook_rec.n == 1 && hook_rec.addr == a2 && hook_rec.len == 2 * GMEM_PAGE && hook_rec.mapped);
	hook_rec.n = 0;
	CHECK(guest_sys_vm_alloc(&gs, false, a2, GMEM_PAGE, 0, &at) == EEXIST && hook_rec.n == 0);
	CHECK(guest_sys_mmap(&gs, LO + 200 * GMEM_PAGE, GMEM_PAGE, 3, ANON | GS_MAP_FIXED, -1, 0, &at) == 0);
	CHECK(hook_rec.n == 1 && hook_rec.addr == LO + 200 * GMEM_PAGE && hook_rec.mapped);
	fail_map = 1;
	hook_rec.n = 0;
	map1(GMEM_PAGE, &e);
	CHECK(e == ENOMEM && hook_rec.n == 0);
	CHECK(guest_sys_vm_alloc(&gs, true, 0, GMEM_PAGE, 0, &at) == ENOMEM && hook_rec.n == 0);
	CHECK(guest_sys_mmap(&gs, LO + 300 * GMEM_PAGE, GMEM_PAGE, 3, ANON | GS_MAP_FIXED, -1, 0, &at) == ENOMEM && hook_rec.n == 1);
	fail_map = 0;

	/* an image mapped without the allocator is reserved: no map lands on it, and munmap releases it */
	reset();
	CHECK(guest_sys_win_reserve(&gs, LO, 10 * GMEM_PAGE) == 0);
	CHECK(guest_sys_win_reserve(&gs, LO - 4 * GMEM_PAGE, 8 * GMEM_PAGE) == 0 && owner(LO + 3 * GMEM_PAGE) == WIN_OWNER_GUEST); /* straddles the edge */
	for (int i = 0; i < 4; i++) mapped[LO / GMEM_PAGE + i] = 1;
	for (int i = 0; i < 4; i++) {
		at = map1(GMEM_PAGE, &e);
		CHECK(e == 0 && at >= LO + 10 * GMEM_PAGE);
	}
	CHECK(guest_sys_win_reserve(&gs, HI - GMEM_PAGE, 8 * GMEM_PAGE) == 0); /* beyond the area: ignored */

	/* a bad alignment is EINVAL whatever the length is */
	reset();
	CHECK(guest_sys_vm_alloc(&gs, true, 0, 0, 3 * GMEM_PAGE, &at) == EINVAL);
	CHECK(guest_sys_vm_alloc(&gs, true, 0, 0, 1, &at) == EINVAL);

	/* a full range table: munmap that splits a range cannot record it; it returns 0 and the range stays owned */
	reset();
	for (uint64_t i = 0; i < win_capacity() - 1; i++)
		CHECK(guest_sys_mmap(&gs, LO + (10 + 2 * i) * GMEM_PAGE, GMEM_PAGE, 3, ANON | GS_MAP_FIXED, -1, 0, &at) == 0);
	CHECK(guest_sys_vm_alloc(&gs, true, 0, 3 * GMEM_PAGE, 0, &a1) == 0 && nranges() == win_capacity());
	CHECK(guest_sys_munmap(&gs, a1 + GMEM_PAGE, GMEM_PAGE) == 0);
	CHECK(owner(a1 + GMEM_PAGE) == WIN_OWNER_GUEST && !mapped[(a1 + GMEM_PAGE) / GMEM_PAGE]);
	/* a fixed vm_allocate that cannot be recorded is refused before it maps anything, so no undo can fail and leave
	 * pages mapped but unowned */
	unmap_mode = 1;
	uint64_t fxp = LO + (10 + 2 * win_capacity()) * GMEM_PAGE;
	CHECK(guest_sys_vm_alloc(&gs, false, fxp, GMEM_PAGE, 0, &at) == ENOMEM && !mapped[fxp / GMEM_PAGE] && owner(fxp) == 0);
	unmap_mode = 0;

	/* a fixed vm_allocate: no other call can slip in between its map and its reservation (test_gap plays that other
	 * call for mutants that release the lock there) */
	reset();
	gap_err = 0;
	CHECK(guest_sys_vm_alloc(&gs, false, LO, GMEM_PAGE, 0, &at) == 0 && gap_err == 0);

	/* two threads: map and reserve of a fixed vm_allocate are one step under win_lock */
	reset();
	b_errors = 0;
	pthread_t ta, tb;
	pthread_create(&ta, NULL, thread_a, NULL);
	pthread_create(&tb, NULL, thread_b, NULL);
	pthread_join(ta, NULL);
	pthread_join(tb, NULL);
	CHECK(b_errors == 0);
	for (uint64_t i = 0; i < 2 * TPAGES; i++) CHECK(!mapped[LO / GMEM_PAGE + i] || owner(LO + i * GMEM_PAGE) == WIN_OWNER_GUEST);

	if (g_fail) { printf("guest_sys_win_test: %d failures\n", g_fail); return 1; }
	printf("guest_sys_win_test: ok\n");
	return 0;
}
