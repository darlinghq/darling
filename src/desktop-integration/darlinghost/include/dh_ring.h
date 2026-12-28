// SPDX-License-Identifier: GPL-3.0-only
// dh_ring: ring v1, the shared-memory ring between a guest program and dh-provider. Internal, not installed. Header-only and
// freestanding: it allocates and maps nothing and calls nothing but memcpy. The caller says where the ring lies, so a ring can sit
// anywhere inside a larger region.
//
// Shared memory holds two index words (uint32, little-endian, free-running, each on its own 128-byte line) and a data area. The
// producer writes head, the consumer writes tail, and head - tail is the fill level. Both words are 0 when the memory is created. The
// sides may then init in any order, and one may already publish before the other's init. Init once per side; to reuse the memory, stop
// both sides and zero both words first. Init does not touch shared memory. Everything else is in dh_ring, which each side keeps in
// PRIVATE memory: capacity and record size are the caller's own values and are never read from shared memory.
//
// Two flavours. A record ring holds fixed-size records and counts its indices and capacity in records. A byte ring counts in bytes
// and holds records of [uint32 payload length][extra fixed bytes][payload], which may split at the end of the data area. With
// extra = 40 such a record is a dh_vdec_record followed by its payload.
//
// The peer is hostile. Each shared word is read once into a local, and only the checked local is used. A side never reads back the
// index it writes. An index or length that breaks the rules makes the ring object return DH_E_DISCONNECTED from then on: the shared
// state cannot be trusted again, so the caller closes the channel; the peer learns of it only from that. The CONTENT of a record is not checked here. It is copied out
// once; the caller validates its copy.
//
// Doorbells: ring one after EVERY publish (push, write) and EVERY release (pop, read, pop_slot) that moved something. There is no waiting flag,
// and callers must not add an "only if it was empty" or "only if it was full" shortcut. Release/acquire does not order the store of
// one's own word before the load of the peer's, so both sides can read old values and both decide not to ring: a lost wake-up. A
// shortcut would need a sequentially consistent fence between that store and that load on BOTH sides.
//
// A published record cannot be changed: a producer that coalesces does so in its own queue, before the push.
// A full or empty ring is DH_OK with a count of 0. One thread at a time may use a dh_ring or dh_slots object. If one
// thread lends slots and another takes them back, the dh_slots object needs the caller's lock.
#ifndef DH_RING_H
#define DH_RING_H
#include <stddef.h>
#include <stdint.h>
#include "darlinghost.h"

#if !defined(__BYTE_ORDER__) || __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "dh_ring.h: little-endian only; for a big-endian guest the bridge runs the ring on the host side"
#endif

#define DH_RING_LINE 128u /* hw.cachelinesize on Apple silicon */
#define DH_RING_PRODUCER 1u
#define DH_RING_CONSUMER 2u

typedef struct dh_ring {
	uint32_t *mine;         /* the shared index this side writes */
	const uint32_t *theirs; /* the shared index the peer writes */
	uint8_t *data;
	uint32_t side, cap;
	uint32_t unit;  /* bytes per index step: the record size, or 1 for a byte ring */
	uint32_t fixed; /* byte ring: length prefix plus extra bytes; 0 for a record ring */
	uint32_t own;   /* what *mine should hold */
	uint32_t seen;  /* the last valid value of *theirs */
	uint32_t cur;   /* byte ring consumer: whole size of the record dh_ring_peek accepted, 0 if none */
	int32_t err;    /* sticky */
} dh_ring;

// The only accesses to the shared index words.
static inline uint32_t dh_ring_load(const uint32_t *p) { return __atomic_load_n(p, __ATOMIC_ACQUIRE); }
static inline void dh_ring_store(uint32_t *p, uint32_t v) { __atomic_store_n(p, v, __ATOMIC_RELEASE); }

#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define DH_RING_BYTE_COPY 1
#endif
#endif
static inline void dh_ring_copy(void *dst, const void *src, size_t n) {
#ifdef DH_RING_BYTE_COPY
	// ThreadSanitizer (Xcode, clang 17) does not see what memcpy touches. The barrier stops clang from making a memcpy of the loop.
	uint8_t *d = (uint8_t *)dst;
	const uint8_t *s = (const uint8_t *)src;
	for (size_t i = 0; i < n; i++) { d[i] = s[i]; __asm__ volatile("" : : : "memory"); }
#else
	if (n) __builtin_memcpy(dst, src, n);
#endif
	// The peer may write src at any time. Without this clang does read it again after the caller's check, when the checked copy is
	// passed on by value (tests/ring_barrier.sh).
	__asm__ volatile("" : : : "memory");
}

static inline int32_t dh_ring_fail(dh_ring *r) { return r->err = DH_E_DISCONNECTED; }

// n index steps starting at index `at`, in at most two pieces.
static inline void dh_ring_in(dh_ring *r, uint32_t at, const void *src, uint32_t n) {
	uint32_t pos = at & (r->cap - 1), first = r->cap - pos;
	if (first > n) first = n;
	dh_ring_copy(r->data + (size_t)pos * r->unit, src, (size_t)first * r->unit);
	if (n > first) dh_ring_copy(r->data, (const uint8_t *)src + (size_t)first * r->unit, (size_t)(n - first) * r->unit);
}
static inline void dh_ring_out(const dh_ring *r, uint32_t at, void *dst, uint32_t n) {
	uint32_t pos = at & (r->cap - 1), first = r->cap - pos;
	if (first > n) first = n;
	dh_ring_copy(dst, r->data + (size_t)pos * r->unit, (size_t)first * r->unit);
	if (n > first) dh_ring_copy((uint8_t *)dst + (size_t)first * r->unit, r->data, (size_t)(n - first) * r->unit);
}

// Whether an index word's line and the data have no byte in common. No sum, so it also holds at the end of the address space.
static inline int dh_ring_clear(uintptr_t word, uintptr_t d, uint64_t bytes) {
	uintptr_t l = word & ~(uintptr_t)(DH_RING_LINE - 1);
	return d >= l ? d - l >= DH_RING_LINE : l - d >= bytes;
}

static inline int32_t dh_ring_setup(dh_ring *r, uint32_t side, uint32_t *head, uint32_t *tail, void *data, uint32_t cap, uint32_t unit,
                                    uint32_t fixed) {
	uintptr_t h = (uintptr_t)head, t = (uintptr_t)tail, d = (uintptr_t)data, line = ~(uintptr_t)(DH_RING_LINE - 1);
	uint64_t bytes = (uint64_t)cap * unit;
	if (!r) return DH_E_INVAL;
	r->mine = 0; r->theirs = 0; r->data = 0;
	r->side = r->cap = r->unit = r->fixed = r->own = r->seen = r->cur = 0;
	r->err = DH_E_INVAL; // an object whose init failed refuses every call
	if (!head || !tail || !data || (side != DH_RING_PRODUCER && side != DH_RING_CONSUMER)) return DH_E_INVAL;
	if (!cap || (cap & (cap - 1)) || !unit) return DH_E_INVAL; // the largest uint32 power of two is 2^31, the limit
	if ((h | t) % sizeof(uint32_t) || (h & line) == (t & line)) return DH_E_INVAL;
	if (bytes > UINTPTR_MAX - d) return DH_E_INVAL;
	if (!dh_ring_clear(h, d, bytes)) return DH_E_INVAL; // the data must stay off both index lines
	if (!dh_ring_clear(t, d, bytes)) return DH_E_INVAL;
	r->mine = side == DH_RING_PRODUCER ? head : tail;
	r->theirs = side == DH_RING_PRODUCER ? tail : head;
	r->data = (uint8_t *)data;
	r->side = side; r->cap = cap; r->unit = unit; r->fixed = fixed;
	return r->err = DH_OK;
}

// Record ring: cap records of rec bytes. cap is a power of two up to 2^31; the data area needs no alignment.
static inline int32_t dh_ring_init(dh_ring *r, uint32_t side, uint32_t *head, uint32_t *tail, void *data, uint32_t cap, uint32_t rec) {
	return dh_ring_setup(r, side, head, tail, data, cap, rec, 0);
}

// Byte ring: cap bytes, a power of two up to 2^31, with `extra` fixed bytes after each length prefix. A whole record (4 + extra +
// payload) is at most cap / 2 bytes.
static inline int32_t dh_ring_init_bytes(dh_ring *r, uint32_t side, uint32_t *head, uint32_t *tail, void *data, uint32_t cap, uint32_t extra) {
	int32_t e = dh_ring_setup(r, side, head, tail, data, cap, 1, 4);
	if (e) return e;
	if (cap / 2 < 4 || extra > cap / 2 - 4) return r->err = DH_E_INVAL;
	r->fixed = 4 + extra;
	return DH_OK;
}

// The validator, and the only reader of the peer's index. *n: for the producer the free space, for the consumer what is ready, in
// records or bytes. The peer's index may only move forward: a producer accepts seen <= tail <= own, a consumer
// seen <= head <= own + cap, both in modular order.
static inline int32_t dh_ring_avail(dh_ring *r, uint32_t *n) {
	uint32_t v, limit;
	if (!n) return DH_E_INVAL;
	*n = 0;
	if (r->err) return r->err;
	v = dh_ring_load(r->theirs);
	limit = r->side == DH_RING_PRODUCER ? r->own - r->seen : r->cap - (r->seen - r->own);
	if (v - r->seen > limit) return dh_ring_fail(r);
	r->seen = v;
	*n = r->side == DH_RING_PRODUCER ? r->cap - (r->own - v) : v - r->own;
	return DH_OK;
}

// Pushes up to n records; *done is how many fitted.
static inline int32_t dh_ring_push(dh_ring *r, const void *recs, uint32_t n, uint32_t *done) {
	uint32_t room;
	int32_t e = dh_ring_avail(r, done);
	if (e) return e;
	room = *done; *done = 0;
	if (r->side != DH_RING_PRODUCER || r->fixed || (n && !recs)) return DH_E_INVAL;
	if (n > room) n = room;
	if (!n) return DH_OK;
	dh_ring_in(r, r->own, recs, n);
	r->own += n;
	dh_ring_store(r->mine, r->own);
	*done = n;
	return DH_OK;
}

// Pops up to n records; *done is how many there were.
static inline int32_t dh_ring_pop(dh_ring *r, void *recs, uint32_t n, uint32_t *done) {
	uint32_t ready;
	int32_t e = dh_ring_avail(r, done);
	if (e) return e;
	ready = *done; *done = 0;
	if (r->side != DH_RING_CONSUMER || r->fixed || (n && !recs)) return DH_E_INVAL;
	if (n > ready) n = ready;
	if (!n) return DH_OK;
	dh_ring_out(r, r->own, recs, n);
	r->own += n;
	dh_ring_store(r->mine, r->own);
	*done = n;
	return DH_OK;
}

// Writes one byte-ring record. *done is 1, or 0 if there is no room for it now. DH_E_TOO_BIG: it can never fit.
static inline int32_t dh_ring_write(dh_ring *r, const void *extra, const void *payload, uint32_t len, uint32_t *done) {
	uint32_t room;
	int32_t e = dh_ring_avail(r, done);
	if (e) return e;
	room = *done; *done = 0;
	if (r->side != DH_RING_PRODUCER || !r->fixed || (r->fixed > 4 && !extra) || (len && !payload)) return DH_E_INVAL;
	if (len > r->cap / 2 - r->fixed) return DH_E_TOO_BIG;
	if (r->fixed + len > room) return DH_OK;
	dh_ring_in(r, r->own, &len, 4);
	dh_ring_in(r, r->own + 4, extra, r->fixed - 4);
	dh_ring_in(r, r->own + r->fixed, payload, len);
	r->own += r->fixed + len;
	dh_ring_store(r->mine, r->own);
	*done = 1;
	return DH_OK;
}

// Looks at the next byte-ring record: *ready is 1 or 0, *len its payload length, extra receives the extra bytes. Nothing is released,
// so there is nothing to ring for. dh_ring_read then uses the length accepted here and does not read the prefix again. A second peek
// reads prefix and extra again, so only the values of the latest peek count.
static inline int32_t dh_ring_peek(dh_ring *r, void *extra, uint32_t *len, uint32_t *ready) {
	uint32_t have, l;
	int32_t e = dh_ring_avail(r, ready);
	if (e) return e;
	have = *ready; *ready = 0;
	if (r->side != DH_RING_CONSUMER || !r->fixed || (r->fixed > 4 && !extra) || !len) return DH_E_INVAL;
	if (!have) return DH_OK;
	if (have < r->fixed) return dh_ring_fail(r); // a producer publishes whole records only
	dh_ring_out(r, r->own, &l, 4);
	if (l > r->cap / 2 - r->fixed || l > have - r->fixed) return dh_ring_fail(r);
	dh_ring_out(r, r->own + 4, extra, r->fixed - 4);
	r->cur = r->fixed + l;
	*len = l;
	*ready = 1;
	return DH_OK;
}

// Copies out the payload of the record dh_ring_peek found, and releases it. DH_E_TOO_BIG if it exceeds payload_bytes:
// the record stays, and the caller calls read again with a larger buffer, without a new peek. A record cannot be skipped, so a consumer
// needs a buffer of up to cap / 2 - 4 - extra bytes, or it closes the channel.
static inline int32_t dh_ring_read(dh_ring *r, void *payload, uint32_t payload_bytes) {
	uint32_t len;
	if (r->err) return r->err;
	if (!r->cur) return DH_E_INVAL;
	len = r->cur - r->fixed;
	if (len > payload_bytes) return DH_E_TOO_BIG;
	if (len && !payload) return DH_E_INVAL;
	dh_ring_out(r, r->own + r->fixed, payload, len);
	r->own += r->cur;
	r->cur = 0;
	dh_ring_store(r->mine, r->own);
	return DH_OK;
}

// Slots lent to the peer, which returns them through a record ring of uint32 slot numbers (the release ring). Private, like dh_ring.
#define DH_SLOTS_MAX 32u
typedef struct dh_slots { uint32_t count, held; /* one bit per slot */ } dh_slots;

static inline int32_t dh_slots_init(dh_slots *s, uint32_t count) {
	if (!s) return DH_E_INVAL;
	*s = (dh_slots){ 0, 0 };
	if (!count || count > DH_SLOTS_MAX) return DH_E_INVAL;
	s->count = count;
	return DH_OK;
}

// Call before the peer can learn of the slot. DH_E_INVAL if there is no such slot or the peer still holds it.
static inline int32_t dh_slots_lend(dh_slots *s, uint32_t slot) {
	if (slot >= s->count || (s->held >> slot & 1)) return DH_E_INVAL;
	s->held |= 1u << slot;
	return DH_OK;
}

// Pops one slot number from the release ring. A slot that the peer does not hold (never lent, no such slot, or released twice) breaks
// the ring like a bad index.
static inline int32_t dh_ring_pop_slot(dh_ring *r, dh_slots *s, uint32_t *slot, uint32_t *done) {
	uint32_t v = 0;
	int32_t e;
	if (done) *done = 0;
	if (!done || !s || !slot || (!r->err && r->unit != 4)) return DH_E_INVAL;
	e = dh_ring_pop(r, &v, 1, done);
	if (e || !*done) return e;
	*done = 0;
	if (v >= s->count || !(s->held >> v & 1)) return dh_ring_fail(r);
	s->held &= ~(1u << v);
	*slot = v;
	*done = 1;
	return DH_OK;
}

#endif
