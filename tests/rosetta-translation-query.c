/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/sysctl.h>

int main(void)
{
	void *library = dlopen("/usr/lib/libRosetta.dylib", RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		fprintf(stderr, "%s\n", dlerror());
		return 1;
	}

	bool (*query)(void) = dlsym(library, "rosetta_is_current_process_translated");
	if (!query) {
		fprintf(stderr, "%s\n", dlerror());
		dlclose(library);
		return 1;
	}

	int translated = 0;
	size_t size = sizeof(translated);
	bool expected = sysctlbyname("sysctl.proc_translated", &translated, &size, NULL, 0) == 0 &&
		size == sizeof(translated) && translated != 0;
	bool actual = query();
	dlclose(library);

	printf("Rosetta translation query: expected %d, got %d\n", expected, actual);
	return actual != expected;
}
