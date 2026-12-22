// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

// The two SkyLight capture option constants that Digital Color Meter imports, compared as 32-bit values.
// Expected values read from the macOS 26.6.2 (25G83) shared cache by a program run in a Darling guest;
// not checked on 27.0.1.
//   clang tests/src/skylight_capture_keys.c -o skylight-capture-keys
// Run it with `darling shell`. Exits non-zero on failure. No window server needed.

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

static int check(void *lib, const char *name, uint32_t expected)
{
	const uint32_t *value = dlsym(lib, name);
	if (!value || *value != expected) {
		printf("FAIL %s\n", name);
		return 1;
	}
	return 0;
}

int main(void)
{
	void *lib = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW);
	if (!lib) {
		printf("FAIL dlopen SkyLight: %s\n", dlerror());
		return 1;
	}
	int failures = check(lib, "kSLSCaptureExtendedRange", 0x200000);
	failures += check(lib, "kSLSCapturePrioritizeCaptureRectCenter", 0x400000);
	if (failures)
		return 1;
	puts("PASS: skylight-capture-keys-32");
	return 0;
}
