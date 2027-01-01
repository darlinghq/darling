/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <MapKit/MKMapCameraZoomRange.h>

// Value and refused ranges: Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_geometry.m.
const CLLocationDistance MKMapCameraZoomDefault = -1.0;

@implementation MKMapCameraZoomRange

@synthesize minCenterCoordinateDistance = _minCenterCoordinateDistance;
@synthesize maxCenterCoordinateDistance = _maxCenterCoordinateDistance;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithMinCenterCoordinateDistance:(CLLocationDistance)minDistance maxCenterCoordinateDistance:(CLLocationDistance)maxDistance
{
    if (minDistance != MKMapCameraZoomDefault && maxDistance != MKMapCameraZoomDefault && minDistance > maxDistance)
    {
        [self release];
        return nil;
    }
    if ((self = [super init]))
    {
        _minCenterCoordinateDistance = minDistance;
        _maxCenterCoordinateDistance = maxDistance;
    }
    return self;
}

- (instancetype)initWithMinCenterCoordinateDistance:(CLLocationDistance)minDistance
{
    return [self initWithMinCenterCoordinateDistance:minDistance maxCenterCoordinateDistance:MKMapCameraZoomDefault];
}

- (instancetype)initWithMaxCenterCoordinateDistance:(CLLocationDistance)maxDistance
{
    return [self initWithMinCenterCoordinateDistance:MKMapCameraZoomDefault maxCenterCoordinateDistance:maxDistance];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self initWithMinCenterCoordinateDistance:[coder decodeDoubleForKey:@"min"] maxCenterCoordinateDistance:[coder decodeDoubleForKey:@"max"]];
}

// GUESS: the keys are our own.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeDouble:_minCenterCoordinateDistance forKey:@"min"];
    [coder encodeDouble:_maxCenterCoordinateDistance forKey:@"max"];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

@end
