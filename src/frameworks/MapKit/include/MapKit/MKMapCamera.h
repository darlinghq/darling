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

#ifndef _MKMapCamera_H_
#define _MKMapCamera_H_

#import <Foundation/Foundation.h>
#import <MapKit/MKGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@interface MKMapCamera : NSObject <NSSecureCoding, NSCopying>
{
@private
    CLLocationCoordinate2D _centerCoordinate;
    CLLocationDirection _heading;
    CLLocationDistance _centerCoordinateDistance;
    CGFloat _pitch;
}

@property (nonatomic) CLLocationCoordinate2D centerCoordinate;
@property (nonatomic) CLLocationDistance centerCoordinateDistance;
@property (nonatomic) CLLocationDirection heading;
@property (nonatomic) CGFloat pitch;
// The height of the camera over the ground. Setting it changes the distance, and setting the pitch changes neither the
// distance nor the center.
@property (nonatomic) CLLocationDistance altitude;

+ (instancetype)camera;
+ (instancetype)cameraLookingAtCenterCoordinate:(CLLocationCoordinate2D)centerCoordinate
                              fromEyeCoordinate:(CLLocationCoordinate2D)eyeCoordinate
                                    eyeAltitude:(CLLocationDistance)eyeAltitude;
+ (instancetype)cameraLookingAtCenterCoordinate:(CLLocationCoordinate2D)centerCoordinate
                                   fromDistance:(CLLocationDistance)distance
                                          pitch:(CGFloat)pitch
                                        heading:(CLLocationDirection)heading;

@end

NS_ASSUME_NONNULL_END

#endif
