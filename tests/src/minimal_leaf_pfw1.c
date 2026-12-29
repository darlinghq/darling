/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stdio.h>

static const char *const kImages[] = {
	"/System/Library/PrivateFrameworks/AvatarKitContent.framework/Versions/A/AvatarKitContent",
	"/System/Library/PrivateFrameworks/URLFormatting.framework/Versions/A/URLFormatting",
	"/System/Library/PrivateFrameworks/LocationLogEncryption.framework/Versions/A/LocationLogEncryption",
	"/System/Library/PrivateFrameworks/CorePDF.framework/Versions/A/CorePDF",
	"/System/Library/PrivateFrameworks/SystemPolicy.framework/Versions/A/SystemPolicy",
	"/System/Library/PrivateFrameworks/_IconServices_SwiftUI.framework/Versions/A/_IconServices_SwiftUI",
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
		printf("FAIL minimal_leaf_pfw1: %d/%zu failed\n", failures, count);
		return 1;
	}
	printf("PASS minimal_leaf_pfw1: %zu/%zu loaded\n", count, count);
	return 0;
}
