// CFLAGS: -framework Foundation -framework CoreLocation -framework MapKit
// MKMapItem, its identifiers and requests, and MKReverseGeocodingRequest (Find My, Journal), as measured on macOS 26.7.3. The test also
// passes on macOS, where the answers of requests depend on the network and are not checked.
#import <Foundation/Foundation.h>
#import <MapKit/MapKit.h>
#include <stdio.h>

@interface MKMapItem (Darling)
+ (NSURL *)_mapsURLWithItems:(NSArray *)mapItems launchOptions:(NSDictionary *)launchOptions;
@end

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static MKMapItem *item(double latitude, double longitude, NSDictionary *address)
{
    MKPlacemark *placemark = [[[MKPlacemark alloc] initWithCoordinate:CLLocationCoordinate2DMake(latitude, longitude) addressDictionary:address] autorelease];
    return [[[MKMapItem alloc] initWithPlacemark:placemark] autorelease];
}

// The name of a place that has none is worded by the system.
static NSString *unnamed(void)
{
    return [[[[MKMapItem alloc] init] autorelease] name];
}

static void testItems(void)
{
    MKMapItem *empty = [[[MKMapItem alloc] init] autorelease];
    CHECK(empty.name.length > 0 && !empty.isCurrentLocation);
    CHECK(empty.placemark.coordinate.latitude == -180 && empty.placemark.coordinate.longitude == -180);

    MKMapItem *current = [MKMapItem mapItemForCurrentLocation];
    CHECK([current.name isEqual:unnamed()] && current.isCurrentLocation && current.placemark == nil);
    CHECK(current == [MKMapItem mapItemForCurrentLocation]);

    MKMapItem *home = item(1, 2, @{@"Street": @"1 Main St", @"City": @"Town"}), *twin = item(1, 2, @{@"Street": @"1 Main St", @"City": @"Town"});
    CHECK([home.name isEqual:@"1 Main St"] && home.placemark.coordinate.latitude == 1);
    CHECK([home isEqual:twin] && home.hash == twin.hash);
    CHECK(![home isEqual:item(1, 3, nil)]);
    CHECK([item(1, 2, nil).name isEqual:unnamed()] && item(1, 2, nil).location.coordinate.longitude == 2);
    CHECK([item(1, 2, @{@"City": @"Town", @"State": @"CA", @"Name": @"Office"}).name isEqual:@"Town CA"]);
    CHECK([item(1, 2, @{@"ZIP": @"94000"}).name isEqual:@"94000"] && [item(1, 2, @{@"Country": @"France"}).name isEqual:@"France"]);
    CHECK([item(1, 2, @{@"CountryCode": @"FR"}).name isEqual:unnamed()]);

    NSMutableString *name = [NSMutableString stringWithString:@"Home"];
    home.name = name;
    [name appendString:@"s"];
    CHECK([home.name isEqual:@"Home"] && ![home isEqual:twin]);
    home.url = [NSURL URLWithString:@"https://example.com/"];
    home.timeZone = [NSTimeZone timeZoneWithName:@"Europe/Paris"];
    home.pointOfInterestCategory = MKPointOfInterestCategoryCafe;

    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:home requiringSecureCoding:YES error:NULL];
    MKMapItem *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[MKMapItem class] fromData:data error:NULL];
    CHECK([decoded.name isEqual:@"Home"] && decoded.placemark.coordinate.longitude == 2);
    CHECK([decoded.url isEqual:home.url] && [decoded.timeZone isEqual:home.timeZone]);
    CHECK([decoded.pointOfInterestCategory isEqual:MKPointOfInterestCategoryCafe]);

    home.name = nil;
    CHECK([home.name isEqual:unnamed()] || [home.name isEqual:@"1 Main St"]);
}

// Darling's own archive keys, with values of another type.
static void testDamagedArchives(void)
{
    if (![MKMapItem respondsToSelector:@selector(_mapsURLWithItems:launchOptions:)])
        return;
    NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
    [archiver encodeObject:@5 forKey:@"name"];
    [archiver encodeObject:@5 forKey:@"identifier"];
    [archiver finishEncoding];
    NSKeyedUnarchiver *unarchiver = [[[NSKeyedUnarchiver alloc] initForReadingFromData:archiver.encodedData error:NULL] autorelease];
    CHECK([[[[[MKMapItem alloc] initWithCoder:unarchiver] autorelease] name] isEqual:unnamed()]);
    CHECK([[MKMapItemIdentifier alloc] initWithCoder:unarchiver] == nil);
}

static void testIdentifiers(void)
{
    MKMapItemIdentifier *identifier = [[[MKMapItemIdentifier alloc] initWithIdentifierString:@"I6380A8EA2B5BB4F3"] autorelease];
    MKMapItemIdentifier *twin = [[[MKMapItemIdentifier alloc] initWithIdentifierString:@"I6380A8EA2B5BB4F3"] autorelease];
    CHECK([identifier.identifierString isEqual:@"I6380A8EA2B5BB4F3"]);
    CHECK([identifier isEqual:twin] && identifier.hash == twin.hash && [[identifier copy] autorelease] == identifier);
    for (NSString *string in @[@"", @"bogus", @"i6380A8EA2B5BB4F3", @"6380A8EA2B5BB4F3", @"I", @"Iabc", @"IG", @"I1 "])
        CHECK([[MKMapItemIdentifier alloc] initWithIdentifierString:string] == nil);
}

static void testReverseGeocoding(void)
{
    CLLocation *location = [[[CLLocation alloc] initWithLatitude:0 longitude:-122] autorelease];
    MKReverseGeocodingRequest *request = [[[MKReverseGeocodingRequest alloc] initWithLocation:location] autorelease];
    CHECK(request.location.coordinate.longitude == -122 && request.preferredLocale == nil && !request.loading && !request.cancelled);
    if (![MKMapItem respondsToSelector:@selector(_mapsURLWithItems:launchOptions:)])
        return;
    __block int calls = 0;
    __block NSInteger code = 0;
    [request getMapItemsWithCompletionHandler:^(NSArray *items, NSError *error) {
        calls++;
        code = [error.domain isEqual:MKErrorDomain] && items == nil ? error.code : -1;
    }];
    CHECK(request.loading && calls == 0);
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
    CHECK(calls == 1 && code == 1 && !request.loading);
}

static void testRequests(void)
{
    BOOL darling = [MKMapItem respondsToSelector:@selector(_mapsURLWithItems:launchOptions:)];
    MKMapItemIdentifier *identifier = [[[MKMapItemIdentifier alloc] initWithIdentifierString:@"I6380A8EA2B5BB4F3"] autorelease];
    MKMapItemRequest *request = [[[MKMapItemRequest alloc] initWithMapItemIdentifier:identifier] autorelease];
    CHECK(!request.loading && !request.cancelled && [request.mapItemIdentifier isEqual:identifier]);
    [request cancel];
    CHECK(!request.cancelled);

    __block int calls = 0;
    __block NSInteger code = 0;
    [request getMapItemWithCompletionHandler:^(MKMapItem *found, NSError *error) {
        calls++;
        code = [error.domain isEqual:MKErrorDomain] && found == nil ? error.code : -1;
    }];
    CHECK(request.loading && calls == 0);
    if (darling) {
        __block NSInteger second = 0;
        [request getMapItemWithCompletionHandler:^(MKMapItem *found, NSError *error) { second = error.code; }];
        [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
        CHECK(calls == 1 && code == 4 && second == 1 && !request.loading);
    }

    request = [[[MKMapItemRequest alloc] initWithMapItemIdentifier:identifier] autorelease];
    __block int cancelledCalls = 0;
    __block NSInteger again = 0;
    void (^count)(MKMapItem *, NSError *) = ^(MKMapItem *found, NSError *error) { cancelledCalls++; };
    void (^keep)(MKMapItem *, NSError *) = ^(MKMapItem *found, NSError *error) { again = error.code; };
    [request getMapItemWithCompletionHandler:count];
    [request cancel];
    CHECK(request.cancelled && request.loading);
    [request getMapItemWithCompletionHandler:keep];
    for (int i = 0; i < 100 && (request.loading || !again); i++)
        [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
    CHECK(again == 1 && request.cancelled && !request.loading && cancelledCalls == 0);

    // it does not start again
    [request getMapItemWithCompletionHandler:count];
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
    CHECK(request.cancelled && request.loading && cancelledCalls == 0);
    again = 0;
    [request getMapItemWithCompletionHandler:keep];
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
    CHECK(again == 1 && request.loading && cancelledCalls == 0);
}

// Darling opens the public map links.
static void testLinks(void)
{
    if (![MKMapItem respondsToSelector:@selector(_mapsURLWithItems:launchOptions:)])
        return;
    MKMapItem *home = item(1.5, -2, nil), *work = item(3, 4, nil), *current = [MKMapItem mapItemForCurrentLocation];
    home.name = @"A & B";
    NSString *(^link)(NSArray *, NSDictionary *) = ^(NSArray *items, NSDictionary *options) {
        return [[MKMapItem _mapsURLWithItems:items launchOptions:options] absoluteString];
    };
    NSDictionary *walk = @{MKLaunchOptionsDirectionsModeKey: MKLaunchOptionsDirectionsModeWalking};
    CHECK([link(@[home], nil) isEqual:@"https://maps.apple.com/?ll=1.500000,-2.000000&q=A%20%26%20B"]);
    CHECK([link(@[home, work], walk) isEqual:@"https://maps.apple.com/?saddr=1.500000,-2.000000&daddr=3.000000,4.000000&dirflg=w"]);
    CHECK([link(@[current, work], walk) isEqual:@"https://maps.apple.com/?daddr=3.000000,4.000000&dirflg=w"]);
    CHECK([link(@[current], nil) isEqual:@"https://maps.apple.com/"]);
    CHECK([link(@[], nil) isEqual:@"https://maps.apple.com/"]);
}

int main(void)
{
    @autoreleasepool {
        testItems();
        testDamagedArchives();
        testIdentifiers();
        testRequests();
        testReverseGeocoding();
        testLinks();
    }
    puts(failures ? "FAILED" : "PASS");
    return failures != 0;
}
