// SPDX-License-Identifier: GPL-3.0-only
// ring v1 tests. Usage: ring_test MODE...; modes: unit, hostile, guard, attack, threads, procs, and script (only in a -DSCRIPT build);
// or ring_test cross FILE p|c rec|byte.
// One line per case: "ok   name" or "FAIL name: got X, want Y". Exits 1 if a case failed. ring.sh and mutate_ring.py run it.
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <stdint.h>

// SCRIPT replaces the three primitives the header uses, so a test sees every shared access in order and can play the peer in between.
#ifdef SCRIPT
static char sc_log[256];
static uint32_t *sc_theirs;
static uint8_t *sc_data; static size_t sc_bytes;
static void (*sc_after)(int nth); // called after the nth copy that touches the ring
static int sc_copies;
static void sc_ev(const char *s) { strlcat(sc_log, *sc_log ? " " : "", sizeof sc_log); strlcat(sc_log, s, sizeof sc_log); }
static uint32_t sc_load(const uint32_t *p, int order) {
	sc_ev(p != sc_theirs ? "load-own" : order == __ATOMIC_ACQUIRE ? "load-acquire" : "load-weak"); return *(const volatile uint32_t *)p;
}
static void sc_store(uint32_t *p, uint32_t v, int order) {
	sc_ev(p == sc_theirs ? "store-peer" : order == __ATOMIC_RELEASE ? "store-release" : "store-weak"); *(volatile uint32_t *)p = v;
}
static void sc_copy(void *d, const void *s, size_t n) {
	int in = (uint8_t *)d >= sc_data && (uint8_t *)d < sc_data + sc_bytes, out = (const uint8_t *)s >= sc_data && (const uint8_t *)s < sc_data + sc_bytes;
	memcpy(d, s, n);
	if (in || out) { sc_ev(in ? "in" : "out"); if (sc_after) sc_after(++sc_copies); }
}
#define __atomic_load_n(p, o) sc_load(p, o)
#define __atomic_store_n(p, v, o) sc_store(p, v, o)
#define __builtin_memcpy(d, s, n) sc_copy(d, s, n)
#elif defined(RELAX_ACQUIRE) // proves that this ThreadSanitizer run would report a missing acquire or release
#define __atomic_load_n(p, o) __atomic_load_n(p, __ATOMIC_RELAXED)
#elif defined(RELAX_RELEASE)
#define __atomic_store_n(p, v, o) __atomic_store_n(p, v, __ATOMIC_RELAXED)
#endif
#include "dh_ring.h"
#undef __atomic_load_n
#undef __atomic_store_n
#undef __builtin_memcpy

#ifdef DH_RING_BYTE_COPY
#define TSAN 1
#else
#define TSAN 0
#endif
#define P DH_RING_PRODUCER
#define C DH_RING_CONSUMER
#define GONE DH_E_DISCONNECTED
static int bad;
static void check(const char *name, long long got, long long want) {
	if (got == want) printf("ok   %s\n", name); else { printf("FAIL %s: got %lld, want %lld\n", name, got, want); bad = 1; }
	fflush(stdout);
}
static uint32_t rnd(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }

// Where a ring lies. IN_REGION: inside a larger region, at an offset that is not a multiple of anything, with known bytes all round.
// The two guard-page places put unmapped pages directly before or directly after the data and around the index words.
enum { IN_REGION, GUARD_AFTER, GUARD_BEFORE };
typedef struct { int kind; uint32_t *head, *tail; uint8_t *base, *end, *data; size_t bytes; } place;
#define REGION 4096u
static uint8_t region[REGION] __attribute__((aligned(128)));
static size_t page;

static uint8_t *guarded(size_t bytes) { // whole pages with an unmapped page on both sides
	size_t n = (bytes + page - 1) / page * page;
	uint8_t *m = mmap(0, n + 2 * page, PROT_NONE, MAP_SHARED | MAP_ANON, -1, 0);
	if (m == MAP_FAILED || mprotect(m + page, n, PROT_READ | PROT_WRITE)) { perror("mmap"); exit(2); }
	return m + page;
}
static place place_new(int kind, size_t max) {
	place w = { .kind = kind };
	if (kind == IN_REGION) { w.head = (uint32_t *)(region + 256); w.tail = (uint32_t *)(region + 384); w.base = region + 1027; w.end = region + REGION - 512; return w; }
	uint8_t *i = guarded(page);
	w.head = (uint32_t *)i; w.tail = (uint32_t *)(i + page - 4); // the first and the last word of a mapped page
	w.base = guarded(max); w.end = w.base + (max + page - 1) / page * page;
	return w;
}
static uint8_t *place_data(place *w, size_t bytes, uint32_t start) { // both indices begin at start
	if (w->kind == IN_REGION) memset(region, 0xA5, REGION);
	w->data = w->kind == GUARD_AFTER ? w->end - bytes : w->base; w->bytes = bytes;
	__atomic_store_n(w->head, start, __ATOMIC_RELAXED); __atomic_store_n(w->tail, start, __ATOMIC_RELAXED);
	return w->data;
}
static int outside_ok(const place *w) { // every byte that belongs to neither the index words nor the data still has its known value
	if (w->kind != IN_REGION) return 1;
	for (const uint8_t *p = region; p < region + REGION; p++) {
		if (p >= (uint8_t *)w->head && p < (uint8_t *)(w->head + 1)) continue;
		if (p >= (uint8_t *)w->tail && p < (uint8_t *)(w->tail + 1)) continue;
		if (p >= w->data && p < w->data + w->bytes) { p = w->data + w->bytes - 1; continue; }
		if (*p != 0xA5) return 0;
	}
	return 1;
}
static void at(dh_ring *r, uint32_t start) { r->own = r->seen = start; } // tests start anywhere, products at 0
static void pair(place *w, dh_ring *p, dh_ring *c, uint32_t cap, uint32_t rec, uint32_t start) {
	place_data(w, (size_t)cap * rec, start);
	if (dh_ring_init(p, P, w->head, w->tail, w->data, cap, rec) || dh_ring_init(c, C, w->head, w->tail, w->data, cap, rec)) { puts("FAIL pair: init"); exit(1); }
	at(p, start); at(c, start);
}
static void pair_bytes(place *w, dh_ring *p, dh_ring *c, uint32_t cap, uint32_t extra, uint32_t start) {
	place_data(w, cap, start);
	if (dh_ring_init_bytes(p, P, w->head, w->tail, w->data, cap, extra) || dh_ring_init_bytes(c, C, w->head, w->tail, w->data, cap, extra)) { puts("FAIL pair_bytes: init"); exit(1); }
	at(p, start); at(c, start);
}
static void fill(uint8_t *b, size_t n, uint32_t seq) { for (size_t i = 0; i < n; i++) b[i] = (uint8_t)(seq * 31 + i * 7 + (i >> 8)); }
static int same(const uint8_t *b, size_t n, uint32_t seq) { for (size_t i = 0; i < n; i++) if (b[i] != (uint8_t)(seq * 31 + i * 7 + (i >> 8))) return 0; return 1; }

// Every record size, capacity, start index around 2^32 and fill level. Private buffers end at a guard page too.
typedef struct { long content, counts, outside; } misses;
static misses sweep_records(int kind) {
	misses m = { 0 }; dh_ring p, c; place w = place_new(kind, 9 * 128); uint32_t n;
	uint8_t *src = guarded(9 * 128), *dst = guarded(9 * 128), *se = src + page, *de = dst + page;
	for (uint32_t rec = 1; rec <= 128; rec += rec < 66 ? 1 : 31)
		for (uint32_t cap = 1; cap <= 8; cap *= 2)
			for (uint32_t s = 0u - cap - 1; s != cap + 2; s++)
				for (uint32_t f = 0; f <= cap; f++) {
					uint8_t *a = se - (size_t)(cap + 1) * rec, *b = de - (size_t)(cap + 1) * rec;
					pair(&w, &p, &c, cap, rec, s);
					fill(a, (size_t)(cap + 1) * rec, s + f);
					m.counts += dh_ring_push(&p, a, f, &n) || n != f;
					m.counts += dh_ring_push(&p, a + (size_t)f * rec, cap + 1 - f, &n) || n != cap - f; // one more than fits
					m.counts += dh_ring_push(&p, a, 1, &n) || n != 0;
					memset(b, 0, (size_t)(cap + 1) * rec);
					m.counts += dh_ring_pop(&c, b, f, &n) || n != f;
					m.counts += dh_ring_avail(&p, &n) || n != f;
					m.counts += dh_ring_pop(&c, b + (size_t)f * rec, cap + 1 - f, &n) || n != cap - f;
					m.counts += dh_ring_pop(&c, b, 1, &n) || n != 0;
					m.content += memcmp(a, b, (size_t)cap * rec) != 0;
					m.outside += !outside_ok(&w) || *w.head != s + cap || *w.tail != s + cap;
				}
	return m;
}
// Every length, start position and a second length, so records end at, before and after the wrap in every combination.
static misses sweep_bytes(int kind) {
	static const uint32_t extras[] = { 0, 1, 4, 40 }; misses m = { 0 }; dh_ring p, c; place w = place_new(kind, 128); uint32_t n, l;
	uint8_t *src = guarded(256), *dst = guarded(256), *se = src + page, *de = dst + page, *xs = guarded(64) + page, *xd = guarded(64) + page;
	for (uint32_t cap = 8; cap <= 128; cap *= 2)
		for (int e = 0; e < 4; e++) {
			uint32_t x = extras[e], fixed = 4 + x;
			if (fixed > cap / 2) continue;
			uint32_t max = cap / 2 - fixed;
			for (uint32_t s = 0u - cap / 2; s != cap / 2; s++)
				for (uint32_t len = 0; len <= max; len++) {
					uint32_t lens[64], k = 0, used = 0, i;
					pair_bytes(&w, &p, &c, cap, x, s);
					for (;; k++) { // until one does not fit
						uint32_t v = k & 1 ? (len * 7 + 3) % (max + 1) : len;
						fill(se - v, v, k + len); fill(xs - x, x, k + 100);
						m.counts += dh_ring_write(&p, xs - x, se - v, v, &n) != 0;
						if (n != (used + fixed + v <= cap)) { m.counts++; break; }
						if (!n) break;
						used += fixed + v; lens[k] = v;
					}
					m.counts += *w.head != s + used;
					for (i = 0; i < k; i++) {
						l = 0xDEAD; memset(xd - x, 0, x);
						m.counts += dh_ring_peek(&c, xd - x, &l, &n) || n != 1 || l != lens[i];
						if (l > max) break;
						memset(de - l, 0, l);
						if (l) m.counts += dh_ring_read(&c, de - l, l - 1) != DH_E_TOO_BIG; // and the record stays
						m.counts += dh_ring_read(&c, de - l, l) != 0;
						m.content += !same(de - l, l, i + len) || !same(xd - x, x, i + 100);
					}
					m.counts += dh_ring_peek(&c, xd - x, &l, &n) || n != 0 || *w.tail != s + used;
					m.outside += !outside_ok(&w);
				}
		}
	return m;
}

static int reap(pid_t k) { // the exit status, 1000 + the signal, or -1 if there is no status: that is a failure too, never a pass
	int s; pid_t w;
	do w = waitpid(k, &s, 0); while (w < 0 && errno == EINTR);
	return w != k ? -1 : WIFSIGNALED(s) ? 1000 + WTERMSIG(s) : WEXITSTATUS(s);
}
// Runs f in a child, so that a stray access is one failed case: see reap(). -2: there was no child.
static void in_child(const char *name, int (*f)(int), int arg) {
	fflush(stdout); pid_t k = fork();
	if (!k) { alarm(100); int m = f(arg); _exit(m > 99 ? 99 : m); }
	check(name, k < 0 ? -2 : reap(k), 0);
}
static dh_ring *victim; // for the calls below, which crash if the check they test is missing
static int g_failed_init(int unused) { uint32_t n, v = 0; (void)unused; return dh_ring_push(victim, &v, 1, &n) != DH_E_INVAL; }
static int g_flavour(int unused) { uint32_t n; uint8_t b[64] = { 0 }; (void)unused; return dh_ring_write(victim, b, b, 1, &n) != DH_E_INVAL; }
static int g_huge(int unused) { uint32_t n; uint8_t b[64]; (void)unused; return dh_ring_write(victim, b, b, UINT32_MAX, &n) != DH_E_TOO_BIG; }

static void t_init(void) {
	uint8_t *m = region; uint32_t *h = (uint32_t *)(m + 256), *t = (uint32_t *)(m + 384); void *d = m + 512; dh_ring r; uint32_t n;
	memset(region, 0xA5, REGION);
	struct { const char *name; uint32_t side; void *h, *t, *d; uint32_t cap, rec; int32_t want; } c[] = {
		{ "init: valid", P, h, t, d, 8, 32, 0 }, { "init: capacity 1", C, h, t, d, 1, 1, 0 },
		{ "init: data directly before the head line", P, h, t, m + 192, 64, 1, 0 },
		{ "init: capacity 0", P, h, t, d, 0, 32, -1 }, { "init: capacity 6", P, h, t, d, 6, 32, -1 }, { "init: record size 0", P, h, t, d, 8, 0, -1 },
		{ "init: side 0", 0, h, t, d, 8, 32, -1 }, { "init: side 3", 3, h, t, d, 8, 32, -1 },
		{ "init: NULL head", P, 0, t, d, 8, 32, -1 }, { "init: NULL tail", P, h, 0, d, 8, 32, -1 }, { "init: NULL data", P, h, t, 0, 8, 1, -1 },
		{ "init: head not aligned", P, m + 258, t, d, 8, 32, -1 }, { "init: tail not aligned", P, h, m + 386, d, 8, 32, -1 },
		{ "init: both words on one line", P, h, m + 256 + 124, d, 8, 32, -1 },
		{ "init: data runs into the head line", P, h, t, m + 193, 64, 1, -1 }, { "init: data starts on the tail line", P, h, t, m + 511, 8, 1, -1 },
		{ "init: data and head on the last line of the address space", P, (void *)(UINTPTR_MAX - 127), t, (void *)(UINTPTR_MAX - 100), 4, 1, -1 },
		{ "init: data past the end of the address space", P, h, t, (void *)(UINTPTR_MAX - 62), 64, 1, -1 },
	};
	for (size_t i = 0; i < sizeof c / sizeof *c; i++) check(c[i].name, dh_ring_init(&r, c[i].side, c[i].h, c[i].t, c[i].d, c[i].cap, c[i].rec), c[i].want);
	check("init: NULL ring", dh_ring_init(0, P, h, t, d, 8, 32), DH_E_INVAL);
	victim = &r; in_child("init: a ring whose init failed refuses push", g_failed_init, 0);
	check("init bytes: capacity 8", dh_ring_init_bytes(&r, P, h, t, d, 8, 0), 0);
	check("init bytes: capacity 4 cannot hold a prefix", dh_ring_init_bytes(&r, P, h, t, d, 4, 0), DH_E_INVAL);
	check("init bytes: extra fills half the ring", dh_ring_init_bytes(&r, P, h, t, d, 128, 60), 0);
	check("init bytes: extra one more than half the ring", dh_ring_init_bytes(&r, P, h, t, d, 128, 61), DH_E_INVAL);
	check("init bytes: and that ring refuses write", dh_ring_write(&r, m, m, 0, &n), DH_E_INVAL);
	check("init bytes: extra 2^32 - 1", dh_ring_init_bytes(&r, P, h, t, d, 128, UINT32_MAX), DH_E_INVAL);
	check("init: shared memory untouched", *h == 0xA5A5A5A5u && *t == 0xA5A5A5A5u, 1);
}

static void t_misuse(void) {
	place w = place_new(IN_REGION, 0); dh_ring p, c, bp, bc; uint32_t n = 9, l; uint8_t b[64] = { 0 };
	pair(&w, &p, &c, 4, 4, 0);
	check("misuse: push on the consumer side", dh_ring_push(&c, b, 1, &n), DH_E_INVAL);
	check("misuse: pop on the producer side", dh_ring_pop(&p, b, 1, &n), DH_E_INVAL);
	check("misuse: count is 0 after a refusal", n, 0);
	victim = &p; in_child("misuse: write on a record ring", g_flavour, 0);
	check("misuse: peek on a record ring", dh_ring_peek(&c, 0, &l, &n), DH_E_INVAL);
	check("misuse: push NULL records", dh_ring_push(&p, 0, 1, &n), DH_E_INVAL);
	check("misuse: pop into NULL", dh_ring_pop(&c, 0, 1, &n), DH_E_INVAL);
	check("misuse: NULL count", dh_ring_push(&p, b, 1, 0), DH_E_INVAL);
	check("misuse: none of these broke the ring", dh_ring_push(&p, b, 1, &n) == 0 && n == 1 && dh_ring_pop(&c, b, 1, &n) == 0 && n == 1, 1);
	pair_bytes(&w, &bp, &bc, 64, 4, 0);
	check("misuse: push on a byte ring", dh_ring_push(&bp, b, 1, &n), DH_E_INVAL);
	check("misuse: pop on a byte ring", dh_ring_pop(&bc, b, 1, &n), DH_E_INVAL);
	check("misuse: write on the consumer side", dh_ring_write(&bc, b, b, 1, &n), DH_E_INVAL);
	check("misuse: write NULL payload", dh_ring_write(&bp, b, 0, 1, &n), DH_E_INVAL);
	check("misuse: write NULL extra", dh_ring_write(&bp, 0, b, 1, &n), DH_E_INVAL);
	check("misuse: read without peek", dh_ring_read(&bc, b, 64), DH_E_INVAL);
	dh_ring_write(&bp, b, b, 5, &n);
	check("misuse: peek on the producer side", dh_ring_peek(&bp, b, &l, &n), DH_E_INVAL);
	check("misuse: peek NULL extra", dh_ring_peek(&bc, 0, &l, &n), DH_E_INVAL);
	check("misuse: peek NULL length", dh_ring_peek(&bc, b, 0, &n), DH_E_INVAL);
	dh_ring_peek(&bc, b, &l, &n);
	check("misuse: read into NULL", dh_ring_read(&bc, 0, 64), DH_E_INVAL);
	check("misuse: the record is still there", dh_ring_read(&bc, b, 5), 0);
	check("misuse: a second read needs a new peek", dh_ring_read(&bc, b, 64), DH_E_INVAL);
}

static void t_late(void) { // the consumer inits after the producer has published
	place w = place_new(IN_REGION, 0); dh_ring p, c; uint32_t n = 0, v[3] = { 5, 6, 7 }, o[3] = { 0 }, l = 0; uint8_t b[8] = { 0 };
	place_data(&w, 32, 0); dh_ring_init(&p, P, w.head, w.tail, w.data, 8, 4); dh_ring_push(&p, v, 3, &n);
	check("late init: records", dh_ring_init(&c, C, w.head, w.tail, w.data, 8, 4) == 0 && dh_ring_pop(&c, o, 3, &n) == 0 && n == 3 && !memcmp(v, o, 12), 1);
	place_data(&w, 32, 0); dh_ring_init_bytes(&p, P, w.head, w.tail, w.data, 32, 0); dh_ring_write(&p, 0, "late", 4, &n);
	check("late init: bytes", dh_ring_init_bytes(&c, C, w.head, w.tail, w.data, 32, 0) == 0 && dh_ring_peek(&c, 0, &l, &n) == 0 && l == 4 && dh_ring_read(&c, b, 8) == 0 && !memcmp(b, "late", 5), 1);
}

static void t_limits(void) {
	place w = place_new(IN_REGION, 0); dh_ring p, c; uint32_t n, l; static uint8_t b[128]; int32_t e;
	pair_bytes(&w, &p, &c, 128, 8, 100);
	check("limits: payload of exactly capacity/2 with its header", dh_ring_write(&p, b, b, 52, &n) == 0 && n == 1, 1);
	check("limits: one byte more", dh_ring_write(&p, b, b, 53, &n), DH_E_TOO_BIG);
	victim = &p; in_child("limits: length 2^32 - 1", g_huge, 0); // in a child: without the check this copies 4 GiB
	check("limits: a second one fills the ring", dh_ring_write(&p, b, b, 52, &n) == 0 && n == 1 && *w.head == 228, 1);
	e = dh_ring_write(&p, b, b, 0, &n); check("limits: full is count 0, not an error", e == 0 && n == 0, 1);
	check("limits: too big is said also when full", dh_ring_write(&p, b, b, 53, &n), DH_E_TOO_BIG);
	check("limits: both records come out", dh_ring_peek(&c, b, &l, &n) == 0 && l == 52 && dh_ring_read(&c, b, 52) == 0 && dh_ring_peek(&c, b, &l, &n) == 0 && l == 52, 1);
	// The largest ring: 2 GiB of address space, of which a few pages are touched. One page more, so an overrun fails a case.
	uint32_t big = 1u << 31, *i = (uint32_t *)region; uint8_t *m = mmap(0, big + 4096ul, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	if (m == MAP_FAILED) { check("limits: map 2 GiB", 0, 1); return; }
	e = dh_ring_init(&p, P, i, i + 32, m, big, 1) | dh_ring_init(&c, C, i, i + 32, m, big, 1); check("limits: init with capacity 2^31", e, 0);
	i[0] = i[32] = big - 2; at(&p, big - 2); at(&c, big - 2);
	e = dh_ring_push(&p, "wrap", 4, &n); check("limits: 2^31: push across the wrap", e == 0 && n == 4 && m[big - 1] == 'r' && m[0] == 'a', 1);
	i[0] = p.own = c.own + big; e = dh_ring_push(&p, b, 1, &n); check("limits: 2^31: a full ring takes nothing", e == 0 && n == 0, 1);
	e = dh_ring_avail(&c, &n); check("limits: 2^31: full for the consumer", e == 0 && n == big, 1);
	i[0]++; check("limits: 2^31: one more is refused", dh_ring_avail(&c, &n), GONE);
	munmap(m, big + 4096ul);
}

static void t_slots(void) {
	place w = place_new(IN_REGION, 0); dh_ring p, c; dh_slots s; uint32_t n, v, slot = 77; int32_t e;
	check("slots: init 0", dh_slots_init(&s, 0), DH_E_INVAL); check("slots: init 33", dh_slots_init(&s, 33), DH_E_INVAL);
	check("slots: a failed init lends nothing", dh_slots_lend(&s, 0), DH_E_INVAL);
	check("slots: init 32, lend 31", dh_slots_init(&s, 32) | dh_slots_lend(&s, 31), 0);
	dh_slots_init(&s, 3);
	check("slots: lend 0", dh_slots_lend(&s, 0), 0); check("slots: lend 0 again", dh_slots_lend(&s, 0), DH_E_INVAL); check("slots: lend 3 of 3", dh_slots_lend(&s, 3), DH_E_INVAL);
	pair(&w, &p, &c, 4, 4, 0);
	e = dh_ring_pop_slot(&c, &s, &slot, &n); check("slots: nothing returned yet", e == 0 && n == 0 && slot == 77, 1);
	v = 0; dh_ring_push(&p, &v, 1, &n); e = dh_ring_pop_slot(&c, &s, &slot, &n); check("slots: a held slot comes back", e == 0 && n == 1 && slot == 0, 1);
	check("slots: and can be lent again", dh_slots_lend(&s, 0), 0);
	static const struct { const char *name; uint32_t slot; } b[] = { { "slots: never lent is refused", 1 }, { "slots: 3 of 3 is refused", 3 }, { "slots: 32 is refused", 32 }, { "slots: 2^32 - 1 is refused", UINT32_MAX } };
	for (int i = 0; i < 4; i++) {
		pair(&w, &p, &c, 4, 4, 0); v = b[i].slot; dh_ring_push(&p, &v, 1, &n);
		e = dh_ring_pop_slot(&c, &s, &slot, &n); check(b[i].name, e, GONE);
	}
	pair(&w, &p, &c, 4, 4, 0); uint32_t twice[3] = { 0, 0, 0 }; dh_ring_push(&p, twice, 2, &n);
	e = dh_ring_pop_slot(&c, &s, &slot, &n); check("slots: first release", e, 0);
	e = dh_ring_pop_slot(&c, &s, &slot, &n); check("slots: double release is refused", e, GONE);
	check("slots: and reports no slot", n, 0);
	check("slots: and the ring stays broken", dh_ring_pop(&c, &v, 1, &n), GONE);
	pair(&w, &p, &c, 4, 8, 0); n = 9; check("slots: a ring of 8-byte records is refused", dh_ring_pop_slot(&c, &s, &slot, &n), DH_E_INVAL);
	check("slots: the count is 0 after a refusal", n, 0);
}

static void t_unit(void) {
	t_init(); t_misuse(); t_late(); t_limits(); t_slots();
	misses m = sweep_records(IN_REGION);
	check("records: contents (misses)", m.content, 0); check("records: counts (misses)", m.counts, 0); check("records: bytes outside the ring (misses)", m.outside, 0);
	m = sweep_bytes(IN_REGION);
	check("bytes: contents (misses)", m.content, 0); check("bytes: counts (misses)", m.counts, 0); check("bytes: bytes outside the ring (misses)", m.outside, 0);
}

// The peer's index, tried at every fill level, with every small step and some large ones, from starts around 2^32.
static void t_hostile(void) {
	static const uint32_t far[] = { 1u << 31, (1u << 31) - 1, (1u << 31) + 1, UINT32_MAX / 3, 0x10000 }; enum { CAP = 8 };
	place w = place_new(IN_REGION, 0); dh_ring p, c, *r; uint32_t n, l; uint8_t b[64] = { 0 }; int32_t e; long let[2] = { 0 }, refused[2] = { 0 }, values[2] = { 0 };
	for (uint32_t s = 0u - 20; s != 20; s++)
		for (uint32_t d = 0; d <= CAP; d++) // how far head is ahead of tail in the victim's view
			for (int k = -20; k < 25; k++)
				for (int side = 0; side < 2; side++) {
					uint32_t step = k < 20 ? (uint32_t)k : far[k - 20], good = side ? CAP - d : d;
					pair(&w, &p, &c, CAP, 4, s); r = side ? &c : &p;
					if (side) c.seen = s + d; else p.own = s + d;
					*(side ? w.head : w.tail) = r->seen + step;
					e = dh_ring_avail(r, &n);
					if (step > good) let[side] += e != GONE; else { refused[side] += e != 0; values[side] += n != (side ? d + step : CAP - d + step); }
				}
	check("hostile: bad tail accepted by the producer (times)", let[0], 0); check("hostile: good tail refused (times)", refused[0], 0);
	check("hostile: wrong free space (times)", values[0], 0);
	check("hostile: bad head accepted by the consumer (times)", let[1], 0); check("hostile: good head refused (times)", refused[1], 0);
	check("hostile: wrong fill level (times)", values[1], 0);

	pair(&w, &p, &c, CAP, 4, 0); dh_ring_push(&p, b, 3, &n); *w.tail = 2; dh_ring_avail(&p, &n); *w.tail = 1;
	check("hostile: tail moves back", dh_ring_avail(&p, &n), GONE);
	pair(&w, &p, &c, CAP, 4, 0); dh_ring_push(&p, b, 3, &n); dh_ring_avail(&c, &n); *w.head = 2;
	check("hostile: head moves back", dh_ring_avail(&c, &n), GONE); check("hostile: count is 0 on a broken ring", n, 0);
	*w.head = 3; check("hostile: a repaired index does not repair the ring", dh_ring_pop(&c, b, 1, &n), GONE);
	pair(&w, &p, &c, CAP, 4, 0); dh_ring_push(&p, b, 1, &n); *w.head = 77; e = dh_ring_push(&p, b, 1, &n);
	check("hostile: the producer ignores what the peer wrote into head", e == 0 && *w.head == 2, 1);
	*w.tail = 77; e = dh_ring_pop(&c, b, 1, &n); check("hostile: the consumer ignores what the peer wrote into tail", e == 0 && *w.tail == 1, 1);

	// Prefixes of a byte ring: capacity 64, extra 4, so a payload is at most 24 bytes. `have` is what the peer published.
	static const struct { const char *name; uint32_t have, len; int32_t want; } q[] = {
		{ "hostile: length 24 with all of it published", 32, 24, 0 }, { "hostile: length 0", 8, 0, 0 },
		{ "hostile: length 25, over capacity/2", 64, 25, GONE }, { "hostile: length 56, all published", 64, 56, GONE }, { "hostile: length 2^32 - 1", 64, UINT32_MAX, GONE }, { "hostile: length 2^32 - 8", 64, UINT32_MAX - 7, GONE },
		{ "hostile: length one more than published", 17, 10, GONE }, { "hostile: only 7 bytes of the 8 before the payload", 7, 0, GONE }, { "hostile: only 1 byte published", 1, 0, GONE } };
	for (size_t i = 0; i < sizeof q / sizeof *q; i++) {
		pair_bytes(&w, &p, &c, 64, 4, 0); memset(w.data, 0, 64); memcpy(w.data, &q[i].len, 4); *w.head = q[i].have;
		check(q[i].name, dh_ring_peek(&c, b, &l, &n), q[i].want);
	}
	check("hostile: a bad length breaks the ring", dh_ring_peek(&c, b, &l, &n), GONE);
	pair_bytes(&w, &p, &c, 64, 4, 0); dh_ring_write(&p, b, b, 5, &n); dh_ring_peek(&c, b, &l, &n); *w.head = 99; dh_ring_avail(&c, &n);
	check("hostile: read after the ring broke", dh_ring_read(&c, b, 64), GONE); check("hostile: and it released nothing", *w.tail, 0);
}

int main(int argc, char **argv) {
	page = (size_t)getpagesize();
	for (int i = 1; i < argc; i++) {
		const char *m = argv[i];
		if (!strcmp(m, "unit")) t_unit();
		else if (!strcmp(m, "hostile")) t_hostile();
		else { fprintf(stderr, "ring_test: unknown mode %s\n", m); return 2; }
	}
	return bad;
}
