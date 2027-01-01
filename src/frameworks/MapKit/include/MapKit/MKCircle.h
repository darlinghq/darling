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

#ifndef _MKCircle_H_
#define _MKCircle_H_

#import <MapKit/MKOverlay.h>
#import <MapKit/MKShape.h>

NS_ASSUME_NONNULL_BEGIN

@interface MKCircle : MKShape <MKOverlay>
{
@private
    CLLocationCoordinate2D _coordinate;
    CLLocationDistance _radius;
    MKMapRect _boundingMapRect;
}

+ (instancetype)circleWithCenterCoordinate:(CLLocationCoordinate2D)coord radius:(CLLocationDistance)radius;
// The circle around the middle of the rectangle that is as wide as its longer side.
+ (instancetype)circleWithMapRect:(MKMapRect)mapRect;

@property (nonatomic, readonly) CLLocationCoordinate2D coordinate;
@property (nonatomic, readonly) CLLocationDistance radius;
@property (nonatomic, readonly) MKMapRect boundingMapRect;

@end

NS_ASSUME_NONNULL_END

#endif
