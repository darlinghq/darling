/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling minimal-stub contract for libBASupport.dylib only:
   dlopen, dlsym, static-link load, and stub return value (false).
   This does NOT verify real macOS runtime semantics. */

#include <dlfcn.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

extern bool ba_is_current_process_extension(void);
extern bool ba_is_process_extension(void);
extern bool ba_is_process_extension_ls(void);

int main(void)
{
	static const char *const kSymbols[] = {
		"ba_is_current_process_extension",
		"ba_is_process_extension",
		"ba_is_process_extension_ls",
	};

	void *h = dlopen("/usr/lib/libBASupport.dylib", RTLD_NOW);
	if (h == NULL) {
		const char *err = dlerror();
		printf("FAIL dlopen libBASupport.dylib: %s\n", err ? err : "(unknown)");
		return 1;
	}

	int failures = 0;
	for (size_t i = 0; i < sizeof(kSymbols) / sizeof(kSymbols[0]); ++i) {
		(void)dlerror();
		if (dlsym(h, kSymbols[i]) == NULL) {
			const char *err = dlerror();
			printf("FAIL dlsym %s: %s\n", kSymbols[i], err ? err : "(unknown)");
			++failures;
		}
	}

	if (ba_is_current_process_extension() != false) {
		printf("FAIL ba_is_current_process_extension returned non-false\n");
		++failures;
	}
	if (ba_is_process_extension() != false) {
		printf("FAIL ba_is_process_extension returned non-false\n");
		++failures;
	}
	if (ba_is_process_extension_ls() != false) {
		printf("FAIL ba_is_process_extension_ls returned non-false\n");
		++failures;
	}

	if (dlclose(h) != 0) {
		const char *err = dlerror();
		printf("FAIL dlclose libBASupport.dylib: %s\n", err ? err : "(unknown)");
		++failures;
	}

	if (failures != 0) {
		printf("FAIL libBASupport: %d failure(s)\n", failures);
		return 1;
	}

	printf("PASS libBASupport: dlopen/dlsym/stub-calls ok\n");
	return 0;
}
