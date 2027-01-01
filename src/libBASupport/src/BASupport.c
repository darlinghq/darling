/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>

/* Load-unblocking stubs: exact macOS parameter types, return types, and
   runtime semantics for these symbols are UNKNOWN and unverified (no public
   docs, SDK headers, or open-source definitions exist). Returning false (0)
   avoids fabricating extension identity per AGENTS.md section 1. If a caller
   expects a different ABI, error code, or out-parameter, diagnose and replace
   only from admissible evidence. */

static void ba_log_unimplemented(const char *func)
{
	int saved_errno = errno;
	fprintf(stderr, "libBASupport: %s is not implemented\n", func);
	errno = saved_errno;
}

__attribute__((visibility("default")))
bool ba_is_current_process_extension(void)
{
	ba_log_unimplemented(__func__);
	return false;
}

__attribute__((visibility("default")))
bool ba_is_process_extension(void)
{
	ba_log_unimplemented(__func__);
	return false;
}

__attribute__((visibility("default")))
bool ba_is_process_extension_ls(void)
{
	ba_log_unimplemented(__func__);
	return false;
}
