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

#ifndef _MKMultiPointInternal_H_
#define _MKMultiPointInternal_H_

#import <CoreLocation/CoreLocation.h>
#import <MapKit/MKMultiPoint.h>
#include <math.h>

// The latitude and longitude extent of a set of coordinates.
typedef struct
{
    CLLocationDegrees minLatitude, maxLatitude, minLongitude, maxLongitude;
} DarlingMKBounds;

static inline DarlingMKBounds DarlingMKEmptyBounds(void)
{
    DarlingMKBounds bounds = { INFINITY, -INFINITY, INFINITY, -INFINITY };
    return bounds;
}

// GUESS: the coordinate of a shape is the middle of its latitude and longitude extent. Apple documents an
// approximate center, typically that of the bounding map rectangle, which is not implemented yet. A shape
// crossing the antimeridian gets a center on the far side of the globe.
static inline CLLocationCoordinate2D DarlingMKBoundsCenter(DarlingMKBounds bounds)
{
    // GUESS for a shape without points.
    if (bounds.minLatitude > bounds.maxLatitude)
        return kCLLocationCoordinate2DInvalid;
    return CLLocationCoordinate2DMake(bounds.minLatitude / 2.0 + bounds.maxLatitude / 2.0,
                                      bounds.minLongitude / 2.0 + bounds.maxLongitude / 2.0);
}

@interface MKMultiPoint (DarlingInternal)
- (instancetype)_initWithCoordinates:(const CLLocationCoordinate2D *)coords count:(NSUInteger)count;
- (void)_extendBounds:(DarlingMKBounds *)bounds;
@end

#endif
