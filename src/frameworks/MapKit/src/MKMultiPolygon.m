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

#import <MapKit/MKMultiPolygon.h>
#import "MKMultiPointInternal.h"

@implementation MKMultiPolygon

- (instancetype)initWithPolygons:(NSArray<MKPolygon *> *)polygons
{
    if ((self = [super init]))
        _polygons = polygons != nil ? [polygons copy] : [[NSArray alloc] init];
    return self;
}

- (void)dealloc
{
    [_polygons release];
    [super dealloc];
}

- (NSArray<MKPolygon *> *)polygons
{
    return _polygons;
}

- (CLLocationCoordinate2D)coordinate
{
    DarlingMKBounds bounds = DarlingMKEmptyBounds();
    for (MKPolygon *polygon in _polygons)
        [polygon _extendBounds:&bounds];
    return DarlingMKBoundsCenter(bounds);
}

@end
