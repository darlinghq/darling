/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <stdbool.h>
#include <stdint.h>
#include <sys/sysctl.h>

bool rosetta_is_current_process_translated(void)
{
	int translated = 0;
	size_t size = sizeof(translated);
	return sysctlbyname("sysctl.proc_translated", &translated, &size, NULL, 0) == 0 &&
		size == sizeof(translated) && translated != 0;
}

/* QUIRK: whether x86-64 programs can be translated, and the versions of the Rosetta runtime the system wants and has.
 * Not documented. Evidence: black-box observation on macOS 27.3 on Apple silicon with Rosetta installed (tier 2): the
 * first returns true, the others a packed version number (a runtime 367.2 gives 367 << 40 | 2 << 32); none of the
 * three writes through its arguments. Darling has no translator to report, so it answers "not available" and version
 * 0. Test: tests/librosetta-imports.c */
bool rosetta_is_translation_available(void)
{
	return false;
}

uint64_t rosetta_get_expected_version(void)
{
	return 0;
}

uint64_t rosetta_get_runtime_version(void)
{
	return 0;
}

/* Stubs: functions that programs import by name. Their parameters are not established; none of them has a
 * translated process or Rosetta runtime to describe, so each returns 0 / NULL. Test: tests/librosetta-imports.c */
void* rosetta_get_runtime_location(void)
{
	return 0;
}

int rosetta_is_process_translated(void)
{
	return 0;
}

void* aot_address_in_shared_cache(void)
{
	return 0;
}

void* aot_get_shared_cache_fragment_type(void)
{
	return 0;
}

void* aot_get_x86_address(void)
{
	return 0;
}

void* aot_get_x86_address_shared_cache(void)
{
	return 0;
}

void* aot_init_shared_cache_info(void)
{
	return 0;
}

void* aot_symbolication_session_create(void)
{
	return 0;
}

void* aot_symbolication_session_destroy(void)
{
	return 0;
}
