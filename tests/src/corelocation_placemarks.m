// CFLAGS: -framework Foundation -framework CoreLocation -framework Contacts -framework MapKit
// Copyright (C) 2026 Darling Developers
// Regions and placemarks of CoreLocation and MapKit, as on macOS 26.7.3 (the test passes there).
#import <Foundation/Foundation.h>
#import <CoreLocation/CoreLocation.h>
#import <Contacts/Contacts.h>
#import <MapKit/MapKit.h>
#include <stdio.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static id coded(id object)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[object class] fromData:data error:NULL] : nil;
}

static BOOL same(id a, id b)
{
	return a == b || [a isEqual:b];
}

static CLCircularRegion *circle(double latitude, double radius, NSString *identifier)
{
	return [[[CLCircularRegion alloc] initWithCenter:CLLocationCoordinate2DMake(latitude, 2) radius:radius identifier:identifier] autorelease];
}

static BOOL sameCircle(CLCircularRegion *a, CLCircularRegion *b)
{
	return a.center.latitude == b.center.latitude && a.center.longitude == b.center.longitude && a.radius == b.radius
		&& a.notifyOnEntry == b.notifyOnEntry && a.notifyOnExit == b.notifyOnExit && [a isEqual:b] && [a hash] == [b hash];
}

static void regions(void)
{
	CLCircularRegion *region = circle(1, 100, @"r");
	CHECK([region isKindOfClass:[CLRegion class]] && [region.identifier isEqual:@"r"] && region.center.latitude == 1 && region.center.longitude == 2 && region.radius == 100);
	CHECK(region.notifyOnEntry && region.notifyOnExit && circle(1, 100, nil) == nil && circle(1, -5, @"n").radius == -5);
	// Only the identifier counts.
	CHECK([region isEqual:circle(5, 200, @"r")] && ![region isEqual:circle(1, 100, @"x")] && ![region isEqual:@"r"]);
	region.notifyOnEntry = NO;
	CLCircularRegion *copy = [[region copy] autorelease];
	CHECK(copy != region && sameCircle(region, copy) && sameCircle(region, coded(region)));
	copy.notifyOnExit = NO;
	CHECK(region.notifyOnExit);
	CHECK([region containsCoordinate:region.center] && [region containsCoordinate:CLLocationCoordinate2DMake(1.00089, 2)]);
	CHECK(![region containsCoordinate:CLLocationCoordinate2DMake(1.00092, 2)] && ![region containsCoordinate:CLLocationCoordinate2DMake(9, 9)]);
	CHECK([[region description] isEqual:@"CLCircularRegion (identifier:'r', center:<+1.00000000,+2.00000000>, radius:100.00m)"]);
	CLRegion *old = [[[CLRegion alloc] initCircularRegionWithCenter:CLLocationCoordinate2DMake(1, 2) radius:7 identifier:@"r"] autorelease];
	CHECK([old isKindOfClass:[CLCircularRegion class]] && old.radius == 7 && old.center.latitude == 1 && [old containsCoordinate:old.center]);
	CLRegion *bare = [[[CLRegion alloc] init] autorelease], *bareCircle = [[[CLCircularRegion alloc] init] autorelease];
	CHECK(bare.identifier == nil && !bare.notifyOnEntry && bare.radius == 0 && [bare containsCoordinate:CLLocationCoordinate2DMake(0, 0)]);
	CHECK([[bare description] isEqual:@"CLRegion (identifier:'(null)')"] && [[bare copy] autorelease] == nil);
	CHECK(bareCircle != nil && !bareCircle.notifyOnExit && [[bareCircle copy] autorelease] == nil && coded(bareCircle) == nil);
}

static BOOL samePlacemark(CLPlacemark *a, CLPlacemark *b)
{
	for (NSString *key in @[@"name", @"thoroughfare", @"subThoroughfare", @"locality", @"subLocality", @"administrativeArea", @"subAdministrativeArea",
			@"postalCode", @"ISOcountryCode", @"country", @"inlandWater", @"ocean", @"region", @"addressDictionary", @"postalAddress"]) {
		if (!same([a valueForKey:key], [b valueForKey:key]))
			return NO;
	}
	return a.location.coordinate.latitude == b.location.coordinate.latitude && a.location.coordinate.longitude == b.location.coordinate.longitude;
}

static MKPlacemark *placemark(NSDictionary *address)
{
	return [[[MKPlacemark alloc] initWithCoordinate:CLLocationCoordinate2DMake(1, 2) addressDictionary:address] autorelease];
}

static void placemarks(void)
{
	NSDictionary *address = @{ @"Name": @"N", @"Street": @"1 Main St", @"Thoroughfare": @"Main St", @"SubThoroughfare": @"1", @"City": @"City",
		@"SubLocality": @"Sub", @"State": @"ST", @"SubAdministrativeArea": @"County", @"ZIP": @"12345", @"Country": @"Country", @"CountryCode": @"US",
		@"InlandWater": @"Lake", @"Ocean": @"Sea" };
	MKPlacemark *full = placemark(address);
	CHECK([full.name isEqual:@"N"] && [full.thoroughfare isEqual:@"Main St"] && [full.subThoroughfare isEqual:@"1"] && [full.locality isEqual:@"City"]);
	CHECK([full.subLocality isEqual:@"Sub"] && [full.administrativeArea isEqual:@"ST"] && [full.subAdministrativeArea isEqual:@"County"] && [full.postalCode isEqual:@"12345"]);
	CHECK([full.country isEqual:@"Country"] && [full.ISOcountryCode isEqual:@"US"] && [full.countryCode isEqual:@"US"] && [full.inlandWater isEqual:@"Lake"] && [full.ocean isEqual:@"Sea"]);
	CHECK(full.coordinate.latitude == 1 && full.coordinate.longitude == 2 && full.location.horizontalAccuracy == 0 && full.region == nil && full.timeZone == nil && full.areasOfInterest == nil);
	CHECK([full.addressDictionary isEqual:address] && [full.title isEqual:@"Main St City ST 12345 Country"] && full.subtitle == nil);
	CHECK([[full description] isEqual:@"N @ <+1.00000000,+2.00000000> +/- 0.00m"]);
	CNPostalAddress *postal = full.postalAddress;
	CHECK([postal.street isEqual:@"1 Main St"] && [postal.subLocality isEqual:@"Sub"] && [postal.city isEqual:@"City"] && [postal.subAdministrativeArea isEqual:@"County"]);
	CHECK([postal.state isEqual:@"ST"] && [postal.postalCode isEqual:@"12345"] && [postal.country isEqual:@"Country"] && [postal.ISOCountryCode isEqual:@"US"]);

	// A placemark does not equal its copy.
	MKPlacemark *copy = [[full copy] autorelease], *decoded = coded(full);
	CHECK(copy != full && ![full isEqual:copy] && [copy isMemberOfClass:[MKPlacemark class]] && samePlacemark(full, copy) && samePlacemark(full, decoded));

	MKPlacemark *fromPostal = [[[MKPlacemark alloc] initWithCoordinate:CLLocationCoordinate2DMake(1, 2) postalAddress:postal] autorelease];
	CHECK(fromPostal.name == nil && [fromPostal.thoroughfare isEqual:@"1 Main St"] && fromPostal.subThoroughfare == nil && [fromPostal.postalAddress isEqual:postal]);
	CHECK([fromPostal.addressDictionary count] == 8 && [fromPostal.addressDictionary[@"CountryCode"] isEqual:@"US"] && [fromPostal.addressDictionary[@"SubAdministrativeArea"] isEqual:@"County"]);

	// A plain placemark does not take the street for the thoroughfare.
	CLPlacemark *plain = [[[CLPlacemark alloc] initWithPlacemark:fromPostal] autorelease];
	CHECK([plain isMemberOfClass:[CLPlacemark class]] && plain.thoroughfare == nil && [plain.locality isEqual:@"City"] && plain.location.coordinate.latitude == 1);
	CHECK(samePlacemark(plain, [[plain copy] autorelease]) && samePlacemark(plain, coded(plain)));

	MKPlacemark *bare = [[[MKPlacemark alloc] initWithCoordinate:CLLocationCoordinate2DMake(1, 2)] autorelease];
	CHECK(bare.addressDictionary == nil && bare.name == nil && bare.thoroughfare == nil && bare.countryCode == nil && [bare.postalAddress.street isEqual:@""]);
	CHECK([[placemark(@{ @"FormattedAddressLines": @[@"Line 1", @"Line 2"], @"Street": @"x" }) title] isEqual:@"Line 1, Line 2"]);
	CHECK([[placemark(@{ @"Street": @"1 Main St\nApt 2", @"City": @"City", @"Country": @"Country" }) title] isEqual:@"1 Main St Apt 2 City Country"]);
	// macOS adds a country here, Darling does not.
	CHECK([[placemark(@{ @"Street": @"1 Main St", @"City": @"City" }) title] hasPrefix:@"1 Main St City"]);
}

int main(void)
{
	@autoreleasepool {
		regions();
		placemarks();
	}
	printf(failures ? "FAIL (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
