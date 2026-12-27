/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The NSMetadata attribute constants: Foundation and CoreServices give the same object, and its value is the one
 * the constant has on macOS (read on 26.7.3, the same on 10.14.4).
 *
 *   clang -framework Foundation -framework CoreServices nsmetadata-constants.m
 */
#import <Foundation/Foundation.h>
#include <dlfcn.h>

#define X(name, value) extern NSString * const name;
#include "nsmetadata-constants.inc"
#undef X

int main(void)
{
	@autoreleasepool {
		void *cs = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_LAZY);
		int failures = 0, count = 0;

#define X(name, value) \
		do { \
			NSString * const *through = (NSString * const *) dlsym(cs, #name); \
			count++; \
			if (![name isEqualToString: @value] || through != &name) { \
				printf("FAIL %s: \"%s\", CoreServices %s\n", #name, [name UTF8String], through == &name ? "same" : "differs"); \
				failures++; \
			} \
		} while (0);
#include "nsmetadata-constants.inc"
#undef X

		printf("%s: %d constants, %d failures\n", failures ? "FAIL" : "PASS", count, failures);
		return failures != 0;
	}
}
