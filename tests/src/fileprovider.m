// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The class of FileProvider.framework that applications import and that has no public documentation.
// Build on a Mac: clang -fobjc-arc -framework Foundation fileprovider.m

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/Frameworks/FileProvider.framework/FileProvider", RTLD_NOW)) {
			printf("FAIL: the framework does not load\n");
			return 1;
		}
		Class domain = NSClassFromString(@"FPProviderDomain");
		if (!domain || [domain superclass] != [NSObject class]) {
			printf("FAIL: FPProviderDomain is %s\n", domain ? "not a direct subclass of NSObject" : "missing");
			return 1;
		}
		printf("PASS\n");
	}
	return 0;
}
