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
#import "camera/DarlingCameraBackend.h"
#import "audio/DarlingAudioCapture.h"
#include <dispatch/dispatch.h>
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>
#include <pthread.h>
#include <stdatomic.h>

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

static char chosenFormatKey, minFrameDurationKey, maxFrameDurationKey;
static char configurationLockKey, discoveryTypesKey, discoveryMediaKey, discoveryPositionKey;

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

	NSRecursiveLock *lock;
	@synchronized (self)
	{
		lock = objc_getAssociatedObject(self, &configurationLockKey);
		if (!lock)
		{
			lock = [[[NSRecursiveLock alloc] init] autorelease];
			objc_setAssociatedObject(self, &configurationLockKey, lock, OBJC_ASSOCIATION_RETAIN);
		}
	}
	[lock lock];
	if ([self isConnected])
		return YES;
	[lock unlock];
	if (error)
		*error = [NSError errorWithDomain: AVFoundationErrorDomain code: AVErrorDeviceNotConnected userInfo: nil];
	return NO;
}

- (void)unlockForConfiguration
{
	[objc_getAssociatedObject(self, &configurationLockKey) unlock];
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
	setFrameDuration(self, &maxFrameDurationKey, duration);
}

- (BOOL)hasMediaType:(AVMediaType)mediaType
{
	return [mediaType isEqualToString: DarlingAudioIsDevice(self) ? AVMediaTypeAudio : AVMediaTypeVideo];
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
