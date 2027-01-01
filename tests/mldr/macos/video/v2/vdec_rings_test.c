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
static void p_flags(Fx *f) { gsubmit(f, 0x100, 1, 1, 1, 1, "x", 1); }
static void p_format_plus(Fx *f) { gsubmit(f, DH_VREC_FORMAT | DH_VREC_KEYFRAME, 1, 1, 1, 1, "x", 1); }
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
		{ "unknown flag", p_flags }, { "FORMAT with another flag", p_format_plus }, { "length above half the ring", p_len_huge },
		{ "length above what was published", p_len_over_have }, { "head a ring ahead", p_head_far }, { "a partial record", p_head_partial },
		{ "head goes back", p_head_back },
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

int main(void)
{
	t_roundtrip();
	t_latest_peek();
	t_poison();
	t_record0();
	puts("vdec_rings_test OK");
	return 0;
}
