// CFLAGS: -fobjc-arc -framework Foundation -framework CoreLocation -framework Contacts -framework Intents
// Copyright (C) 2026 Darling Developers
// The placemarks that Intents makes and INEnumResolutionResult, as on macOS 26.7.3 (the test passes there in a Mac Catalyst process).
#import <Foundation/Foundation.h>
#import <CoreLocation/CoreLocation.h>
#import <Contacts/Contacts.h>
#import <Intents/Intents.h>
#include <stdio.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static id coded(id object)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[object class] fromData:data error:NULL] : nil;
}

static void checkPlace(CLPlacemark *place, NSString *name, NSString *city)
{
	CLLocation *location = place.location;
	CHECK([place isMemberOfClass:[CLPlacemark class]] && location.coordinate.latitude == 1 && location.coordinate.longitude == 2);
	CHECK(location.horizontalAccuracy == 100 && location.verticalAccuracy == -1 && location.altitude == 0);
	CHECK([place.region isKindOfClass:[CLCircularRegion class]] && [place.region.identifier isEqual:@"<+1.00000000,+2.00000000> radius 0.00"]);
	CHECK(((CLCircularRegion *)place.region).radius == 0 && ((CLCircularRegion *)place.region).center.longitude == 2);
	CHECK((place.name == name || [place.name isEqual:name]) && (place.locality == city || [place.locality isEqual:city]) && place.thoroughfare == nil);
}

int main(void)
{
	@autoreleasepool {
		CLLocation *here = [[CLLocation alloc] initWithLatitude:1 longitude:2];
		CNMutablePostalAddress *address = [CNMutablePostalAddress new];
		address.street = @"1 Main St";
		address.city = @"City";
		address.ISOCountryCode = @"US";

		CLPlacemark *home = [CLPlacemark placemarkWithLocation:here name:@"Home" postalAddress:address];
		checkPlace(home, @"Home", @"City");
		CHECK([home.postalAddress.street isEqual:@"1 Main St"] && [home.ISOcountryCode isEqual:@"US"]);
		CLPlacemark *bare = [CLPlacemark placemarkWithLocation:here name:nil postalAddress:nil];
		checkPlace(bare, nil, nil);
		CHECK(bare.addressDictionary == nil);
		CHECK([[home description] isEqual:@"Home @ <+1.00000000,+2.00000000> +/- 100.00m, region CLCircularRegion (identifier:'<+1.00000000,+2.00000000> radius 0.00', center:<+1.00000000,+2.00000000>, radius:0.00m)"]);

		// An intent keeps the region of its placemark.
		INListRideOptionsIntent *list = [[INListRideOptionsIntent alloc] initWithPickupLocation:home dropOffLocation:bare];
		for (INListRideOptionsIntent *each in @[list, [list copy], coded(list)]) {
			checkPlace(each.pickupLocation, @"Home", @"City");
			checkPlace(each.dropOffLocation, nil, nil);
		}

		Class result = [INEnumResolutionResult class];
		CHECK([[INEnumResolutionResult successWithResolvedValue:3] isMemberOfClass:result] && [[INEnumResolutionResult confirmationRequiredWithValueToConfirm:3] isMemberOfClass:result]);
		CHECK([[INEnumResolutionResult needsValue] isMemberOfClass:result] && [[INEnumResolutionResult unsupported] isMemberOfClass:result]);
	}
	printf(failures ? "FAIL (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
