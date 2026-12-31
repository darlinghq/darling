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

#import <AVFoundation/AVCaptureDevice.h>
#import <AVFoundation/AVCaptureSystemPressure.h>
#import <AVFoundation/AVError.h>
#import "DarlingCaptureGraph.h"
#import "camera/DarlingCameraBackend.h"
#import "audio/DarlingAudioCapture.h"
#include <dispatch/dispatch.h>
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>
#include <pthread.h>
#include <stdatomic.h>

// The values of these constants are those of macOS 27.3.
AVCaptureDeviceType const AVCaptureDeviceTypeBuiltInDuoCamera = @"AVCaptureDeviceTypeBuiltInDualCamera";

const float AVCaptureMaxAvailableTorchLevel = 0x1.fffffep+127f;
const float AVCaptureLensPositionCurrent = 0x1.fffffep+127f;
const float AVCaptureExposureTargetBiasCurrent = 0x1.fffffep+127f;
const CMTime AVCaptureExposureDurationCurrent = {0, 0, 0, 0};
const AVCaptureWhiteBalanceGains AVCaptureWhiteBalanceGainsCurrent = {0, 0, 0};

AVCaptureWhiteBalanceTemperatureAndTintValues const AVCaptureWhiteBalanceTemperatureAndTintValuesTungsten = {3200, 0};
AVCaptureWhiteBalanceTemperatureAndTintValues const AVCaptureWhiteBalanceTemperatureAndTintValuesFluorescent = {4000, 0};
AVCaptureWhiteBalanceTemperatureAndTintValues const AVCaptureWhiteBalanceTemperatureAndTintValuesDaylight = {5500, 0};
AVCaptureWhiteBalanceTemperatureAndTintValues const AVCaptureWhiteBalanceTemperatureAndTintValuesCloudy = {6500, 0};
AVCaptureWhiteBalanceTemperatureAndTintValues const AVCaptureWhiteBalanceTemperatureAndTintValuesShadow = {7500, 0};

AVCaptureAspectRatio const AVCaptureAspectRatio1x1 = @"AVCaptureAspectRatio1x1";
AVCaptureAspectRatio const AVCaptureAspectRatio16x9 = @"AVCaptureAspectRatio16x9";
AVCaptureAspectRatio const AVCaptureAspectRatio9x16 = @"AVCaptureAspectRatio9x16";
AVCaptureAspectRatio const AVCaptureAspectRatio4x3 = @"AVCaptureAspectRatio4x3";
AVCaptureAspectRatio const AVCaptureAspectRatio3x4 = @"AVCaptureAspectRatio3x4";

static atomic_int g_videoAuthorizationStatus = AVAuthorizationStatusNotDetermined;
static pthread_mutex_t g_preferredCameraLock = PTHREAD_MUTEX_INITIALIZER;
static AVCaptureDevice *g_userPreferredCamera = nil;
static dispatch_queue_t videoAuthorizationQueue(void)
{
	static dispatch_queue_t queue;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		queue = dispatch_queue_create("org.darlinghq.avfoundation.camera.authorization", DISPATCH_QUEUE_SERIAL);
	});
	return queue;
}

__attribute__((visibility("hidden")))
@interface DarlingDeviceConfiguration : NSObject
{
@public
	// How often the device is locked. The lock belongs to the device, not to a thread: a program may lock on one
	// thread and configure or unlock on another.
	NSUInteger locks;
	BOOL observesSubjectArea;
	BOOL automaticallyEnablesLowLightBoost;
	BOOL adjustsHDRManually;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingDeviceConfiguration);

@implementation DarlingDeviceConfiguration
@end

static char chosenFormatKey, minFrameDurationKey, maxFrameDurationKey;
static char configurationLockKey, discoveryTypesKey, discoveryMediaKey, discoveryPositionKey;

static DarlingDeviceConfiguration *deviceConfiguration(AVCaptureDevice *device)
{
	@synchronized (device)
	{
		DarlingDeviceConfiguration *configuration = objc_getAssociatedObject(device, &configurationLockKey);
		if (!configuration)
		{
			configuration = [[[DarlingDeviceConfiguration alloc] init] autorelease];
			objc_setAssociatedObject(device, &configurationLockKey, configuration, OBJC_ASSOCIATION_RETAIN);
		}
		return configuration;
	}
}

static void requireConfigurationLock(AVCaptureDevice *device)
{
	@synchronized (device)
	{
		if (!deviceConfiguration(device)->locks)
			[NSException raise: NSGenericException format: @"The device must be locked for configuration"];
	}
}

static AVCaptureCenterStageControlMode centerStageMode = AVCaptureCenterStageControlModeUser;
static BOOL centerStageEnabled = NO;

static BOOL microphoneType(AVCaptureDeviceType type)
{
	return [type isEqualToString: AVCaptureDeviceTypeMicrophone] ||
		[type isEqualToString: AVCaptureDeviceTypeBuiltInMicrophone];
}

static BOOL matchesPosition(AVCaptureDevice *device, AVCaptureDevicePosition position)
{
	return position == AVCaptureDevicePositionUnspecified || [device position] == position;
}

@implementation AVCaptureDeviceDiscoverySession

+ (instancetype)discoverySessionWithDeviceTypes:(NSArray *)deviceTypes
	mediaType:(AVMediaType)mediaType position:(AVCaptureDevicePosition)position
{
	AVCaptureDeviceDiscoverySession *session = [[[self alloc] init] autorelease];
	objc_setAssociatedObject(session, &discoveryTypesKey, deviceTypes, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(session, &discoveryMediaKey, mediaType, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(session, &discoveryPositionKey, [NSNumber numberWithInteger: position], OBJC_ASSOCIATION_RETAIN);
	return session;
}

- (NSArray *)devices
{
	NSArray *types = objc_getAssociatedObject(self, &discoveryTypesKey);
	AVMediaType media = objc_getAssociatedObject(self, &discoveryMediaKey);
	AVCaptureDevicePosition position = [objc_getAssociatedObject(self, &discoveryPositionKey) integerValue];
	NSMutableOrderedSet *result = [NSMutableOrderedSet orderedSet];
	for (AVCaptureDeviceType type in types)
	{
		BOOL audio = microphoneType(type);
		AVMediaType deviceMedia = audio ? AVMediaTypeAudio : AVMediaTypeVideo;
		if (media && ![media isEqualToString: deviceMedia])
			continue;
		if (audio && position != AVCaptureDevicePositionUnspecified)
			continue;
		for (AVCaptureDevice *device in [AVCaptureDevice devicesWithMediaType: deviceMedia])
			if ((audio || [[device deviceType] isEqualToString: type]) && matchesPosition(device, position))
				[result addObject: device];
	}
	return [result array];
}

@end

@implementation AVCaptureDevice

- (AVCaptureSystemPressureState *)systemPressureState
{
	return [[[AVCaptureSystemPressureState alloc] init] autorelease];
}

+ (NSArray*)devices
{
	return [[AVCaptureDevice darling_cameraDevices] arrayByAddingObjectsFromArray: DarlingAudioDevices()];
}

+ (NSArray*)devicesWithMediaType:(AVMediaType)mediaType
{
	if ([mediaType isEqualToString: AVMediaTypeAudio])
		return DarlingAudioDevices();
	if ([mediaType isEqualToString: AVMediaTypeVideo])
		return [AVCaptureDevice darling_cameraDevices];
	return [NSArray array];
}

+ (AVCaptureDevice*)defaultDeviceWithMediaType:(AVMediaType)mediaType
{
	if ([mediaType isEqualToString: AVMediaTypeAudio])
		return DarlingAudioDefaultDevice();
	return [mediaType isEqualToString: AVMediaTypeVideo] ? [AVCaptureDevice darling_cameraDevice] : nil;
}

+ (AVCaptureDevice *)deviceWithUniqueID:(NSString *)uniqueID
{
	if (!uniqueID)
		return nil;
	for (AVCaptureDevice *device in [self darling_cameraDevices])
		if ([[device uniqueID] isEqualToString: uniqueID])
			return device;
	for (AVCaptureDevice *device in DarlingAudioDevices())
		if ([[device uniqueID] isEqualToString: uniqueID])
			return device;
	return nil;
}

+ (AVCaptureDevice *)defaultDeviceWithDeviceType:(AVCaptureDeviceType)deviceType
	mediaType:(AVMediaType)mediaType position:(AVCaptureDevicePosition)position
{
	if (!deviceType)
		return nil;
	if (microphoneType(deviceType))
		return (!mediaType || [mediaType isEqualToString: AVMediaTypeAudio]) &&
			position == AVCaptureDevicePositionUnspecified ? DarlingAudioDefaultDevice() : nil;
	return [[[AVCaptureDeviceDiscoverySession discoverySessionWithDeviceTypes: [NSArray arrayWithObject: deviceType]
		mediaType: mediaType position: position] devices] firstObject];
}

+ (AVAuthorizationStatus)authorizationStatusForMediaType:(AVMediaType)mediaType
{
	if (![mediaType isEqualToString: AVMediaTypeAudio] && ![mediaType isEqualToString: AVMediaTypeVideo])
	{
		[NSException raise: NSInvalidArgumentException
			format: @"Media type must be AVMediaTypeVideo or AVMediaTypeAudio, not %@", mediaType];
	}

	if ([mediaType isEqualToString: AVMediaTypeVideo])
	{
		if (!DarlingCameraBackendCameraPresent())
			return AVAuthorizationStatusRestricted;
		return (AVAuthorizationStatus) atomic_load(&g_videoAuthorizationStatus);
	}

	if (!DarlingAudioHasDefaultInput())
		return AVAuthorizationStatusRestricted;

	return AVAuthorizationStatusAuthorized;
}

+ (void)requestAccessForMediaType:(AVMediaType)mediaType completionHandler:(void (^)(BOOL granted))handler
{
	if (![mediaType isEqualToString: AVMediaTypeAudio] && ![mediaType isEqualToString: AVMediaTypeVideo])
	{
		[NSException raise: NSInvalidArgumentException
			format: @"Media type must be AVMediaTypeVideo or AVMediaTypeAudio, not %@", mediaType];
	}

	void (^copiedHandler)(BOOL) = [handler copy];
	if (!copiedHandler)
		return;

	if ([mediaType isEqualToString: AVMediaTypeAudio])
	{
		const BOOL granted = [self authorizationStatusForMediaType: mediaType] == AVAuthorizationStatusAuthorized;
		dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
			copiedHandler(granted);
			[copiedHandler release];
		});
		return;
	}

	dispatch_async(videoAuthorizationQueue(), ^{
		BOOL granted = NO;
		const AVAuthorizationStatus status = (AVAuthorizationStatus) atomic_load(&g_videoAuthorizationStatus);
		if (status == AVAuthorizationStatusAuthorized || status == AVAuthorizationStatusDenied)
		{
			granted = status == AVAuthorizationStatusAuthorized;
		}
		else if (!DarlingCameraBackendCameraPresent())
		{
			atomic_store(&g_videoAuthorizationStatus, AVAuthorizationStatusRestricted);
			granted = NO;
		}
		else
		{
			const int result = DarlingCameraBackendRequestAccess();
			if (result == DARLING_CAMERA_RESULT_OK)
			{
				atomic_store(&g_videoAuthorizationStatus, AVAuthorizationStatusAuthorized);
				granted = YES;
			}
			else if (result == DARLING_CAMERA_RESULT_DENIED)
			{
				atomic_store(&g_videoAuthorizationStatus, AVAuthorizationStatusDenied);
				granted = NO;
			}
			else
			{
				granted = NO;
			}
		}

		dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
			copiedHandler(granted);
			[copiedHandler release];
		});
	});
}

+ (AVCaptureMicrophoneMode)preferredMicrophoneMode
{
	return AVCaptureMicrophoneModeStandard;
}

+ (AVCaptureMicrophoneMode)activeMicrophoneMode
{
	return AVCaptureMicrophoneModeStandard;
}

+ (void)showSystemUserInterface:(AVCaptureSystemUserInterface)systemUserInterface
{
	(void) systemUserInterface;
}

+ (AVCaptureDevice *)userPreferredCamera
{
	pthread_mutex_lock(&g_preferredCameraLock);
	AVCaptureDevice *camera = [g_userPreferredCamera retain];
	pthread_mutex_unlock(&g_preferredCameraLock);
	return [camera autorelease];
}

+ (void)setUserPreferredCamera:(AVCaptureDevice *)userPreferredCamera
{
	// Per Apple docs, setting userPreferredCamera to nil has no effect.
	if (userPreferredCamera == nil)
		return;

	AVCaptureDevice *incoming = [userPreferredCamera retain];
	pthread_mutex_lock(&g_preferredCameraLock);
	AVCaptureDevice *expected = g_userPreferredCamera;
	pthread_mutex_unlock(&g_preferredCameraLock);
	if (expected == incoming) {
		[incoming release];
		return;
	}

	[self willChangeValueForKey: @"userPreferredCamera"];
	[self willChangeValueForKey: @"systemPreferredCamera"];
	pthread_mutex_lock(&g_preferredCameraLock);
	AVCaptureDevice *toRelease = nil;
	if (g_userPreferredCamera == expected) {
		toRelease = g_userPreferredCamera;
		g_userPreferredCamera = incoming;
	} else {
		toRelease = incoming;
	}
	pthread_mutex_unlock(&g_preferredCameraLock);
	[self didChangeValueForKey: @"systemPreferredCamera"];
	[self didChangeValueForKey: @"userPreferredCamera"];
	[toRelease release];
}

+ (AVCaptureDevice *)systemPreferredCamera
{
	return [self userPreferredCamera] ?: [self darling_cameraDevice];
}

- (NSString *)uniqueID
{
	return objc_getAssociatedObject(self, &kDarlingCaptureUniqueIDKey);
}

- (NSString *)modelID
{
	if (DarlingAudioIsDevice(self))
	{
		// GUESS: use the stable device UID when the driver has no model UID.
		return DarlingAudioDeviceModel(self) ?: [self uniqueID];
	}
	return [self uniqueID] ?: [self localizedName] ?: @"";
}

- (AVCaptureDeviceType)deviceType
{
	return objc_getAssociatedObject(self, &kDarlingCaptureDeviceTypeKey);
}

- (NSString *)localizedName
{
	return objc_getAssociatedObject(self, &kDarlingCaptureNameKey);
}

- (NSString *)manufacturer
{
	return DarlingAudioIsDevice(self) ? DarlingAudioDeviceManufacturer(self) ?: @"" : @"";
}

- (int32_t)transportType
{
	return DarlingAudioIsDevice(self) ? DarlingAudioDeviceTransport(self) : 0;
}

- (AVCaptureDevicePosition)position
{
	return AVCaptureDevicePositionUnspecified;
}

- (BOOL)isConnected
{
	return DarlingAudioIsDevice(self) ? DarlingAudioDeviceConnected(self) : [self uniqueID] != nil;
}

- (BOOL)lockForConfiguration:(NSError **)error
{
	if (![self isConnected])
	{
		if (error)
			*error = [NSError errorWithDomain: AVFoundationErrorDomain code: AVErrorDeviceNotConnected userInfo: nil];
		return NO;
	}

	@synchronized (self)
	{
		++deviceConfiguration(self)->locks;
	}
	return YES;
}

- (void)unlockForConfiguration
{
	@synchronized (self)
	{
		DarlingDeviceConfiguration *configuration = deviceConfiguration(self);
		if (configuration->locks)
			--configuration->locks;
	}
}

- (BOOL)isInUseByAnotherApplication
{
	return NO;
}

- (NSArray<AVCaptureDeviceFormat *> *)formats
{
	return objc_getAssociatedObject(self, &kDarlingCaptureFormatsKey) ?: [NSArray array];
}

- (AVCaptureDeviceFormat *)activeFormat
{
	return objc_getAssociatedObject(self, &kDarlingCaptureActiveFormatKey)
		?: [[self formats] firstObject];
}

- (void)setActiveFormat:(AVCaptureDeviceFormat *)format
{
	requireConfigurationLock(self);
	[self darling_chooseFormat: format];
}

- (void)darling_chooseFormat:(AVCaptureDeviceFormat *)format
{
	// A microphone has only its current native format.
	if (DarlingAudioIsDevice(self) || ![[self formats] containsObject: format])
		return;
	[self darling_activateFormat: format];
	objc_setAssociatedObject(self, &chosenFormatKey, @YES, OBJC_ASSOCIATION_RETAIN);
}

- (BOOL)darling_hasChosenFormat
{
	return objc_getAssociatedObject(self, &chosenFormatKey) != nil;
}

- (void)darling_forgetChosenFormat
{
	objc_setAssociatedObject(self, &chosenFormatKey, nil, OBJC_ASSOCIATION_RETAIN);
}

- (void)darling_activateFormat:(AVCaptureDeviceFormat *)format
{
	if (format != [self activeFormat])
	{
		objc_setAssociatedObject(self, &kDarlingCaptureActiveFormatKey, format,
			OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(self, &minFrameDurationKey, nil, OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(self, &maxFrameDurationKey, nil, OBJC_ASSOCIATION_RETAIN);
	}
}

static void setFrameDuration(AVCaptureDevice *device, const void *key, CMTime duration)
{
	NSValue *value = nil;
	if (CMTIME_IS_VALID(duration))
	{
		BOOL supported = NO;
		for (AVFrameRateRange *range in [[device activeFormat] videoSupportedFrameRateRanges])
			if (CMTimeCompare(duration, [range minFrameDuration]) >= 0 && CMTimeCompare(duration, [range maxFrameDuration]) <= 0)
				supported = YES;
		if (!supported)
			[NSException raise: NSInvalidArgumentException format: @"The active format doesn't support a frame duration of %lld/%d s",
				(long long) duration.value, (int) duration.timescale];
		value = [NSValue valueWithBytes: &duration objCType: @encode(CMTime)];
	}
	objc_setAssociatedObject(device, key, value, OBJC_ASSOCIATION_RETAIN);
}

- (CMTime)activeVideoMinFrameDuration
{
	NSValue *value = objc_getAssociatedObject(self, &minFrameDurationKey);
	AVFrameRateRange *range = [[[self activeFormat] videoSupportedFrameRateRanges] firstObject];
	CMTime duration = range ? [range minFrameDuration] : kCMTimeInvalid;
	if (value)
		[value getValue: &duration];
	return duration;
}

- (void)setActiveVideoMinFrameDuration:(CMTime)duration
{
	requireConfigurationLock(self);
	setFrameDuration(self, &minFrameDurationKey, duration);
}

- (CMTime)activeVideoMaxFrameDuration
{
	NSValue *value = objc_getAssociatedObject(self, &maxFrameDurationKey);
	AVFrameRateRange *range = [[[self activeFormat] videoSupportedFrameRateRanges] firstObject];
	CMTime duration = range ? [range maxFrameDuration] : kCMTimeInvalid;
	if (value)
		[value getValue: &duration];
	return duration;
}

// Kept only: a camera of the host can't be told to deliver at least so many pictures.
- (void)setActiveVideoMaxFrameDuration:(CMTime)duration
{
	requireConfigurationLock(self);
	setFrameDuration(self, &maxFrameDurationKey, duration);
}

- (BOOL)hasMediaType:(AVMediaType)mediaType
{
	return [mediaType isEqualToString: DarlingAudioIsDevice(self) ? AVMediaTypeAudio : AVMediaTypeVideo];
}

// The source reports whether it is present, but has no suspension state.
- (BOOL)isSuspended
{
	return NO;
}

- (BOOL)supportsAVCaptureSessionPreset:(AVCaptureSessionPreset)preset
{
	if (![self isConnected])
		return NO;
	if ([preset isEqualToString: AVCaptureSessionPresetInputPriority])
		return [self activeFormat] != nil;
	return [self hasMediaType: AVMediaTypeVideo] && [self darling_formatForPreset: preset] != nil;
}

- (NSArray<AVCaptureDevice *> *)linkedDevices
{
	return @[];
}

- (BOOL)isVideoFrameDurationLocked
{
	return NO;
}

// GUESS: Invalid times represent the unavailable frame duration limits.
- (CMTime)minSupportedLockedVideoFrameDuration
{
	return kCMTimeInvalid;
}

- (BOOL)isFollowingExternalSyncDevice
{
	return NO;
}

- (CMTime)minSupportedExternalSyncFrameDuration
{
	return kCMTimeInvalid;
}

- (BOOL)isAutoVideoFrameRateEnabled
{
	return NO;
}

- (void)setAutoVideoFrameRateEnabled:(BOOL)autoVideoFrameRateEnabled
{
	requireConfigurationLock(self);
	if (!autoVideoFrameRateEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Automatic frame rate is unavailable"];
}

- (NSArray<AVCaptureDeviceInputSource *> *)inputSources
{
	return @[];
}

- (AVCaptureDeviceInputSource *)activeInputSource
{
	return nil;
}

- (void)setActiveInputSource:(AVCaptureDeviceInputSource *)activeInputSource
{
	requireConfigurationLock(self);
	if (!activeInputSource)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Input source is unavailable"];
}

- (BOOL)isVirtualDevice
{
	return NO;
}

- (NSArray<AVCaptureDevice *> *)constituentDevices
{
	return @[];
}

- (NSArray<NSNumber *> *)virtualDeviceSwitchOverVideoZoomFactors
{
	return @[];
}

- (void)setPrimaryConstituentDeviceSwitchingBehavior:(AVCapturePrimaryConstituentDeviceSwitchingBehavior)switchingBehavior restrictedSwitchingBehaviorConditions:(AVCapturePrimaryConstituentDeviceRestrictedSwitchingBehaviorConditions)restrictedSwitchingBehaviorConditions
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Constituent device switching is unavailable"];
}

- (AVCapturePrimaryConstituentDeviceSwitchingBehavior)primaryConstituentDeviceSwitchingBehavior
{
	return AVCapturePrimaryConstituentDeviceSwitchingBehaviorUnsupported;
}

- (AVCapturePrimaryConstituentDeviceRestrictedSwitchingBehaviorConditions)primaryConstituentDeviceRestrictedSwitchingBehaviorConditions
{
	return 0;
}

- (AVCapturePrimaryConstituentDeviceSwitchingBehavior)activePrimaryConstituentDeviceSwitchingBehavior
{
	return AVCapturePrimaryConstituentDeviceSwitchingBehaviorUnsupported;
}

- (AVCapturePrimaryConstituentDeviceRestrictedSwitchingBehaviorConditions)activePrimaryConstituentDeviceRestrictedSwitchingBehaviorConditions
{
	return 0;
}

- (AVCaptureDevice *)activePrimaryConstituentDevice
{
	return nil;
}

- (NSArray<AVCaptureDevice *> *)supportedFallbackPrimaryConstituentDevices
{
	return @[];
}

- (NSArray<AVCaptureDevice *> *)fallbackPrimaryConstituentDevices
{
	return @[];
}

- (void)setFallbackPrimaryConstituentDevices:(NSArray<AVCaptureDevice *> *)fallbackPrimaryConstituentDevices
{
	requireConfigurationLock(self);
	if (fallbackPrimaryConstituentDevices.count == 0)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Fallback constituent devices is unavailable"];
}

- (BOOL)hasFlash
{
	return NO;
}

- (BOOL)isFlashAvailable
{
	return NO;
}

- (BOOL)isFlashActive
{
	return NO;
}

// GUESS: A device without flash reports no selectable flash modes. Setting the mode that it has anyway is accepted,
// here and for torch, focus, exposure and white balance, so that code that only resets a camera keeps running.
- (BOOL)isFlashModeSupported:(AVCaptureFlashMode)flashMode
{
	return NO;
}

- (AVCaptureFlashMode)flashMode
{
	return AVCaptureFlashModeOff;
}

- (void)setFlashMode:(AVCaptureFlashMode)flashMode
{
	requireConfigurationLock(self);
	if (flashMode == AVCaptureFlashModeOff)
		return;
	[NSException raise: NSInvalidArgumentException format: @"flashMode is unavailable"];
}

- (BOOL)hasTorch
{
	return NO;
}

- (BOOL)isTorchAvailable
{
	return NO;
}

- (BOOL)isTorchActive
{
	return NO;
}

- (float)torchLevel
{
	return 0;
}

// GUESS: A device without a torch reports no selectable torch modes.
- (BOOL)isTorchModeSupported:(AVCaptureTorchMode)torchMode
{
	return NO;
}

- (AVCaptureTorchMode)torchMode
{
	return AVCaptureTorchModeOff;
}

- (void)setTorchMode:(AVCaptureTorchMode)torchMode
{
	requireConfigurationLock(self);
	if (torchMode == AVCaptureTorchModeOff)
		return;
	[NSException raise: NSInvalidArgumentException format: @"torchMode is unavailable"];
}

- (BOOL)setTorchModeOnWithLevel:(float)torchLevel error:(NSError * _Nullable * _Nullable)outError
{
	requireConfigurationLock(self);
	if (!(torchLevel > 0 && (torchLevel <= 1 || torchLevel == AVCaptureMaxAvailableTorchLevel)))
		[NSException raise: NSInvalidArgumentException format: @"Invalid torch level"];
	if (outError)
		*outError = [NSError errorWithDomain: AVFoundationErrorDomain code: AVErrorTorchLevelUnavailable userInfo: nil];
	return NO;
}

// GUESS: A device without focus controls reports no selectable focus modes.
- (BOOL)isFocusModeSupported:(AVCaptureFocusMode)focusMode
{
	return NO;
}

- (BOOL)isLockingFocusWithCustomLensPositionSupported
{
	return NO;
}

- (AVCaptureFocusMode)focusMode
{
	return AVCaptureFocusModeLocked;
}

- (void)setFocusMode:(AVCaptureFocusMode)focusMode
{
	requireConfigurationLock(self);
	if (focusMode == AVCaptureFocusModeLocked)
		return;
	[NSException raise: NSInvalidArgumentException format: @"focusMode is unavailable"];
}

- (BOOL)isFocusPointOfInterestSupported
{
	return NO;
}

// GUESS: With no adjustable focus point, report the center of the image.
- (CGPoint)focusPointOfInterest
{
	return CGPointMake(0.5, 0.5);
}

- (void)setFocusPointOfInterest:(CGPoint)focusPointOfInterest
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"focusPointOfInterest is unavailable"];
}

- (BOOL)isFocusRectOfInterestSupported
{
	return NO;
}

- (CGSize)minFocusRectOfInterestSize
{
	return CGSizeZero;
}

- (CGRect)focusRectOfInterest
{
	return CGRectZero;
}

- (void)setFocusRectOfInterest:(CGRect)focusRectOfInterest
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"focusRectOfInterest is unavailable"];
}

- (CGRect)defaultRectForFocusPointOfInterest:(CGPoint)pointOfInterest
{
	return CGRectZero;
}

- (BOOL)isAdjustingFocus
{
	return NO;
}

- (BOOL)isAutoFocusRangeRestrictionSupported
{
	return NO;
}

- (AVCaptureAutoFocusRangeRestriction)autoFocusRangeRestriction
{
	return 0;
}

- (void)setAutoFocusRangeRestriction:(AVCaptureAutoFocusRangeRestriction)autoFocusRangeRestriction
{
	requireConfigurationLock(self);
	if (autoFocusRangeRestriction == AVCaptureAutoFocusRangeRestrictionNone)
		return;
	[NSException raise: NSInvalidArgumentException format: @"autoFocusRangeRestriction is unavailable"];
}

- (BOOL)isSmoothAutoFocusSupported
{
	return NO;
}

- (BOOL)isSmoothAutoFocusEnabled
{
	return NO;
}

- (void)setSmoothAutoFocusEnabled:(BOOL)smoothAutoFocusEnabled
{
	requireConfigurationLock(self);
	if (!smoothAutoFocusEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"smoothAutoFocusEnabled is unavailable"];
}

- (BOOL)automaticallyAdjustsFaceDrivenAutoFocusEnabled
{
	return NO;
}

- (void)setAutomaticallyAdjustsFaceDrivenAutoFocusEnabled:(BOOL)automaticallyAdjustsFaceDrivenAutoFocusEnabled
{
	requireConfigurationLock(self);
	if (!automaticallyAdjustsFaceDrivenAutoFocusEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"automaticallyAdjustsFaceDrivenAutoFocusEnabled is unavailable"];
}

- (BOOL)isFaceDrivenAutoFocusEnabled
{
	return NO;
}

- (void)setFaceDrivenAutoFocusEnabled:(BOOL)faceDrivenAutoFocusEnabled
{
	requireConfigurationLock(self);
	if (!faceDrivenAutoFocusEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"faceDrivenAutoFocusEnabled is unavailable"];
}

- (float)lensPosition
{
	return 0;
}

- (void)setFocusModeLockedWithLensPosition:(float)lensPosition completionHandler:(nullable void (^)(CMTime syncTime))handler
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Lens positioning is unavailable"];
}

- (NSInteger)minimumFocusDistance
{
	return -1;
}

- (void)setCinematicVideoTrackingFocusWithDetectedObjectID:(NSInteger)detectedObjectID focusMode:(AVCaptureCinematicVideoFocusMode)focusMode
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Cinematic focus is unavailable"];
}

- (void)setCinematicVideoTrackingFocusAtPoint:(CGPoint)point focusMode:(AVCaptureCinematicVideoFocusMode)focusMode
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Cinematic focus is unavailable"];
}

- (void)setCinematicVideoFixedFocusAtPoint:(CGPoint)point focusMode:(AVCaptureCinematicVideoFocusMode)focusMode
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Cinematic focus is unavailable"];
}

// GUESS: A device without exposure controls reports no selectable exposure modes.
- (BOOL)isExposureModeSupported:(AVCaptureExposureMode)exposureMode
{
	return NO;
}

- (AVCaptureExposureMode)exposureMode
{
	return AVCaptureExposureModeLocked;
}

- (void)setExposureMode:(AVCaptureExposureMode)exposureMode
{
	requireConfigurationLock(self);
	if (exposureMode == AVCaptureExposureModeLocked)
		return;
	[NSException raise: NSInvalidArgumentException format: @"exposureMode is unavailable"];
}

- (BOOL)isExposurePointOfInterestSupported
{
	return NO;
}

// GUESS: With no adjustable exposure point, report the center of the image.
- (CGPoint)exposurePointOfInterest
{
	return CGPointMake(0.5, 0.5);
}

- (void)setExposurePointOfInterest:(CGPoint)exposurePointOfInterest
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"exposurePointOfInterest is unavailable"];
}

- (BOOL)isExposureRectOfInterestSupported
{
	return NO;
}

- (CGSize)minExposureRectOfInterestSize
{
	return CGSizeZero;
}

- (CGRect)exposureRectOfInterest
{
	return CGRectZero;
}

- (void)setExposureRectOfInterest:(CGRect)exposureRectOfInterest
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"exposureRectOfInterest is unavailable"];
}

- (CGRect)defaultRectForExposurePointOfInterest:(CGPoint)pointOfInterest
{
	return CGRectZero;
}

- (BOOL)automaticallyAdjustsFaceDrivenAutoExposureEnabled
{
	return NO;
}

- (void)setAutomaticallyAdjustsFaceDrivenAutoExposureEnabled:(BOOL)automaticallyAdjustsFaceDrivenAutoExposureEnabled
{
	requireConfigurationLock(self);
	if (!automaticallyAdjustsFaceDrivenAutoExposureEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"automaticallyAdjustsFaceDrivenAutoExposureEnabled is unavailable"];
}

- (BOOL)isFaceDrivenAutoExposureEnabled
{
	return NO;
}

- (void)setFaceDrivenAutoExposureEnabled:(BOOL)faceDrivenAutoExposureEnabled
{
	requireConfigurationLock(self);
	if (!faceDrivenAutoExposureEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"faceDrivenAutoExposureEnabled is unavailable"];
}

- (CMTime)activeMaxExposureDuration
{
	return kCMTimeInvalid;
}

- (void)setActiveMaxExposureDuration:(CMTime)activeMaxExposureDuration
{
	requireConfigurationLock(self);
	if (!CMTIME_IS_VALID(activeMaxExposureDuration))
		return;
	[NSException raise: NSInvalidArgumentException format: @"Exposure duration is unavailable"];
}

- (BOOL)isAdjustingExposure
{
	return NO;
}

- (float)lensAperture
{
	return 0;
}

- (CMTime)exposureDuration
{
	return kCMTimeInvalid;
}

- (void)setExposureModeCustomWithDuration:(CMTime)duration ISO:(float)ISO completionHandler:(nullable void (^)(CMTime syncTime))handler
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Custom exposure is unavailable"];
}

- (float)exposureTargetOffset
{
	return 0;
}

- (float)exposureTargetBias
{
	return 0;
}

- (float)minExposureTargetBias
{
	return 0;
}

- (float)maxExposureTargetBias
{
	return 0;
}

// The only bias in the range is 0. The handler is called on the main queue.
// GUESS: with no picture that the setting applies to, the time is invalid.
- (void)setExposureTargetBias:(float)bias completionHandler:(nullable void (^)(CMTime syncTime))handler
{
	requireConfigurationLock(self);
	if (bias != 0 && bias != AVCaptureExposureTargetBiasCurrent)
		[NSException raise: NSRangeException format: @"The only available exposure target bias is 0"];
	if (handler)
		dispatch_async(dispatch_get_main_queue(), ^{ handler(kCMTimeInvalid); });
}

- (BOOL)isGlobalToneMappingEnabled
{
	return NO;
}

- (void)setGlobalToneMappingEnabled:(BOOL)globalToneMappingEnabled
{
	requireConfigurationLock(self);
	if (!globalToneMappingEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"globalToneMappingEnabled is unavailable"];
}

// GUESS: A device without white balance controls reports no selectable modes.
- (BOOL)isWhiteBalanceModeSupported:(AVCaptureWhiteBalanceMode)whiteBalanceMode
{
	return NO;
}

- (BOOL)isLockingWhiteBalanceWithCustomDeviceGainsSupported
{
	return NO;
}

- (AVCaptureWhiteBalanceMode)whiteBalanceMode
{
	return AVCaptureWhiteBalanceModeLocked;
}

- (void)setWhiteBalanceMode:(AVCaptureWhiteBalanceMode)whiteBalanceMode
{
	requireConfigurationLock(self);
	if (whiteBalanceMode == AVCaptureWhiteBalanceModeLocked)
		return;
	[NSException raise: NSInvalidArgumentException format: @"whiteBalanceMode is unavailable"];
}

- (BOOL)isAdjustingWhiteBalance
{
	return NO;
}

// GUESS: Unity gain is the neutral value for a camera without white balance controls.
- (AVCaptureWhiteBalanceGains)deviceWhiteBalanceGains
{
	return (AVCaptureWhiteBalanceGains){1, 1, 1};
}

- (AVCaptureWhiteBalanceGains)grayWorldDeviceWhiteBalanceGains
{
	return (AVCaptureWhiteBalanceGains){1, 1, 1};
}

- (float)maxWhiteBalanceGain
{
	return 1;
}

- (void)setWhiteBalanceModeLockedWithDeviceWhiteBalanceTemperatureAndTintValues:(AVCaptureWhiteBalanceTemperatureAndTintValues)whiteBalanceTemperatureAndTintValues completionHandler:(nullable void (^)(CMTime syncTime))handler
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Custom white balance is unavailable"];
}

- (void)setWhiteBalanceModeLockedWithDeviceWhiteBalanceGains:(AVCaptureWhiteBalanceGains)whiteBalanceGains completionHandler:(nullable void (^)(CMTime syncTime))handler
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Custom white balance is unavailable"];
}

// GUESS: Uncalibrated cameras have no chromaticity or temperature conversion.
- (AVCaptureWhiteBalanceChromaticityValues)chromaticityValuesForDeviceWhiteBalanceGains:(AVCaptureWhiteBalanceGains)whiteBalanceGains
{
	return (AVCaptureWhiteBalanceChromaticityValues){0};
}

- (AVCaptureWhiteBalanceGains)deviceWhiteBalanceGainsForChromaticityValues:(AVCaptureWhiteBalanceChromaticityValues)chromaticityValues
{
	return (AVCaptureWhiteBalanceGains){1, 1, 1};
}

- (AVCaptureWhiteBalanceTemperatureAndTintValues)temperatureAndTintValuesForDeviceWhiteBalanceGains:(AVCaptureWhiteBalanceGains)whiteBalanceGains
{
	return (AVCaptureWhiteBalanceTemperatureAndTintValues){0};
}

- (AVCaptureWhiteBalanceGains)deviceWhiteBalanceGainsForTemperatureAndTintValues:(AVCaptureWhiteBalanceTemperatureAndTintValues)tempAndTintValues
{
	return (AVCaptureWhiteBalanceGains){1, 1, 1};
}

- (BOOL)isSubjectAreaChangeMonitoringEnabled
{
	@synchronized (self) { return deviceConfiguration(self)->observesSubjectArea; }
}

- (void)setSubjectAreaChangeMonitoringEnabled:(BOOL)subjectAreaChangeMonitoringEnabled
{
	requireConfigurationLock(self);
	@synchronized (self) { deviceConfiguration(self)->observesSubjectArea = subjectAreaChangeMonitoringEnabled; }
}

- (BOOL)isLowLightBoostSupported
{
	return NO;
}

- (BOOL)isLowLightBoostEnabled
{
	return NO;
}

- (BOOL)automaticallyEnablesLowLightBoostWhenAvailable
{
	@synchronized (self) { return deviceConfiguration(self)->automaticallyEnablesLowLightBoost; }
}

- (void)setAutomaticallyEnablesLowLightBoostWhenAvailable:(BOOL)automaticallyEnablesLowLightBoostWhenAvailable
{
	requireConfigurationLock(self);
	@synchronized (self)
	{
		deviceConfiguration(self)->automaticallyEnablesLowLightBoost = automaticallyEnablesLowLightBoostWhenAvailable;
	}
}

- (CGFloat)videoZoomFactor
{
	return 1;
}

- (void)setVideoZoomFactor:(CGFloat)videoZoomFactor
{
	requireConfigurationLock(self);
	if (videoZoomFactor != 1)
		[NSException raise: NSRangeException format: @"The only available video zoom factor is 1"];
}

- (void)rampToVideoZoomFactor:(CGFloat)factor withRate:(float)rate
{
	requireConfigurationLock(self);
	if (factor != 1)
		[NSException raise: NSRangeException format: @"The only available video zoom factor is 1"];
	if (!(rate > 0))
		[NSException raise: NSInvalidArgumentException format: @"The zoom rate must be positive"];
}

- (BOOL)isRampingVideoZoom
{
	return NO;
}

- (void)cancelVideoZoomRamp
{
	// No zoom ramp can be pending.
	requireConfigurationLock(self);
}

- (CGFloat)dualCameraSwitchOverVideoZoomFactor
{
	return 0;
}

- (CGFloat)displayVideoZoomFactorMultiplier
{
	return 1;
}

- (BOOL)transportControlsSupported
{
	return NO;
}

- (AVCaptureDeviceTransportControlsPlaybackMode)transportControlsPlaybackMode
{
	return 0;
}

- (AVCaptureDeviceTransportControlsSpeed)transportControlsSpeed
{
	return 0;
}

- (void)setTransportControlsPlaybackMode:(AVCaptureDeviceTransportControlsPlaybackMode)mode speed:(AVCaptureDeviceTransportControlsSpeed)speed
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"Transport controls is unavailable"];
}

- (BOOL)automaticallyAdjustsVideoHDREnabled
{
	@synchronized (self) { return !deviceConfiguration(self)->adjustsHDRManually; }
}

- (void)setAutomaticallyAdjustsVideoHDREnabled:(BOOL)automaticallyAdjustsVideoHDREnabled
{
	requireConfigurationLock(self);
	@synchronized (self) { deviceConfiguration(self)->adjustsHDRManually = !automaticallyAdjustsVideoHDREnabled; }
}

- (BOOL)isVideoHDREnabled
{
	return NO;
}

- (void)setVideoHDREnabled:(BOOL)videoHDREnabled
{
	requireConfigurationLock(self);
	if (!videoHDREnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"videoHDREnabled is unavailable"];
}

- (AVCaptureColorSpace)activeColorSpace
{
	return AVCaptureColorSpace_sRGB;
}

- (void)setActiveColorSpace:(AVCaptureColorSpace)activeColorSpace
{
	requireConfigurationLock(self);
	if (activeColorSpace == AVCaptureColorSpace_sRGB)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Requested color space is unavailable"];
}

- (AVCaptureDeviceFormat *)activeDepthDataFormat
{
	return nil;
}

- (void)setActiveDepthDataFormat:(AVCaptureDeviceFormat *)activeDepthDataFormat
{
	requireConfigurationLock(self);
	if (!activeDepthDataFormat)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Depth capture is unavailable"];
}

- (CMTime)activeDepthDataMinFrameDuration
{
	return kCMTimeInvalid;
}

- (void)setActiveDepthDataMinFrameDuration:(CMTime)activeDepthDataMinFrameDuration
{
	requireConfigurationLock(self);
	if (!CMTIME_IS_VALID(activeDepthDataMinFrameDuration))
		return;
	[NSException raise: NSInvalidArgumentException format: @"Depth capture is unavailable"];
}

- (CGFloat)minAvailableVideoZoomFactor
{
	return 1;
}

- (CGFloat)maxAvailableVideoZoomFactor
{
	return 1;
}

- (BOOL)isGeometricDistortionCorrectionSupported
{
	return NO;
}

- (BOOL)isGeometricDistortionCorrectionEnabled
{
	return NO;
}

- (void)setGeometricDistortionCorrectionEnabled:(BOOL)geometricDistortionCorrectionEnabled
{
	requireConfigurationLock(self);
	if (!geometricDistortionCorrectionEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"geometricDistortionCorrectionEnabled is unavailable"];
}

+ (nullable NSData *)extrinsicMatrixFromDevice:(AVCaptureDevice *)fromDevice toDevice:(AVCaptureDevice *)toDevice
{
	return nil;
}

+ (AVCaptureCenterStageControlMode)centerStageControlMode
{
	@synchronized ([AVCaptureDevice class])
	{
		return centerStageMode;
	}
}

+ (void)setCenterStageControlMode:(AVCaptureCenterStageControlMode)centerStageControlMode
{
	if (centerStageControlMode < AVCaptureCenterStageControlModeUser ||
		centerStageControlMode > AVCaptureCenterStageControlModeCooperative)
		[NSException raise: NSInvalidArgumentException format: @"Invalid Center Stage control mode"];
	[self willChangeValueForKey: @"centerStageControlMode"];
	@synchronized ([AVCaptureDevice class])
	{
		centerStageMode = centerStageControlMode;
	}
	[self didChangeValueForKey: @"centerStageControlMode"];
}

+ (BOOL)isCenterStageEnabled
{
	@synchronized ([AVCaptureDevice class])
	{
		return centerStageEnabled;
	}
}

// The setting is kept. No camera frames a picture by itself, so no device becomes active with it.
+ (void)setCenterStageEnabled:(BOOL)enabled
{
	if ([self centerStageControlMode] == AVCaptureCenterStageControlModeUser)
		[NSException raise: NSInvalidArgumentException format: @"Center Stage is under the control of the user"];
	[self willChangeValueForKey: @"centerStageEnabled"];
	@synchronized ([AVCaptureDevice class])
	{
		centerStageEnabled = enabled;
	}
	[self didChangeValueForKey: @"centerStageEnabled"];
}

- (BOOL)isCenterStageActive
{
	return NO;
}

- (BOOL)isCenterStageRectOfInterestSupported
{
	return NO;
}

- (CGRect)centerStageRectOfInterest
{
	return CGRectZero;
}

- (void)setCenterStageRectOfInterest:(CGRect)centerStageRectOfInterest
{
	requireConfigurationLock(self);
	[NSException raise: NSInvalidArgumentException format: @"centerStageRectOfInterest is unavailable"];
}

+ (BOOL)isPortraitEffectEnabled
{
	return NO;
}

- (BOOL)isPortraitEffectActive
{
	return NO;
}

// The user's setting, on by default as in macOS. No camera can perform a reaction all the same.
+ (BOOL)reactionEffectsEnabled
{
	return YES;
}

+ (BOOL)reactionEffectGesturesEnabled
{
	return NO;
}

- (BOOL)canPerformReactionEffects
{
	return NO;
}

- (NSSet<AVCaptureReactionType> *)availableReactionTypes
{
	return [NSSet set];
}

- (void)performEffectForReaction:(AVCaptureReactionType)reactionType
{
	// GUESS: ignore the request. No reaction can be performed by a device without reaction effects.
}

- (NSArray<AVCaptureReactionEffectState *> *)reactionEffectsInProgress
{
	return @[];
}

+ (BOOL)isBackgroundReplacementEnabled
{
	return NO;
}

- (BOOL)isBackgroundReplacementActive
{
	return NO;
}

- (BOOL)isContinuityCamera
{
	return NO;
}

- (AVCaptureDevice *)companionDeskViewCamera
{
	return nil;
}

- (NSSet<AVSpatialCaptureDiscomfortReason> *)spatialCaptureDiscomfortReasons
{
	return [NSSet set];
}

- (NSSet<AVCaptureSceneMonitoringStatus> *)cinematicVideoCaptureSceneMonitoringStatuses
{
	return [NSSet set];
}

- (AVCaptureAspectRatio)dynamicAspectRatio
{
	return nil;
}

- (CMVideoDimensions)dynamicDimensions
{
	return (CMVideoDimensions){[[self activeFormat] darling_width], [[self activeFormat] darling_height]};
}

// GUESS: An unsupported aspect ratio request reports an AVFoundation error to its handler.
- (void)setDynamicAspectRatio:(AVCaptureAspectRatio)dynamicAspectRatio completionHandler:(nullable void (^)(CMTime syncTime, NSError * _Nullable error))handler
{
	requireConfigurationLock(self);
	if (!handler)
		return;
	NSError *error = [NSError errorWithDomain: AVFoundationErrorDomain
		code: AVErrorOperationNotSupportedForAsset userInfo: nil];
	// Deliver an unsupported request asynchronously on the main queue.
	dispatch_async(dispatch_get_main_queue(), ^{ handler(kCMTimeInvalid, error); });
}

- (AVCaptureSmartFramingMonitor *)smartFramingMonitor
{
	return nil;
}

- (float)nominalFocalLengthIn35mmFilm
{
	return 0;
}

+ (BOOL)isStudioLightEnabled
{
	return NO;
}

- (BOOL)isStudioLightActive
{
	return NO;
}

+ (BOOL)isEdgeLightEnabled
{
	return NO;
}

+ (BOOL)isEdgeLightActive
{
	return NO;
}

- (void)setCameraLensSmudgeDetectionEnabled:(BOOL)cameraLensSmudgeDetectionEnabled detectionInterval:(CMTime)detectionInterval
{
	requireConfigurationLock(self);
	if (!cameraLensSmudgeDetectionEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Lens smudge detection is unavailable"];
}

- (BOOL)isCameraLensSmudgeDetectionEnabled
{
	return NO;
}

- (CMTime)cameraLensSmudgeDetectionInterval
{
	return kCMTimeInvalid;
}

- (AVCaptureCameraLensSmudgeDetectionStatus)cameraLensSmudgeDetectionStatus
{
	return AVCaptureCameraLensSmudgeDetectionStatusDisabled;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
