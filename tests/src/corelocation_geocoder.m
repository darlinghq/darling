// CFLAGS: -DDARLING=1 -framework Foundation -framework CoreLocation -framework Contacts
// Copyright (C) 2026 Darling developers
//
// CLGeocoder: the handler runs once, later, on the main thread, isGeocoding
// stays NO (QUIRK in CLGeocoder.m) and a cancelled request gets its code.
//
// The checks under DARLING state Darling's answers: there is no geocoding
// service, so every request fails. The rest follows the documentation and what
// macOS 26.7.3 was seen to do; this test has not been run on a Mac since.
#import <Contacts/Contacts.h>
#import <CoreLocation/CoreLocation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_calls;
static NSInteger g_code;

static CLGeocodeCompletionHandler recorder(void)
{
	return [[^(NSArray *placemarks, NSError *error) {
		g_calls++;
		g_code = [error code];
		CHECK([NSThread isMainThread]);
#ifdef DARLING
		CHECK(placemarks == nil);
		CHECK([[error domain] isEqualToString:kCLErrorDomain]);
#else
		CHECK(error == nil || [[error domain] isEqualToString:kCLErrorDomain]);
#endif
	} copy] autorelease];
}

// Runs the main run loop until there are `calls` calls, for at most 10 seconds,
// and then a little longer to catch a call too many.
static void waitFor(int calls)
{
	NSDate *limit = [NSDate dateWithTimeIntervalSinceNow:10];
	while (g_calls < calls && [limit timeIntervalSinceNow] > 0)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.2, false);
	CHECK(g_calls == calls);
}

int main(void)
{
	@autoreleasepool {
		CLGeocoder *geocoder = [[CLGeocoder alloc] init];
		CHECK(![geocoder isGeocoding]);

		// QUIRK: isGeocoding is NO right after a request and inside the handler.
		g_calls = 0;
		CLGeocodeCompletionHandler record = recorder();
		[geocoder geocodeAddressString:@"Paris, France" completionHandler:^(NSArray *placemarks, NSError *error) {
			CHECK(![geocoder isGeocoding]);
			record(placemarks, error);
		}];
		CHECK(![geocoder isGeocoding]);
		CHECK(g_calls == 0);
		waitFor(1);
		CHECK(![geocoder isGeocoding]);

		// A cancelled request still gets its one call, not from inside cancelGeocode.
		g_calls = 0;
		[geocoder geocodeAddressString:@"Berlin, Germany" completionHandler:^(NSArray *placemarks, NSError *error) {
			g_calls++;
			CHECK(placemarks == nil);
			CHECK([[error domain] isEqualToString:kCLErrorDomain] && [error code] == kCLErrorGeocodeCanceled);
		}];
		[geocoder cancelGeocode];
		CHECK(![geocoder isGeocoding]);
		CHECK(g_calls == 0);
		waitFor(1);

#ifdef DARLING
		CLLocation *location = [[[CLLocation alloc] initWithLatitude:1.5 longitude:-2.25] autorelease];
		CNPostalAddress *address = [[[CNMutablePostalAddress alloc] init] autorelease];
		NSLocale *locale = [[[NSLocale alloc] initWithLocaleIdentifier:@"en_US"] autorelease];

#define REQUEST(message) do { \
		g_calls = 0; \
		[geocoder message]; \
		CHECK(g_calls == 0); \
		waitFor(1); \
		CHECK(g_code == kCLErrorNetwork); \
		CHECK(![geocoder isGeocoding]); \
	} while (0)

		REQUEST(reverseGeocodeLocation:location completionHandler:recorder());
		REQUEST(reverseGeocodeLocation:location preferredLocale:locale completionHandler:recorder());
		REQUEST(geocodeAddressDictionary:[NSDictionary dictionaryWithObject:@"x" forKey:@"City"] completionHandler:recorder());
		REQUEST(geocodeAddressString:@"x" completionHandler:recorder());
		REQUEST(geocodeAddressString:@"x" inRegion:nil completionHandler:recorder());
		REQUEST(geocodeAddressString:@"x" inRegion:nil preferredLocale:nil completionHandler:recorder());
		REQUEST(geocodePostalAddress:address completionHandler:recorder());
		REQUEST(geocodePostalAddress:address preferredLocale:nil completionHandler:recorder());

		// With nothing pending, cancel does nothing, also to the next request.
		g_calls = 0;
		[geocoder cancelGeocode];
		waitFor(0);
		REQUEST(geocodeAddressString:@"x" completionHandler:recorder());

		// One cancel ends both pending requests.
		g_calls = 0;
		CLGeocodeCompletionHandler cancelled = ^(NSArray *placemarks, NSError *error) {
			g_calls++;
			CHECK([error code] == kCLErrorGeocodeCanceled);
		};
		[geocoder geocodeAddressString:@"x" completionHandler:cancelled];
		[geocoder reverseGeocodeLocation:location completionHandler:cancelled];
		[geocoder cancelGeocode];
		waitFor(2);

		// Two requests at once.
		g_calls = 0;
		[geocoder geocodeAddressString:@"x" completionHandler:recorder()];
		[geocoder reverseGeocodeLocation:location completionHandler:recorder()];
		waitFor(2);

		// No handler.
		g_calls = 0;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnonnull"
		[geocoder geocodeAddressString:@"x" completionHandler:nil];
#pragma clang diagnostic pop
		waitFor(0);
		CHECK(![geocoder isGeocoding]);

		// Requested on another thread, answered on the main thread.
		g_calls = 0;
		CLGeocodeCompletionHandler handler = recorder();
		dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
			[geocoder geocodeAddressString:@"x" completionHandler:handler];
		});
		waitFor(1);

		// The handler may start a new request and release the geocoder.
		g_calls = 0;
		// __block: the handler does not retain it.
		__block CLGeocoder *owned = geocoder;
		[owned geocodeAddressString:@"x" completionHandler:^(NSArray *placemarks, NSError *error) {
			[owned geocodeAddressString:@"y" completionHandler:recorder()];
			[owned release];
		}];
		waitFor(1);

		// The caller may release the geocoder while the request is pending.
		g_calls = 0;
		geocoder = [[CLGeocoder alloc] init];
		[geocoder reverseGeocodeLocation:location completionHandler:recorder()];
		[geocoder release];
		waitFor(1);
#endif
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
