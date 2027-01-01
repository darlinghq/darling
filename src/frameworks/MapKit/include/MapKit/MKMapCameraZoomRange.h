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

#ifndef _MKMapCameraZoomRange_H_
#define _MKMapCameraZoomRange_H_

#import <Foundation/Foundation.h>
#import <CoreLocation/CLLocation.h>

NS_ASSUME_NONNULL_BEGIN

// Stands for a limit that is not set.
FOUNDATION_EXPORT const CLLocationDistance MKMapCameraZoomDefault API_AVAILABLE(ios(13.0), macos(10.15), tvos(13.0));

API_AVAILABLE(ios(13.0), macos(10.15), tvos(13.0))
NS_SWIFT_NAME(MKMapView.CameraZoomRange)
@interface MKMapCameraZoomRange : NSObject <NSSecureCoding, NSCopying>
{
@private
    CLLocationDistance _minCenterCoordinateDistance;
    CLLocationDistance _maxCenterCoordinateDistance;
}

- (nullable instancetype)initWithMinCenterCoordinateDistance:(CLLocationDistance)minDistance
                                maxCenterCoordinateDistance:(CLLocationDistance)maxDistance NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithMinCenterCoordinateDistance:(CLLocationDistance)minDistance;
- (nullable instancetype)initWithMaxCenterCoordinateDistance:(CLLocationDistance)maxDistance;
- (nullable instancetype)initWithCoder:(NSCoder *)coder;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@property (nonatomic, readonly) CLLocationDistance minCenterCoordinateDistance;
@property (nonatomic, readonly) CLLocationDistance maxCenterCoordinateDistance;

@end

NS_ASSUME_NONNULL_END

#endif
