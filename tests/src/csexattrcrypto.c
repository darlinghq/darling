/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>

static const char *const kDefaultPath =
	"/System/Library/PrivateFrameworks/CSExattrCrypto.framework/Versions/A/CSExattrCrypto";

/* Checked for dlsym != NULL only; never call these UNKNOWN-signature stubs */
static const char *const kAllSymbols[] = {
	"_MDItemCopyXattrsForURL",
	"_MDItemDecrypt",
	"_MDItemFetchPrivateAttributesForURL",
	"_MDItemSetPrivateAttributesForURL",
};

_Static_assert(sizeof(kAllSymbols) / sizeof(kAllSymbols[0]) == 4, "expected 4 exported symbols");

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
	if (rc != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose rc=%d: %s\n", rc, err != NULL ? err : "unknown");
		failures++;
	}

	if (failures != 0) {
		fprintf(stderr, "FAIL: csexattrcrypto_test (%d failures)\n", failures);
		return 1;
	}
	printf("PASS: csexattrcrypto_test\n");
	return 0;
}
