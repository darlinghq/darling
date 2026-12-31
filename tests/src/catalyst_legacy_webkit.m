/*
 * A macOS bundle that links WebKit and uses WebPreferences and WebView loads, as on macOS 26.7.3, into a macOS process
 * and into a Mac Catalyst one, where the classes come from the WebKit of /System/iOSSupport. The test list runs it a
 * second time with DYLD_FORCE_PLATFORM=6, with which dyld makes it a Catalyst process. The bundle is
 * catalyst_legacy_webkit_bundle.m. Prints PASS and exits 0.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <Foundation/Foundation.h>
#include <stdio.h>

@protocol LegacyWebKitCheck
+ (int)failures;
@end

int main(void)
{
	@autoreleasepool {
		NSString *directory = [[[NSBundle mainBundle] executablePath] stringByDeletingLastPathComponent];
		NSBundle *bundle = [NSBundle bundleWithPath:
			[directory stringByAppendingPathComponent:@"catalyst_legacy_webkit.bundle"]];
		NSError *error = nil;
		if (![bundle loadAndReturnError:&error]) {
			printf("FAIL: the bundle did not load: %s\n",
				[[error.userInfo[@"NSDebugDescription"] ?: [error description] description] UTF8String]);
			return 1;
		}
		int failures = [(Class<LegacyWebKitCheck>)[bundle principalClass] failures];
		printf("%s: %d failures\n", failures == 0 ? "PASS" : "FAIL", failures);
		return failures == 0 ? 0 : 1;
	}
}
