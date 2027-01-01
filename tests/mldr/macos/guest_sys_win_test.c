/* SPDX-License-Identifier: GPL-3.0-only */
/* guest_sys over a fake gmem: who owns which range after map, unmap, MAP_FIXED and vm_allocate, including the failure
 * paths, in what order the invalidate hook runs against ownership, and what no call may do to the slot. The fake is
 * compiled in as gmem_map, gmem_unmap and gmem_protect (-Dgmem_map=... see guest_sys_win.sh), so this runs on any host
 * arch and needs no real window. */
#include "guest_sys.h"
#include "gmem.h"
#include "winalloc.h"

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

static int g_fail;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

#define LO 0x300000000ULL
#define HI 0x800000000ULL
#define NPAGES (HI / GMEM_PAGE)
static uint8_t mapped[NPAGES], prots[NPAGES];
static int gmem_calls;

/* unmap_mode: 0 works, 1 refuses with nothing changed (GMEM_EINVAL), 2 unmaps and then reports a host error */
static int fail_map, unmap_mode;
/* protect_mode: 0 works, 1 changes and then reports a host error (GMEM_EIO), 2 refuses with nothing changed */
static int protect_mode, probe_lock, lock_was_free;
static atomic_int lock_taken;
static pthread_t lock_taker;
/* gmem's own lock: the real one is a leaf under win_lock, so the fakes take it too */
static pthread_mutex_t gmem_mu = PTHREAD_MUTEX_INITIALIZER;

long gmem_map(uint64_t addr, uint64_t len, unsigned prot, unsigned flags, long fd, long off)
{
	(void)prot; (void)flags; (void)fd; (void)off;
	uint64_t p = addr / GMEM_PAGE;
	long ret = (long)addr; /* like gmem_map: the address */
	pthread_mutex_lock(&gmem_mu);
	gmem_calls++;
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
	gmem_calls++;
	for (uint64_t i = 0; i < len / GMEM_PAGE; i++) mapped[addr / GMEM_PAGE + i] = 0;
	pthread_mutex_unlock(&gmem_mu);
	return unmap_mode == 2 ? -5 : 0;
}

static void *take_lock(void *arg)
{
	(void)arg;
	win_lock();
	lock_taken = 1;
	win_unlock();
	return NULL;
}

long gmem_protect(uint64_t addr, uint64_t len, unsigned prot)
{
	gmem_calls++;
	if ((addr | len) & (GMEM_PAGE - 1)) return GMEM_EINVAL;
	if (protect_mode == 2) return GMEM_EINVAL;
	if (addr >= HI || len > HI - addr) return GMEM_ENOMEM;
	for (uint64_t i = 0; i < len / GMEM_PAGE; i++)
		if (!mapped[addr / GMEM_PAGE + i]) return GMEM_ENOMEM;
	for (uint64_t i = 0; i < len / GMEM_PAGE; i++) prots[addr / GMEM_PAGE + i] = (uint8_t)prot;
	if (probe_lock) { /* does another thread get win_lock while gmem changes the pages? */
		lock_taken = 0;
		pthread_create(&lock_taker, NULL, take_lock, NULL);
		usleep(100000);
		lock_was_free = lock_taken;
	}
	return protect_mode == 1 ? GMEM_EIO : 0;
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
static void die_test(const char *fmt, ...) { printf("FAIL: die: %s\n", fmt); fflush(stdout); abort(); }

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
	for (uint64_t i = 0; i < NPAGES; i++) mapped[i] = prots[i] = 0;
	fail_map = unmap_mode = protect_mode = 0;
	hook_rec.n = 0;
	CHECK(guest_sys_win_init(&gs, LO, HI) == 0);
}

#define P GMEM_PAGE
#define SL (4 * P)
enum call { MMAP, MUNMAP, MPROTECT, VM_ALLOC, VM_FREE, NCALLS };
static const int refused[NCALLS] = { ENOMEM, EINVAL, ENOMEM, EINVAL, EINVAL };

static int do_call(enum call c, uint64_t addr, uint64_t len)
{
	uint64_t at = 0;
	if (c == MMAP) return guest_sys_mmap(&gs, addr, len, 3, ANON | GS_MAP_FIXED, -1, 0, &at);
	if (c == MUNMAP) return guest_sys_munmap(&gs, addr, len);
	if (c == MPROTECT) return guest_sys_mprotect(&gs, addr, len, 3);
	if (c == VM_ALLOC) return guest_sys_vm_alloc(&gs, false, addr, len, 0, &at);
	return guest_sys_vm_free(&gs, addr, len);
}

/* what a refused call must leave alone: the slot and four pages on each side, the range table, gmem and the hook */
struct state { uint8_t mapped[12], prots[12]; uint32_t owner[12]; size_t nranges; int hooks, calls; };
static struct state take_state(void)
{
	struct state s;
	memset(&s, 0, sizeof s);
	for (int i = 0; i < 12; i++) {
		const uint64_t a = gs.slot + (uint64_t)i * P - 4 * P;
		s.mapped[i] = mapped[a / P];
		s.prots[i] = prots[a / P];
		s.owner[i] = owner(a);
	}
	s.nranges = nranges();
	s.hooks = hook_rec.n;
	s.calls = gmem_calls;
	return s;
}

/* The slot readable, not in the range table (so that a reserve or free of it shows); the page on each side mapped too,
 * except for an allocation, which needs them free. */
static void slot_setup(bool neighbours)
{
	reset();
	for (int i = -1; i <= 4; i++) {
		const uint64_t p = gs.slot / P + (uint64_t)(int64_t)i;
		mapped[p] = neighbours || (i >= 0 && i < 4);
		prots[p] = i >= 0 && i < 4 ? GMEM_PROT_READ : GMEM_PROT_READ | GMEM_PROT_WRITE;
	}
}

static void expect(enum call c, uint64_t addr, uint64_t len, int want)
{
	slot_setup(c != VM_ALLOC);
	const struct state before = take_state();
	const int got = do_call(c, addr, len);
	const struct state after = take_state();
	const bool same = !memcmp(&before, &after, sizeof before);
	if (got != want || (want && !same)) {
		g_fail++;
		printf("FAIL: slot 0x%llx call %d addr 0x%llx len 0x%llx: %d (want %d)%s\n", (unsigned long long)gs.slot, (int)c,
		       (unsigned long long)addr, (unsigned long long)len, got, want, same ? "" : ", state changed");
	}
}

static void slot_rows(uint64_t s)
{
	gs.slot = s;
	gs.slot_len = SL;
	const struct { uint64_t addr, len; bool hit; } row[] = {
		{ s - P, P, false },           { s - P, 2 * P, true },    { s + SL - P, 2 * P, true }, { s + SL, P, false },
		{ s + P, P, true },            { s - P, SL + 2 * P, true }, { s + SL - P, P - 1, true }, /* ends 1 below the slot end */
	};
	for (enum call c = MMAP; c < NCALLS; c++) {
		for (size_t i = 0; i < sizeof row / sizeof *row; i++) expect(c, row[i].addr, row[i].len, row[i].hit ? refused[c] : 0);
		/* zero length, unaligned and wrapping: today's results */
		expect(c, s, 0, c == MPROTECT ? 0 : c == VM_ALLOC ? ENOMEM : EINVAL);
		expect(c, s + 8, P, EINVAL);
		expect(c, s + SL - 1, 1, EINVAL);
		expect(c, UINT64_MAX - P + 1, 2 * P, refused[c]);
		expect(c, s, UINT64_MAX - s + 2 * P + 1, refused[c]);
		expect(c, 0x7fffffe00000ULL, P, refused[c]); /* outside the window: not the slot's address */
	}
	expect(MPROTECT, s, UINT64_MAX, EINVAL); /* the rounded length wraps */
	CHECK(guest_sys_hits_slot(&gs, s - P, P + 1) && guest_sys_hits_slot(&gs, s + SL - 1, 1));
	CHECK(!guest_sys_hits_slot(&gs, s - P, P) && !guest_sys_hits_slot(&gs, s + SL, P) && !guest_sys_hits_slot(&gs, s, 0));
	CHECK(guest_sys_hits_slot(&gs, P, UINT64_MAX - 100) && guest_sys_hits_slot(&gs, 0, UINT64_MAX));
	/* a range that starts past the slot and wraps through 0 over it */
	CHECK(guest_sys_hits_slot(&gs, s + SL + P, UINT64_MAX - P) && !guest_sys_hits_slot(&gs, s + SL, (uint64_t)0 - SL));
	gs.slot_len = 0;
	CHECK(!guest_sys_hits_slot(&gs, s, P));
	slot_setup(true);
	CHECK(guest_sys_mprotect(&gs, s, P, 3) == 0 && prots[s / P] == 3); /* no slot: an ordinary page */
}

static void mprotect_rows(void)
{
	gs.slot = LO + 64 * P;
	gs.slot_len = SL;
	const uint64_t n = gs.slot + SL; /* the page after the slot */
	slot_setup(true);
	CHECK(guest_sys_mprotect(&gs, n, 100, 4) == 0 && prots[n / P] == GMEM_PROT_READ); /* rounded up, X reaches gmem as R */
	CHECK(hook_rec.n == 1 && hook_rec.addr == n && hook_rec.len == P);
	slot_setup(true);
	const struct state before = take_state();
	CHECK(guest_sys_mprotect(&gs, n, P, 8) == EINVAL && guest_sys_mprotect(&gs, n, P, 6) == EINVAL);
	const struct state after = take_state();
	CHECK(!memcmp(&before, &after, sizeof before));
	CHECK(guest_sys_mprotect(&gs, n + P, P, 1) == ENOMEM && hook_rec.n == 0); /* a hole */
	protect_mode = 2;
	CHECK(guest_sys_mprotect(&gs, n, P, 1) == EINVAL && hook_rec.n == 0);
	protect_mode = 1; /* half done: the translations go */
	CHECK(guest_sys_mprotect(&gs, n, P, 1) == EIO && hook_rec.n == 1);
	protect_mode = 0;
	probe_lock = 1;
	CHECK(guest_sys_mprotect(&gs, n, P, 1) == 0);
	probe_lock = 0;
	pthread_join(lock_taker, NULL);
	CHECK(!lock_was_free);

	/* protection, alignment and zero length are checked before the slot, with the results of any other page */
	slot_setup(true);
	const struct state untouched = take_state();
	uint64_t at = 0;
	CHECK(guest_sys_mprotect(&gs, gs.slot, P, 8) == EINVAL && guest_sys_mprotect(&gs, gs.slot, P, 6) == EINVAL);
	CHECK(guest_sys_mprotect(&gs, gs.slot + 8, 0, 1) == EINVAL && guest_sys_mprotect(&gs, gs.slot, 0, 8) == EINVAL);
	CHECK(guest_sys_mmap(&gs, gs.slot, P, 6, ANON | GS_MAP_FIXED, -1, 0, &at) == EACCES); /* W+X */
	const struct state still = take_state();
	CHECK(!memcmp(&untouched, &still, sizeof untouched));

	/* the host address is the window's base plus the guest address */
	slot_setup(true);
	gs.win = (uint8_t *)(uintptr_t)(8 * P);
	mapped[n / P + 8] = 1;
	CHECK(guest_sys_mprotect(&gs, n, P, 1) == 0 && prots[n / P + 8] == 1 && hook_rec.addr == n);
	gs.win = 0;
	gs.slot_len = 0;

	/* a flat image has no gmem: the host's mprotect, on host pages */
	const size_t hp = (size_t)getpagesize();
	uint8_t *page = mmap(NULL, hp, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	CHECK(page != MAP_FAILED);
	struct guest_sys flat = { .win = page, .win_size = hp, .invalidate = hook, .die_fn = die_test };
	const int calls = gmem_calls, hooks = hook_rec.n;
	CHECK(guest_sys_mprotect(&flat, 0, hp, PROT_READ) == 0 && gmem_calls == calls && hook_rec.n == hooks);
	CHECK(guest_sys_mprotect(&flat, 8, 8, PROT_READ) == EINVAL);
	CHECK(munmap(page, hp) == 0);
}

/* a second address of the slot's first page, outside the window: only whole ranges inside it are the slot */
static void alias_rows(void)
{
	const uint64_t a = 0x7fffffe00000ULL;
	gs.slot = LO + 64 * P;
	gs.slot_len = SL;
	gs.alias = a;
	CHECK(guest_sys_xlate(&gs, a, P) == gs.slot && guest_sys_xlate(&gs, a + P - 1, 1) == gs.slot + P - 1);
	CHECK(guest_sys_xlate(&gs, a + P - 1, 2) == a + P - 1 && guest_sys_xlate(&gs, a + P, 1) == a + P);
	CHECK(guest_sys_xlate(&gs, a - 1, 1) == a - 1 && guest_sys_xlate(&gs, a, UINT64_MAX) == a);
	CHECK(guest_sys_ptr(&gs, a + 8, 8) == (void *)(uintptr_t)(gs.slot + 8)); /* win is 0 here */
	CHECK(!guest_sys_in_window(&gs, a, 1)); /* so mmap, mprotect and munmap refuse it as before */
	gs.alias = 0;
	CHECK(guest_sys_xlate(&gs, 8, 8) == 8);
	gs.slot_len = 0;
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

	mprotect_rows();
	alias_rows();
	slot_rows(LO + 64 * P);
	gs.win_size = 1ull << 32; /* the i386 window and slot: 48 KiB of window follow it */
	slot_rows(0xffff0000ULL);
	expect(MPROTECT, 0xfffff000ULL, 2 * P, ENOMEM); /* past 2^32 */
	expect(MUNMAP, 0xfffff000ULL, 2 * P, EINVAL);

	if (g_fail) { printf("guest_sys_win_test: %d failures\n", g_fail); return 1; }
	printf("guest_sys_win_test: ok\n");
	return 0;
}
