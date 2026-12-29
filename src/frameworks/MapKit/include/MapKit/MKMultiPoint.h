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

#ifndef _MKMultiPoint_H_
#define _MKMultiPoint_H_

#import <MapKit/MKGeoJSONObject.h>
#import <MapKit/MKShape.h>

NS_ASSUME_NONNULL_BEGIN

@interface MKMultiPoint : MKShape <MKGeoJSONObject>
{
@private
    CLLocationCoordinate2D *_coordinates;
    NSUInteger _pointCount;
    MKMapPoint *_points;
}

// The points on the map. They live as long as the object.
- (MKMapPoint *)points NS_RETURNS_INNER_POINTER;

@property (nonatomic, readonly) NSUInteger pointCount;

- (void)getCoordinates:(CLLocationCoordinate2D *)coords range:(NSRange)range;

@end

NS_ASSUME_NONNULL_END

#endif
