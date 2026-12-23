// CFLAGS: -framework Foundation -framework StoreKit
// Copyright (C) 2026 Darling developers
//
// Without an Apple Music account SKCloudServiceController reports restricted access,
// no capabilities and no token, calling each handler once. Without the class
// this program does not link.
#import <Foundation/Foundation.h>
#import <StoreKit/StoreKit.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

static dispatch_semaphore_t done;
static int calls = 0;

static BOOL waitForAnswer(void)
{
	return dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0;
}

static void (^stringHandler)(NSString *, NSError *) = ^(NSString *value, NSError *error) {
	calls++;
	CHECK(value == nil);
	CHECK([[error domain] isEqualToString: SKErrorDomain]);
	CHECK([error code] == SKErrorCloudServicePermissionDenied);
	dispatch_semaphore_signal(done);
};

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	done = dispatch_semaphore_create(0);
	CHECK(SKCloudServiceAuthorizationStatusNotDetermined == 0 && SKCloudServiceAuthorizationStatusDenied == 1);
	CHECK(SKCloudServiceAuthorizationStatusRestricted == 2 && SKCloudServiceAuthorizationStatusAuthorized == 3);
	CHECK(SKCloudServiceCapabilityNone == 0 && SKCloudServiceCapabilityMusicCatalogPlayback == 1);
	CHECK(SKCloudServiceCapabilityMusicCatalogSubscriptionEligible == 2);
	CHECK(SKCloudServiceCapabilityAddToCloudMusicLibrary == 256);
	CHECK(SKErrorCloudServicePermissionDenied == 6);
	CHECK([SKStorefrontIdentifierDidChangeNotification isEqualToString: @"SKStorefrontIdentifierDidChangeNotification"]);
	CHECK([SKCloudServiceCapabilitiesDidChangeNotification isEqualToString: @"SKCloudServiceCapabilitiesDidChangeNotification"]);
	CHECK([SKStorefrontCountryCodeDidChangeNotification isEqualToString: @"SKStorefrontCountryCodeDidChangeNotification"]);
	CHECK([SKCloudServiceController authorizationStatus] == SKCloudServiceAuthorizationStatusRestricted);
	[SKCloudServiceController requestAuthorization: ^(SKCloudServiceAuthorizationStatus status) {
		calls++;
		CHECK(status == SKCloudServiceAuthorizationStatusRestricted);
		dispatch_semaphore_signal(done);
	}];
	CHECK(waitForAnswer());

	SKCloudServiceController *controller = [[[SKCloudServiceController alloc] init] autorelease];
	[controller requestCapabilitiesWithCompletionHandler: ^(SKCloudServiceCapability capabilities, NSError *error) {
		calls++;
		CHECK(capabilities == SKCloudServiceCapabilityNone);
		CHECK([error code] == SKErrorCloudServicePermissionDenied);
		dispatch_semaphore_signal(done);
	}];
	CHECK(waitForAnswer());
	[controller requestStorefrontIdentifierWithCompletionHandler: stringHandler];
	CHECK(waitForAnswer());
	[controller requestStorefrontCountryCodeWithCompletionHandler: stringHandler];
	CHECK(waitForAnswer());
	[controller requestUserTokenForDeveloperToken: @"token" completionHandler: stringHandler];
	CHECK(waitForAnswer());

	// A missing handler is ignored.
	void (^noStatus)(SKCloudServiceAuthorizationStatus) = nil;
	void (^noCapabilities)(SKCloudServiceCapability, NSError *) = nil;
	void (^noString)(NSString *, NSError *) = nil;
	[SKCloudServiceController requestAuthorization: noStatus];
	[controller requestCapabilitiesWithCompletionHandler: noCapabilities];
	[controller requestStorefrontIdentifierWithCompletionHandler: noString];
	[controller requestStorefrontCountryCodeWithCompletionHandler: noString];
	[controller requestUserTokenForDeveloperToken: @"token" completionHandler: noString];

	usleep(200000); // room for a second, wrong call
	CHECK(calls == 5);
	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
