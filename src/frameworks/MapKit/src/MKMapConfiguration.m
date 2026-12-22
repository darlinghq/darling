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

#import <MapKit/MKHybridMapConfiguration.h>
#import <MapKit/MKImageryMapConfiguration.h>
#import <MapKit/MKStandardMapConfiguration.h>
#import <objc/message.h>

static NSString *const kMKMapConfigurationElevationStyleKey = @"elevationStyle";
// GUESS: Apple does not document the archive keys.
static NSString *const kMKMapConfigurationEmphasisStyleKey = @"emphasisStyle";
static NSString *const kMKMapConfigurationFilterKey = @"pointOfInterestFilter";
static NSString *const kMKMapConfigurationShowsTrafficKey = @"showsTraffic";

// Subclasses cannot send -init to this class: its header marks it unavailable.
@interface MKMapConfiguration ()
- (instancetype)_initConfiguration;
@end

@implementation MKMapConfiguration

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)init
{
    return [self _initConfiguration];
}

- (instancetype)_initConfiguration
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

@implementation MKStandardMapConfiguration

@synthesize emphasisStyle = _emphasisStyle;
@synthesize pointOfInterestFilter = _pointOfInterestFilter;
@synthesize showsTraffic = _showsTraffic;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

+ (instancetype)new
{
    return [[self alloc] init];
}

// GUESS: flat elevation, default emphasis, no filter and no traffic. The
// defaults are not documented.
- (instancetype)init
{
    return [super _initConfiguration];
}

- (instancetype)initWithElevationStyle:(MKMapElevationStyle)elevationStyle
{
    return [self initWithElevationStyle:elevationStyle emphasisStyle:MKStandardMapEmphasisStyleDefault];
}

- (instancetype)initWithEmphasisStyle:(MKStandardMapEmphasisStyle)emphasisStyle
{
    return [self initWithElevationStyle:MKMapElevationStyleFlat emphasisStyle:emphasisStyle];
}

- (instancetype)initWithElevationStyle:(MKMapElevationStyle)elevationStyle emphasisStyle:(MKStandardMapEmphasisStyle)emphasisStyle
{
    if ((self = [self init])) {
        self.elevationStyle = elevationStyle;
        _emphasisStyle = emphasisStyle;
    }
    return self;
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder]) && [coder allowsKeyedCoding]) {
        _emphasisStyle = [coder decodeIntegerForKey:kMKMapConfigurationEmphasisStyleKey];
        _showsTraffic = [coder decodeBoolForKey:kMKMapConfigurationShowsTrafficKey];
        id filter = [coder decodeObjectOfClass:[MKPointOfInterestFilter class] forKey:kMKMapConfigurationFilterKey];
        if (filter != nil && ![filter isKindOfClass:[MKPointOfInterestFilter class]]) {
            [self release];
            return nil;
        }
        _pointOfInterestFilter = [filter copy];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    if ([coder allowsKeyedCoding]) {
        [coder encodeInteger:_emphasisStyle forKey:kMKMapConfigurationEmphasisStyleKey];
        [coder encodeBool:_showsTraffic forKey:kMKMapConfigurationShowsTrafficKey];
        [coder encodeObject:_pointOfInterestFilter forKey:kMKMapConfigurationFilterKey];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    MKStandardMapConfiguration *copy = [super copyWithZone:zone];
    if (copy != nil) {
        copy.emphasisStyle = _emphasisStyle;
        copy.pointOfInterestFilter = _pointOfInterestFilter;
        copy.showsTraffic = _showsTraffic;
    }
    return copy;
}

- (void)dealloc
{
    [_pointOfInterestFilter release];
    [super dealloc];
}

// GUESS: isEqual: and hash are not documented.
- (BOOL)isEqual:(id)object
{
    if (![super isEqual:object]) {
        return NO;
    }
    MKStandardMapConfiguration *other = (MKStandardMapConfiguration *)object;
    return _emphasisStyle == other->_emphasisStyle && _showsTraffic == other->_showsTraffic
        && (_pointOfInterestFilter == other->_pointOfInterestFilter
            || [_pointOfInterestFilter isEqual:other->_pointOfInterestFilter]);
}

- (NSUInteger)hash
{
    return [super hash] ^ ((NSUInteger)_emphasisStyle << 1) ^ ((NSUInteger)_showsTraffic << 2)
        ^ ([_pointOfInterestFilter hash] << 3);
}

@end

@implementation MKHybridMapConfiguration

@synthesize pointOfInterestFilter = _pointOfInterestFilter;
@synthesize showsTraffic = _showsTraffic;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

+ (instancetype)new
{
    return [[self alloc] init];
}

// GUESS: flat elevation, no filter and no traffic. The defaults are not
// documented.
- (instancetype)init
{
    return [super _initConfiguration];
}

- (instancetype)initWithElevationStyle:(MKMapElevationStyle)elevationStyle
{
    if ((self = [self init])) {
        self.elevationStyle = elevationStyle;
    }
    return self;
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder]) && [coder allowsKeyedCoding]) {
        _showsTraffic = [coder decodeBoolForKey:kMKMapConfigurationShowsTrafficKey];
        id filter = [coder decodeObjectOfClass:[MKPointOfInterestFilter class] forKey:kMKMapConfigurationFilterKey];
        if (filter != nil && ![filter isKindOfClass:[MKPointOfInterestFilter class]]) {
            [self release];
            return nil;
        }
        _pointOfInterestFilter = [filter copy];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    if ([coder allowsKeyedCoding]) {
        [coder encodeBool:_showsTraffic forKey:kMKMapConfigurationShowsTrafficKey];
        [coder encodeObject:_pointOfInterestFilter forKey:kMKMapConfigurationFilterKey];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    MKHybridMapConfiguration *copy = [super copyWithZone:zone];
    if (copy != nil) {
        copy.pointOfInterestFilter = _pointOfInterestFilter;
        copy.showsTraffic = _showsTraffic;
    }
    return copy;
}

- (void)dealloc
{
    [_pointOfInterestFilter release];
    [super dealloc];
}

// GUESS: isEqual: and hash are not documented.
- (BOOL)isEqual:(id)object
{
    if (![super isEqual:object]) {
        return NO;
    }
    MKHybridMapConfiguration *other = (MKHybridMapConfiguration *)object;
    return _showsTraffic == other->_showsTraffic
        && (_pointOfInterestFilter == other->_pointOfInterestFilter
            || [_pointOfInterestFilter isEqual:other->_pointOfInterestFilter]);
}

- (NSUInteger)hash
{
    return [super hash] ^ ((NSUInteger)_showsTraffic << 2) ^ ([_pointOfInterestFilter hash] << 3);
}

@end

@implementation MKImageryMapConfiguration

+ (BOOL)supportsSecureCoding
{
    return YES;
}

+ (instancetype)new
{
    return [[self alloc] init];
}

// GUESS: flat elevation. The default is not documented.
- (instancetype)init
{
    return [super _initConfiguration];
}

- (instancetype)initWithElevationStyle:(MKMapElevationStyle)elevationStyle
{
    if ((self = [self init])) {
        self.elevationStyle = elevationStyle;
    }
    return self;
}

@end
