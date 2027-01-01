/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling minimal-stub contract for librealtime_safety.dylib only:
   for all 8 exported symbols, a call through the linked symbol and one
   through dlopen and dlsym (and NULL for an unknown symbol), errno
   preservation across calls, zero/NULL return values, and captured
   unimplemented stderr diagnostics. This does NOT verify real macOS runtime
   semantics or ABI. */

#include <dlfcn.h>
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern int __realtime_assert_rtn(void);
extern int realtime_runtime_check_crash(void);
extern int realtime_runtime_check_pop_authorization(void);
extern int realtime_runtime_check_push_authorization(void);
extern int realtime_runtime_check_register_checker(void);
extern int realtime_runtime_check_start(void);
extern int realtime_runtime_check_stop(void);
extern void *realtime_runtime_checker_get_current_thread_storage(void);

typedef int (*int_stub_fn)(void);
typedef void *(*ptr_stub_fn)(void);

struct stub_entry {
	const char *name;
	int returns_ptr;
	void *linked;
};

static int call_and_check_stub(const char *name, int returns_ptr, void *sym, int sentinel_errno)
{
	int saved_stderr = -1;
	int pfd[2] = { -1, -1 };
	char buf[512];
	size_t used = 0;
	int failures = 0;
	int int_ret = 0;
	void *ptr_ret = NULL;
	int after_errno = 0;

	if (fflush(stderr) != 0) {
		printf("FAIL %s: fflush(stderr) before redirect failed\n", name);
		return 1;
	}
	saved_stderr = dup(STDERR_FILENO);
	if (saved_stderr < 0 || pipe(pfd) != 0) {
		printf("FAIL %s: stderr capture setup failed\n", name);
		if (saved_stderr >= 0) {
			close(saved_stderr);
		}
		return 1;
	}
	if (dup2(pfd[1], STDERR_FILENO) < 0) {
		printf("FAIL %s: dup2 redirect failed\n", name);
		close(pfd[0]);
		close(pfd[1]);
		close(saved_stderr);
		return 1;
	}

	if (returns_ptr) {
		ptr_stub_fn fn = (ptr_stub_fn)sym;
		errno = sentinel_errno;
		ptr_ret = fn();
		after_errno = errno;
	} else {
		int_stub_fn fn = (int_stub_fn)sym;
		errno = sentinel_errno;
		int_ret = fn();
		after_errno = errno;
	}

	fflush(stderr);
	dup2(saved_stderr, STDERR_FILENO);
	close(saved_stderr);
	close(pfd[1]);

	while (used + 1 < sizeof(buf)) {
		ssize_t n = read(pfd[0], buf + used, sizeof(buf) - 1 - used);
		if (n <= 0) {
			break;
		}
		used += (size_t)n;
	}
	buf[used] = '\0';
	close(pfd[0]);

	if (returns_ptr) {
		if (ptr_ret != NULL) {
			printf("FAIL %s returned non-NULL\n", name);
			++failures;
		}
	} else if (int_ret != 0) {
		printf("FAIL %s returned %d != 0\n", name, int_ret);
		++failures;
	}
	if (after_errno != sentinel_errno) {
		printf("FAIL %s modified errno (%d != %d)\n", name, after_errno, sentinel_errno);
		++failures;
	}
	if (strstr(buf, "librealtime_safety.dylib") == NULL || strstr(buf, name) == NULL) {
		printf("FAIL %s missing stderr diagnostic (got: %s)\n", name, buf);
		++failures;
	}
	return failures;
}

int main(void)
{
	static const struct stub_entry all_syms[] = {
		{ "__realtime_assert_rtn", 0, (void *)__realtime_assert_rtn },
		{ "realtime_runtime_check_crash", 0, (void *)realtime_runtime_check_crash },
		{ "realtime_runtime_check_pop_authorization", 0, (void *)realtime_runtime_check_pop_authorization },
		{ "realtime_runtime_check_push_authorization", 0, (void *)realtime_runtime_check_push_authorization },
		{ "realtime_runtime_check_register_checker", 0, (void *)realtime_runtime_check_register_checker },
		{ "realtime_runtime_check_start", 0, (void *)realtime_runtime_check_start },
		{ "realtime_runtime_check_stop", 0, (void *)realtime_runtime_check_stop },
		{ "realtime_runtime_checker_get_current_thread_storage", 1, (void *)realtime_runtime_checker_get_current_thread_storage },
	};
	int failures = 0;

	/* Calls through the linked symbols. */
	for (size_t i = 0; i < sizeof(all_syms) / sizeof(all_syms[0]); ++i) {
		failures += call_and_check_stub(all_syms[i].name, all_syms[i].returns_ptr, all_syms[i].linked, EINVAL);
	}

	(void)dlerror();
	void *h = dlopen("/usr/lib/librealtime_safety.dylib", RTLD_NOW);
	if (h == NULL) {
		const char *err = dlerror();
		printf("FAIL dlopen librealtime_safety.dylib: %s\n", err ? err : "(unknown)");
		return 1;
	}

	(void)dlerror();
	void *missing = dlsym(h, "realtime_runtime_check_nonexistent_probe");
	if (missing != NULL) {
		printf("FAIL nonexistent probe symbol unexpectedly resolved\n");
		++failures;
	}

	for (size_t i = 0; i < sizeof(all_syms) / sizeof(all_syms[0]); ++i) {
		const struct stub_entry *entry = &all_syms[i];
		(void)dlerror();
		void *sym = dlsym(h, entry->name);
		if (sym == NULL) {
			printf("FAIL dlsym %s returned NULL\n", entry->name);
			++failures;
			continue;
		}
		failures += call_and_check_stub(entry->name, entry->returns_ptr, sym,
			entry->returns_ptr ? ENOENT : EINVAL);
	}

	if (dlclose(h) != 0) {
		const char *err = dlerror();
		printf("FAIL dlclose librealtime_safety.dylib: %s\n", err ? err : "(unknown)");
		++failures;
	}

	if (failures != 0) {
		printf("FAIL librealtime_safety: %d failure(s)\n", failures);
		return 1;
	}

	printf("PASS librealtime_safety: 8/8 exports + stub contract ok\n");
	return 0;
}
