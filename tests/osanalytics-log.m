// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

// kOSALogMetadataAppName, which Console imports. Expected value read from the macOS 26.6.2 (25G83) shared
// cache by a program run in a Darling guest.
//   clang -framework Foundation tests/osanalytics-log.m -o osanalytics-log
// Run it with `darling shell`. Exits non-zero on failure.

#import <Foundation/Foundation.h>

#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		void *lib = dlopen("/System/Library/PrivateFrameworks/OSAnalytics.framework/OSAnalytics", RTLD_NOW);
		NSString *const *key = lib ? (NSString *const *) dlsym(lib, "kOSALogMetadataAppName") : NULL;
		if (!key || ![*key isEqualToString:@"name"]) {
			puts("FAIL kOSALogMetadataAppName");
			return 1;
		}
		puts("PASS: osanalytics-log-metadata-app-name-4e82");
	}
	return 0;
}
