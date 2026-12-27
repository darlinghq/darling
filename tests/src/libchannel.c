/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>

static const char *const kDefaultPath = "/usr/lib/libchannel.dylib";

/* Checked for dlsym != NULL only; never call these UNKNOWN-signature stubs */
static const char *const kAllSymbols[] = {
	"channel_abandon_message",
	"channel_bytes_received",
	"channel_bytes_sent",
	"channel_commit_message",
	"channel_create_asymmetric_endpoint_and_request",
	"channel_dispatch_activate",
	"channel_dispatch_cancel",
	"channel_dispatch_create_from_reply",
	"channel_dispatch_create_from_request",
	"channel_dispatch_is_closed",
	"channel_dispatch_set_cancel_handler",
	"channel_dispatch_set_message_handler",
	"channel_dispatch_try_activate",
	"channel_get_readonly_shared_memory",
	"channel_get_readwrite_shared_memory",
	"channel_release",
	"channel_reserve_aligned_message",
	"channel_retain",
	"channel_rt_close",
	"channel_rt_create_from_reply",
	"channel_rt_create_from_request",
	"channel_rt_poll_closed",
	"channel_rt_pop_message",
	"channel_rt_probe_message",
	"channel_rt_receive_message",
	"channel_rt_unwire",
	"channel_rt_wait_message",
	"channel_rt_wire",
	"channel_seqlock_read_try_end",
	"channel_seqlock_read_try_start",
	"channel_seqlock_write_end",
	"channel_seqlock_write_start",
};

_Static_assert(sizeof(kAllSymbols) / sizeof(kAllSymbols[0]) == 32, "expected 32 exported symbols");

int main(int argc, char **argv) {
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	int failures = 0;

	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown error");
		return 1;
	}

	size_t nsyms = sizeof(kAllSymbols) / sizeof(kAllSymbols[0]);
	for (size_t i = 0; i < nsyms; i++) {
		(void)dlerror();
		void *sym = dlsym(handle, kAllSymbols[i]);
		const char *err = dlerror();
		if (sym == NULL || err != NULL) {
			fprintf(stderr, "FAIL: missing symbol %s (%s)\n", kAllSymbols[i], err != NULL ? err : "unknown error");
			failures++;
		}
	}

	(void)dlerror();
	int rc = dlclose(handle);
	const char *close_err = dlerror();
	if (rc != 0 || close_err != NULL) {
		fprintf(stderr, "FAIL: dlclose rc=%d: %s\n", rc, close_err != NULL ? close_err : "unknown");
		failures++;
	}

	if (failures != 0) {
		fprintf(stderr, "FAIL: libchannel_test (%d failures)\n", failures);
		return 1;
	}
	printf("PASS: libchannel_test\n");
	return 0;
}
