/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <errno.h>
#include <stddef.h>
#include <stdio.h>

/* Load-unblocking stubs (Rung 6): exact macOS arity, parameter types, return
   types, struct layouts, error codes, real-time safety guarantees, and runtime
   semantics for all 8 symbols are UNKNOWN and unverified (no public docs, SDK
   headers, or open-source definitions exist).

   Explicit caveats:
   - None of the stubs dereference incoming arguments or fabricate handles,
     authorization state, or thread-local storage buffers.
   - __realtime_assert_rtn and realtime_runtime_check_crash return 0 (GUESS)
     rather than aborting; callers compiled against noreturn semantics may fall
     through or continue past a failed check.
   - realtime_runtime_checker_get_current_thread_storage returns NULL (GUESS)
     rather than fabricating an undersized buffer; callers that dereference it
     without a NULL check will fault loudly.
   - stderr logging is not allocation-free or lock-free real-time safe.
   - If a caller expects floating-point, multi-register, or hidden sret struct
     returns, diagnose and replace only from admissible evidence. */

static void realtime_safety_log_unimplemented(const char *func)
{
	int saved_errno = errno;
	fprintf(stderr, "librealtime_safety.dylib: %s is not implemented\n", func);
	errno = saved_errno;
}

__attribute__((visibility("default")))
int __realtime_assert_rtn(void)
{
	realtime_safety_log_unimplemented(__func__);
	return 0;
}

__attribute__((visibility("default")))
int realtime_runtime_check_crash(void)
{
	realtime_safety_log_unimplemented(__func__);
	return 0;
}

__attribute__((visibility("default")))
int realtime_runtime_check_pop_authorization(void)
{
	realtime_safety_log_unimplemented(__func__);
	return 0;
}

__attribute__((visibility("default")))
int realtime_runtime_check_push_authorization(void)
{
	realtime_safety_log_unimplemented(__func__);
	return 0;
}

__attribute__((visibility("default")))
int realtime_runtime_check_register_checker(void)
{
	realtime_safety_log_unimplemented(__func__);
	return 0;
}

__attribute__((visibility("default")))
int realtime_runtime_check_start(void)
{
	realtime_safety_log_unimplemented(__func__);
	return 0;
}

__attribute__((visibility("default")))
int realtime_runtime_check_stop(void)
{
	realtime_safety_log_unimplemented(__func__);
	return 0;
}

__attribute__((visibility("default")))
void *realtime_runtime_checker_get_current_thread_storage(void)
{
	realtime_safety_log_unimplemented(__func__);
	return NULL;
}
