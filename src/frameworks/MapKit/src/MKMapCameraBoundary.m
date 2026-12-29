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

#import <MapKit/MKMapCameraBoundary.h>
#import "MKGeometryInternal.h"

@implementation MKMapCameraBoundary

@synthesize mapRect = _mapRect;

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithMapRect:(MKMapRect)mapRect
{
    if (MKMapRectIsNull(mapRect))
    {
        [self release];
        return nil;
    }
    if ((self = [super init]))
        _mapRect = mapRect;
    return self;
}

- (instancetype)initWithCoordinateRegion:(MKCoordinateRegion)region
{
    return [self initWithMapRect:DarlingMKMapRectForRegion(region)];
}

- (MKCoordinateRegion)region
{
    return MKCoordinateRegionForMapRect(_mapRect);
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self initWithMapRect:MKMapRectMake([coder decodeDoubleForKey:@"x"], [coder decodeDoubleForKey:@"y"],
                                               [coder decodeDoubleForKey:@"width"], [coder decodeDoubleForKey:@"height"])];
}

// GUESS: the keys are our own.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeDouble:_mapRect.origin.x forKey:@"x"];
    [coder encodeDouble:_mapRect.origin.y forKey:@"y"];
    [coder encodeDouble:_mapRect.size.width forKey:@"width"];
    [coder encodeDouble:_mapRect.size.height forKey:@"height"];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

@end
