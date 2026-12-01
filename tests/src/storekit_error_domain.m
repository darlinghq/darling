// CFLAGS: -framework Foundation -framework StoreKit
// Copyright (C) 2026 Lubos Dolezel
//
// SKErrorDomain, the domain of StoreKit's NSErrors. Apps import it as a data symbol; before it was exported this
// program did not link (undefined symbol) and an app binding it died in dyld at load.

#import <Foundation/Foundation.h>
#import <StoreKit/StoreKit.h>
#include <stdio.h>

static int failures = 0;
#define check(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	check(SKErrorDomain != nil);
	check([SKErrorDomain isEqualToString: @"SKErrorDomain"]);

	// These two check Foundation, not StoreKit: that the domain works as an NSError domain and reads as logs show it.
	NSError *error = [NSError errorWithDomain: SKErrorDomain code: 2 userInfo: nil];
	check([[error domain] isEqualToString: @"SKErrorDomain"]);
	check([[error description] hasPrefix: @"Error Domain=SKErrorDomain Code=2"]);
	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
