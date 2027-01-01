/* SPDX-License-Identifier: GPL-3.0-only */
/* vdec_rings.c against a guest written with the same dh_ring.h: records in, descriptors out, releases, doorbells. Host only. Built with
 * -DDH_TEST_HOOKS. Every case ends with the names, mappings and threads it made gone. Exit 0 and "vdec_rings_test OK" on success. */
#include "dh_ring.h"
#include "vdec_proto.h"
#include "vdec_rings.h"

#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(c, ...) \
	do { \
		if (!(c)) { \
			fprintf(stderr, "vdec_rings_test: %s:%d: %s: ", __FILE__, __LINE__, #c); \
			fprintf(stderr, __VA_ARGS__); \
			fputc('\n', stderr); \
			exit(1); \
		} \
	} while (0)

static uint64_t now_ms(void) { return dh_bell_now_ns() / 1000000u; }

static unsigned send_refs(mach_port_t p)
{
	mach_port_urefs_t u = 0;
	mach_port_get_refs(mach_task_self(), p, MACH_PORT_RIGHT_SEND, &u);
	return u;
}

static atomic_uint g_pokes;
void vdec_engine_poke(vdec_engine *e) /* the engine itself is not part of this test */
{
	(void)e;
	atomic_fetch_add(&g_pokes, 1);
}

/* The guest's side: its ring objects over the same memory, and its two doorbell ports (receive right and a send right to itself). */
typedef struct {
	vdec_rings *r;
	vdec_rings_cfg c;
	vdec_ring_layout l;
	vdec_io io;
	uint8_t *mem, *slots;
	dh_ring gbs, gdesc, grel;
	mach_port_t space, desc;
	int bound;
} Fx;

static mach_port_t gport(void)
{
	mach_port_t p;
	CHECK(!mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p) &&
	    !mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND), "port");
	return p;
}

static int name_gone(mach_port_t p)
{
	mach_port_type_t t;
	return mach_port_type(mach_task_self(), p, &t) == KERN_INVALID_NAME;
}

enum { SLOT_BYTES = 16 << 10 };

static void fx_open(Fx *f, uint32_t ring_bytes, uint32_t slots)
{
	memset(f, 0, sizeof *f);
	CHECK(!vdec_rings_layout(ring_bytes, slots, &f->l), "layout");
	mach_vm_address_t a = 0, b = 0;
	CHECK(!mach_vm_allocate(mach_task_self(), &a, f->l.total, VM_FLAGS_ANYWHERE) &&
	    !mach_vm_allocate(mach_task_self(), &b, (uint64_t)slots * SLOT_BYTES, VM_FLAGS_ANYWHERE), "memory"); /* zero filled */
	f->mem = (uint8_t *)(uintptr_t)a;
	f->slots = (uint8_t *)(uintptr_t)b;
	CHECK(!dh_pbell_open(&f->c.bitstream) && !dh_pbell_open(&f->c.release), "bells");
	f->space = gport();
	f->desc = gport();
	f->c.ring_base = f->mem;
	f->c.ring_total = f->l.total;
	f->c.slots_base = f->slots;
	f->c.ring_bytes = ring_bytes;
	f->c.slots = slots;
	f->c.slot_bytes = SLOT_BYTES;
	f->c.space_tx = f->space;
	f->c.desc_tx = f->desc;
	CHECK(!vdec_rings_create(&f->c, &f->r), "create");
	vdec_rings_io(f->r, &f->io);
	uint8_t *m = f->mem;
	vdec_ring_layout *l = &f->l;
	CHECK(!dh_ring_init_bytes(&f->gbs, DH_RING_PRODUCER, (uint32_t *)(m + l->bs_head), (uint32_t *)(m + l->bs_tail), m + l->bs_off, ring_bytes, 40) &&
	    !dh_ring_init(&f->gdesc, DH_RING_CONSUMER, (uint32_t *)(m + l->desc_head), (uint32_t *)(m + l->desc_tail), m + l->desc_off, l->desc_cap, 128) &&
	    !dh_ring_init(&f->grel, DH_RING_PRODUCER, (uint32_t *)(m + l->rel_head), (uint32_t *)(m + l->rel_tail), m + l->rel_off, l->rel_cap, 8), "guest rings");
}

/* The provider side is closed in the order the control path uses, then every name is checked. */
static void fx_close(Fx *f)
{
	mach_port_t b0 = f->c.bitstream.rx, b1 = f->c.release.rx;
	vdec_rings_unbind(f->r);
	vdec_rings_destroy(f->r);
	dh_pbell_close(&f->c.bitstream);
	dh_pbell_close(&f->c.release);
	CHECK(name_gone(b0) && name_gone(b1), "a doorbell of the provider is still there");
	mach_port_destruct(mach_task_self(), f->space, 0, 0);
	mach_port_destruct(mach_task_self(), f->desc, 0, 0);
	mach_vm_deallocate(mach_task_self(), (mach_vm_address_t)(uintptr_t)f->mem, f->l.total);
	mach_vm_deallocate(mach_task_self(), (mach_vm_address_t)(uintptr_t)f->slots, (uint64_t)f->c.slots * SLOT_BYTES);
}

/* A record from the guest: payload, flags, token, times. Returns 1 if it fitted. Rings the bitstream doorbell. */
static int gsubmit(Fx *f, uint32_t flags, uint64_t token, int64_t pts, int64_t dts, uint32_t ts, const void *payload, uint32_t len)
{
	dh_vdec_record h;
	uint32_t done = 0;
	memset(&h, 0, sizeof h);
	h.len = len;
	h.flags = flags;
	dh_set_u64(&h.pts_lo, &h.pts_hi, (uint64_t)pts);
	dh_set_u64(&h.dts_lo, &h.dts_hi, (uint64_t)dts);
	h.timescale = ts;
	dh_set_u64(&h.token_lo, &h.token_hi, token);
	CHECK(!dh_ring_write(&f->gbs, &h.flags, payload, len, &done), "write");
	if (done)
		dh_bell_ring(f->c.bitstream.tx);
	return (int)done;
}

static void fill(uint8_t *p, uint32_t n, uint32_t seed)
{
	for (uint32_t i = 0; i < n; i++)
		p[i] = (uint8_t)(seed * 31 + i * 7 + (i >> 8));
}

static int poll_bell(mach_port_t rx) { return dh_bell_wait(rx, 0) == DH_OK; }

/* Every size up to the largest record, with the ring wrapping under them: each record comes out once, whole, with its fields, and every
 * pop rings the space doorbell. */
static void t_roundtrip(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	uint32_t max = (64 << 10) / 2 - 44;
	uint8_t *pay = malloc(max), *want = malloc(max);
	uint32_t sizes[] = { 0, 1, max, max - 1, 7, 4096, 12345 };
	for (uint32_t i = 0; i < 3000; i++) {
		uint32_t n = i < 7 ? sizes[i] : (uint32_t)(i * 2654435761u) % (max + 1);
		fill(pay, n, i);
		CHECK(gsubmit(&f, i & 1 ? DH_VREC_KEYFRAME : 0, 0x100000000ull * i + i, (int64_t)i * 1001 - 5, (int64_t)i * 1001 - 9, 90000 + i % 7, pay, n),
		    "record %u of %u bytes did not fit in an empty ring", i, n);
		vdec_rec r;
		CHECK(f.io.pop(f.io.ctx, &r, 0) == 1, "record %u: no pop", i);
		fill(want, n, i);
		CHECK(r.len == n && !memcmp(r.data, want, n) && r.flags == (i & 1 ? VDEC_REC_KEYFRAME : 0u) && r.token == 0x100000000ull * i + i &&
		    r.pts.value == (int64_t)i * 1001 - 5 && r.dts.value == (int64_t)i * 1001 - 9 && r.pts.timescale == (int32_t)(90000 + i % 7),
		    "record %u: len %zu flags %x token %llx pts %lld", i, r.len, r.flags, r.token, r.pts.value);
		CHECK(poll_bell(f.space), "record %u: no space doorbell after the pop", i);
		CHECK(f.io.pop(f.io.ctx, &r, 0) == 0, "record %u: a second record", i);
	}
	CHECK(!vdec_rings_test_poisoned(f.r), "poisoned");
	free(pay);
	free(want);
	fx_close(&f);
}

static unsigned g_hook_at;
static Fx *g_hook_fx;
static void hook_grow_len(void *arg)
{
	(void)arg;
	uint32_t huge = 0x7fff0000u;
	memcpy(g_hook_fx->mem + g_hook_fx->l.bs_off + g_hook_at, &huge, 4); /* the guest rewrites the length after the peek */
}

/* The length the provider checked is the length it uses: the guest changes the prefix between the peek and the read. */
static void t_latest_peek(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	uint8_t pay[100], want[100];
	fill(pay, sizeof pay, 9);
	CHECK(gsubmit(&f, 0, 1, 2, 3, 90000, pay, sizeof pay), "submit");
	g_hook_fx = &f;
	g_hook_at = f.gbs.own - (4 + 40 + sizeof pay); /* the record starts at 0 */
	vdec_rings_test_after_peek(hook_grow_len, NULL);
	vdec_rec r;
	CHECK(f.io.pop(f.io.ctx, &r, 0) == 1, "pop");
	vdec_rings_test_after_peek(NULL, NULL);
	fill(want, sizeof want, 9);
	CHECK(r.len == sizeof pay && !memcmp(r.data, want, sizeof want), "the length was read again: %zu", r.len);
	fx_close(&f);
}

/* One hostile thing at a time: pop returns -1 and keeps returning -1, the ring is poisoned, and the descriptor ring still works so that
 * the engine can end the stream. */
typedef void (*tamper_fn)(Fx *f);
static void p_len_huge(Fx *f)
{
	gsubmit(f, 0, 1, 1, 1, 1, "x", 1);
	uint32_t v = 0x7fffffffu;
	memcpy(f->mem + f->l.bs_off, &v, 4);
}
static void p_len_over_have(Fx *f)
{
	gsubmit(f, 0, 1, 1, 1, 1, "x", 1);
	uint32_t v = 5000;
	memcpy(f->mem + f->l.bs_off, &v, 4);
}
static void p_head_far(Fx *f) { dh_ring_store((uint32_t *)(f->mem + f->l.bs_head), f->c.ring_bytes + 1); }
static void p_head_partial(Fx *f) { dh_ring_store((uint32_t *)(f->mem + f->l.bs_head), 10); }
static void p_head_back(Fx *f)
{
	uint8_t b = 0;
	gsubmit(f, 0, 1, 1, 1, 1, &b, 1);
	vdec_rec r;
	CHECK(f->io.pop(f->io.ctx, &r, 0) == 1, "the first record");
	gsubmit(f, 0, 2, 1, 1, 1, &b, 1);
	dh_ring_store((uint32_t *)(f->mem + f->l.bs_head), 0); /* an index that goes back */
}

static void t_poison(void)
{
	static const struct { const char *name; tamper_fn fn; } cases[] = {
		{ "length above half the ring", p_len_huge }, { "length above what was published", p_len_over_have },
		{ "head a ring ahead", p_head_far }, { "a partial record", p_head_partial }, { "head goes back", p_head_back },
	};
	for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
		Fx f;
		fx_open(&f, 64 << 10, 4);
		cases[i].fn(&f);
		vdec_rec r;
		CHECK(f.io.pop(f.io.ctx, &r, 0) == -1, "%s: pop did not fail", cases[i].name);
		dh_ring_store((uint32_t *)(f.mem + f.l.bs_head), f.gbs.own); /* the guest puts it right: too late */
		CHECK(f.io.pop(f.io.ctx, &r, 0) == -1 && f.io.pop(f.io.ctx, &r, 50) == -1 && (vdec_rings_test_poisoned(f.r) & 1) &&
		    !vdec_rings_has_record0(f.r), "%s: not for good", cases[i].name);
		vdec_desc d = { .kind = VDEC_FRAME_DROPPED, .flags = VDEC_FF_TERMINAL, .status = VDEC_E_INVAL, .pts = kCMTimeInvalid };
		CHECK(f.io.publish(f.io.ctx, &d) == 1, "%s: the terminal descriptor cannot go out", cases[i].name);
		fx_close(&f);
	}
}

/* Flags are the engine's to judge: a record with a flag nobody knows, or FORMAT with another flag, has sound framing, so it comes out as
 * it was sent, the ring is not poisoned, and the record behind it is read as well. */
static void t_flags(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	static const uint32_t flags[] = { 0x100, DH_VREC_FORMAT | DH_VREC_KEYFRAME, 0x80000000u | DH_VREC_BARRIER, 0 };
	for (uint32_t i = 0; i < 4; i++)
		CHECK(gsubmit(&f, flags[i], i + 1, 5, 5, 1, "xy", 2), "submit %u", i);
	for (uint32_t i = 0; i < 4; i++) {
		vdec_rec r;
		CHECK(f.io.pop(f.io.ctx, &r, 0) == 1 && r.flags == flags[i] && r.token == i + 1 && r.len == 2, "record %u came back as flags %x", i, r.flags);
	}
	CHECK(!vdec_rings_test_poisoned(f.r), "a flag poisoned the bitstream");
	fx_close(&f);
}

/* Record 0 is complete and a FORMAT record, and nothing else counts. */
static void t_record0(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	CHECK(!vdec_rings_has_record0(f.r), "empty");
	uint8_t avcc[8] = { 1 };
	gsubmit(&f, DH_VREC_KEYFRAME, 1, 0, 0, 1, avcc, 8);
	CHECK(!vdec_rings_has_record0(f.r), "a keyframe record is no record 0");
	fx_close(&f);
	fx_open(&f, 64 << 10, 4);
	gsubmit(&f, DH_VREC_FORMAT, 1, 0, 0, 1, avcc, 8);
	CHECK(vdec_rings_has_record0(f.r) && vdec_rings_has_record0(f.r), "record 0");
	vdec_rec r;
	CHECK(f.io.pop(f.io.ctx, &r, 0) == 1 && (r.flags & VDEC_REC_FORMAT) && r.len == 8, "record 0 is popped after the look");
	fx_close(&f);
}


/* Both sides wait on doorbells and neither may lose a wake-up: a guest that fills the ring and a provider that pops slowly, 2000 records of
 * 30000 bytes in a ring that holds two. Every wake-up is a bell, so no wait slice may run out (count the slices of both sides). */
typedef struct {
	Fx *f;
	unsigned n;
	atomic_uint g_expired;
} Wk;

static void *guest_main(void *p)
{
	Wk *w = p;
	uint8_t *pay = malloc(30000);
	for (unsigned i = 0; i < w->n; i++) {
		fill(pay, 30000, i);
		while (!gsubmit(w->f, 0, i, i, i, 1, pay, 30000))
			if (dh_bell_wait(w->f->space, 100000) == DH_E_TIMEOUT)
				atomic_fetch_add(&w->g_expired, 1);
		if (i % 64 == 0)
			usleep(2000); /* now and then the provider waits for the guest */
	}
	free(pay);
	return NULL;
}

static void t_wake(void)
{
	Fx f;
	Wk w = { .f = &f, .n = 2000 };
	fx_open(&f, 64 << 10, 4);
	pthread_t g;
	pthread_create(&g, NULL, guest_main, &w);
	uint8_t *want = malloc(30000);
	for (unsigned i = 0; i < w.n; i++) {
		vdec_rec r;
		if (i % 5 == 0)
			usleep(1000); /* a slow consumer: the ring is full when the guest looks */
		CHECK(f.io.pop(f.io.ctx, &r, 20000) == 1, "record %u did not come: the wake-up was lost", i);
		fill(want, 30000, i);
		CHECK(r.len == 30000 && !memcmp(r.data, want, 30000) && r.token == i, "record %u is wrong", i);
	}
	pthread_join(g, NULL);
	/* A starved thread can miss a 100 ms slice (this runs on loaded machines, also under TSan); a lost wake-up costs a slice for every record. */
	CHECK(atomic_load(&w.g_expired) + vdec_rings_test_expired(f.r) < 25, "wait slices ran out: guest %u, provider %u", atomic_load(&w.g_expired),
	    vdec_rings_test_expired(f.r));
	free(want);
	fx_close(&f);
}

/* A lost space bell that the next bell would hide: t_wake keeps pops coming, so a lost bell is followed by another and nobody notices. Here
 * the provider takes ONE record per round and then does nothing until the guest has woken: the guest fills the ring, is surely blocked in
 * its wait (the provider gives it a few ms), and only that one bell can wake it. 150 rounds, so that a bell lost in 1 of 128 is hit. A
 * wait that ran out its slice is the failure; on a loaded machine the allowance is one. */
typedef struct {
	Fx *f;
	unsigned rounds;
	atomic_uint full, woke, expired;
} Ls;

static void *lockstep_guest(void *p)
{
	Ls *l = p;
	uint8_t pay[1000];
	uint64_t tok = 0;
	memset(pay, 0x5c, sizeof pay);
	for (unsigned r = 0; r < l->rounds; r++) {
		while (gsubmit(l->f, 0, tok, tok, tok, 1, pay, sizeof pay))
			tok++;
		atomic_store(&l->full, r + 1);
		if (dh_bell_wait(l->f->space, 3000000) == DH_E_TIMEOUT)
			atomic_fetch_add(&l->expired, 1);
		atomic_store(&l->woke, r + 1);
	}
	return NULL;
}

static void t_wake_lockstep(void)
{
	Fx f;
	Ls l = { .f = &f, .rounds = 150 };
	fx_open(&f, 64 << 10, 4);
	pthread_t g;
	pthread_create(&g, NULL, lockstep_guest, &l);
	for (unsigned r = 0; r < l.rounds; r++) {
		vdec_rec rec;
		while (atomic_load(&l.full) != r + 1)
			usleep(200);
		usleep(3000); /* the guest is blocked in its wait */
		CHECK(f.io.pop(f.io.ctx, &rec, 5000) == 1, "round %u: no record", r);
		while (atomic_load(&l.woke) != r + 1)
			usleep(200);
	}
	pthread_join(g, NULL);
	CHECK(!atomic_load(&l.expired), "%u of %u rounds ended by the slice, not by the space bell", atomic_load(&l.expired), l.rounds);
	fx_close(&f);
}

/* A wait of 350 ms with nothing to read ends after 350 ms, in slices of 100 ms: three of them run out, the last one is the rest. A loaded
 * machine can stretch a slice past the next one, so two also pass; a wait that is not cut into slices has none. */
static void t_slices(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	vdec_rec r;
	uint64_t t0 = now_ms();
	CHECK(f.io.pop(f.io.ctx, &r, 350) == 0, "pop");
	uint64_t dt = now_ms() - t0;
	CHECK(dt >= 340 && dt < 1500 && vdec_rings_test_expired(f.r) >= 2 && vdec_rings_test_expired(f.r) <= 3, "%llu ms, %u slices", dt, vdec_rings_test_expired(f.r));
	t0 = now_ms();
	CHECK(f.io.pop(f.io.ctx, &r, 0) == 0 && now_ms() - t0 < 50, "a poll waited");
	fx_close(&f);
}

static void *pop_main(void *p)
{
	Fx *f = p;
	vdec_rec r;
	return (void *)(intptr_t)f->io.pop(f->io.ctx, &r, 60000);
}

/* A pop that waits for a minute is ended by wake() at once (by the message, not by the end of its slice), and the rings go away
 * in the control path's order with every name back. The bell thread pokes the engine for a release and ends at once on unbind. */
static void t_teardown(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	pthread_t t;
	pthread_create(&t, NULL, pop_main, &f);
	usleep(130000); /* one slice has run out */
	CHECK(vdec_rings_test_expired(f.r) == 1, "the waiter did not wait: %u", vdec_rings_test_expired(f.r));
	uint64_t t0 = now_ms();
	f.io.wake(f.io.ctx);
	void *rv;
	pthread_join(t, &rv);
	CHECK(!rv && vdec_rings_test_expired(f.r) == 1, "the wake-up came by the slice (%u slices)", vdec_rings_test_expired(f.r));
	CHECK(now_ms() - t0 < 80, "%llu ms to end a pop", now_ms() - t0);
	vdec_rec r;
	CHECK(f.io.pop(f.io.ctx, &r, 5000) == 0, "after the wake a pop still waits");
	fx_close(&f);

	fx_open(&f, 64 << 10, 4);
	CHECK(vdec_rings_bind(f.r, (vdec_engine *)&f) == DH_OK, "bind");
	f.bound = 1;
	CHECK(vdec_rings_live_threads() == 1, "the bell thread is not counted: %d", vdec_rings_live_threads());
	unsigned p0 = atomic_load(&g_pokes);
	dh_bell_ring(f.c.release.tx); /* a release or a consumed descriptor */
	for (int i = 0; i < 200 && atomic_load(&g_pokes) == p0; i++)
		usleep(5000);
	CHECK(atomic_load(&g_pokes) > p0, "the engine was not poked");
	usleep(120000);
	t0 = now_ms();
	vdec_rings_unbind(f.r);
	CHECK(now_ms() - t0 < 40, "%llu ms to unbind: the bell thread was not woken", now_ms() - t0);
	CHECK(vdec_rings_live_threads() == 0, "the bell thread is still counted after the unbind: %d", vdec_rings_live_threads());
	unsigned p1 = atomic_load(&g_pokes);
	usleep(250000);
	CHECK(atomic_load(&g_pokes) == p1, "poked after the unbind");
	fx_close(&f);
}

/* The timescale of a record must fit a CMTime: 1 to INT32_MAX. Anything else gives an invalid time, not a wrapped one. */
static void t_times(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	static const struct { uint32_t ts; int valid; } c[] = { { 0, 0 }, { 1, 1 }, { 0x7fffffffu, 1 }, { 0x80000000u, 0 }, { 0xffffffffu, 0 } };
	for (uint32_t i = 0; i < sizeof c / sizeof c[0]; i++) {
		vdec_rec r;
		CHECK(gsubmit(&f, 0, i, 123, 122, c[i].ts, "x", 1) && f.io.pop(f.io.ctx, &r, 0) == 1, "record %u", i);
		CHECK(CMTIME_IS_VALID(r.pts) == c[i].valid && CMTIME_IS_VALID(r.dts) == c[i].valid && (!c[i].valid || (r.pts.value == 123 && r.pts.timescale == (int32_t)c[i].ts)),
		    "timescale %x: pts valid %d", c[i].ts, CMTIME_IS_VALID(r.pts));
	}
	fx_close(&f);
}

/* The engine hands slot numbers back in its own words; a slot outside the table has no memory. */
static void t_slot(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	for (uint32_t i = 0; i < 4; i++)
		CHECK(f.io.slot_base(f.io.ctx, i) == f.slots + (uint64_t)i * SLOT_BYTES, "slot %u", i);
	CHECK(!f.io.slot_base(f.io.ctx, 4) && !f.io.slot_base(f.io.ctx, 5) && !f.io.slot_base(f.io.ctx, UINT32_MAX), "a slot past the table has memory");
	fx_close(&f);
}

/* Anything in a doorbell ends a wait and is destroyed unread, its rights too: the guest floods it with messages that carry a right and a
 * body too large for the receive buffer. */
static void junk(mach_port_t to, mach_port_t x)
{
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d; char pad[1000]; } m;
	memset(&m, 0, sizeof m);
	m.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	m.h.msgh_size = sizeof m;
	m.h.msgh_remote_port = to;
	m.h.msgh_id = 77;
	m.b.msgh_descriptor_count = 1;
	m.d = (mach_msg_port_descriptor_t){ x, 0, 0, MACH_MSG_TYPE_COPY_SEND, MACH_MSG_PORT_DESCRIPTOR };
	kern_return_t kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL);
	if (kr)
		mach_msg_destroy(&m.h); /* the queue holds one: the rest come back */
}

static void t_flood(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	mach_port_t x = gport();
	unsigned base = send_refs(x);
	for (int i = 0; i < 60; i++)
		junk(f.c.bitstream.tx, x), junk(f.c.release.tx, x);
	vdec_rec r;
	uint8_t b = 0;
	CHECK(gsubmit(&f, 0, 5, 0, 0, 1, &b, 1), "submit");
	uint64_t t0 = now_ms();
	CHECK(f.io.pop(f.io.ctx, &r, 5000) == 1 && now_ms() - t0 < 1000, "a record behind the junk");
	CHECK(f.io.pop(f.io.ctx, &r, 150) == 0, "pop");
	/* the release bell too: the bell thread takes the junk (each message ends its wait), pokes, and destroys it */
	CHECK(vdec_rings_bind(f.r, (vdec_engine *)&f) == DH_OK, "bind");
	f.bound = 1;
	for (int i = 0; i < 60; i++)
		junk(f.c.release.tx, x), usleep(1000);
	usleep(150000);
	vdec_rings_unbind(f.r);
	CHECK(send_refs(x) == base, "the rights in the junk were not released: %u, was %u", send_refs(x), base);
	mach_port_destruct(mach_task_self(), x, 0, 0);
	fx_close(&f);
}

static void pub(Fx *f, uint32_t i, int valid_pts)
{
	vdec_desc d = { .kind = VDEC_FRAME_FRAME, .flags = VDEC_FF_KEYFRAME, .slot = i % 2, .gen = i + 1, .status = 0, .host_status = -7, .token = 0x500000000ull + i,
	    .pts = valid_pts ? CMTimeMake(1000 + i, 600) : kCMTimeInvalid, .w = 64, .h = 48, .pixel_format = DH_VPIX_420V, .cicp = { 1, 2, 3 },
	    .full_range = 1, .n_planes = 2, .plane_offset = { 0, 4096, 0 }, .plane_bpr = { 64, 64, 0 }, .plane_height = { 48, 24, 0 } };
	CHECK(f->io.publish(f->io.ctx, &d) == 1, "publish %u", i);
	CHECK(poll_bell(f->desc), "publish %u: no descriptor doorbell", i);
}

/* Descriptors: 32 fit (slots 2), the 33rd waits; what the guest reads is what was published, in 128 bytes with a zero tail; the
 * guest's consumption comes back as credits, once; a tail that passes the head poisons the ring. */
static void t_desc(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 2);
	CHECK(f.l.desc_cap == 32 && f.io.tail_advanced(f.io.ctx) == 0, "cap %u", f.l.desc_cap);
	for (uint32_t i = 0; i < 32; i++)
		pub(&f, i, i % 3 != 0);
	vdec_desc d = { .kind = VDEC_FRAME_DROPPED, .pts = kCMTimeInvalid };
	CHECK(f.io.publish(f.io.ctx, &d) == 0, "a full ring took a descriptor");
	uint8_t rec[128 * 5];
	uint32_t done = 0;
	CHECK(!dh_ring_pop(&f.gdesc, rec, 5, &done) && done == 5, "guest pop");
	for (uint32_t i = 0; i < 5; i++) {
		dh_vdec_frame fr;
		memcpy(&fr, rec + 128 * i, sizeof fr);
		CHECK(fr.kind == DH_VFRAME_FRAME && fr.slot == i % 2 && fr.host_status == -7 && fr.flags == DH_VFF_KEYFRAME &&
		    dh_u64(fr.token_lo, fr.token_hi) == 0x500000000ull + i && fr.w == 64 && fr.h == 48 && fr.pixel_format == DH_VPIX_420V &&
		    fr.cicp_primaries == 1 && fr.cicp_transfer == 2 && fr.cicp_matrix == 3 && fr.full_range == 1 && fr.n_planes == 2 &&
		    fr.plane_offset[1] == 4096 && fr.plane_bytes_per_row[0] == 64 && fr.plane_height[1] == 24 &&
		    (i % 3 != 0 ? dh_u64(fr.pts_lo, fr.pts_hi) == 1000 + i && fr.timescale == 600 : !fr.timescale) && !fr.dur_lo && !fr.dur_hi, "descriptor %u", i);
		for (uint32_t k = sizeof fr; k < 128; k++)
			CHECK(!rec[128 * i + k], "descriptor %u: byte %u of the padding", i, k);
	}
	CHECK(f.io.tail_advanced(f.io.ctx) == 5 && f.io.tail_advanced(f.io.ctx) == 0, "credits");
	for (uint32_t i = 40; i < 45; i++)
		pub(&f, i, 1);
	CHECK(f.io.publish(f.io.ctx, &d) == 0, "a ring with the credits used took one more");
	dh_ring_store((uint32_t *)(f.mem + f.l.desc_tail), f.gdesc.own + 50); /* the guest consumed what was never published */
	CHECK(f.io.tail_advanced(f.io.ctx) == 0 && (vdec_rings_test_poisoned(f.r) & 2) && f.io.publish(f.io.ctx, &d) == 0, "a tail past the head");
	fx_close(&f);
}

/* Releases come out in order as {slot, generation}, a slot out of range is handed on for the engine to count, and an index that runs
 * away poisons the release ring only. */
static void t_release(void)
{
	Fx f;
	fx_open(&f, 64 << 10, 4);
	uint32_t slot = 0, gen = 0;
	CHECK(!f.io.pop_release(f.io.ctx, &slot, &gen), "a release from nowhere");
	uint32_t v[2][2] = { { 3, 9 }, { 99, 7 } }, done = 0;
	CHECK(!dh_ring_push(&f.grel, v, 2, &done) && done == 2, "guest push");
	dh_bell_ring(f.c.release.tx);
	CHECK(f.io.pop_release(f.io.ctx, &slot, &gen) && slot == 3 && gen == 9, "first release");
	CHECK(f.io.pop_release(f.io.ctx, &slot, &gen) && slot == 99 && gen == 7, "second release");
	CHECK(!f.io.pop_release(f.io.ctx, &slot, &gen), "a third");
	dh_ring_store((uint32_t *)(f.mem + f.l.rel_head), f.grel.own + f.l.rel_cap + 1);
	CHECK(!f.io.pop_release(f.io.ctx, &slot, &gen) && vdec_rings_test_poisoned(f.r) == 4, "a head a ring ahead");
	vdec_rec r;
	CHECK(f.io.pop(f.io.ctx, &r, 0) == 0, "the bitstream is not affected");
	fx_close(&f);
}

int main(int argc, char **argv)
{
	static const struct { const char *name; void (*fn)(void); } cases[] = {
		{ "roundtrip", t_roundtrip }, { "peek", t_latest_peek }, { "poison", t_poison }, { "record0", t_record0 }, { "desc", t_desc },
		{ "flags", t_flags }, { "times", t_times }, { "slot", t_slot }, { "release", t_release }, { "slices", t_slices }, { "flood", t_flood }, { "wake", t_wake }, { "lockstep", t_wake_lockstep }, { "teardown", t_teardown },
	};
	/* With a case's name as the argument, only that case runs: a mutant is proven by the case that is meant to see it. */
	for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++)
		if (argc < 2 || !strcmp(argv[1], cases[i].name))
			cases[i].fn();
	puts("vdec_rings_test OK");
	return 0;
}
