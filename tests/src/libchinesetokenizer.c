/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>

static const char *const kDefaultPath = "/usr/lib/libChineseTokenizer.dylib";

/* Checked for dlsym != NULL only; never call these UNKNOWN-signature stubs */
static const char *const kAllSymbols[] = {
	"ChineseTokenizerAdvanceToNextToken",
	"ChineseTokenizerCreate",
	"ChineseTokenizerGetCurrentTokenRange",
	"ChineseTokenizerGoToTokenAtIndex",
	"ChineseTokenizerRelease",
	"ChineseTokenizerSetCustomWordCheckBlock",
	"ChineseTokenizerSetDynamicLexicon",
	"ChineseTokenizerSetString",
};

_Static_assert(sizeof(kAllSymbols) / sizeof(kAllSymbols[0]) == 8, "expected 8 exported symbols");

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
		fprintf(stderr, "FAIL: libchinesetokenizer_test (%d failures)\n", failures);
		return 1;
	}
	printf("PASS: libchinesetokenizer_test\n");
	return 0;
}
