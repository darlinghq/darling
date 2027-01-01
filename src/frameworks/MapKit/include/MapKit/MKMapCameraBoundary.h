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

#ifndef _MKMapCameraBoundary_H_
#define _MKMapCameraBoundary_H_

#import <Foundation/Foundation.h>
#import <MapKit/MKGeometry.h>

NS_ASSUME_NONNULL_BEGIN

// The area that the center of the map stays in.
API_AVAILABLE(ios(13.0), macos(10.15), tvos(13.0))
NS_SWIFT_NAME(MKMapView.CameraBoundary)
@interface MKMapCameraBoundary : NSObject <NSSecureCoding, NSCopying>
{
@private
    MKMapRect _mapRect;
}

- (nullable instancetype)initWithMapRect:(MKMapRect)mapRect NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoordinateRegion:(MKCoordinateRegion)region;
- (nullable instancetype)initWithCoder:(NSCoder *)coder;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@property (nonatomic, readonly) MKMapRect mapRect;
@property (nonatomic, readonly) MKCoordinateRegion region;

@end

NS_ASSUME_NONNULL_END

#endif
