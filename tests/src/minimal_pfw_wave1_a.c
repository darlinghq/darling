/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stdio.h>

static const char *const kImages[] = {
	"/System/Library/PrivateFrameworks/PosterFuturesKit.framework/Versions/A/PosterFuturesKit",
	"/System/Library/PrivateFrameworks/SessionFoundation.framework/Versions/A/SessionFoundation",
	"/System/Library/PrivateFrameworks/IMTransferServices.framework/Versions/A/IMTransferServices",
	"/System/Library/PrivateFrameworks/Recap.framework/Versions/A/Recap",
	"/System/Library/PrivateFrameworks/AvatarKit.framework/Versions/A/AvatarKit",
	"/System/Library/PrivateFrameworks/AvatarPersistence.framework/Versions/A/AvatarPersistence",
	"/System/Library/PrivateFrameworks/CallsUtilities.framework/Versions/A/CallsUtilities",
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
		printf("FAIL minimal_pfw_wave1_a: %d/%zu failed\n", failures, count);
		return 1;
	}
	printf("PASS minimal_pfw_wave1_a: %zu/%zu loaded\n", count, count);
	return 0;
}
