/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <stdbool.h>
#include <stddef.h>
#include <sys/sysctl.h>

__attribute__((visibility("default")))
bool oah_is_current_process_translated(void)
{
	int translated = 0;
	size_t size = sizeof(translated);
	return sysctlbyname("sysctl.proc_translated", &translated, &size, NULL, 0) == 0 &&
		size == sizeof(translated) && translated != 0;
}

__attribute__((visibility("default")))
bool oah_is_translation_available(void)
{
	return false;
}
