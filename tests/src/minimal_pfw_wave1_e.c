/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stdio.h>

static const char *const kImages[] = {
	"/System/Library/PrivateFrameworks/BlastDoor.framework/Versions/A/BlastDoor",
	"/System/Library/PrivateFrameworks/ChronoKit.framework/Versions/A/ChronoKit",
	"/System/Library/PrivateFrameworks/ToolKit.framework/Versions/A/ToolKit",
	"/System/Library/PrivateFrameworks/CommunicationTrust.framework/Versions/A/CommunicationTrust",
	"/System/Library/PrivateFrameworks/iCloudQuotaUI.framework/Versions/A/iCloudQuotaUI",
	"/System/Library/PrivateFrameworks/AppleAccountUI.framework/Versions/A/AppleAccountUI",
	"/System/Library/PrivateFrameworks/SnippetUI.framework/Versions/A/SnippetUI",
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
		printf("FAIL minimal_pfw_wave1_e: %d/%zu failed\n", failures, count);
		return 1;
	}
	printf("PASS minimal_pfw_wave1_e: %zu/%zu loaded\n", count, count);
	return 0;
}
