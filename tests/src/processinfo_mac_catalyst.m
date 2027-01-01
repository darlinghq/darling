/*
 * -[NSProcessInfo isMacCatalystApp] is YES in a Mac Catalyst process and NO in a macOS one; neither is an iOS program on a
 * Mac. The same results on macOS 26.7.3. The test list runs it a second time with DYLD_FORCE_PLATFORM=6, with which dyld
 * makes it a Catalyst process. Prints PASS and exits 0.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
	const char *forced = getenv("DYLD_FORCE_PLATFORM");
	BOOL expected = forced != NULL && strcmp(forced, "6") == 0;
	NSProcessInfo *info = [NSProcessInfo processInfo];
	BOOL passed = [info isMacCatalystApp] == expected && ![info isiOSAppOnMac];

	printf("%s: Catalyst %d, iOS %d\n", passed ? "PASS" : "FAIL", [info isMacCatalystApp], [info isiOSAppOnMac]);
	return passed ? 0 : 1;
}
