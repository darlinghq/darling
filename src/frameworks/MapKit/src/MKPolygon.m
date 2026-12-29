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

#import <MapKit/MKPolygon.h>
#import "MKMultiPointInternal.h"

@implementation MKPolygon

+ (instancetype)polygonWithCoordinates:(const CLLocationCoordinate2D *)coords count:(NSUInteger)count
{
    return [self polygonWithCoordinates:coords count:count interiorPolygons:nil];
}

+ (instancetype)polygonWithCoordinates:(const CLLocationCoordinate2D *)coords
                                 count:(NSUInteger)count
                      interiorPolygons:(NSArray<MKPolygon *> *)interiorPolygons
{
    MKPolygon *polygon = [[self alloc] _initWithCoordinates:coords count:count];
    // GUESS: without interior polygons the property is nil, not an empty array.
    if (polygon != nil && [interiorPolygons count] > 0)
        polygon->_interiorPolygons = [interiorPolygons copy];
    return [polygon autorelease];
}

- (void)dealloc
{
    [_interiorPolygons release];
    [super dealloc];
}

- (NSArray<MKPolygon *> *)interiorPolygons
{
    return _interiorPolygons;
}

+ (instancetype)polygonWithPoints:(const MKMapPoint *)points count:(NSUInteger)count
{
    return [[[self alloc] _initWithPoints:points count:count] autorelease];
}

- (MKMapRect)boundingMapRect
{
    return [self _boundingRect];
}

- (BOOL)intersectsMapRect:(MKMapRect)mapRect
{
    return MKMapRectIntersectsRect(self.boundingMapRect, mapRect);
}

@end
