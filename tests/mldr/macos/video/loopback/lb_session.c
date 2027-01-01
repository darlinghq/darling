/* SPDX-License-Identifier: GPL-3.0-only */
/* Connect, create, destroy and the fault injection of the loopback. See lb_int.h. */
#include "lb_int.h"

int32_t dh_connect(uint32_t api_version, uint32_t flags, uint32_t *conn, uint32_t *provider_version, uint32_t *provider_mode)
{
	(void)flags;
	if ((api_version >> 16) != (DH_API_VERSION >> 16))
		return DH_E_VERSION;
	pthread_mutex_lock(&lb_G);
	int32_t e = lb_gone ? DH_E_PROVIDER_GONE : 0; /* one connection, shared */
	if (!e) {
		lb_conn_open = 1;
		*conn = CONN;
		*provider_version = DH_API_VERSION;
		*provider_mode = DH_MODE_TEST | DH_MODE_OFFSCREEN;
	}
	pthread_mutex_unlock(&lb_G);
	return e;
}

int32_t dh_disconnect(uint32_t conn)
{
	pthread_mutex_lock(&lb_G);
	if (lb_gone || !lb_conn_open || conn != CONN) {
		int32_t e = lb_gone ? DH_E_PROVIDER_GONE : DH_E_HANDLE;
		pthread_mutex_unlock(&lb_G);
		return e;
	}
	lb_conn_open = 0;
	for (session *s; (s = lb_sessions) != NULL;) {
		while (s && s->dead)
			s = s->next;
		if (!s)
			break;
		s->refs++;
		pthread_mutex_unlock(&lb_G);
		lb_destroy(s);
		pthread_mutex_lock(&lb_G);
	}
	pthread_mutex_unlock(&lb_G);
	return 0;
}

static size_t lb_align_up(size_t v, size_t a)
{
	return (v + a - 1) & ~(a - 1);
}

int32_t dh_vdec_create(uint32_t conn, const dh_vdec_desc *d, const void *extradata, uint32_t buf_bytes, uint32_t *out)
{
	if (!d || !out)
		return DH_E_INVAL;
	uint32_t ring = d->ring_bytes ? d->ring_bytes : 8u << 20, slots = d->slots ? d->slots : 8;
	if (!d->w || d->w > 8192 || !d->h || d->h > 8192 || ring < 65536u || ring > (128u << 20) || (ring & (ring - 1)) ||
	    slots < 2 || slots > 16 || (d->flags & ~DH_VDEC_LOW_LATENCY) || !extradata || !buf_bytes || buf_bytes > MAX_EXTRA)
		return DH_E_INVAL;
	vdec_out_fmt fmt;
	if (d->codec != DH_VCODEC_AVC1)
		return DH_E_UNSUPPORTED;
	if (d->out_format == DH_VPIX_420V)
		fmt = VDEC_OUT_420V;
	else if (d->out_format == DH_VPIX_420F)
		fmt = VDEC_OUT_420F;
	else if (d->out_format == DH_VPIX_BGRA)
		fmt = VDEC_OUT_BGRA;
	else
		return DH_E_UNSUPPORTED;
	size_t sb = fmt == VDEC_OUT_BGRA ? lb_align_up((size_t)d->w * 4, 64) * d->h
	                                  : lb_align_up(d->w, 64) * d->h + lb_align_up(((size_t)d->w + 1) / 2 * 2, 64) * ((d->h + 1) / 2);
	sb = lb_align_up(sb, LB_ROUND);

	pthread_mutex_lock(&lb_G);
	int32_t e = lb_gone ? DH_E_PROVIDER_GONE : (!lb_conn_open || conn != CONN) ? DH_E_HANDLE : 0;
	if (!e && lb_fail_n > 0) {
		lb_fail_n--;
		e = lb_fail_status;
	}
	if (!e && (lb_live + lb_creating >= lb_max_live || sb > (64u << 20)))
		e = DH_E_LIMIT;
	if (!e) {
		lb_creating++;
		lb_created++;
	}
	pthread_mutex_unlock(&lb_G);
	if (e)
		return e;

	session *s = calloc(1, sizeof *s);
	rec *r = calloc(1, sizeof *r + buf_bytes);
	if (!s || !r)
		abort();
	s->dcap = 16;
	while (s->dcap < 4 * slots + 16)
		s->dcap *= 2;
	s->ring = calloc(s->dcap, sizeof(vdec_desc));
	s->mem = calloc(slots, sb);
	if (!s->ring || !s->mem)
		abort();
	pthread_cond_init(&s->cv, NULL);
	s->refs = 1;
	s->conn = conn;
	s->slots = slots;
	s->slot_bytes = (uint32_t)sb;
	s->ring_bytes = ring;
	r->flags = VDEC_REC_FORMAT;
	r->len = buf_bytes;
	r->pts = r->dts = kCMTimeInvalid;
	lb_copy(r->data, extradata, buf_bytes);
	s->head = s->tail = r;
	s->used = REC_HDR + buf_bytes;

	vdec_io io = { s, io_pop, io_wake, io_publish, io_tail, io_pop_release, io_slot };
	vdec_engine_cfg cfg = { slots, s->slot_bytes, fmt, (int)(d->flags & DH_VDEC_LOW_LATENCY) };
	if (vdec_engine_create(&cfg, &io, on_started, s, &s->eng)) {
		e = DH_E_PROVIDER;
	} else {
		deadline dl;
		lb_dl_init(&dl, 20u * 1000000u);
		pthread_mutex_lock(&lb_G);
		while (!s->started && !lb_dl_wait(s, &dl))
			;
		e = !s->started ? DH_E_TIMEOUT : s->start_status == 0 ? 0 : s->start_status == VDEC_E_INVAL ? DH_E_INVAL :
		    s->start_status == VDEC_E_UNSUPPORTED ? DH_E_UNSUPPORTED : DH_E_PROVIDER;
		pthread_mutex_unlock(&lb_G);
		lb_poke(s);
	}
	pthread_mutex_lock(&lb_G);
	lb_creating--;
	if (!e && lb_gone)
		e = DH_E_PROVIDER_GONE;
	if (!e) {
		s->handle = lb_next_handle++;
		s->next = lb_sessions;
		lb_sessions = s;
		lb_live++;
		*out = s->handle;
	}
	pthread_mutex_unlock(&lb_G);
	if (e) {
		if (s->eng)
			vdec_engine_close(s->eng);
		lb_session_free(s);
	}
	return e;
}

/* s carries one reference the caller took; this takes it over. The engine leaves the session under lb_G, so no call can poke it any
 * more, and is closed without lb_G: close joins the engine's threads, which take lb_G in the io callbacks. They use s until then, so
 * the references are dropped after it. */
void lb_destroy(session *s)
{
	pthread_mutex_lock(&lb_G);
	int was_dead = s->dead;
	vdec_engine *eng = s->eng;
	s->eng = NULL;
	s->dead = 1;
	for (session **p = &lb_sessions; *p; p = &(*p)->next)
		if (*p == s) {
			*p = s->next;
			lb_live--;
			break;
		}
	pthread_cond_broadcast(&s->cv);
	pthread_mutex_unlock(&lb_G);
	if (!was_dead) {
		vdec_engine_close(eng);
		lb_unref(s); /* the reference of create */
	}
	lb_unref(s);
}

int32_t dh_vdec_destroy(uint32_t conn, uint32_t h)
{
	session *s;
	int32_t e = lb_acquire(conn, h, &s);
	if (e)
		return e;
	lb_destroy(s);
	return 0;
}

/* ---- fault injection ---- */

void dh_lb_reset(void)
{
	pthread_mutex_lock(&lb_G);
	lb_gone = 0;
	lb_fail_n = 0;
	lb_max_live = ~0u;
	lb_have_swallow = 0;
	pthread_mutex_unlock(&lb_G);
}

void dh_lb_fail_create(int n, int32_t status)
{
	pthread_mutex_lock(&lb_G);
	lb_fail_n = n;
	lb_fail_status = status;
	pthread_mutex_unlock(&lb_G);
}

void dh_lb_limit_sessions(unsigned max)
{
	pthread_mutex_lock(&lb_G);
	lb_max_live = max;
	pthread_mutex_unlock(&lb_G);
}

void dh_lb_provider_gone(void)
{
	pthread_mutex_lock(&lb_G);
	lb_gone = 1;
	for (session *s = lb_sessions; s; s = s->next) {
		s->gone = 1;
		pthread_cond_broadcast(&s->cv);
	}
	pthread_mutex_unlock(&lb_G);
}

void dh_lb_swallow_token(uint64_t token)
{
	pthread_mutex_lock(&lb_G);
	lb_have_swallow = 1;
	lb_swallow = token;
	pthread_mutex_unlock(&lb_G);
}

int32_t dh_lb_poison(uint32_t conn, uint32_t h)
{
	session *s;
	int32_t e = lb_acquire(conn, h, &s);
	if (e)
		return e;
	rec *r = calloc(1, sizeof *r);
	if (!r)
		abort();
	r->poison = 1;
	pthread_mutex_lock(&lb_G);
	if (!(e = lb_state(s))) {
		if (s->tail)
			s->tail->next = r;
		else
			s->head = r;
		s->tail = r;
		pthread_cond_broadcast(&s->cv);
	}
	pthread_mutex_unlock(&lb_G);
	if (e)
		free(r);
	else
		lb_poke(s);
	lb_unref(s);
	return e;
}

unsigned dh_lb_live_sessions(void)
{
	pthread_mutex_lock(&lb_G);
	unsigned n = lb_live;
	pthread_mutex_unlock(&lb_G);
	return n;
}

void dh_lb_session_counts(unsigned *created, unsigned *freed)
{
	pthread_mutex_lock(&lb_G);
	*created = lb_created;
	*freed = lb_freed;
	pthread_mutex_unlock(&lb_G);
}
