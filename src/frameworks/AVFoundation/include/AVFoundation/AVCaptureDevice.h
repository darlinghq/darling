/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#include <Foundation/Foundation.h>
#import <CoreMedia/CMTime.h>
#import <AVFoundation/AVMediaFormat.h>
#import <AVFoundation/AVCaptureDeviceFormat.h>

typedef NS_ENUM(NSInteger, AVAuthorizationStatus) {
	AVAuthorizationStatusNotDetermined = 0,
	AVAuthorizationStatusRestricted = 1,
	AVAuthorizationStatusDenied = 2,
	AVAuthorizationStatusAuthorized = 3,
};

typedef NS_ENUM(NSInteger, AVCaptureMicrophoneMode) {
	AVCaptureMicrophoneModeStandard = 0,
	AVCaptureMicrophoneModeWideSpectrum = 1,
	AVCaptureMicrophoneModeVoiceIsolation = 2,
};

typedef NS_ENUM(NSInteger, AVCaptureSystemUserInterface) {
	AVCaptureSystemUserInterfaceVideoEffects = 1,
	AVCaptureSystemUserInterfaceMicrophoneModes = 2,
};

extern NSString *const AVCaptureDeviceTypeBuiltInWideAngleCamera;
extern NSString *const AVCaptureDeviceTypeBuiltInTelephotoCamera;
extern NSString *const AVCaptureDeviceTypeBuiltInUltraWideCamera;
extern NSString *const AVCaptureDeviceTypeBuiltInDualCamera;
extern NSString *const AVCaptureDeviceTypeBuiltInDualWideCamera;
extern NSString *const AVCaptureDeviceTypeBuiltInTripleCamera;
extern NSString *const AVCaptureDeviceTypeBuiltInTrueDepthCamera;
extern NSString *const AVCaptureDeviceTypeBuiltInLiDARDepthCamera;
extern NSString *const AVCaptureDeviceTypeBuiltInMicrophone;
extern NSString *const AVCaptureDeviceTypeMicrophone;
extern NSString *const AVCaptureDeviceTypeExternalUnknown;
extern NSString *const AVCaptureDeviceTypeExternal;
extern NSString *const AVCaptureDeviceTypeContinuityCamera;
extern NSString *const AVCaptureDeviceTypeDeskViewCamera;

typedef NSString *AVCaptureDeviceType;

typedef NSString * AVCaptureReactionType;
typedef NSString * AVCaptureSceneMonitoringStatus;
typedef NSString * AVSpatialCaptureDiscomfortReason;

extern AVCaptureReactionType const AVCaptureReactionTypeBalloons API_AVAILABLE(macos(14.0));
extern AVCaptureReactionType const AVCaptureReactionTypeConfetti API_AVAILABLE(macos(14.0));
extern AVCaptureReactionType const AVCaptureReactionTypeFireworks API_AVAILABLE(macos(14.0));
extern AVCaptureReactionType const AVCaptureReactionTypeHeart API_AVAILABLE(macos(14.0));
extern AVCaptureReactionType const AVCaptureReactionTypeLasers API_AVAILABLE(macos(14.0));
extern AVCaptureReactionType const AVCaptureReactionTypeRain API_AVAILABLE(macos(14.0));
extern AVCaptureReactionType const AVCaptureReactionTypeThumbsDown API_AVAILABLE(macos(14.0));
extern AVCaptureReactionType const AVCaptureReactionTypeThumbsUp API_AVAILABLE(macos(14.0));
extern AVCaptureSceneMonitoringStatus const AVCaptureSceneMonitoringStatusNotEnoughLight API_AVAILABLE(macos(26.0));
extern AVSpatialCaptureDiscomfortReason const AVSpatialCaptureDiscomfortReasonNotEnoughLight API_AVAILABLE(macos(15.0));
extern AVSpatialCaptureDiscomfortReason const AVSpatialCaptureDiscomfortReasonSubjectTooClose API_AVAILABLE(macos(15.0));

extern NSString *const AVCaptureDeviceSubjectAreaDidChangeNotification;
// Passed for the ISO of a custom exposure to keep the current ISO.
extern const float AVCaptureISOCurrent;

typedef NS_ENUM(NSInteger, AVCaptureFlashMode) {
	AVCaptureFlashModeOff = 0,
	AVCaptureFlashModeOn = 1,
	AVCaptureFlashModeAuto = 2,
} NS_SWIFT_NAME(AVCaptureDevice.FlashMode);

typedef NS_ENUM(NSInteger, AVCaptureColorSpace) {
	AVCaptureColorSpace_sRGB = 0,
	AVCaptureColorSpace_P3_D65 = 1,
	AVCaptureColorSpace_HLG_BT2020 = 2,
	AVCaptureColorSpace_AppleLog = 3,
};

typedef NS_ENUM(NSInteger, AVCaptureDevicePosition) {
	AVCaptureDevicePositionUnspecified = 0,
	AVCaptureDevicePositionBack = 1,
	AVCaptureDevicePositionFront = 2,
};

@class AVCaptureSystemPressureState;

@interface AVCaptureDevice : NSObject

+ (NSArray*)devices;
+ (NSArray*)devicesWithMediaType:(AVMediaType)mediaType;
+ (AVCaptureDevice*)defaultDeviceWithMediaType:(AVMediaType)mediaType;
+ (nullable AVCaptureDevice *)deviceWithUniqueID:(NSString * _Nonnull)deviceUniqueID;
+ (nullable AVCaptureDevice *)defaultDeviceWithDeviceType:(AVCaptureDeviceType _Nonnull)deviceType
	mediaType:(nullable AVMediaType)mediaType position:(AVCaptureDevicePosition)position API_AVAILABLE(macos(10.15));

+ (AVAuthorizationStatus)authorizationStatusForMediaType:(AVMediaType)mediaType;
+ (void)requestAccessForMediaType:(AVMediaType)mediaType completionHandler:(void (^)(BOOL granted))handler;

@property(class, readonly) AVCaptureMicrophoneMode preferredMicrophoneMode;
@property(class, readonly) AVCaptureMicrophoneMode activeMicrophoneMode;
+ (void)showSystemUserInterface:(AVCaptureSystemUserInterface)systemUserInterface;

@property(class, readonly) AVCaptureDevice *systemPreferredCamera;
@property(class, retain, readwrite) AVCaptureDevice *userPreferredCamera;

@property(nonatomic, readonly) NSString *uniqueID;
@property(nonatomic, readonly) NSString *modelID;
@property(nonatomic, readonly) AVCaptureDeviceType deviceType;
@property(nonatomic, readonly) NSString *localizedName;
@property(nonatomic, readonly, getter=isInUseByAnotherApplication) BOOL inUseByAnotherApplication;
@property(nonatomic, readonly) NSArray<AVCaptureDeviceFormat *> *formats;
@property(nonatomic, retain) AVCaptureDeviceFormat *activeFormat;
// The shortest and the longest time between two pictures. kCMTimeInvalid sets the default of the active format; so does
// a change of that format. A duration outside of the format's frame rate ranges raises NSInvalidArgumentException.
@property(nonatomic) CMTime activeVideoMinFrameDuration;
@property(nonatomic) CMTime activeVideoMaxFrameDuration API_AVAILABLE(macos(10.9));

@property(nonatomic, readonly) AVCaptureDevicePosition position API_AVAILABLE(macos(10.15));
@property(nonatomic, readonly, getter=isConnected) BOOL connected;
@property(nonatomic, readonly) NSString * _Nonnull manufacturer;
@property(nonatomic, readonly) int32_t transportType;

- (BOOL)lockForConfiguration:(NSError * _Nullable * _Nullable)outError;
- (void)unlockForConfiguration;
- (BOOL)hasMediaType:(AVMediaType)mediaType;
@property(nonatomic, readonly) AVCaptureSystemPressureState *systemPressureState;

@end

API_AVAILABLE(macos(10.15))
@interface AVCaptureDeviceDiscoverySession : NSObject

+ (instancetype _Nonnull)discoverySessionWithDeviceTypes:(NSArray<AVCaptureDeviceType> * _Nonnull)deviceTypes
	mediaType:(nullable AVMediaType)mediaType position:(AVCaptureDevicePosition)position;
@property(nonatomic, readonly) NSArray<AVCaptureDevice *> * _Nonnull devices;

@end
