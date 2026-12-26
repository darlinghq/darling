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

#import <MapKit/MKPlacemark.h>
#import <darling-stub-forwarding.h>

// Observed on macOS 26.7.3. Test: tests/src/corelocation_placemarks.m
@implementation MKPlacemark

- (instancetype)initWithCoordinate:(CLLocationCoordinate2D)coordinate
{
    return [self initWithCoordinate:coordinate addressDictionary:nil];
}

- (instancetype)initWithCoordinate:(CLLocationCoordinate2D)coordinate addressDictionary:(NSDictionary *)addressDictionary
{
    CLLocation *location = [[CLLocation alloc] initWithLatitude:coordinate.latitude longitude:coordinate.longitude];
    self = [super _initWithLocation:location region:nil addressDictionary:addressDictionary];
    [location release];
    return self;
}

- (instancetype)initWithCoordinate:(CLLocationCoordinate2D)coordinate postalAddress:(CNPostalAddress *)postalAddress
{
    return [self initWithCoordinate:coordinate addressDictionary:[CLPlacemark _addressDictionaryWithPostalAddress:postalAddress]];
}

- (CLLocationCoordinate2D)coordinate
{
    return self.location.coordinate;
}

- (NSString *)countryCode
{
    return self.ISOcountryCode;
}

// Unlike in CLPlacemark, the whole street stands in for a missing thoroughfare.
- (NSString *)thoroughfare
{
    id street = self.addressDictionary[@"Street"];
    return [super thoroughfare] ?: ([street isKindOfClass:[NSString class]] ? street : nil);
}

// The formatted lines, else the address on one line, always in the order used in the United States. macOS orders the parts
// by country, and names the United States when neither the country nor its code is known, even for a bare coordinate.
- (NSString *)title
{
    NSArray *lines = self.addressDictionary[@"FormattedAddressLines"];
    if ([lines isKindOfClass:[NSArray class]] && [lines count] > 0)
        return [lines componentsJoinedByString:@", "];

    NSString *code = self.ISOcountryCode;
    NSString *country = self.country ?: (code ? [[NSLocale currentLocale] displayNameForKey:NSLocaleCountryCode value:code] : nil);
    NSString *parts[] = { self.thoroughfare, self.locality, self.administrativeArea, self.postalCode, country };
    NSMutableArray *title = [NSMutableArray array];
    for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++)
    {
        if ([parts[i] length] > 0)
            [title addObject:[parts[i] stringByReplacingOccurrencesOfString:@"\n" withString:@" "]];
    }
    return [title count] > 0 ? [title componentsJoinedByString:@" "] : nil;
}

- (NSString *)subtitle
{
    return nil;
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
