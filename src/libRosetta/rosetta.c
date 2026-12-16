/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <stdbool.h>
#include <sys/sysctl.h>

bool rosetta_is_current_process_translated(void)
{
	int translated = 0;
	size_t size = sizeof(translated);
	return sysctlbyname("sysctl.proc_translated", &translated, &size, NULL, 0) == 0 &&
		size == sizeof(translated) && translated != 0;
}
