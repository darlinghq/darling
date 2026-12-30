/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The host tests of the loader have no application heap (cfm_appheap.c is the launcher's). */
#include "cfm_appheap.h"

int cfm_appheap_init(const struct cfm_host *host, const char *path, uint32_t size)
{
	(void)host; (void)path; (void)size;
	return 0;
}

void *cfm_appheap_routine(const char *name)
{
	(void)name;
	return 0;
}

void cfm_appheap_release(void *p)
{
	(void)p;
}
