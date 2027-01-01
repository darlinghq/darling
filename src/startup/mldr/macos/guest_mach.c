/* SPDX-License-Identifier: GPL-3.0-only */
/* Mach message conversion between guest ABIs and the host's. See guest_mach.h. */
#include "guest_mach.h"
#include <mach/mach_vm.h>
#include <stdlib.h>
#include <string.h>

enum {
	HDR = 24,          /* mach_msg_header_t is 24 bytes in every ABI */
	DESC_TYPE_AT = 11, /* the descriptor type byte is at offset 11 in every descriptor of every ABI */
	TRL_MIN = 8,       /* type and size */
	TRL_AUDIT = 52,    /* end of the audit token: what both sides lay out alike */
	TRL_CTX_HOST = 60, /* context trailer: adds an 8-byte context on the host, 4 bytes for a 32-bit guest */
	TRL_AV_HOST = 68,  /* AV trailer: adds two words */
	GUEST_PAGE = 4096, /* the guests' page size */
	/* the most port names the kernel takes in one array (it answers MACH_SEND_MSG_TOO_LARGE above); a count, not a size */
	OOL_PORTS_MAX = 16384, /* arch-lint: not-page */
};

static bool be_of(const struct guest_mach *gm) { return gm->abi == GM_ABI_PPC; }
static bool wide_of(const struct guest_mach *gm) { return gm->abi == GM_ABI_X86_64; }

static uint32_t rd32(const uint8_t *p, bool be)
{
	return be ? (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]
	          : (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

static uint16_t rd16(const uint8_t *p, bool be) { return be ? (uint16_t)(p[0] << 8 | p[1]) : (uint16_t)(p[1] << 8 | p[0]); }

static uint64_t rd64(const uint8_t *p, bool be)
{
	uint64_t lo = rd32(p, be), hi = rd32(p + 4, be);
	return be ? lo << 32 | hi : hi << 32 | lo;
}

static void wr32(uint8_t *p, uint32_t v, bool be)
{
	for (int i = 0; i < 4; i++) p[be ? 3 - i : i] = (uint8_t)(v >> (8 * i));
}

static void wr16(uint8_t *p, uint16_t v, bool be)
{
	p[be ? 1 : 0] = (uint8_t)v;
	p[be ? 0 : 1] = (uint8_t)(v >> 8);
}

static void wr64(uint8_t *p, uint64_t v, bool be)
{
	wr32(p, (uint32_t)(be ? v >> 32 : v), be);
	wr32(p + 4, (uint32_t)(be ? v : v >> 32), be);
}

/* One descriptor with every field of every kind. The guest layouts are mach_msg_*32_t (i386, PPC) and *64_t (x86_64, host);
 * the flag bytes sit at the same offsets on both byte orders because bitfields fill from the low bit on LE and the high on BE. */
struct gm_desc {
	uint8_t type, disp, dealloc, copy;
	uint16_t gflags;
	uint32_t name, size; /* size: bytes for OOL memory, count for an OOL port array */
	uint64_t ctx, addr;
};

static bool is_ool(uint8_t type)
{
	return type == MACH_MSG_OOL_DESCRIPTOR || type == MACH_MSG_OOL_PORTS_DESCRIPTOR || type == MACH_MSG_OOL_VOLATILE_DESCRIPTOR;
}

static unsigned desc_size(uint8_t type, bool wide) { return type == MACH_MSG_PORT_DESCRIPTOR || !wide ? 12 : 16; }

static void desc_get(const uint8_t *p, bool wide, bool be, struct gm_desc *d)
{
	memset(d, 0, sizeof *d);
	d->type = p[DESC_TYPE_AT];
	d->disp = p[10];
	if (is_ool(d->type)) {
		d->dealloc = p[8];
		d->copy = p[9];
		d->addr = wide ? rd64(p, be) : rd32(p, be);
		d->size = rd32(p + (wide ? 12 : 4), be);
	} else if (d->type == MACH_MSG_PORT_DESCRIPTOR) {
		d->name = rd32(p, be);
	} else if (d->type == MACH_MSG_GUARDED_PORT_DESCRIPTOR) {
		d->gflags = rd16(p + 8, be);
		d->ctx = wide ? rd64(p, be) : rd32(p, be);
		d->name = rd32(p + (wide ? 12 : 4), be);
	}
}

static void desc_put(uint8_t *p, bool wide, bool be, const struct gm_desc *d)
{
	memset(p, 0, desc_size(d->type, wide));
	p[DESC_TYPE_AT] = d->type;
	p[10] = d->disp;
	if (is_ool(d->type)) {
		p[8] = d->dealloc;
		p[9] = d->copy;
		if (wide) wr64(p, d->addr, be); else wr32(p, (uint32_t)d->addr, be);
		wr32(p + (wide ? 12 : 4), d->size, be);
	} else if (d->type == MACH_MSG_PORT_DESCRIPTOR) {
		wr32(p, d->name, be);
	} else if (d->type == MACH_MSG_GUARDED_PORT_DESCRIPTOR) {
		wr16(p + 8, d->gflags, be);
		if (wide) wr64(p, d->ctx, be); else wr32(p, (uint32_t)d->ctx, be);
		wr32(p + (wide ? 12 : 4), d->name, be);
	}
}

static void hdr_copy(uint8_t *dst, bool dbe, const uint8_t *src, bool sbe)
{
	for (int i = 0; i < HDR; i += 4) wr32(dst + i, rd32(src + i, sbe), dbe);
}

/* The whole guest pages a range covers: what can_unmap is asked and what unmap is given. */
static void page_range(uint64_t addr, uint64_t len, uint64_t *lo, uint64_t *n)
{
	*lo = addr & ~(uint64_t)(GUEST_PAGE - 1);
	*n = ((addr + len + GUEST_PAGE - 1) & ~(uint64_t)(GUEST_PAGE - 1)) - *lo;
}

/* Would a guest region of len bytes at gaddr be visible to this guest? A 32-bit one addresses below 4 GiB. */
static bool fits_guest(const struct guest_mach *gm, uint64_t gaddr, uint64_t len)
{
	return wide_of(gm) || gaddr + len <= (uint64_t)1 << 32;
}

/* Give up the rights named in a kernel-made port array, by the array's disposition. */
static void destroy_names(const uint32_t *names, uint32_t n, uint8_t disp)
{
	for (uint32_t w = 0; w < n; w++) {
		if (!names[w]) continue;
		if (disp == MACH_MSG_TYPE_MOVE_RECEIVE) mach_port_mod_refs(mach_task_self(), names[w], MACH_PORT_RIGHT_RECEIVE, -1);
		else mach_port_deallocate(mach_task_self(), names[w]);
	}
}

static void release(const struct guest_mach *gm, struct guest_mach_send *st)
{
	for (uint32_t i = 0; i < st->nool; i++) {
		struct gm_ool *o = &st->ool[i];
		if (o->pinned) gm->ops.unpin(gm->ops.arg, o->gaddr, o->len);
		free(o->copy_buf);
		o->pinned = false;
		o->copy_buf = NULL;
	}
}

static void free_state(struct guest_mach_send *st)
{
	free(st->ool);
	st->ool = NULL;
	st->nool = st->cap = 0;
}

/* Pin what an out-of-line descriptor points at and aim the host descriptor at it, with deallocate cleared: the kernel must
 * not unmap our window; we do that after the send, through the guest's own map. A range we cannot pin is sent from the guard. */
static kern_return_t ool_to_host(const struct guest_mach *gm, struct guest_mach_send *st, uint32_t i, struct gm_desc *d)
{
	const bool ports = d->type == MACH_MSG_OOL_PORTS_DESCRIPTOR;
	if (st->nool == st->cap) {
		uint32_t cap = st->cap ? st->cap * 2 : 8;
		struct gm_ool *n = realloc(st->ool, (size_t)cap * sizeof *n);
		if (!n) return MACH_SEND_NO_BUFFER;
		st->ool = n;
		st->cap = cap;
	}
	struct gm_ool *o = &st->ool[st->nool++];
	*o = (struct gm_ool){ .idx = i, .active = true, .dealloc = d->dealloc, .type = d->type, .copy = d->copy, .gaddr = d->addr,
		.len = ports ? (uint64_t)d->size * 4 : d->size };
	d->dealloc = 0;
	/* A physical copy is charged to the kernel's per-message copy limit (fails from 8 MiB), a deallocating send never is:
	 * send a virtual copy when the guest asked to deallocate, and give its own copy value back on a failed send. */
	if (!ports && o->dealloc) d->copy = MACH_MSG_VIRTUAL_COPY;
	if (o->len == 0) { /* the kernel ignores the address of an empty range */
		d->addr = 0;
		return MACH_MSG_SUCCESS;
	}
	const void *p = NULL;
	bool allowed = true;
	if (o->dealloc && gm->ops.can_unmap) {
		uint64_t lo, n;
		page_range(o->gaddr, o->len, &lo, &n);
		allowed = gm->ops.can_unmap(gm->ops.arg, lo, n);
	}
	if (allowed && !(ports && be_of(gm) && st->ports_over)) p = gm->ops.pin(gm->ops.arg, o->gaddr, o->len, false);
	if (p && ports && be_of(gm)) { /* the kernel reads names as little endian: send a swapped copy */
		uint8_t *buf = malloc(o->len);
		if (!buf) {
			gm->ops.unpin(gm->ops.arg, o->gaddr, o->len);
			return MACH_SEND_NO_BUFFER;
		}
		for (uint32_t w = 0; w < d->size; w++) wr32(buf + 4 * w, rd32((const uint8_t *)p + 4 * w, true), false);
		gm->ops.unpin(gm->ops.arg, o->gaddr, o->len);
		o->copy_buf = buf;
		p = buf;
	} else if (p) {
		o->pinned = true;
	}
	if (!p) {
		p = gm->ops.guard;
		if (st->first_bad < 0) st->first_bad = (int)i;
	}
	o->sent = p;
	d->addr = (uintptr_t)p;
	return MACH_MSG_SUCCESS;
}

/* Sum the names of all port arrays of the message, in 64 bits, before anything is allocated. The walk stops at the
 * first descriptor it cannot size; prepare reports that error itself. */
static uint64_t total_port_names(const struct guest_mach *gm, const uint8_t *gmsg, uint32_t gsize, uint32_t n)
{
	const bool be = be_of(gm), wide = wide_of(gm);
	uint64_t total = 0;
	uint32_t gi = HDR + 4;
	for (uint32_t i = 0; i < n && gsize - gi >= 12; i++) {
		uint8_t type = gmsg[gi + DESC_TYPE_AT];
		if (type > MACH_MSG_DESCRIPTOR_MAX || gsize - gi < desc_size(type, wide)) break;
		if (type == MACH_MSG_OOL_PORTS_DESCRIPTOR) {
			struct gm_desc d;
			desc_get(gmsg + gi, wide, be, &d);
			total += d.size;
		}
		gi += desc_size(type, wide);
	}
	return total;
}

static kern_return_t prepare(const struct guest_mach *gm, const uint8_t *gmsg, uint32_t gsize,
    uint8_t *hmsg, uint32_t hcap, uint32_t *hsize, struct guest_mach_send *st)
{
	const bool be = be_of(gm), wide = wide_of(gm);
	memset(st, 0, sizeof *st);
	st->first_bad = st->first_rights = -1;
	if (gsize < HDR || (gsize & 3)) return MACH_SEND_MSG_TOO_SMALL;
	if (hcap < HDR) return MACH_SEND_TOO_LARGE;
	hdr_copy(hmsg, false, gmsg, be);
	uint32_t gi = HDR, hi = HDR;
	if (rd32(gmsg, be) & MACH_MSGH_BITS_COMPLEX) {
		if (gsize < HDR + 4 || hcap < HDR + 4) return MACH_SEND_MSG_TOO_SMALL;
		uint32_t n = rd32(gmsg + HDR, be);
		wr32(hmsg + HDR, n, false);
		gi = hi = HDR + 4;
		st->ndesc = n;
		st->ports_over = total_port_names(gm, gmsg, gsize, n) >= OOL_PORTS_MAX;
		for (uint32_t i = 0; i < n; i++) {
			if (gsize - gi < 12) return MACH_SEND_MSG_TOO_SMALL;
			uint8_t type = gmsg[gi + DESC_TYPE_AT];
			if (type > MACH_MSG_DESCRIPTOR_MAX) return MACH_SEND_INVALID_TYPE;
			if (gsize - gi < desc_size(type, wide)) return MACH_SEND_MSG_TOO_SMALL;
			if (hcap - hi < desc_size(type, true)) return MACH_SEND_TOO_LARGE;
			struct gm_desc d;
			desc_get(gmsg + gi, wide, be, &d);
			if (type != MACH_MSG_OOL_DESCRIPTOR && type != MACH_MSG_OOL_VOLATILE_DESCRIPTOR) {
				if (st->first_rights < 0) st->first_rights = (int)i;
				st->nrights++;
			}
			if (is_ool(type)) {
				kern_return_t kr = ool_to_host(gm, st, i, &d);
				if (kr) return kr;
			}
			desc_put(hmsg + hi, true, false, &d);
			gi += desc_size(type, wide);
			hi += desc_size(type, true);
		}
	}
	/* gi and hi never pass gsize and hcap, so the differences cannot wrap; a sum of guest values could */
	if (gsize - gi > hcap - hi) return MACH_SEND_TOO_LARGE;
	memcpy(hmsg + hi, gmsg + gi, gsize - gi);
	hi += gsize - gi;
	wr32(hmsg + 4, hi, false);
	st->gsize = gsize;
	*hsize = st->hsize = hi;
	return MACH_MSG_SUCCESS;
}

kern_return_t guest_mach_send_prepare(const struct guest_mach *gm, const uint8_t *gmsg, uint32_t gsize,
    uint8_t *hmsg, uint32_t hcap, uint32_t *hsize, struct guest_mach_send *st)
{
	kern_return_t kr = prepare(gm, gmsg, gsize, hmsg, hcap, hsize, st);
	if (kr) {
		release(gm, st);
		free_state(st);
	}
	return kr;
}

static void unmap_guest(const struct guest_mach *gm, uint64_t addr, uint64_t len)
{
	uint64_t lo, n;
	page_range(addr, len, &lo, &n);
	gm->ops.unmap(gm->ops.arg, lo, n);
}

/* The kernel handed a timed-out or interrupted send back in hmsg: rebuild the guest's message from it. */
static void restore(const struct guest_mach *gm, const struct guest_mach_send *st, uint8_t *hmsg, uint8_t *gmsg)
{
	const bool be = be_of(gm), wide = wide_of(gm);
	hdr_copy(gmsg, be, hmsg, false);
	uint32_t hi = HDR, gi = HDR;
	if (st->ndesc || (rd32(hmsg, false) & MACH_MSGH_BITS_COMPLEX)) {
		wr32(gmsg + HDR, st->ndesc, be);
		hi = gi = HDR + 4;
		uint32_t k = 0;
		for (uint32_t i = 0; i < st->ndesc; i++) {
			struct gm_desc d;
			desc_get(hmsg + hi, true, false, &d);
			const struct gm_ool *o = k < st->nool && st->ool[k].idx == i ? &st->ool[k++] : NULL;
			if (o && o->len) {
				const uint32_t *names = (const uint32_t *)(uintptr_t)d.addr;
				const bool ports = o->type == MACH_MSG_OOL_PORTS_DESCRIPTOR;
				d.addr = o->gaddr;
				d.dealloc = o->dealloc;
				d.copy = o->copy;
				if (!ports) {
					d.size = (uint32_t)o->len; /* a kernel that reports address 0 reports size 0 too: the guest's own length */
				} else if (!names) {
					d.size = 0; /* address 0 with a count: never read, an empty array with the kernel's error */
				} else { /* the rights came back under new names: the guest's array must say so */
					uint8_t *p = gm->ops.pin(gm->ops.arg, o->gaddr, o->len, true);
					uint64_t ga = o->gaddr, len = o->len;
					if (!p && !gm->ops.map(gm->ops.arg, len, &ga)) {
						uint64_t lo, n;
						page_range(ga, len, &lo, &n);
						if (fits_guest(gm, ga, n)) p = gm->ops.pin(gm->ops.arg, ga, len, true);
						if (p) { /* a new array: the guest does not know it exists, so it owns it and must deallocate it */
							d.addr = ga;
							d.dealloc = 1;
						} else {
							gm->ops.unmap(gm->ops.arg, lo, n);
						}
					}
					for (uint32_t w = 0; p && w < d.size; w++) wr32(p + 4 * w, names[w], be);
					if (p) gm->ops.unpin(gm->ops.arg, ga, len);
					else destroy_names(names, d.size, d.disp); /* nowhere to tell the guest the new names: give the rights up */
				}
				if (names && (const void *)names != o->sent) mach_vm_deallocate(mach_task_self(), (mach_vm_address_t)names, o->len);
			}
			desc_put(gmsg + gi, wide, be, &d);
			hi += desc_size(d.type, true);
			gi += desc_size(d.type, wide);
		}
	}
	memcpy(gmsg + gi, hmsg + hi, st->hsize - hi);
	wr32(gmsg + 4, st->gsize, be);
}

kern_return_t guest_mach_send_finish(const struct guest_mach *gm, struct guest_mach_send *st, kern_return_t kr,
    uint8_t *hmsg, uint8_t *gmsg)
{
	/* the kernel may OR copy-out errors (MACH_MSG_VM_SPACE, MACH_MSG_IPC_SPACE...) into a code: compare the code itself */
	const kern_return_t code = kr & ~MACH_MSG_MASK;
	if (code == MACH_SEND_TIMED_OUT || code == MACH_SEND_INTERRUPTED) restore(gm, st, hmsg, gmsg);
	release(gm, st); /* after restore: a swapped copy sent unchanged is also what the kernel hands back */
	for (uint32_t k = 0; k < st->nool; k++) {
		const struct gm_ool *o = &st->ool[k];
		const int i = (int)o->idx;
		bool taken = kr == MACH_MSG_SUCCESS || (code == MACH_SEND_INVALID_MEMORY && i < st->first_bad) ||
		    (code == MACH_SEND_INVALID_RIGHT && (i < st->first_rights || (st->nrights == 1 && i == st->first_rights)));
		if (taken && o->active && o->dealloc && o->len) unmap_guest(gm, o->gaddr, o->len);
	}
	free_state(st);
	return kr;
}

/* Host trailer to guest trailer; returns the guest trailer size or 0 for a size the kernel never produces. */
static uint32_t trailer_from_host(const struct guest_mach *gm, const uint8_t *h, uint32_t hsz, uint8_t *g)
{
	const bool be = be_of(gm);
	if (hsz != TRL_MIN && hsz != 12 && hsz != 20 && hsz != TRL_AUDIT && hsz != TRL_CTX_HOST && hsz != TRL_AV_HOST) return 0;
	if (wide_of(gm)) {
		memcpy(g, h, hsz);
		return hsz;
	}
	uint32_t n = hsz < TRL_AUDIT ? hsz : TRL_AUDIT;
	for (uint32_t i = 0; i < n; i += 4) wr32(g + i, rd32(h + i, false), be);
	uint32_t gsz = hsz;
	if (hsz >= TRL_CTX_HOST) {
		wr32(g + 52, (uint32_t)rd64(h + 52, false), be);
		gsz = hsz - 4;
		if (hsz == TRL_AV_HOST) {
			wr32(g + 56, rd32(h + 60, false), be);
			wr32(g + 60, rd32(h + 64, false), be);
		}
	}
	wr32(g + 4, gsz, be);
	return gsz;
}

/* Destroy a received host message: its rights and its out-of-line memory. mach_msg_destroy frees the arrays of a message the
 * kernel delivered but skips VOLATILE descriptors, so every out-of-line part is released here first (names in a port array
 * by disposition: a receive right loses its receive reference, the others one user reference) and its descriptor emptied; then
 * mach_msg_destroy handles the header and the inline rights. The walk stays inside hlen: a message whose descriptors do not fit
 * or have an unknown type (the kernel never delivers one) is released as far as it goes, and mach_msg_destroy is not called. */
void guest_mach_destroy_host(uint8_t *hmsg, uint32_t hlen)
{
	if (hlen < HDR) return;
	uint32_t hsize = rd32(hmsg + 4, false);
	if (hsize > hlen) hsize = hlen;
	bool valid = true;
	if (rd32(hmsg, false) & MACH_MSGH_BITS_COMPLEX) {
		uint32_t at = HDR + 4, n = hsize >= at ? rd32(hmsg + HDR, false) : 0;
		valid = hsize >= at;
		for (uint32_t i = 0; valid && i < n; i++) {
			if (hsize - at < 12 || hmsg[at + DESC_TYPE_AT] > MACH_MSG_DESCRIPTOR_MAX || hsize - at < desc_size(hmsg[at + DESC_TYPE_AT], true)) {
				valid = false;
				break;
			}
			struct gm_desc d;
			desc_get(hmsg + at, true, false, &d);
			if (is_ool(d.type) && d.addr && d.size) {
				const uint32_t *names = (const uint32_t *)(uintptr_t)d.addr;
				if (d.type == MACH_MSG_OOL_PORTS_DESCRIPTOR) destroy_names(names, d.size, d.disp);
				mach_vm_deallocate(mach_task_self(), d.addr, d.type == MACH_MSG_OOL_PORTS_DESCRIPTOR ? (uint64_t)d.size * 4 : d.size);
				d.addr = d.size = 0;
				desc_put(hmsg + at, true, false, &d);
			}
			at += desc_size(d.type, true);
		}
	}
	if (valid) mach_msg_destroy((mach_msg_header_t *)hmsg);
}

struct gm_region {
	uint64_t gaddr, glen;          /* the guest's fresh copy */
	mach_vm_address_t haddr, hlen; /* the host's, to free once the message is converted */
};

/* Copy what the host's descriptor points at into a fresh guest region and aim the descriptor at it. The region is recorded
 * in *r before anything can fail, so the caller can give it back. */
static bool ool_to_guest(const struct guest_mach *gm, struct gm_desc *d, struct gm_region *r)
{
	const bool ports = d->type == MACH_MSG_OOL_PORTS_DESCRIPTOR;
	const uint64_t len = ports ? (uint64_t)d->size * 4 : d->size;
	if (len == 0) {
		d->addr = 0;
		return true;
	}
	r->haddr = d->addr;
	r->hlen = len;
	if (!d->addr || gm->ops.map(gm->ops.arg, len, &r->gaddr)) return false;
	r->glen = (len + GUEST_PAGE - 1) & ~(uint64_t)(GUEST_PAGE - 1);
	if (!fits_guest(gm, r->gaddr, r->glen)) return false;
	uint8_t *p = gm->ops.pin(gm->ops.arg, r->gaddr, len, true);
	if (!p) return false;
	const uint8_t *src = (const uint8_t *)(uintptr_t)d->addr;
	if (ports && be_of(gm)) for (uint32_t w = 0; w < d->size; w++) wr32(p + 4 * w, rd32(src + 4 * w, false), true);
	else memcpy(p, src, len);
	gm->ops.unpin(gm->ops.arg, r->gaddr, len);
	d->addr = r->gaddr;
	return true;
}

static kern_return_t recv_convert(const struct guest_mach *gm, uint8_t *hmsg, uint32_t hlen, uint8_t *gmsg,
    uint32_t gcap, uint32_t *gtotal)
{
	const bool be = be_of(gm), wide = wide_of(gm);
	if (hlen < HDR) return MACH_RCV_INVALID_DATA;
	uint32_t hsize = rd32(hmsg + 4, false);
	if (hsize < HDR || hsize > hlen || hlen - hsize < TRL_MIN) return MACH_RCV_INVALID_DATA;
	uint32_t hsz_trl = rd32(hmsg + hsize + 4, false);
	if (hsz_trl > hlen - hsize) return MACH_RCV_INVALID_DATA;
	uint8_t trl[TRL_AV_HOST];
	uint32_t gtrl = trailer_from_host(gm, hmsg + hsize, hsz_trl, trl);
	if (!gtrl) return MACH_RCV_INVALID_DATA;
	/* size pass: the guest message is smaller by the descriptor difference */
	uint32_t hi = HDR, gsz = HDR, n = 0, nool = 0;
	const bool cplx = rd32(hmsg, false) & MACH_MSGH_BITS_COMPLEX;
	if (cplx) {
		if (hsize < HDR + 4) return MACH_RCV_INVALID_DATA;
		n = rd32(hmsg + HDR, false);
		hi = gsz = HDR + 4;
		for (uint32_t i = 0; i < n; i++) {
			if (hsize - hi < 12) return MACH_RCV_INVALID_DATA;
			uint8_t type = hmsg[hi + DESC_TYPE_AT];
			if (type > MACH_MSG_DESCRIPTOR_MAX) return MACH_RCV_INVALID_TYPE;
			if (hsize - hi < desc_size(type, true)) return MACH_RCV_INVALID_DATA;
			hi += desc_size(type, true);
			gsz += desc_size(type, wide);
			nool += is_ool(type);
		}
	}
	uint64_t total = (uint64_t)gsz + (hsize - hi) + gtrl;
	if (total > UINT32_MAX) return MACH_RCV_INVALID_DATA;
	*gtotal = (uint32_t)total;
	if (total > gcap) return MACH_RCV_TOO_LARGE;
	hdr_copy(gmsg, be, hmsg, false);
	struct gm_region *reg = calloc(nool ? nool : 1, sizeof *reg);
	if (!reg) { /* nothing is changed yet: same outcome as a full window */
		guest_mach_destroy_host(hmsg, hlen);
		return MACH_RCV_BODY_ERROR | MACH_MSG_VM_SPACE;
	}
	uint32_t ri = 0;
	hi = gsz = HDR;
	if (cplx) {
		wr32(gmsg + HDR, n, be);
		hi = gsz = HDR + 4;
		for (uint32_t i = 0; i < n; i++) {
			struct gm_desc d;
			desc_get(hmsg + hi, true, false, &d);
			if (is_ool(d.type) && !ool_to_guest(gm, &d, &reg[ri++])) {
				/* window full: give the guest regions back and destroy the message with its rights and host memory */
				for (uint32_t j = 0; j < ri; j++)
					if (reg[j].glen) gm->ops.unmap(gm->ops.arg, reg[j].gaddr, reg[j].glen);
				free(reg);
				guest_mach_destroy_host(hmsg, hlen);
				return MACH_RCV_BODY_ERROR | MACH_MSG_VM_SPACE;
			}
			desc_put(gmsg + gsz, wide, be, &d);
			hi += desc_size(d.type, true);
			gsz += desc_size(d.type, wide);
		}
	}
	memcpy(gmsg + gsz, hmsg + hi, hsize - hi);
	gsz += hsize - hi;
	wr32(gmsg + 4, gsz, be);
	memcpy(gmsg + gsz, trl, gtrl);
	for (uint32_t i = 0; i < ri; i++)
		if (reg[i].hlen) mach_vm_deallocate(mach_task_self(), reg[i].haddr, reg[i].hlen);
	free(reg);
	return MACH_MSG_SUCCESS;
}

kern_return_t guest_mach_recv_convert(const struct guest_mach *gm, uint8_t *hmsg, uint32_t hlen, uint8_t *gmsg,
    uint32_t gcap, uint32_t *gtotal)
{
	kern_return_t kr = recv_convert(gm, hmsg, hlen, gmsg, gcap, gtotal);
	if (kr == MACH_RCV_INVALID_DATA || kr == MACH_RCV_INVALID_TYPE) guest_mach_destroy_host(hmsg, hlen);
	return kr;
}
