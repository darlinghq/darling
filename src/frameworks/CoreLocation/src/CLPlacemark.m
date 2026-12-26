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

#import <CoreLocation/CLPlacemark.h>
#import <darling-stub-forwarding.h>
#include <dlfcn.h>

// A placemark is a location, a region and an address dictionary, which the other properties read. Observed on macOS
// 26.7.3, as is that a placemark does not equal its copy. Test: tests/src/corelocation_placemarks.m
@interface CLPlacemark ()
- (NSString *)_addressPart:(NSString *)key;
@end

// The properties of CNPostalAddress and their keys in the address dictionary.
static NSDictionary *postalKeys(void)
{
    return @{
        @"street": @"Street", @"subLocality": @"SubLocality", @"city": @"City", @"subAdministrativeArea": @"SubAdministrativeArea",
        @"state": @"State", @"postalCode": @"ZIP", @"country": @"Country", @"ISOCountryCode": @"CountryCode",
    };
}

@implementation CLPlacemark

@synthesize location = _location;
@synthesize region = _region;
@synthesize addressDictionary = _addressDictionary;

- (instancetype)_initWithLocation:(CLLocation *)location region:(CLRegion *)region addressDictionary:(NSDictionary *)addressDictionary
{
    self = [super init];
    if (self)
    {
        _location = [location copy];
        _region = [region copy];
        _addressDictionary = [addressDictionary copy];
    }
    return self;
}

+ (NSDictionary *)_addressDictionaryWithPostalAddress:(CNPostalAddress *)address
{
    // The 32-bit Contacts classes are stubs.
    if (![address respondsToSelector:@selector(street)])
        return nil;
    NSMutableDictionary *dictionary = [NSMutableDictionary dictionary];
    NSDictionary *keys = postalKeys();
    for (NSString *key in keys)
    {
        NSString *part = [(id)address valueForKey:key];
        if ([part length] > 0)
            dictionary[keys[key]] = part;
    }
    return [dictionary count] > 0 ? dictionary : nil;
}

- (instancetype)initWithPlacemark:(CLPlacemark *)placemark
{
    return [self _initWithLocation:placemark.location region:placemark.region addressDictionary:placemark.addressDictionary];
}

- (void)dealloc
{
    [_location release];
    [_region release];
    [_addressDictionary release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithPlacemark:self];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

// The keys are Darling's own: archives are not interchangeable with macOS.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_location forKey:@"location"];
    [coder encodeObject:_region forKey:@"region"];
    [coder encodeObject:_addressDictionary forKey:@"addressDictionary"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    NSSet *parts = [NSSet setWithObjects:[NSDictionary class], [NSArray class], [NSString class], [NSNumber class], nil];
    id location = [coder decodeObjectOfClass:[CLLocation class] forKey:@"location"];
    id region = [coder decodeObjectOfClass:[CLRegion class] forKey:@"region"];
    id address = [coder decodeObjectOfClasses:parts forKey:@"addressDictionary"];
    // Property-list values are not checked against the classes given.
    return [self _initWithLocation:[location isKindOfClass:[CLLocation class]] ? location : nil
                            region:[region isKindOfClass:[CLRegion class]] ? region : nil
                 addressDictionary:[address isKindOfClass:[NSDictionary class]] ? address : nil];
}

- (NSString *)_addressPart:(NSString *)key
{
    id part = _addressDictionary[key];
    return [part isKindOfClass:[NSString class]] ? part : nil;
}

- (NSString *)name
{
    return [self _addressPart:@"Name"];
}

- (NSString *)thoroughfare
{
    return [self _addressPart:@"Thoroughfare"];
}

- (NSString *)subThoroughfare
{
    return [self _addressPart:@"SubThoroughfare"];
}

- (NSString *)locality
{
    return [self _addressPart:@"City"];
}

- (NSString *)subLocality
{
    return [self _addressPart:@"SubLocality"];
}

- (NSString *)administrativeArea
{
    return [self _addressPart:@"State"];
}

- (NSString *)subAdministrativeArea
{
    return [self _addressPart:@"SubAdministrativeArea"];
}

- (NSString *)postalCode
{
    return [self _addressPart:@"ZIP"];
}

- (NSString *)ISOcountryCode
{
    return [self _addressPart:@"CountryCode"];
}

- (NSString *)country
{
    return [self _addressPart:@"Country"];
}

- (NSString *)inlandWater
{
    return [self _addressPart:@"InlandWater"];
}

- (NSString *)ocean
{
    return [self _addressPart:@"Ocean"];
}

// Nothing in Darling knows these two.
- (NSTimeZone *)timeZone
{
    return nil;
}

- (NSArray *)areasOfInterest
{
    return nil;
}

// CoreLocation does not link Contacts, so that not every user of a location loads it.
- (CNPostalAddress *)postalAddress
{
    static Class addressClass;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        if (!dlopen("/System/Library/Frameworks/Contacts.framework/Contacts", RTLD_LAZY))
            NSLog(@"CLPlacemark: no postal address, %s", dlerror());
        // The 32-bit one is a stub.
        Class class = NSClassFromString(@"CNMutablePostalAddress");
        addressClass = [class instancesRespondToSelector:@selector(setStreet:)] ? class : Nil;
    });
    id address = [[addressClass alloc] init];
    NSDictionary *keys = postalKeys();
    for (NSString *key in keys)
        [address setValue:[self _addressPart:keys[key]] ?: @"" forKey:key];
    CNPostalAddress *result = [address copy];
    [address release];
    return [(id)result autorelease];
}

- (NSString *)description
{
    NSMutableString *description = [NSMutableString string];
    if (self.name)
        [description appendFormat:@"%@ @ ", self.name];
    [description appendFormat:@"<%+.8f,%+.8f> +/- %.2fm", _location.coordinate.latitude, _location.coordinate.longitude, _location.horizontalAccuracy];
    if (_region)
        [description appendFormat:@", region %@", _region];
    return description;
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
