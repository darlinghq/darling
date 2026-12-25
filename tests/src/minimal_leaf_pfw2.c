/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <dlfcn.h>
#include <stdio.h>

static const char *const kImages[] = {
	"/System/Library/PrivateFrameworks/CallsPersistence.framework/Versions/A/CallsPersistence",
	"/System/Library/PrivateFrameworks/MathTypesetting.framework/Versions/A/MathTypesetting",
	"/System/Library/PrivateFrameworks/CallsXPC.framework/Versions/A/CallsXPC",
	"/System/Library/PrivateFrameworks/StorageContainersPrivate.framework/Versions/A/StorageContainersPrivate",
	"/System/Library/PrivateFrameworks/LocalAuthenticationCredentialServices.framework/Versions/A/LocalAuthenticationCredentialServices",
	"/System/Library/PrivateFrameworks/LinkPresentationStyleSheetParsing.framework/Versions/A/LinkPresentationStyleSheetParsing",
	"/System/Library/PrivateFrameworks/LiftUI.framework/Versions/A/LiftUI",
	"/System/Library/PrivateFrameworks/GRDBInternal.framework/Versions/A/GRDBInternal",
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
		printf("FAIL minimal_leaf_pfw2: %d/%zu failed\n", failures, count);
		return 1;
	}
	printf("PASS minimal_leaf_pfw2: %zu/%zu loaded\n", count, count);
	return 0;
}
