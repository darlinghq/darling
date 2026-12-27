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

#import <CoreLocation/CLCircularRegion.h>
#import <darling-stub-forwarding.h>
#include <math.h>

@implementation CLCircularRegion

@synthesize center = _center;
@synthesize radius = _radius;

- (instancetype)initWithCenter:(CLLocationCoordinate2D)center
                        radius:(CLLocationDistance)radius
                    identifier:(NSString *)identifier
{
    self = [super _initWithIdentifier:identifier];
    if (self)
    {
        _center = center;
        _radius = radius;
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone
{
    CLCircularRegion *copy = [super copyWithZone:zone];
    if (copy)
    {
        copy->_center = _center;
        copy->_radius = _radius;
    }
    return copy;
}

- (NSString *)description
{
    return [NSString stringWithFormat:@"CLCircularRegion (identifier:'%@', center:<%+.8f,%+.8f>, radius:%.2fm)",
            self.identifier, _center.latitude, _center.longitude, _radius];
}

// Needed in each class with its own -initWithCoder:.
+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    [coder encodeDouble:_center.latitude forKey:@"latitude"];
    [coder encodeDouble:_center.longitude forKey:@"longitude"];
    [coder encodeDouble:_radius forKey:@"radius"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super initWithCoder:coder];
    if (self)
    {
        _center.latitude = [coder decodeDoubleForKey:@"latitude"];
        _center.longitude = [coder decodeDoubleForKey:@"longitude"];
        _radius = [coder decodeDoubleForKey:@"radius"];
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
