/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <MapKit/MKMapConfiguration.h>
#import <objc/message.h>

static NSString *const kMKMapConfigurationElevationStyleKey = @"elevationStyle";

@implementation MKMapConfiguration

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _elevationStyle = MKMapElevationStyleFlat;
    }
    return self;
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        if ([coder allowsKeyedCoding]) {
            _elevationStyle = [coder decodeIntegerForKey:kMKMapConfigurationElevationStyleKey];
        } else {
            _elevationStyle = MKMapElevationStyleFlat;
        }
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding]) {
        [coder encodeInteger:_elevationStyle forKey:kMKMapConfigurationElevationStyleKey];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    MKMapConfiguration *copy = ((MKMapConfiguration *(*)(id, SEL))objc_msgSend)([[self class] allocWithZone:zone], @selector(init));
    if (copy != nil) {
        copy->_elevationStyle = _elevationStyle;
    }
    return copy;
}

- (MKMapElevationStyle)elevationStyle
{
    return _elevationStyle;
}

- (void)setElevationStyle:(MKMapElevationStyle)elevationStyle
{
    _elevationStyle = elevationStyle;
}

- (BOOL)isEqual:(id)object
{
    if (self == object) {
        return YES;
    }
    if (![object isMemberOfClass:[self class]]) {
        return NO;
    }
    MKMapConfiguration *other = (MKMapConfiguration *)object;
    return _elevationStyle == other->_elevationStyle;
}

- (NSUInteger)hash
{
    return (NSUInteger)_elevationStyle;
}

@end
