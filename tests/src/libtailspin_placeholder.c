// CFLAGS: -Wall -Wextra -Werror -framework CoreFoundation
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The names of libtailspin that Xcode imports resolve, and a dump fails. */

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;
	void *image = dlopen("/usr/lib/libtailspin.dylib", RTLD_NOW);
	if (!image) {
		fprintf(stderr, "FAIL: %s\n", dlerror());
		return 1;
	}
	static const char *const names[] = {
		"TSPDumpOptions_CollectOsLogs", "TSPDumpOptions_CollectOsSignposts", "TSPDumpOptions_ScrubOutput",
	};
	CFMutableSetRef values = CFSetCreateMutable(NULL, 0, &kCFTypeSetCallBacks);
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
		CFStringRef *option = dlsym(image, names[i]);
		if (!option || !*option || CFGetTypeID(*option) != CFStringGetTypeID()) {
			fprintf(stderr, "FAIL: %s\n", names[i]);
			++failures;
			continue;
		}
		CFSetAddValue(values, *option);
	}
	if (CFSetGetCount(values) != 3) {
		fprintf(stderr, "FAIL: the options differ from each other\n");
		++failures;
	}
	CFRelease(values);
	bool (*dump)(void) = (bool (*)(void))dlsym(image, "tailspin_dump_output_with_options");
	errno = 0;
	if (!dump || dump() || errno != ENOTSUP) {
		fprintf(stderr, "FAIL: a dump fails with ENOTSUP\n");
		++failures;
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
