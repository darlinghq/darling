// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "libdisplaywarpsupport_syms1.h"
#include "libdisplaywarpsupport_syms2.h"

enum {
	K_DWS_EXPECTED_EXPORTS = 522
};

_Static_assert(
	(sizeof(k_dws_syms_part1) / sizeof(k_dws_syms_part1[0])) +
		(sizeof(k_dws_syms_part2) / sizeof(k_dws_syms_part2[0])) ==
		K_DWS_EXPECTED_EXPORTS,
	"expected exactly 522 libDisplayWarpSupport exported symbols");

static void *load_symbol(void *handle, const char *name)
{
	(void)dlerror();
	void *sym = dlsym(handle, name);
	const char *err = dlerror();
	if (err != NULL || sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err ? err : "NULL return");
		return NULL;
	}
	return sym;
}

static int check_symbols(void *handle, const char *const *syms, size_t count)
{
	for (size_t i = 0; i < count; i++) {
		if (load_symbol(handle, syms[i]) == NULL) {
			return -1;
		}
	}
	return 0;
}

static int close_library(void *handle, const char *path)
{
	(void)dlerror();
	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose(%s): %s\n", path, err ? err : "unknown");
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	const char *path = "/usr/lib/libDisplayWarpSupport.dylib";
	if (argc > 1 && argv[1] != NULL && argv[1][0] != '\0') {
		path = argv[1];
	}

	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err ? err : "unknown");
		return 1;
	}

	int status = 0;
	if (check_symbols(handle, k_dws_syms_part1,
			sizeof(k_dws_syms_part1) / sizeof(k_dws_syms_part1[0])) != 0) {
		status = 1;
	}
	if (status == 0 &&
		check_symbols(handle, k_dws_syms_part2,
			sizeof(k_dws_syms_part2) / sizeof(k_dws_syms_part2[0])) != 0) {
		status = 1;
	}

	if (status == 0) {
		const char *zts = (const char *)load_symbol(handle, "_ZTSN3dws18bora_wpc_evaluatorE");
		if (zts == NULL || strcmp(zts, "N3dws18bora_wpc_evaluatorE") != 0) {
			fprintf(stderr, "FAIL: _ZTSN3dws18bora_wpc_evaluatorE mismatch\n");
			status = 1;
		}
	}

	if (close_library(handle, path) != 0) {
		status = 1;
	}

	if (status != 0) {
		return 1;
	}

	printf("PASS: libdisplaywarpsupport_test\n");
	return 0;
}
