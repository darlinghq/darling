// CFLAGS: -framework Foundation -framework CoreLocation -framework MapKit
// MKMapItem, MKMapItemIdentifier and MKMapItemRequest (Find My, Journal), as measured on macOS 26.7.3. The test also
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

static void testItems(void)
{
    MKMapItem *empty = [[[MKMapItem alloc] init] autorelease];
    CHECK([empty.name isEqual:@"Unknown Location"] && !empty.isCurrentLocation);
    CHECK(empty.placemark.coordinate.latitude == -180 && empty.placemark.coordinate.longitude == -180);

    MKMapItem *current = [MKMapItem mapItemForCurrentLocation];
    CHECK([current.name isEqual:@"Unknown Location"] && current.isCurrentLocation && current.placemark == nil);

    MKMapItem *home = item(1, 2, @{@"Street": @"1 Main St", @"City": @"Town"}), *twin = item(1, 2, @{@"Street": @"1 Main St", @"City": @"Town"});
    CHECK([home.name isEqual:@"1 Main St"] && home.placemark.coordinate.latitude == 1);
    CHECK([home isEqual:twin] && home.hash == twin.hash);
    CHECK(![home isEqual:item(1, 3, nil)]);
    CHECK([item(1, 2, nil).name isEqual:@"Unknown Location"]);

    NSMutableString *name = [NSMutableString stringWithString:@"Home"];
    home.name = name;
    [name appendString:@"s"];
    CHECK([home.name isEqual:@"Home"] && ![home isEqual:twin]);
    home.url = [NSURL URLWithString:@"https://example.com/"];
    home.timeZone = [NSTimeZone timeZoneWithName:@"Europe/Paris"];

    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:home requiringSecureCoding:YES error:NULL];
    MKMapItem *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[MKMapItem class] fromData:data error:NULL];
    CHECK([decoded.name isEqual:@"Home"] && decoded.placemark.coordinate.longitude == 2);

    home.name = nil;
    CHECK([home.name isEqual:@"Unknown Location"] || [home.name isEqual:@"1 Main St"]);
}

static void testIdentifiers(void)
{
    MKMapItemIdentifier *identifier = [[[MKMapItemIdentifier alloc] initWithIdentifierString:@"I6380A8EA2B5BB4F3"] autorelease];
    MKMapItemIdentifier *twin = [[[MKMapItemIdentifier alloc] initWithIdentifierString:@"I6380A8EA2B5BB4F3"] autorelease];
    CHECK([identifier.identifierString isEqual:@"I6380A8EA2B5BB4F3"]);
    CHECK([identifier isEqual:twin] && identifier.hash == twin.hash && [[identifier copy] autorelease] == identifier);
    for (NSString *string in @[@"", @"bogus", @"i6380A8EA2B5BB4F3", @"6380A8EA2B5BB4F3"])
        CHECK([[MKMapItemIdentifier alloc] initWithIdentifierString:string] == nil);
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
        [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
        CHECK(calls == 1 && code == 4 && !request.loading);
    }

    request = [[[MKMapItemRequest alloc] initWithMapItemIdentifier:identifier] autorelease];
    __block int cancelledCalls = 0;
    [request getMapItemWithCompletionHandler:^(MKMapItem *found, NSError *error) { cancelledCalls++; }];
    [request cancel];
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
    CHECK(request.cancelled && cancelledCalls == 0);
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
    CHECK(link(@[], nil) == nil);
}

int main(void)
{
    @autoreleasepool {
        testItems();
        testIdentifiers();
        testRequests();
        testLinks();
    }
    puts(failures ? "FAILED" : "PASS");
    return failures != 0;
}
