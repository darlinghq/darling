/* SPDX-License-Identifier: GPL-3.0-only */
/* The data path of the loopback: submit, flush, next, release and copy_frame. See lb_int.h. */
#include "lb_int.h"

/* Puts one record on the bitstream; the engine copies the payload, so the caller's buffer is free on return. */
static int32_t push(session *s, uint32_t flags, uint64_t token, CMTime pts, CMTime dts, const void *p, uint32_t len,
    uint32_t timeout_us)
{
	uint64_t total = (uint64_t)REC_HDR + len;
	if (total > s->ring_bytes / 2)
		return DH_E_TOO_BIG;
	rec *r = calloc(1, sizeof *r + len);
	if (!r)
		abort();
	r->flags = flags;
	r->len = len;
	r->token = token;
	r->pts = pts;
	r->dts = dts;
	if (len)
		lb_copy(r->data, p, len);
	deadline d;
	lb_dl_init(&d, timeout_us);
	int32_t e = 0;
	pthread_mutex_lock(&lb_G);
	while (!(e = lb_state(s)) && s->used + total > s->ring_bytes)
		if (lb_dl_wait(s, &d)) {
			if (!(e = lb_state(s)) && s->used + total > s->ring_bytes)
				e = DH_E_TIMEOUT;
			break;
		}
	if (!e) {
		if (s->tail)
			s->tail->next = r;
		else
			s->head = r;
		s->tail = r;
		s->used += total;
		pthread_cond_broadcast(&s->cv);
	}
	pthread_mutex_unlock(&lb_G);
	if (e)
		free(r);
	return e;
}

int32_t dh_vdec_submit(uint32_t conn, uint32_t h, const dh_vdec_record *r, const void *payload, uint32_t buf_bytes,
    uint32_t timeout_us)
{
	session *s;
	int32_t e = lb_acquire(conn, h, &s);
	if (e)
		return e;
	if (!r || r->len != buf_bytes || (buf_bytes && !payload))
		e = DH_E_INVAL;
	else {
		CMTime pts = r->timescale ? CMTimeMake(dh_i64(r->pts_lo, r->pts_hi), (int32_t)r->timescale) : kCMTimeInvalid;
		CMTime dts = r->timescale ? CMTimeMake(dh_i64(r->dts_lo, r->dts_hi), (int32_t)r->timescale) : kCMTimeInvalid;
		e = push(s, r->flags, dh_u64(r->token_lo, r->token_hi), pts, dts, payload, buf_bytes, timeout_us);
		if (!e)
			lb_poke(s);
	}
	lb_unref(s);
	return e;
}

int32_t dh_vdec_flush(uint32_t conn, uint32_t h, uint32_t token_lo, uint32_t token_hi, uint32_t timeout_us)
{
	session *s;
	int32_t e = lb_acquire(conn, h, &s);
	if (e)
		return e;
	e = push(s, VDEC_REC_BARRIER, dh_u64(token_lo, token_hi), kCMTimeInvalid, kCMTimeInvalid, NULL, 0, timeout_us);
	if (!e)
		lb_poke(s);
	lb_unref(s);
	return e;
}

static void release_held(session *s, uint32_t slot)
{
	s->rel[s->nrel][0] = slot;
	s->rel[s->nrel++][1] = s->held[slot] - 1;
	s->held[slot] = 0;
}

int32_t dh_vdec_next(uint32_t conn, uint32_t h, dh_vdec_frame *f, uint32_t timeout_us)
{
	session *s;
	int32_t e = lb_acquire(conn, h, &s);
	if (e)
		return e;
	if (!f) {
		lb_unref(s);
		return DH_E_INVAL;
	}
	deadline d;
	lb_dl_init(&d, timeout_us);
	pthread_mutex_lock(&lb_G);
	vdec_desc x;
	for (;;) {
		while (!(e = lb_state(s)) && !s->dcount)
			if (lb_dl_wait(s, &d)) {
				if (!(e = lb_state(s)) && !s->dcount)
					e = DH_E_TIMEOUT;
				break;
			}
		if (e)
			break;
		x = s->ring[s->dhead];
		s->dhead = (s->dhead + 1) % s->dcap;
		s->dcount--;
		s->tail_adv++;
		if (x.kind == VDEC_FRAME_FRAME && x.slot >= s->slots) {
			e = DH_E_PROVIDER;
			break;
		}
		if (x.kind == VDEC_FRAME_FRAME) {
			s->held[x.slot] = x.gen + 1;
			s->hdesc[x.slot] = x;
		}
		if (lb_have_swallow && x.token == lb_swallow && x.kind != VDEC_FRAME_DROPPED) {
			lb_have_swallow = 0;
			if (x.kind == VDEC_FRAME_FRAME)
				release_held(s, x.slot);
			continue; /* looks as if the provider never sent it */
		}
		break;
	}
	pthread_mutex_unlock(&lb_G);
	if (!e) {
		memset(f, 0, sizeof *f);
		f->kind = x.kind;
		f->slot = x.kind == VDEC_FRAME_FRAME ? x.slot : 0;
		f->status = x.status;
		f->host_status = x.host_status;
		f->flags = x.flags & (DH_VFF_DROPPED | DH_VFF_KEYFRAME | DH_VFF_TERMINAL);
		dh_set_u64(&f->pts_lo, &f->pts_hi, (uint64_t)x.pts.value);
		f->timescale = x.pts.timescale > 0 ? (uint32_t)x.pts.timescale : 0;
		dh_set_u64(&f->token_lo, &f->token_hi, x.token);
		f->w = x.w;
		f->h = x.h;
		f->pixel_format = x.pixel_format;
		f->cicp_primaries = x.cicp[0];
		f->cicp_transfer = x.cicp[1];
		f->cicp_matrix = x.cicp[2];
		f->full_range = x.full_range;
		f->n_planes = x.n_planes;
		for (uint32_t i = 0; i < DH_VDEC_MAX_PLANES; i++) {
			f->plane_offset[i] = x.plane_offset[i];
			f->plane_bytes_per_row[i] = x.plane_bpr[i];
			f->plane_height[i] = x.plane_height[i];
		}
		lb_poke(s);
	}
	lb_unref(s);
	return e;
}

int32_t dh_vdec_release(uint32_t conn, uint32_t h, uint32_t slot)
{
	session *s;
	int32_t e = lb_acquire(conn, h, &s);
	if (e)
		return e;
	pthread_mutex_lock(&lb_G);
	if (!(e = lb_state(s))) {
		if (slot >= s->slots || !s->held[slot])
			e = DH_E_HANDLE;
		else
			release_held(s, slot);
	}
	pthread_mutex_unlock(&lb_G);
	if (!e)
		lb_poke(s);
	lb_unref(s);
	return e;
}

int32_t dh_vdec_copy_frame(uint32_t conn, uint32_t h, uint32_t slot, void *dst, uint32_t buf_bytes, const dh_plane_layout *lay)
{
	session *s;
	int32_t e = lb_acquire(conn, h, &s);
	if (e)
		return e;
	pthread_mutex_lock(&lb_G);
	vdec_desc x = { 0 };
	if (!(e = lb_state(s))) {
		if (slot >= s->slots || !s->held[slot])
			e = DH_E_HANDLE;
		else
			x = s->hdesc[slot];
	}
	pthread_mutex_unlock(&lb_G);
	if (e) {
		lb_unref(s);
		return e;
	}
	int bad = !dst || !lay || lay->n_planes != x.n_planes;
	for (uint32_t p = 0; !bad && p < x.n_planes; p++) {
		uint64_t row = x.n_planes == 1 ? (uint64_t)x.w * 4 : p ? ((uint64_t)x.w + 1) / 2 * 2 : x.w;
		bad = lay->bytes_per_row[p] < row ||
		    (uint64_t)lay->dst_offset[p] + (uint64_t)lay->bytes_per_row[p] * x.plane_height[p] > buf_bytes;
	}
	if (!bad) {
		const uint8_t *src = s->mem + (size_t)slot * s->slot_bytes;
		for (uint32_t p = 0; p < x.n_planes; p++) {
			size_t row = x.n_planes == 1 ? (size_t)x.w * 4 : p ? ((size_t)x.w + 1) / 2 * 2 : x.w;
			for (uint32_t y = 0; y < x.plane_height[p]; y++)
				lb_copy((uint8_t *)dst + lay->dst_offset[p] + (size_t)y * lay->bytes_per_row[p],
				    src + x.plane_offset[p] + (size_t)y * x.plane_bpr[p], row);
		}
	}
	pthread_mutex_lock(&lb_G); /* the slot is released even when the copy was refused */
	if (!(e = lb_state(s)) && s->held[slot])
		release_held(s, slot);
	pthread_mutex_unlock(&lb_G);
	if (!e)
		lb_poke(s);
	lb_unref(s);
	return e ? e : bad ? DH_E_INVAL : 0;
}
