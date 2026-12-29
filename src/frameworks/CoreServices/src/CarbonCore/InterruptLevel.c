/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* See InterruptLevel.h. */
#include <CarbonCore/InterruptLevel.h>

#include <pthread.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_free = PTHREAD_COND_INITIALIZER;
/* a ticket lock: the threads get the level in the order in which they took their tickets */
static unsigned long g_next, g_serving;
static pthread_t g_owner;
static unsigned g_depth;

static int held(void)
{
	return g_depth != 0 && pthread_equal(g_owner, pthread_self());
}

void _CarbonInterruptLevelEnter(void)
{
	pthread_mutex_lock(&g_lock);
	if (!held()) {
		unsigned long ticket = g_next++;

		while (ticket != g_serving)
			pthread_cond_wait(&g_free, &g_lock);
		g_owner = pthread_self();
	}
	g_depth++;
	pthread_mutex_unlock(&g_lock);
}

void _CarbonInterruptLevelLeave(void)
{
	pthread_mutex_lock(&g_lock);
	if (held() && --g_depth == 0) {
		g_serving++;
		pthread_cond_broadcast(&g_free);
	}
	pthread_mutex_unlock(&g_lock);
}

int _CarbonInterruptLevelHeld(void)
{
	int result;

	pthread_mutex_lock(&g_lock);
	result = held();
	pthread_mutex_unlock(&g_lock);
	return result;
}
