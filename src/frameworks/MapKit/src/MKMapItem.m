/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <AppKit/AppKit.h>
#import <MapKit/MKMapItem.h>
#import <MapKit/MKMapItemIdentifier.h>
#import <darling-stub-forwarding.h>

// Imported by Mac apps. The values were read by calling dlsym on each constant of
// macOS.
// Test: tests/src/mapkit_constants.m
NSString *const MKLaunchOptionsCameraKey = @"MKLaunchOptionsCameraKey";
NSString *const MKLaunchOptionsDirectionsModeKey = @"MKLaunchOptionsDirectionsMode";
NSString *const MKLaunchOptionsMapCenterKey = @"MKLaunchOptionsMapCenter";
NSString *const MKLaunchOptionsMapSpanKey = @"MKLaunchOptionsMapSpan";
NSString *const MKMapItemTypeIdentifier = @"com.apple.mapkit.map-item";
NSString *const MKLaunchOptionsDirectionsModeDefault = @"MKLaunchOptionsDirectionsModeDefault";
NSString *const MKLaunchOptionsDirectionsModeDriving = @"MKLaunchOptionsDirectionsModeDriving";
NSString *const MKLaunchOptionsDirectionsModeWalking = @"MKLaunchOptionsDirectionsModeWalking";
NSString *const MKLaunchOptionsDirectionsModeTransit = @"MKLaunchOptionsDirectionsModeTransit";

@interface MKMapItem ()
+ (NSURL *)_mapsURLWithItems:(NSArray *)mapItems launchOptions:(NSDictionary *)launchOptions;
@end

// Observed on macOS 26.7.3. Test: tests/src/mapkit_map_items.m
@implementation MKMapItem
@synthesize placemark = _placemark, isCurrentLocation = _isCurrentLocation, phoneNumber = _phoneNumber, url = _url, timeZone = _timeZone;

+ (MKMapItem *)mapItemForCurrentLocation
{
    MKMapItem *item = [[[self alloc] init] autorelease];
    [item->_placemark release];
    item->_placemark = nil;
    item->_isCurrentLocation = YES;
    return item;
}

- (instancetype)init
{
    MKPlacemark *nowhere = [[MKPlacemark alloc] initWithCoordinate:kCLLocationCoordinate2DInvalid];
    self = [self initWithPlacemark:nowhere];
    [nowhere release];
    return self;
}

- (instancetype)initWithPlacemark:(MKPlacemark *)placemark
{
    if ((self = [super init]))
        _placemark = placemark ? [placemark copy] : [[MKPlacemark alloc] initWithCoordinate:CLLocationCoordinate2DMake(0, 0)];
    return self;
}

- (void)dealloc
{
    [_placemark release];
    [_name release];
    [_phoneNumber release];
    [_url release];
    [_timeZone release];
    [super dealloc];
}

- (void)setName:(NSString *)name
{
    if (name != _name)
    {
        [_name release];
        _name = [name copy];
    }
}

- (NSString *)name
{
    return _name ?: _placemark.name ?: _placemark.thoroughfare ?: @"Unknown Location";
}

// Only items of Apple's map service have one.
- (MKMapItemIdentifier *)identifier
{
    return nil;
}

static BOOL same(id a, id b)
{
    return a == b || [a isEqual:b];
}

- (BOOL)isEqual:(id)object
{
    if (object == self)
        return YES;
    if (![object isKindOfClass:[MKMapItem class]])
        return NO;
    MKMapItem *item = object;
    CLLocationCoordinate2D here = _placemark.coordinate, there = item->_placemark.coordinate;
    return _isCurrentLocation == item->_isCurrentLocation && here.latitude == there.latitude && here.longitude == there.longitude
        && same(_placemark.addressDictionary, item->_placemark.addressDictionary) && same(self.name, item.name)
        && same(_phoneNumber, item->_phoneNumber) && same(_url, item->_url) && same(_timeZone, item->_timeZone);
}

- (NSUInteger)hash
{
    return [self.name hash];
}

- (NSString *)description
{
    return [NSString stringWithFormat:@"<%@: %p> { isCurrentLocation = %d; name = \"%@\"; phoneNumber = \"%@\"; placemark = \"%@\"; url = \"%@\"; }",
        [self class], self, _isCurrentLocation, self.name, _phoneNumber, _placemark, _url];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

// The keys are Darling's own: archives are not interchangeable with macOS.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_placemark forKey:@"placemark"];
    [coder encodeBool:_isCurrentLocation forKey:@"currentLocation"];
    [coder encodeObject:_name forKey:@"name"];
    [coder encodeObject:_phoneNumber forKey:@"phoneNumber"];
    [coder encodeObject:_url forKey:@"url"];
    [coder encodeObject:_timeZone forKey:@"timeZone"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init]))
    {
        _placemark = [[coder decodeObjectOfClass:[MKPlacemark class] forKey:@"placemark"] retain];
        _isCurrentLocation = [coder decodeBoolForKey:@"currentLocation"];
        _name = [[coder decodeObjectOfClass:[NSString class] forKey:@"name"] copy];
        _phoneNumber = [[coder decodeObjectOfClass:[NSString class] forKey:@"phoneNumber"] copy];
        _url = [[coder decodeObjectOfClass:[NSURL class] forKey:@"url"] retain];
        _timeZone = [[coder decodeObjectOfClass:[NSTimeZone class] forKey:@"timeZone"] retain];
    }
    return self;
}

static NSString *place(MKMapItem *item)
{
    CLLocationCoordinate2D coordinate = item.placemark.coordinate;
    return item.isCurrentLocation ? nil : [NSString stringWithFormat:@"%.6f,%.6f", coordinate.latitude, coordinate.longitude];
}

// A link as in Apple's Map Links reference, which has directions between two places, or one place.
+ (NSURL *)_mapsURLWithItems:(NSArray *)mapItems launchOptions:(NSDictionary *)launchOptions
{
    MKMapItem *first = [mapItems firstObject], *last = [mapItems lastObject];
    if (!first)
        return nil;

    NSMutableArray *query = [NSMutableArray array];
    void (^add)(NSString *, NSString *) = ^(NSString *key, NSString *value) {
        if (value)
            [query addObject:[NSURLQueryItem queryItemWithName:key value:value]];
    };
    NSString *mode = launchOptions[MKLaunchOptionsDirectionsModeKey];
    if (mode)
    {
        add(@"saddr", first != last ? place(first) : nil);
        add(@"daddr", place(last) ?: @"Current Location");
        add(@"dirflg", @{MKLaunchOptionsDirectionsModeDriving: @"d", MKLaunchOptionsDirectionsModeWalking: @"w", MKLaunchOptionsDirectionsModeTransit: @"r"}[mode]);
    }
    else
    {
        add(@"ll", place(first));
        add(@"q", first.name);
    }
    NSURLComponents *components = [NSURLComponents componentsWithString:@"https://maps.apple.com/"];
    components.queryItems = query;
    return components.URL;
}

+ (BOOL)openMapsWithItems:(NSArray *)mapItems launchOptions:(NSDictionary *)launchOptions
{
    NSURL *url = [self _mapsURLWithItems:mapItems launchOptions:launchOptions];
    return url && [[NSWorkspace sharedWorkspace] openURL:url];
}

- (BOOL)openInMapsWithLaunchOptions:(NSDictionary *)launchOptions
{
    return [MKMapItem openMapsWithItems:@[self] launchOptions:launchOptions];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
