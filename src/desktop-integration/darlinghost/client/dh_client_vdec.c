// SPDX-License-Identifier: GPL-3.0-only
// dh_client_vdec: the client side of the video decode channel (dh_vdec_proto.h).
// Bell indices in dh_cchan: rx[0] = desc (also returned by dh_doorbell_port), rx[1] = space, tx[0] = bitstream, tx[1] = release.
// Regions in dh_cchan (all internal): id 1 = ring RW, DH_REGION_SLOT(0..slots-1) = slot RO.
#include "darlinghost.h"
#include "dh_bell.h"
#include "dh_client_call.h"
#include "dh_client_chan.h"
#include "dh_ring.h"
#include "dh_shared.h"
#include "dh_vdec_proto.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum { VDEC_REG_RING = 1u, VDEC_BELL_DESC = 0, VDEC_BELL_SPACE = 1, VDEC_BELL_BS = 0, VDEC_BELL_REL = 1 };

typedef struct vst {
	uint32_t handle, slots, slot_bytes, max_payload;
	pthread_mutex_t wmu, rmu, smu;
	dh_ring bs, desc, rel;
	uint8_t *slot_addr[VDEC_MAX_SLOTS];
	uint8_t slot_live[VDEC_MAX_SLOTS];
	uint32_t slot_gen[VDEC_MAX_SLOTS];
	dh_vdec_frame slot_frame[VDEC_MAX_SLOTS];
} vst;

static void vst_free(void *p)
{
	vst *st = p;
	pthread_mutex_destroy(&st->wmu);
	pthread_mutex_destroy(&st->rmu);
	pthread_mutex_destroy(&st->smu);
	free(st);
}

static uint64_t deadline_ns(uint32_t timeout_us, int *forever)
{
	*forever = (timeout_us == DH_WAIT_FOREVER);
	if (*forever) return 0;
	uint64_t now = dh_bell_now_ns(), add = (uint64_t)timeout_us * 1000u;
	return UINT64_MAX - now < add ? UINT64_MAX : now + add;
}

static int32_t wait_step(dh_cchan *c, uint32_t bell, int forever, uint64_t end, int *final_poll)
{
	if (dh_cchan_closing(c)) return DH_E_HANDLE;
	if (*final_poll) return DH_E_TIMEOUT;
	uint32_t rem = DH_WAIT_FOREVER;
	if (!forever) {
		uint64_t now = dh_bell_now_ns();
		if (now >= end) return DH_E_TIMEOUT;
		rem = (uint32_t)((end - now + 999) / 1000);
	}
	int32_t r = dh_cchan_wait(c, bell, rem);
	if (r == DH_E_TIMEOUT) {
		if (!forever && dh_bell_now_ns() >= end) *final_poll = 1;
		return DH_OK;
	}
	return r;
}

static int32_t ring_bell(dh_cchan *c, uint32_t bell)
{
	int32_t r = dh_cchan_ring(c, bell);
	return (r == DH_OK || r == DH_E_HANDLE || r == DH_E_DISCONNECTED || r == DH_E_PROVIDER_GONE) ? r : DH_E_PROVIDER;
}

static int32_t destroy_remote(uint32_t conn, uint32_t handle)
{
	dh_msg_vdec_destroy q = { .h = { .msgh_size = sizeof q, .msgh_id = DH_MSG_VDEC_DESTROY }, .handle = handle };
	dh_reply_buf m;
	return dh_call(conn, &q.h, sizeof(dh_msg_vdec_destroy_reply), 0, &m);
}

static void drop_reply_ports(const dh_reply_buf *m)
{
	for (uint32_t i = 0; i < VDEC_REPLY_PORTS; i++) {
		mach_port_t p = dh_reply_port(m, i);
		if (p != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), p);
	}
}

static int ports_distinct(const mach_port_t *ports, uint32_t n)
{
	for (uint32_t i = 0; i < n; i++) {
		if (!MACH_PORT_VALID(ports[i])) return 0;
		for (uint32_t j = i + 1; j < n; j++)
			if (ports[i] == ports[j]) return 0;
	}
	return 1;
}

static int32_t plane_row_bytes(const dh_vdec_frame *f, uint32_t p, uint64_t *out)
{
	if (f->pixel_format == DH_VPIX_BGRA && f->n_planes == 1 && p == 0) { *out = (uint64_t)f->w * 4; return DH_OK; }
	if ((f->pixel_format == DH_VPIX_420V || f->pixel_format == DH_VPIX_420F) && f->n_planes == 2 && p < 2) {
		*out = p == 0 ? (uint64_t)f->w : (((uint64_t)f->w + 1) / 2) * 2;
		return DH_OK;
	}
	return DH_E_PROVIDER;
}

static int frame_valid(const vst *st, const dh_vdec_frame *f)
{
	if (f->kind == DH_VFRAME_DROPPED || f->kind == DH_VFRAME_BARRIER) return 1;
	if (f->kind != DH_VFRAME_FRAME || f->slot >= st->slots || !f->w || !f->h ||
	    f->n_planes < 1 || f->n_planes > DH_VDEC_MAX_PLANES) return 0;
	for (uint32_t p = 0; p < f->n_planes; p++) {
		uint64_t min_row = 0, want_h = (f->pixel_format == DH_VPIX_BGRA || p == 0) ? (uint64_t)f->h : ((uint64_t)f->h + 1) / 2;
		if (plane_row_bytes(f, p, &min_row) != DH_OK || f->plane_bytes_per_row[p] < min_row || f->plane_height[p] != want_h)
			return 0;
		uint64_t size = (uint64_t)f->plane_bytes_per_row[p] * f->plane_height[p];
		if ((uint64_t)f->plane_offset[p] > st->slot_bytes || size > st->slot_bytes - f->plane_offset[p]) return 0;
	}
	return 1;
}

static int32_t init_rings(uint32_t conn, uint32_t handle, uint32_t ring_bytes, const dh_vdec_ring_layout_t *l, vst *st)
{
	dh_cchan *c = dh_cchan_enter(conn, handle, DH_CK_VDEC);
	if (!c) return DH_E_HANDLE;
	uint64_t ra = 0;
	int32_t r = dh_cchan_region(c, VDEC_REG_RING, &ra);
	if (r == DH_OK) {
		uint8_t *m = (uint8_t *)(uintptr_t)ra;
		r = dh_ring_init_bytes(&st->bs, DH_RING_PRODUCER, (uint32_t *)(m + l->bs_head), (uint32_t *)(m + l->bs_tail),
		                       m + l->bs_off, ring_bytes, VDEC_RECORD_EXTRA);
		if (r == DH_OK)
			r = dh_ring_init(&st->desc, DH_RING_CONSUMER, (uint32_t *)(m + l->desc_head), (uint32_t *)(m + l->desc_tail),
			                 m + l->desc_off, l->desc_cap, VDEC_DESC_SIZE);
		if (r == DH_OK)
			r = dh_ring_init(&st->rel, DH_RING_PRODUCER, (uint32_t *)(m + l->rel_head), (uint32_t *)(m + l->rel_tail),
			                 m + l->rel_off, l->rel_cap, VDEC_REL_SIZE);
	}
	for (uint32_t i = 0; r == DH_OK && i < st->slots; i++) {
		uint64_t sa = 0;
		r = dh_cchan_region(c, DH_REGION_SLOT(i), &sa);
		if (r == DH_OK) st->slot_addr[i] = (uint8_t *)(uintptr_t)sa;
	}
	dh_cchan_leave(c);
	return r;
}

static int32_t submit_locked(dh_cchan *c, vst *st, const dh_vdec_record *r, const void *payload, uint32_t buf_bytes, uint32_t timeout_us)
{
	int forever = 0, final_poll = (timeout_us == 0);
	uint64_t end = deadline_ns(timeout_us, &forever);
	int32_t res = DH_OK;
	pthread_mutex_lock(&st->wmu);
	for (;;) {
		uint32_t done = 0;
		if (dh_ring_write(&st->bs, &r->flags, payload, buf_bytes, &done)) { res = DH_E_PROVIDER; break; }
		if (done) { res = ring_bell(c, VDEC_BELL_BS); break; }
		if ((res = wait_step(c, VDEC_BELL_SPACE, forever, end, &final_poll)) != DH_OK) break;
	}
	pthread_mutex_unlock(&st->wmu);
	return res;
}

int32_t dh_vdec_create(uint32_t conn, const dh_vdec_desc *d, const void *extradata, uint32_t buf_bytes, uint32_t *s)
{
	if (!d || !s || !extradata || !buf_bytes) return DH_E_INVAL;
	uint32_t want_ring = d->ring_bytes ? d->ring_bytes : VDEC_RING_DEFAULT;
	uint32_t want_slots = d->slots ? d->slots : VDEC_SLOTS_DEFAULT;
	dh_vdec_ring_layout_t layout = { 0 };
	int layout_ok = dh_vdec_ring_layout(want_ring, want_slots, &layout) == DH_OK;
	if (layout_ok && buf_bytes > want_ring / 2u - (uint32_t)sizeof(dh_vdec_record)) return DH_E_TOO_BIG;
	int32_t r = dh_conn_check(conn, 0);
	if (r) return r;

	mach_port_t sp_rx = MACH_PORT_NULL, sp_tx = MACH_PORT_NULL, ds_rx = MACH_PORT_NULL, ds_tx = MACH_PORT_NULL, nul = MACH_PORT_NULL;
	if ((r = dh_cchan_bell_new(&sp_rx, &sp_tx)) != DH_OK) return r;
	if ((r = dh_cchan_bell_new(&ds_rx, &ds_tx)) != DH_OK) { dh_cchan_bell_free(&sp_rx, &sp_tx); return r; }
	dh_msg_vdec_create q = {
		.h = { .msgh_bits = MACH_MSGH_BITS_COMPLEX, .msgh_size = sizeof q, .msgh_id = DH_MSG_VDEC_CREATE },
		.b = { .msgh_descriptor_count = 2 },
		.space = { .name = sp_tx, .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR },
		.desc = { .name = ds_tx, .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR },
		.body = *d,
	};
	dh_reply_buf m;
	if ((r = dh_call(conn, &q.h, sizeof(dh_msg_vdec_create_reply), VDEC_REPLY_PORTS, &m)) != DH_OK) {
		dh_cchan_bell_free(&sp_rx, &nul);
		dh_cchan_bell_free(&ds_rx, &nul);
		return r;
	}

	dh_vdec_create_reply_body body;
	memcpy(&body, dh_reply_body(&m, VDEC_REPLY_PORTS), sizeof body);
	uint32_t handle = body.handle;
	dh_cchan *dup_c = handle ? dh_cchan_enter(conn, handle, DH_CK_VDEC) : NULL;
	int dup = dup_c != NULL;
	if (dup_c) dh_cchan_leave(dup_c);

	mach_port_t all_ports[2 + VDEC_REPLY_PORTS] = { ds_rx, sp_rx };
	uint32_t used_ports = VDEC_RP_SLOT0 + (layout_ok ? want_slots : 0);
	for (uint32_t i = 0; i < used_ports; i++) all_ports[2 + i] = dh_reply_port(&m, i);
	int ok = layout_ok && !dup && handle && body.ring_bytes == want_ring && body.slots == want_slots &&
	         body.ring_total_bytes == layout.total && body.slot_bytes &&
	         (body.slot_bytes % VDEC_REGION_GRANULE) == 0 && body.slot_bytes <= VDEC_SLOT_MAX &&
	         ports_distinct(all_ports, 2 + used_ports);
	for (uint32_t i = used_ports; ok && i < VDEC_REPLY_PORTS; i++)
		if (dh_reply_port(&m, i) != MACH_PORT_NULL) ok = 0;

	vst *st = ok ? calloc(1, sizeof *st) : NULL;
	if (!ok || !st) {
		free(st);
		drop_reply_ports(&m);
		dh_cchan_bell_free(&sp_rx, &nul);
		dh_cchan_bell_free(&ds_rx, &nul);
		if (handle && !dup) destroy_remote(conn, handle);
		return DH_E_PROVIDER;
	}
	st->handle = handle;
	st->slots = body.slots;
	st->slot_bytes = body.slot_bytes;
	st->max_payload = body.ring_bytes / 2u - (uint32_t)sizeof(dh_vdec_record);
	pthread_mutex_init(&st->wmu, NULL);
	pthread_mutex_init(&st->rmu, NULL);
	pthread_mutex_init(&st->smu, NULL);

	dh_cregion_desc regs[1 + VDEC_MAX_SLOTS];
	regs[0] = (dh_cregion_desc){ VDEC_REG_RING, dh_reply_port(&m, VDEC_RP_RING), body.ring_total_bytes, DH_MAP_READ | DH_MAP_WRITE, 1 };
	for (uint32_t i = 0; i < body.slots; i++)
		regs[1 + i] = (dh_cregion_desc){ DH_REGION_SLOT(i), dh_reply_port(&m, VDEC_RP_SLOT0 + i), body.slot_bytes, DH_MAP_READ, 1 };
	mach_port_t brx[DH_CCHAN_BELLS] = { ds_rx, sp_rx };
	mach_port_t btx[DH_CCHAN_BELLS] = { dh_reply_port(&m, VDEC_RP_BITSTREAM), dh_reply_port(&m, VDEC_RP_RELEASE) };
	if ((r = dh_cchan_add(conn, handle, DH_CK_VDEC, regs, 1 + body.slots, brx, btx, st, vst_free)) != DH_OK) {
		if (r == DH_E_PROVIDER) destroy_remote(conn, handle);
		return r == DH_E_HANDLE ? r : DH_E_PROVIDER;
	}

	r = init_rings(conn, handle, body.ring_bytes, &layout, st);
	if (r == DH_OK) {
		dh_cchan *c = dh_cchan_enter(conn, handle, DH_CK_VDEC);
		if (!c) r = DH_E_HANDLE;
		else {
			dh_vdec_record rec0 = { .len = buf_bytes, .flags = DH_VREC_FORMAT };
			r = submit_locked(c, st, &rec0, extradata, buf_bytes, 0);
			dh_cchan_leave(c);
		}
	}
	if (r == DH_OK) {
		dh_msg_vdec_start sq = { .h = { .msgh_size = sizeof sq, .msgh_id = DH_MSG_VDEC_START }, .handle = handle };
		dh_reply_buf sm;
		r = dh_call(conn, &sq.h, sizeof(dh_msg_vdec_start_reply), 0, &sm);
	}
	if (r != DH_OK) { dh_cchan_remove(conn, handle); destroy_remote(conn, handle); return r; }
	*s = handle;
	return DH_OK;
}

int32_t dh_vdec_submit(uint32_t conn, uint32_t s, const dh_vdec_record *r, const void *payload, uint32_t buf_bytes, uint32_t timeout_us)
{
	if (!r || (!payload && buf_bytes) || r->len != buf_bytes) return DH_E_INVAL;
	int32_t st_err = dh_conn_check(conn, 1);
	dh_cchan *c = st_err ? NULL : dh_cchan_enter(conn, s, DH_CK_VDEC);
	if (st_err || !c) return st_err ? st_err : DH_E_HANDLE;
	vst *st = dh_cchan_kind(c);
	st_err = buf_bytes > st->max_payload ? DH_E_TOO_BIG : submit_locked(c, st, r, payload, buf_bytes, timeout_us);
	dh_cchan_leave(c);
	return st_err;
}

int32_t dh_vdec_next(uint32_t conn, uint32_t s, dh_vdec_frame *f, uint32_t timeout_us)
{
	if (!f) return DH_E_INVAL;
	int32_t r = dh_conn_check(conn, 1);
	dh_cchan *c = r ? NULL : dh_cchan_enter(conn, s, DH_CK_VDEC);
	if (r || !c) return r ? r : DH_E_HANDLE;
	vst *st = dh_cchan_kind(c);
	int forever = 0, final_poll = (timeout_us == 0);
	uint64_t end = deadline_ns(timeout_us, &forever);
	for (;;) {
		uint8_t rec[VDEC_DESC_SIZE];
		uint32_t done = 0;
		pthread_mutex_lock(&st->rmu);
		r = dh_ring_pop(&st->desc, rec, 1, &done);
		pthread_mutex_unlock(&st->rmu);
		if (r) { r = DH_E_PROVIDER; break; }
		if (done) {
			dh_vdec_frame tmp;
			memcpy(&tmp, rec, sizeof tmp);
			if (!frame_valid(st, &tmp)) { r = DH_E_PROVIDER; break; }
			if (tmp.kind == DH_VFRAME_FRAME) {
				pthread_mutex_lock(&st->smu);
				if (st->slot_live[tmp.slot]) r = DH_E_PROVIDER;
				else { st->slot_live[tmp.slot] = 1; st->slot_gen[tmp.slot]++; st->slot_frame[tmp.slot] = tmp; }
				pthread_mutex_unlock(&st->smu);
				if (r) break;
			}
			*f = tmp;
			break;
		}
		if ((r = wait_step(c, VDEC_BELL_DESC, forever, end, &final_poll)) != DH_OK) break;
	}
	dh_cchan_leave(c);
	return r;
}

int32_t dh_vdec_copy_frame(uint32_t conn, uint32_t s, uint32_t slot, void *dst, uint32_t buf_bytes, const dh_plane_layout *layout)
{
	if (!dst || !layout) return DH_E_INVAL;
	int32_t r = dh_conn_check(conn, 1);
	dh_cchan *c = r ? NULL : dh_cchan_enter(conn, s, DH_CK_VDEC);
	if (r || !c) return r ? r : DH_E_HANDLE;
	vst *st = dh_cchan_kind(c);
	pthread_mutex_lock(&st->smu);
	if (slot >= st->slots || !st->slot_live[slot]) {
		r = DH_E_INVAL;
	} else {
		dh_vdec_frame sf = st->slot_frame[slot];
		const uint8_t *src = st->slot_addr[slot];
		if (layout->n_planes != sf.n_planes) r = DH_E_INVAL;
		else {
			uint64_t row[DH_VDEC_MAX_PLANES] = { 0 };
			for (uint32_t p = 0; p < sf.n_planes; p++) {
				if (plane_row_bytes(&sf, p, &row[p]) != DH_OK || layout->bytes_per_row[p] < row[p]) { r = DH_E_INVAL; break; }
				uint64_t span = (uint64_t)(sf.plane_height[p] - 1) * layout->bytes_per_row[p] + row[p];
				if ((uint64_t)layout->dst_offset[p] > buf_bytes || span > buf_bytes - layout->dst_offset[p]) { r = DH_E_TOO_BIG; break; }
			}
			for (uint32_t p = 0; r == DH_OK && p < sf.n_planes; p++)
				for (uint32_t y = 0; y < sf.plane_height[p]; y++)
					dh_shared_out((uint8_t *)dst + (size_t)layout->dst_offset[p] + (size_t)y * layout->bytes_per_row[p],
					              src + (size_t)sf.plane_offset[p] + (size_t)y * sf.plane_bytes_per_row[p], (size_t)row[p]);
		}
	}
	pthread_mutex_unlock(&st->smu);
	dh_cchan_leave(c);
	return r;
}

int32_t dh_vdec_release(uint32_t conn, uint32_t s, uint32_t slot)
{
	int32_t r = dh_conn_check(conn, 1);
	dh_cchan *c = r ? NULL : dh_cchan_enter(conn, s, DH_CK_VDEC);
	if (r || !c) return r ? r : DH_E_HANDLE;
	vst *st = dh_cchan_kind(c);
	pthread_mutex_lock(&st->smu);
	if (slot >= st->slots || !st->slot_live[slot]) r = DH_E_INVAL;
	else {
		uint32_t pair[2] = { slot, st->slot_gen[slot] }, done = 0;
		r = (dh_ring_push(&st->rel, pair, 1, &done) || !done) ? DH_E_PROVIDER : DH_OK;
		if (r == DH_OK) st->slot_live[slot] = 0;
	}
	pthread_mutex_unlock(&st->smu);
	if (r == DH_OK) r = ring_bell(c, VDEC_BELL_REL);
	dh_cchan_leave(c);
	return r;
}

int32_t dh_vdec_flush(uint32_t conn, uint32_t s, uint32_t token_lo, uint32_t token_hi, uint32_t timeout_us)
{
	dh_vdec_record rec = { .flags = DH_VREC_BARRIER, .token_lo = token_lo, .token_hi = token_hi };
	return dh_vdec_submit(conn, s, &rec, NULL, 0, timeout_us);
}

int32_t dh_vdec_destroy(uint32_t conn, uint32_t s)
{
	dh_cchan *c = dh_cchan_enter(conn, s, DH_CK_VDEC);
	if (!c) return DH_E_HANDLE;
	dh_cchan_leave(c);
	dh_cchan_remove(conn, s);
	return destroy_remote(conn, s);
}
