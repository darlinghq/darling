/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stdio.h>

static const char *const kImages[] = {
	"/System/Library/PrivateFrameworks/FindMyCommon.framework/Versions/A/FindMyCommon",
	"/System/Library/PrivateFrameworks/PosterModel.framework/Versions/A/PosterModel",
	"/System/Library/PrivateFrameworks/CloudKitCode.framework/Versions/A/CloudKitCode",
	"/System/Library/PrivateFrameworks/AppleMediaServicesKitInternal.framework/Versions/A/AppleMediaServicesKitInternal",
	"/System/Library/PrivateFrameworks/FindMyBase.framework/Versions/A/FindMyBase",
	"/System/Library/PrivateFrameworks/CoreTransparency.framework/Versions/A/CoreTransparency",
	"/System/Library/PrivateFrameworks/NeighborhoodActivityConduit.framework/Versions/A/NeighborhoodActivityConduit",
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
		printf("FAIL minimal_pfw_wave1_b: %d/%zu failed\n", failures, count);
		return 1;
	}
	printf("PASS minimal_pfw_wave1_b: %zu/%zu loaded\n", count, count);
	return 0;
}
