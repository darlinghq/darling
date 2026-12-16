/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* See Help.h. */
#ifndef __LP64__

#include <HIToolbox/Help.h>
#include <pthread.h>

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Boolean g_balloons;

Boolean HMGetBalloons(void)
{
	Boolean on;

	pthread_mutex_lock(&g_lock);
	on = g_balloons;
	pthread_mutex_unlock(&g_lock);
	return on;
}

OSErr HMSetBalloons(Boolean flag)
{
	pthread_mutex_lock(&g_lock);
	g_balloons = flag != 0;
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

Boolean HMIsBalloon(void)
{
	return false;
}

OSErr HMRemoveBalloon(void)
{
	return noErr;
}

#endif
