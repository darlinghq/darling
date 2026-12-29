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

#pragma once

#import <UIKit/UIKitDefines.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

typedef double UIAccelerationValue;

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@class UIAccelerometer, UIAcceleration;

@protocol UIAccelerometerDelegate <NSObject>
@optional
- (void)accelerometer:(UIAccelerometer *)accelerometer didAccelerate:(UIAcceleration *)acceleration;
@end

@interface UIAcceleration : NSObject
@property (nonatomic, readonly) NSTimeInterval timestamp;
@property (nonatomic, readonly) UIAccelerationValue x;
@property (nonatomic, readonly) UIAccelerationValue y;
@property (nonatomic, readonly) UIAccelerationValue z;
@end

@interface UIAccelerometer : NSObject
+ (UIAccelerometer *)sharedAccelerometer;
@property (nonatomic) NSTimeInterval updateInterval;
@property (nullable, nonatomic, weak) id<UIAccelerometerDelegate> delegate;
@end

NS_ASSUME_NONNULL_END
