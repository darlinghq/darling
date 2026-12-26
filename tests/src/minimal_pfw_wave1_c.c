/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stdio.h>

static const char *const kImages[] = {
	"/System/Library/PrivateFrameworks/RemoteUI.framework/Versions/A/RemoteUI",
	"/System/Library/PrivateFrameworks/JetUI.framework/Versions/A/JetUI",
	"/System/Library/PrivateFrameworks/PassKitUIFoundation.framework/Versions/A/PassKitUIFoundation",
	"/System/Library/PrivateFrameworks/AskToCore.framework/Versions/A/AskToCore",
	"/System/Library/PrivateFrameworks/SonicFoundation.framework/Versions/A/SonicFoundation",
	"/System/Library/PrivateFrameworks/AccountsUI.framework/Versions/A/AccountsUI",
	"/System/Library/PrivateFrameworks/ChronoUIServices.framework/Versions/A/ChronoUIServices",
	"/System/Library/PrivateFrameworks/FindMyLocate.framework/Versions/A/FindMyLocate",
};

int main(void)
{
	int failures = 0;
	size_t count = sizeof(kImages) / sizeof(kImages[0]);
	for (size_t i = 0; i < count; ++i) {
		void *h = dlopen(kImages[i], RTLD_NOW);
		if (h == NULL) {
			const char *err = dlerror();
			printf("FAIL dlopen %s: %s\n", kImages[i], err ? err : "(unknown)");
			++failures;
			continue;
		}
		if (dlclose(h) != 0) {
			const char *err = dlerror();
			printf("FAIL dlclose %s: %s\n", kImages[i], err ? err : "(unknown)");
			++failures;
		}
	}
	if (failures != 0) {
		printf("FAIL minimal_pfw_wave1_c: %d/%zu failed\n", failures, count);
		return 1;
	}
	printf("PASS minimal_pfw_wave1_c: %zu/%zu loaded\n", count, count);
	return 0;
}
