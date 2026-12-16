/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* See MixedModeCallable.h. */
#include <CarbonCore/MixedModeCallable.h>

#include <stddef.h>

static struct MixedModeCallableHook g_hook;
static int g_installed;

void _MixedModeSetCallableHook(const struct MixedModeCallableHook* hook)
{
	/* the launcher installs it before any other thread exists: a program that runs PEF code has one converter for its life */
	if (hook)
	{
		g_hook = *hook;
		__atomic_store_n(&g_installed, 1, __ATOMIC_RELEASE);
	}
	else
	{
		__atomic_store_n(&g_installed, 0, __ATOMIC_RELEASE);
	}
}

void* _MixedModeCallable(void* proc)
{
	if (!proc || !__atomic_load_n(&g_installed, __ATOMIC_ACQUIRE))
		return proc;
	return g_hook.callable(g_hook.ctx, proc);
}
