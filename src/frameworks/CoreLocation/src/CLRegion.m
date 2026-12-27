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

#import <CoreLocation/CLRegion.h>
#import <CoreLocation/CLCircularRegion.h>
#import <darling-stub-forwarding.h>

// Defaults and equality were observed on macOS 26.7.3. Test: tests/src/corelocation_placemarks.m
@implementation CLRegion

@synthesize identifier = _identifier;
@synthesize notifyOnEntry = _notifyOnEntry;
@synthesize notifyOnExit = _notifyOnExit;

- (instancetype)_initWithIdentifier:(NSString *)identifier
{
    self = [super init];
    if (self && !identifier)
    {
        [self release];
        return nil;
    }
    if (self)
    {
        _identifier = [identifier copy];
        _notifyOnEntry = YES;
        _notifyOnExit = YES;
    }
    return self;
}

- (instancetype)initCircularRegionWithCenter:(CLLocationCoordinate2D)center
                                      radius:(CLLocationDistance)radius
                                  identifier:(NSString *)identifier
{
    [self release];
    return (id)[[CLCircularRegion alloc] initWithCenter:center radius:radius identifier:identifier];
}

- (CLLocationCoordinate2D)center
{
    return CLLocationCoordinate2DMake(0, 0);
}

- (CLLocationDistance)radius
{
    return 0;
}

- (BOOL)containsCoordinate:(CLLocationCoordinate2D)coordinate
{
    CLLocation *center = [[CLLocation alloc] initWithLatitude:self.center.latitude longitude:self.center.longitude];
    CLLocation *other = [[CLLocation alloc] initWithLatitude:coordinate.latitude longitude:coordinate.longitude];
    BOOL contains = [center distanceFromLocation:other] <= self.radius;
    [center release];
    [other release];
    return contains;
}

- (void)dealloc
{
    [_identifier release];
    [super dealloc];
}

// A region without an identifier, which only -init makes, copies to nil.
- (id)copyWithZone:(NSZone *)zone
{
    CLRegion *copy = [[[self class] allocWithZone:zone] _initWithIdentifier:_identifier];
    copy.notifyOnEntry = _notifyOnEntry;
    copy.notifyOnExit = _notifyOnExit;
    return copy;
}

// Only the identifier counts, not even the center or the radius of a circular region.
- (BOOL)isEqual:(id)object
{
    return object == self || ([object isKindOfClass:[CLRegion class]] && [_identifier isEqual:[object identifier]]);
}

- (NSUInteger)hash
{
    return [_identifier hash];
}

- (NSString *)description
{
    return [NSString stringWithFormat:@"CLRegion (identifier:'%@')", _identifier];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

// The keys are Darling's own: archives are not interchangeable with macOS.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_identifier forKey:@"identifier"];
    [coder encodeBool:_notifyOnEntry forKey:@"notifyOnEntry"];
    [coder encodeBool:_notifyOnExit forKey:@"notifyOnExit"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    NSString *identifier = [coder decodeObjectOfClass:[NSString class] forKey:@"identifier"];
    self = [self _initWithIdentifier:[identifier isKindOfClass:[NSString class]] ? identifier : nil];
    if (self)
    {
        _notifyOnEntry = [coder decodeBoolForKey:@"notifyOnEntry"];
        _notifyOnExit = [coder decodeBoolForKey:@"notifyOnExit"];
    }
    return self;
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
