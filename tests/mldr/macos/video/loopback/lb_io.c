/* SPDX-License-Identifier: GPL-3.0-only */
/* The loopback's session plumbing and the transport the decode engine runs on. See lb_int.h. */
#include "lb_int.h"

pthread_mutex_t lb_G = PTHREAD_MUTEX_INITIALIZER;
session *lb_sessions;
uint32_t lb_next_handle = 1;
unsigned lb_live, lb_max_live = ~0u, lb_creating, lb_created, lb_freed;
int lb_gone, lb_conn_open, lb_fail_n, lb_have_swallow;
int32_t lb_fail_status;
uint64_t lb_swallow;

void lb_copy(void *d, const void *s, size_t n)
{
#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
	/* This Xcode's TSan does not see memcpy. */
	for (size_t i = 0; i < n; i++)
		((volatile uint8_t *)d)[i] = ((const uint8_t *)s)[i];
	return;
#endif
#endif
	memcpy(d, s, n);
}

void lb_dl_init(deadline *d, uint32_t us)
{
	d->forever = us == DH_WAIT_FOREVER;
	clock_gettime(CLOCK_REALTIME, &d->until);
	d->until.tv_sec += us / 1000000u;
	d->until.tv_nsec += (long)(us % 1000000u) * 1000;
	if (d->until.tv_nsec >= 1000000000L) {
		d->until.tv_sec++;
		d->until.tv_nsec -= 1000000000L;
	}
}

/* lb_G held. 1 when the deadline passed. */
int lb_dl_wait(session *s, deadline *d)
{
	if (d->forever) {
		pthread_cond_wait(&s->cv, &lb_G);
		return 0;
	}
	return pthread_cond_timedwait(&s->cv, &lb_G, &d->until) == ETIMEDOUT;
}

void lb_session_free(session *s)
{
	for (rec *r = s->head; r;) {
		rec *n = r->next;
		free(r);
		r = n;
	}
	free(s->cur);
	free(s->ring);
	free(s->mem);
	pthread_cond_destroy(&s->cv);
	free(s);
	pthread_mutex_lock(&lb_G);
	lb_freed++;
	pthread_mutex_unlock(&lb_G);
}

void lb_unref(session *s)
{
	pthread_mutex_lock(&lb_G);
	int last = --s->refs == 0;
	pthread_mutex_unlock(&lb_G);
	if (last)
		lb_session_free(s);
}

/* The caller's reference keeps s, not the engine, so the engine is used under lb_G only. The poke is a semaphore signal: it does not
 * block and calls nothing back. */
void lb_poke(session *s)
{
	pthread_mutex_lock(&lb_G);
	if (s->eng)
		vdec_engine_poke(s->eng);
	pthread_mutex_unlock(&lb_G);
}

/* The error a call on s returns now, lb_G held; 0 when it may go on. */
int32_t lb_state(session *s)
{
	return lb_gone || s->gone ? DH_E_PROVIDER_GONE : s->dead ? DH_E_HANDLE : 0;
}

int32_t lb_acquire(uint32_t conn, uint32_t h, session **out)
{
	int32_t e = DH_E_HANDLE;
	pthread_mutex_lock(&lb_G);
	if (lb_gone)
		e = DH_E_PROVIDER_GONE;
	else if (lb_conn_open && conn == CONN)
		for (session *s = lb_sessions; s; s = s->next)
			if (s->handle == h && !s->dead) {
				s->refs++;
				*out = s;
				e = 0;
				break;
			}
	pthread_mutex_unlock(&lb_G);
	return e;
}

/* ---- the engine's transport ---- */

int io_pop(void *ctx, vdec_rec *r, int ms)
{
	session *s = ctx;
	deadline d;
	lb_dl_init(&d, (uint32_t)ms * 1000u);
	pthread_mutex_lock(&lb_G);
	free(s->cur); /* the previous record is valid until this call */
	s->cur = NULL;
	while (!s->head && !s->poisoned && !s->woke && !lb_dl_wait(s, &d))
		;
	s->woke = 0;
	int ret = 0;
	if (s->poisoned) {
		*r = (vdec_rec){ 0 };
		ret = -1;
	} else if (s->head) {
		rec *x = s->head;
		s->head = x->next;
		if (!s->head)
			s->tail = NULL;
		if (x->poison) {
			free(x);
			s->poisoned = 1;
			*r = (vdec_rec){ 0 };
			pthread_mutex_unlock(&lb_G);
			return -1;
		}
		s->cur = x;
		s->used -= REC_HDR + x->len;
		*r = (vdec_rec){ x->flags, x->token, x->pts, x->dts, x->data, x->len };
		ret = 1;
		pthread_cond_broadcast(&s->cv);
	}
	pthread_mutex_unlock(&lb_G);
	return ret;
}

void io_wake(void *ctx)
{
	session *s = ctx;
	pthread_mutex_lock(&lb_G);
	s->woke = 1;
	pthread_cond_broadcast(&s->cv);
	pthread_mutex_unlock(&lb_G);
}

int io_publish(void *ctx, const vdec_desc *d)
{
	session *s = ctx;
	pthread_mutex_lock(&lb_G);
	int ok = s->dcount < s->dcap;
	if (ok) {
		s->ring[(s->dhead + s->dcount++) % s->dcap] = *d;
		pthread_cond_broadcast(&s->cv);
	}
	pthread_mutex_unlock(&lb_G);
	return ok;
}

uint32_t io_tail(void *ctx)
{
	session *s = ctx;
	pthread_mutex_lock(&lb_G);
	uint32_t n = s->tail_adv;
	s->tail_adv = 0;
	pthread_mutex_unlock(&lb_G);
	return n;
}

int io_pop_release(void *ctx, uint32_t *slot, uint32_t *gen)
{
	session *s = ctx;
	pthread_mutex_lock(&lb_G);
	int ok = s->nrel > 0;
	if (ok) {
		*slot = s->rel[0][0];
		*gen = s->rel[0][1];
		memmove(s->rel[0], s->rel[1], (--s->nrel) * sizeof s->rel[0]);
	}
	pthread_mutex_unlock(&lb_G);
	return ok;
}

uint8_t *io_slot(void *ctx, uint32_t slot)
{
	session *s = ctx;
	return s->mem + (size_t)slot * s->slot_bytes;
}

void on_started(void *ctx, int32_t st, int32_t host)
{
	session *s = ctx;
	(void)host;
	pthread_mutex_lock(&lb_G);
	s->start_status = st;
	s->started = 1;
	pthread_cond_broadcast(&s->cv);
	pthread_mutex_unlock(&lb_G);
}
