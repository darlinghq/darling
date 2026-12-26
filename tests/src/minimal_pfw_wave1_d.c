/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stdio.h>

static const char *const kImages[] = {
	"/System/Library/PrivateFrameworks/SiriUtilities.framework/Versions/A/SiriUtilities",
	"/System/Library/PrivateFrameworks/JetEngine.framework/Versions/A/JetEngine",
	"/System/Library/PrivateFrameworks/IntelligenceFlowShared.framework/Versions/A/IntelligenceFlowShared",
	"/System/Library/PrivateFrameworks/SnippetKit.framework/Versions/A/SnippetKit",
	"/System/Library/PrivateFrameworks/VisionKitCore.framework/Versions/A/VisionKitCore",
	"/System/Library/PrivateFrameworks/Settings.framework/Versions/A/Settings",
	"/System/Library/PrivateFrameworks/AppIntentsServices.framework/Versions/A/AppIntentsServices",
	"/System/Library/PrivateFrameworks/IntelligenceFlow.framework/Versions/A/IntelligenceFlow",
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
		printf("FAIL minimal_pfw_wave1_d: %d/%zu failed\n", failures, count);
		return 1;
	}
	printf("PASS minimal_pfw_wave1_d: %zu/%zu loaded\n", count, count);
	return 0;
}
