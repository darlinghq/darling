// CFLAGS: -framework Foundation -F/System/Library/PrivateFrameworks -framework AuthKit
// Copyright (C) 2026 Darling developers
//
// AuthKit exports AKAppleIDAuthenticationErrorDomain as an NSString constant.
// Black-box macOS 26.1 arm64 probe (X54) observed @"AKAuthenticationError".
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AuthKit/AuthKit.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		NSString *domain = AKAppleIDAuthenticationErrorDomain;
		if (domain == nil || ![domain isKindOfClass:[NSString class]]) {
			printf("FAIL: AKAppleIDAuthenticationErrorDomain is nil or not an NSString\n");
			failures++;
		} else if (![domain isEqualToString:@"AKAuthenticationError"]) {
			printf("FAIL: AKAppleIDAuthenticationErrorDomain is \"%s\", expected \"AKAuthenticationError\"\n",
			       [domain UTF8String] ?: "(nil)");
			failures++;
		}
	}
	if (failures != 0) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("OK\n");
	return 0;
}
