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

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *AVCaptureSystemPressureLevel NS_TYPED_ENUM;

extern AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelNominal;
extern AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelFair;
extern AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelSerious;
extern AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelCritical;
extern AVCaptureSystemPressureLevel const AVCaptureSystemPressureLevelShutdown;

typedef NS_OPTIONS(NSUInteger, AVCaptureSystemPressureFactors) {
	AVCaptureSystemPressureFactorNone = 0,
	AVCaptureSystemPressureFactorSystemTemperature = 1 << 0,
	AVCaptureSystemPressureFactorPeakPower = 1 << 1,
	AVCaptureSystemPressureFactorDepthModuleTemperature = 1 << 2,
} NS_SWIFT_NAME(AVCaptureDevice.SystemPressureState.Factors);

// The pressure the system is under. Darling measures none, so the level is always nominal.
NS_SWIFT_NAME(AVCaptureDevice.SystemPressureState)
@interface AVCaptureSystemPressureState : NSObject

@property (atomic, readonly) AVCaptureSystemPressureLevel level;
@property (atomic, readonly) AVCaptureSystemPressureFactors factors;

@end

NS_ASSUME_NONNULL_END
