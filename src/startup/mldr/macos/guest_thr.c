/* SPDX-License-Identifier: GPL-3.0-only */
#include "guest_thr.h"

#include <stdlib.h>

static struct guest_thr g_slot[GUEST_THR_MAX];
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_key_t g_current;
static uint32_t g_next_id = 1;
static int g_ready;

int guest_thr_init(void)
{
	int r = g_ready ? 0 : pthread_key_create(&g_current, NULL);
	if (!r) g_ready = 1;
	return r;
}

void guest_thr_lock(void) { if (pthread_mutex_lock(&g_lock)) abort(); }
void guest_thr_unlock(void) { if (pthread_mutex_unlock(&g_lock)) abort(); }

struct guest_thr *guest_thr_claim(void)
{
	for (unsigned i = 0; i < GUEST_THR_MAX; i++) {
		struct guest_thr *t = &g_slot[i];
		if (t->used) continue;
		t->used = 1;
		t->id = g_next_id++;
		t->engine = NULL;
		atomic_store(&t->stop.state, GUEST_STOP_NEW);
		atomic_store(&t->stop.pending, 0);
		return t;
	}
	return NULL;
}

void guest_thr_release(struct guest_thr *t)
{
	t->used = 0;
	t->engine = NULL;
}

void guest_thr_exit(struct guest_thr *t)
{
	guest_thr_lock();
	guest_thr_release(t);
	guest_thr_set_current(NULL);
	guest_thr_unlock();
}

struct guest_thr *guest_thr_slot(unsigned i) { return &g_slot[i]; }
void guest_thr_set_current(struct guest_thr *t) { if (pthread_setspecific(g_current, t)) abort(); }
struct guest_thr *guest_thr_current(void) { return g_ready ? (struct guest_thr *)pthread_getspecific(g_current) : NULL; }
