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

#import <CoreMotion/CoreMotion.h>
#import <CoreLocation/CLLocation.h>

// Private symbol from _LocationEssentials (re-exported by CoreLocation).
extern double CLLocationCoordinate2DGetDistanceFrom(const CLLocationCoordinate2D *from, const CLLocationCoordinate2D *to);

// A computer running Darling exposes no motion sensors or barometer, so every sensor reports itself unavailable.
// The documentation tells apps to check availability first; starting updates of an unavailable sensor never calls the
// handler, and the data properties stay nil.

NSString * const CMErrorDomain = @"CMErrorDomain";

@implementation CMLogItem

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [super init];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

@end

@implementation CMAccelerometerData
@end

@implementation CMGyroData
@end

@implementation CMDeviceMotion
@end

@implementation CMAltitudeData
@end

@implementation CMMotionManager

- (BOOL)isAccelerometerAvailable { return NO; }
- (BOOL)isAccelerometerActive { return NO; }
- (CMAccelerometerData *)accelerometerData { return nil; }
- (BOOL)isGyroAvailable { return NO; }
- (BOOL)isGyroActive { return NO; }
- (CMGyroData *)gyroData { return nil; }
- (BOOL)isDeviceMotionAvailable { return NO; }
- (BOOL)isDeviceMotionActive { return NO; }
- (CMDeviceMotion *)deviceMotion { return nil; }

- (void)startAccelerometerUpdates {}
- (void)startAccelerometerUpdatesToQueue:(NSOperationQueue *)queue withHandler:(CMAccelerometerHandler)handler {}
- (void)stopAccelerometerUpdates {}
- (void)startGyroUpdates {}
- (void)startGyroUpdatesToQueue:(NSOperationQueue *)queue withHandler:(CMGyroHandler)handler {}
- (void)stopGyroUpdates {}
- (void)startDeviceMotionUpdates {}
- (void)startDeviceMotionUpdatesToQueue:(NSOperationQueue *)queue withHandler:(CMDeviceMotionHandler)handler {}
- (void)stopDeviceMotionUpdates {}

@end

@implementation CMAltimeter

+ (BOOL)isRelativeAltitudeAvailable { return NO; }
+ (BOOL)isAbsoluteAltitudeAvailable { return NO; }

// The altimeter needs no authorization when there is none to use; GUESS: "restricted", the status for a service the
// app cannot use, is the most conservative answer.
+ (CMAuthorizationStatus)authorizationStatus { return CMAuthorizationStatusRestricted; }

- (void)startRelativeAltitudeUpdatesToQueue:(NSOperationQueue *)queue withHandler:(CMAltitudeHandler)handler {}
- (void)stopRelativeAltitudeUpdates {}

@end

// Private coordinate distance helper exported from CoreMotion; forwards to CoreLocation's
// _LocationEssentials Vincenty implementation so both frameworks return identical distances.
double CLClientGetDistanceCoordinates(CLLocationCoordinate2D from, CLLocationCoordinate2D to)
{
	return CLLocationCoordinate2DGetDistanceFrom(&from, &to);
}
