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

#ifndef _MKLocalPointsOfInterestRequest_H_
#define _MKLocalPointsOfInterestRequest_H_

#import <Foundation/Foundation.h>
#import <CoreLocation/CoreLocation.h>
#import <MapKit/MKGeometry.h>

@class MKPointOfInterestFilter;

NS_ASSUME_NONNULL_BEGIN

// The largest radius the documentation allows, in meters.
FOUNDATION_EXPORT const CLLocationDistance MKPointsOfInterestRequestMaxRadius;

@interface MKLocalPointsOfInterestRequest : NSObject <NSCopying>
{
@private
    CLLocationCoordinate2D _coordinate;
    CLLocationDistance _radius;
    MKCoordinateRegion _region;
    MKPointOfInterestFilter *_pointOfInterestFilter;
}

- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithCenterCoordinate:(CLLocationCoordinate2D)coordinate radius:(CLLocationDistance)radius;
- (instancetype)initWithCoordinateRegion:(MKCoordinateRegion)region;

@property (nonatomic, readonly) CLLocationCoordinate2D coordinate;
@property (nonatomic, readonly) CLLocationDistance radius;
@property (nonatomic, readonly) MKCoordinateRegion region;
@property (nonatomic, copy, nullable) MKPointOfInterestFilter *pointOfInterestFilter;

@end

NS_ASSUME_NONNULL_END

#endif
