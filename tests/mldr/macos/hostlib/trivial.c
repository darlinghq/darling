/* SPDX-License-Identifier: GPL-3.0-only */
/* The provider the hostlib bridge tests call: libtrivial.dylib, on the host. Every function is flat (int32 status,
 * values in out parameters) so the bridge's flat marshaller can carry it; the prototypes are in
 * trivial.h, which trivial.hostlib includes and hostlib_gen_check.py checks gen/trivial.c against. */
#include "trivial.h"
#include <malloc/malloc.h>
#include <pthread.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* These mirror the DH_E_* values of libdarlinghost (the bridge itself returns TH_E_FAULT for a bad guest pointer). */
#define TH_E_INVAL (-1)
#define TH_E_HANDLE (-2)
#define TH_E_TIMEOUT (-6)
#define TH_E_FAULT (-8)

/* The last out or struct pointer a call was given, so a test can tell a copy from the guest's own address. */
const void *volatile th_last;

#define NH 8
#define RING 4096

/* mu and cv are initialised once and never overwritten: a slot is reused by resetting the fields around them. */
static struct th_conn {
	int used, closing, ready, busy; /* busy: calls inside the connection, which th_close waits for */
	uint32_t gen;
	pthread_t thr;
	pthread_mutex_t mu;
	pthread_cond_t cv;
	uint8_t ring[RING];
	uint32_t head, tail; /* free-running: head - tail bytes are queued */
	int32_t kind;
} conns[NH];
static pthread_mutex_t table_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t table_cv = PTHREAD_COND_INITIALIZER;

__attribute__((constructor)) static void init_conns(void)
{
	for (int i = 0; i < NH; i++) {
		pthread_mutex_init(&conns[i].mu, 0);
		pthread_cond_init(&conns[i].cv, 0);
	}
}

/* A handle is (generation << 8 | slot + 1): a stale or invented one is TH_E_HANDLE, never another connection. */
static struct th_conn *acquire(uint32_t h)
{
	uint32_t slot = (h & 0xff) - 1;
	struct th_conn *c = 0;
	pthread_mutex_lock(&table_mu);
	if ((h & 0xff) != 0 && slot < NH && conns[slot].used && !conns[slot].closing && conns[slot].gen == h >> 8) {
		c = &conns[slot];
		c->busy++;
	}
	pthread_mutex_unlock(&table_mu);
	return c;
}

static void release(struct th_conn *c)
{
	pthread_mutex_lock(&table_mu);
	if (--c->busy == 0) pthread_cond_broadcast(&table_cv);
	pthread_mutex_unlock(&table_mu);
}

static void *filler(void *arg)
{
	struct th_conn *c = arg;
	usleep(20000);
	pthread_mutex_lock(&c->mu);
	for (int32_t i = 0; i < c->kind && c->head - c->tail < RING; i++) c->ring[c->head++ % RING] = (uint8_t)i;
	c->ready = 1;
	pthread_cond_broadcast(&c->cv);
	pthread_mutex_unlock(&c->mu);
	return 0;
}

int32_t th_add(int32_t a, int32_t b, int32_t *out)
{
	if (!out) return TH_E_INVAL;
	th_last = out;
	*out = (int32_t)((uint32_t)a + (uint32_t)b);
	return 0;
}

/* Eight arguments, the most a ppc trap passes (r3 to r10), each with its own weight: an argument that is lost or taken from
 * the wrong register changes the result. */
int32_t th_mix(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f, int32_t g, int32_t *out)
{
	if (!out) return TH_E_INVAL;
	th_last = out;
	uint32_t s = 0;
	const uint32_t v[7] = { (uint32_t)a, (uint32_t)b, (uint32_t)c, (uint32_t)d, (uint32_t)e, (uint32_t)f, (uint32_t)g };
	for (int i = 0; i < 7; i++) s = s * 131u + v[i];
	*out = (int32_t)s;
	return (int32_t)(v[0] ^ v[6]) & 0xff; /* a status of its own: the first and the last argument */
}

int32_t th_sum(const uint8_t *buf, uint32_t len, uint32_t *out)
{
	if (!out || (!buf && len)) return TH_E_INVAL;
	uint32_t s = 0;
	for (uint32_t i = 0; i < len; i++) s += buf[i];
	*out = s;
	return 0;
}

int32_t th_strlen(const char *s, uint32_t *out)
{
	if (!s || !out) return TH_E_INVAL;
	*out = (uint32_t)strlen(s);
	return 0;
}

int32_t th_fill(struct th_rec *r)
{
	if (!r) return TH_E_INVAL;
	th_last = r;
	r->a = -2; r->b = 0x80000001u; r->c = -3; r->d = 0x1234;
	for (int i = 0; i < 4; i++) r->e[i] = (uint8_t)(0xa0 + i);
	return 0;
}

int32_t th_scale(struct th_rec *r, int32_t k)
{
	if (!r) return TH_E_INVAL;
	th_last = r;
	uint32_t m = (uint32_t)k; /* unsigned: wrapping, never signed overflow */
	r->a = (int32_t)((uint32_t)r->a * m); r->b *= m;
	r->c = (int16_t)((uint32_t)r->c * m); r->d = (int16_t)((uint32_t)r->d * m);
	for (int i = 0; i < 4; i++) r->e[i] = (uint8_t)(r->e[i] * m);
	return 0;
}

/* Adds the index to every element of both arrays, so a swap that is wrong for one element shows. */
int32_t th_planes(struct th_pl *p)
{
	if (!p) return TH_E_INVAL;
	th_last = p;
	for (uint32_t i = 0; i < 3; i++) {
		p->off[i] += i;
		p->row[i] += (int32_t)i;
	}
	return 0;
}

/* An order- and field-sensitive sum of n points; a NULL array is only valid for n == 0 (DH_E_INVAL otherwise). */
int32_t th_rects(const struct th_pt *r, uint32_t n, uint32_t *sum)
{
	if (!sum || (!r && n)) return TH_E_INVAL;
	th_last = r;
	uint32_t s = 0;
	for (uint32_t i = 0; i < n; i++) {
		s = s * 31u + (uint32_t)r[i].x;
		s = s * 31u + (uint32_t)r[i].y;
		s = s * 31u + (uint32_t)r[i].w;
		s = s * 31u + (uint32_t)r[i].h;
	}
	*sum = s;
	return 0;
}

int32_t th_open(int32_t kind, uint32_t *h)
{
	if (!h) return TH_E_INVAL;
	if (kind < 0 || kind > RING) return TH_E_INVAL;
	int32_t rc = TH_E_INVAL;
	pthread_mutex_lock(&table_mu);
	for (int i = 0; i < NH; i++) {
		struct th_conn *c = &conns[i];
		if (c->used) continue;
		c->closing = c->ready = c->busy = 0;
		c->head = c->tail = 0;
		c->kind = kind;
		c->gen = (c->gen + 1) & 0xffffff;
		if (c->gen == 0) c->gen = 1; /* 24 bits, never 0: the lookup compares what the handle carries */
		c->used = 1;
		if (pthread_create(&c->thr, 0, filler, c)) {
			c->used = 0; /* the slot is as before: mu and cv were never touched */
			break;
		}
		*h = c->gen << 8 | (uint32_t)(i + 1);
		rc = 0;
		break;
	}
	pthread_mutex_unlock(&table_mu);
	return rc;
}

int32_t th_wait(uint32_t h, uint32_t timeout_us)
{
	struct th_conn *c = acquire(h);
	if (!c) return TH_E_HANDLE;
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	uint64_t ns = (uint64_t)ts.tv_nsec + (uint64_t)timeout_us * 1000;
	ts.tv_sec += (time_t)(ns / 1000000000u); ts.tv_nsec = (long)(ns % 1000000000u);
	int32_t rc = 0;
	pthread_mutex_lock(&c->mu);
	while (!c->ready && rc == 0)
		if (pthread_cond_timedwait(&c->cv, &c->mu, &ts)) rc = TH_E_TIMEOUT;
	pthread_mutex_unlock(&c->mu);
	release(c);
	return rc;
}

int32_t th_ring_write(uint32_t h, const uint8_t *buf, uint32_t n, uint32_t *done)
{
	if (!done || (!buf && n)) return TH_E_INVAL;
	struct th_conn *c = acquire(h);
	if (!c) return TH_E_HANDLE;
	pthread_mutex_lock(&c->mu);
	uint32_t k = 0;
	while (k < n && c->head - c->tail < RING) c->ring[c->head++ % RING] = buf[k++];
	pthread_mutex_unlock(&c->mu);
	release(c);
	*done = k;
	return 0;
}

int32_t th_ring_read(uint32_t h, uint8_t *buf, uint32_t n, uint32_t *done)
{
	if (!done || (!buf && n)) return TH_E_INVAL;
	struct th_conn *c = acquire(h);
	if (!c) return TH_E_HANDLE;
	pthread_mutex_lock(&c->mu);
	uint32_t k = 0;
	while (k < n && c->head != c->tail) buf[k++] = c->ring[c->tail++ % RING];
	pthread_mutex_unlock(&c->mu);
	release(c);
	*done = k;
	return 0;
}

/* Marks the connection closing (no new call gets in), waits for the calls inside, then joins the thread. */
int32_t th_close(uint32_t h)
{
	uint32_t slot = (h & 0xff) - 1;
	pthread_mutex_lock(&table_mu);
	if ((h & 0xff) == 0 || slot >= NH || !conns[slot].used || conns[slot].closing || conns[slot].gen != h >> 8) {
		pthread_mutex_unlock(&table_mu);
		return TH_E_HANDLE;
	}
	struct th_conn *c = &conns[slot];
	c->closing = 1;
	while (c->busy) pthread_cond_wait(&table_cv, &table_mu);
	pthread_mutex_unlock(&table_mu); /* the slot stays closing, so nothing can claim or look it up while we join */
	pthread_join(c->thr, 0);
	pthread_mutex_lock(&table_mu);
	c->used = 0;
	pthread_mutex_unlock(&table_mu);
	return 0;
}

/* The bridge claims no allocation per call: the tests read this before and after a loop of calls. */
int32_t th_allocs(uint32_t *out)
{
	if (!out) return TH_E_INVAL;
	malloc_statistics_t st;
	malloc_zone_statistics(0, &st);
	*out = (uint32_t)st.blocks_in_use;
	return 0;
}
