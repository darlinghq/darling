// CFLAGS: -framework Foundation
// Copyright (C) 2026 Darling developers
//
// OSAnalytics has an OSALog class, an NSObject subclass (superclass seen by a
// program run in a Darling guest against the shared cache of macOS 26.6.2,
// 25G83). Its methods are unknown: Darling's placeholder must answer any message
// without raising.
#import <Foundation/Foundation.h>

#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		dlopen("/System/Library/PrivateFrameworks/OSAnalytics.framework/OSAnalytics", RTLD_NOW);
		Class cls = NSClassFromString(@"OSALog");
		if (!cls || [cls superclass] != [NSObject class]) {
			puts("FAIL: OSALog is missing or is not a direct NSObject subclass");
			return 1;
		}
		SEL unknown = NSSelectorFromString(@"darlingTestUnknownMessage:");
		@try {
			id log = [[[cls alloc] init] autorelease];
			if (!log || [log performSelector:unknown withObject:nil] != nil
				|| [cls performSelector:unknown withObject:nil] != nil) {
				puts("FAIL: an unknown message was not answered with nil");
				return 1;
			}
		} @catch (NSException *exception) {
			printf("FAIL: an unknown message raised %s\n", [[exception name] UTF8String]);
			return 1;
		}
		puts("PASS: osanalytics-osalog-class");
	}
	return 0;
}
