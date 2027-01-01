// Copyright (C) 2026 Lubos Dolezel
//
// AdSupport without permission to track: the advertising identifier is all zeros, as documented for
// -[ASIdentifierManager advertisingIdentifier], and tracking is not enabled.
#import <AdSupport/AdSupport.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		ASIdentifierManager *manager = [ASIdentifierManager sharedManager];
		if (manager == nil || manager != [ASIdentifierManager sharedManager]) {
			printf("FAIL: shared manager\n");
			failures++;
		}
		if (![[[manager advertisingIdentifier] UUIDString] isEqualToString:@"00000000-0000-0000-0000-000000000000"]) {
			printf("FAIL: advertising identifier\n");
			failures++;
		}
		if ([manager isAdvertisingTrackingEnabled]) {
			printf("FAIL: tracking enabled\n");
			failures++;
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures != 0;
}
