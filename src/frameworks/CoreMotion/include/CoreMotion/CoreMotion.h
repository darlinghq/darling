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

#ifndef _COREMOTION_H_
#define _COREMOTION_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, CMAuthorizationStatus) {
	CMAuthorizationStatusNotDetermined = 0,
	CMAuthorizationStatusRestricted,
	CMAuthorizationStatusDenied,
	CMAuthorizationStatusAuthorized,
};

typedef struct {
	double x;
	double y;
	double z;
} CMAcceleration;

typedef struct {
	double x;
	double y;
	double z;
} CMRotationRate;

FOUNDATION_EXPORT NSString * const CMErrorDomain;

@interface CMLogItem : NSObject <NSSecureCoding, NSCopying>
@property (readonly) NSTimeInterval timestamp;
@end

@interface CMAccelerometerData : CMLogItem
@property (readonly) CMAcceleration acceleration;
@end

@interface CMGyroData : CMLogItem
@property (readonly) CMRotationRate rotationRate;
@end

typedef struct {
	double x;
	double y;
	double z;
	double w;
} CMQuaternion;

typedef NS_OPTIONS(NSUInteger, CMAttitudeReferenceFrame) {
	CMAttitudeReferenceFrameXArbitraryZVertical = 1 << 0,
	CMAttitudeReferenceFrameXArbitraryCorrectedZVertical = 1 << 1,
	CMAttitudeReferenceFrameXMagneticNorthZVertical = 1 << 2,
	CMAttitudeReferenceFrameXTrueNorthZVertical = 1 << 3,
};

@interface CMAttitude : NSObject <NSCopying, NSSecureCoding>
@property (readonly) double roll;
@property (readonly) double pitch;
@property (readonly) double yaw;
@property (readonly) CMQuaternion quaternion;
@end

@interface CMDeviceMotion : CMLogItem
@property (readonly) CMAttitude *attitude;
@property (readonly) CMAcceleration gravity;
@property (readonly) CMAcceleration userAcceleration;
@property (readonly) CMRotationRate rotationRate;
@end

@interface CMAltitudeData : CMLogItem
@property (readonly) NSNumber *relativeAltitude;
@property (readonly) NSNumber *pressure;
@end

typedef void (^CMAccelerometerHandler)(CMAccelerometerData * _Nullable accelerometerData, NSError * _Nullable error);
typedef void (^CMGyroHandler)(CMGyroData * _Nullable gyroData, NSError * _Nullable error);
typedef void (^CMDeviceMotionHandler)(CMDeviceMotion * _Nullable motion, NSError * _Nullable error);
typedef void (^CMAltitudeHandler)(CMAltitudeData * _Nullable altitudeData, NSError * _Nullable error);

@interface CMMotionManager : NSObject
@property (assign) NSTimeInterval accelerometerUpdateInterval;
@property (readonly, getter=isAccelerometerAvailable) BOOL accelerometerAvailable;
@property (readonly, getter=isAccelerometerActive) BOOL accelerometerActive;
@property (readonly, nullable) CMAccelerometerData *accelerometerData;
@property (assign) NSTimeInterval gyroUpdateInterval;
@property (readonly, getter=isGyroAvailable) BOOL gyroAvailable;
@property (readonly, getter=isGyroActive) BOOL gyroActive;
@property (readonly, nullable) CMGyroData *gyroData;
@property (assign) NSTimeInterval deviceMotionUpdateInterval;
@property (readonly, getter=isDeviceMotionAvailable) BOOL deviceMotionAvailable;
@property (readonly, getter=isDeviceMotionActive) BOOL deviceMotionActive;
@property (readonly, nullable) CMDeviceMotion *deviceMotion;
@property (assign) BOOL showsDeviceMovementDisplay;
- (void)startAccelerometerUpdates;
- (void)startAccelerometerUpdatesToQueue:(NSOperationQueue *)queue withHandler:(CMAccelerometerHandler)handler;
- (void)stopAccelerometerUpdates;
- (void)startGyroUpdates;
- (void)startGyroUpdatesToQueue:(NSOperationQueue *)queue withHandler:(CMGyroHandler)handler;
- (void)stopGyroUpdates;
- (void)startDeviceMotionUpdates;
- (void)startDeviceMotionUpdatesToQueue:(NSOperationQueue *)queue withHandler:(CMDeviceMotionHandler)handler;
- (void)startDeviceMotionUpdatesUsingReferenceFrame:(CMAttitudeReferenceFrame)referenceFrame;
- (void)startDeviceMotionUpdatesUsingReferenceFrame:(CMAttitudeReferenceFrame)referenceFrame toQueue:(NSOperationQueue *)queue withHandler:(CMDeviceMotionHandler)handler NS_SWIFT_NAME(startDeviceMotionUpdates(using:to:withHandler:));
- (void)stopDeviceMotionUpdates;
@end

@interface CMAltimeter : NSObject
+ (BOOL)isRelativeAltitudeAvailable;
+ (BOOL)isAbsoluteAltitudeAvailable;
+ (CMAuthorizationStatus)authorizationStatus;
- (void)startRelativeAltitudeUpdatesToQueue:(NSOperationQueue *)queue withHandler:(CMAltitudeHandler)handler;
- (void)stopRelativeAltitudeUpdates;
@end

NS_ASSUME_NONNULL_END

#endif
