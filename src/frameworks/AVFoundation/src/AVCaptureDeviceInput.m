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

#import <AVFoundation/AVCaptureDeviceInput.h>
#import <AVFoundation/AVError.h>
#import <AVFoundation/AVFrameRateRange.h>
#import "DarlingCaptureGraph.h"
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>

__attribute__((visibility("hidden")))
@interface DarlingCaptureDeviceInputState : NSObject
{
@public
	BOOL unifiedAutoExposureDefaults;
	CMTime minFrameDurationOverride;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingCaptureDeviceInputState);

@implementation DarlingCaptureDeviceInputState
@end

static char inputStateKey;

@implementation AVCaptureDeviceInput

+ (instancetype)deviceInputWithDevice:(AVCaptureDevice *)device error:(NSError **)error
{
	return [[[self alloc] initWithDevice: device error: error] autorelease];
}

- (instancetype)initWithDevice:(AVCaptureDevice *)device error:(NSError **)error
{
	if (!device || ![device isConnected])
	{
		if (error)
			*error = [NSError errorWithDomain: AVFoundationErrorDomain code: AVErrorDeviceNotConnected userInfo: nil];
		[self release];
		return nil;
	}
	self = [super init];
	if (self)
	{
		DarlingCaptureDeviceInputState *state = [[DarlingCaptureDeviceInputState alloc] init];
		state->minFrameDurationOverride = kCMTimeInvalid;
		objc_setAssociatedObject(self, &inputStateKey, state, OBJC_ASSOCIATION_RETAIN);
		[state release];
		AVMediaType mediaType = [device hasMediaType: AVMediaTypeAudio] ? AVMediaTypeAudio : AVMediaTypeVideo;
		AVCaptureInputPort *port = [AVCaptureInputPort darling_portWithInput: self mediaType: mediaType];
		objc_setAssociatedObject(self, &kDarlingCaptureDeviceInputDeviceKey, device, OBJC_ASSOCIATION_RETAIN);
		objc_setAssociatedObject(self, &kDarlingCapturePortsKey, [NSArray arrayWithObject: port], OBJC_ASSOCIATION_RETAIN);
	}
	return self;
}

- (AVCaptureDevice *)device
{
	return objc_getAssociatedObject(self, &kDarlingCaptureDeviceInputDeviceKey);
}

- (BOOL)unifiedAutoExposureDefaultsEnabled
{
	@synchronized (self)
	{
		DarlingCaptureDeviceInputState *state = objc_getAssociatedObject(self, &inputStateKey);
		return state && state->unifiedAutoExposureDefaults;
	}
}

- (void)setUnifiedAutoExposureDefaultsEnabled:(BOOL)unifiedAutoExposureDefaultsEnabled
{
	DarlingCaptureDeviceInputState *state = objc_getAssociatedObject(self, &inputStateKey);
	@synchronized (self)
	{
		if (state)
			state->unifiedAutoExposureDefaults = unifiedAutoExposureDefaultsEnabled;
	}
}

- (NSArray<AVCaptureInputPort *> *)portsWithMediaType:(nullable AVMediaType)mediaType sourceDeviceType:(nullable AVCaptureDeviceType)sourceDeviceType sourceDevicePosition:(AVCaptureDevicePosition)sourceDevicePosition
{
	AVCaptureDevice *device = [self device];
	if ((sourceDeviceType && ![sourceDeviceType isEqualToString: [device deviceType]]) ||
		(sourceDevicePosition != AVCaptureDevicePositionUnspecified && sourceDevicePosition != [device position]))
		return @[];
	if (!mediaType)
		return [self ports];
	NSMutableArray *ports = [NSMutableArray array];
	for (AVCaptureInputPort *port in [self ports])
		if ([mediaType isEqualToString: [port mediaType]])
			[ports addObject: port];
	return ports;
}

- (CMTime)videoMinFrameDurationOverride
{
	return [self darling_videoMinFrameDurationOverride];
}

- (CMTime)darling_videoMinFrameDurationOverride
{
	@synchronized (self)
	{
		DarlingCaptureDeviceInputState *state = objc_getAssociatedObject(self, &inputStateKey);
		return state ? state->minFrameDurationOverride : kCMTimeInvalid;
	}
}

- (void)setVideoMinFrameDurationOverride:(CMTime)videoMinFrameDurationOverride
{
	DarlingCaptureDeviceInputState *state = objc_getAssociatedObject(self, &inputStateKey);
	if (CMTIME_IS_VALID(videoMinFrameDurationOverride))
	{
		BOOL supported = NO;
		if (CMTIME_IS_NUMERIC(videoMinFrameDurationOverride))
			for (AVCaptureDeviceFormat *format in [[self device] formats])
				for (AVFrameRateRange *range in [format videoSupportedFrameRateRanges])
					if (CMTimeCompare(videoMinFrameDurationOverride, [range minFrameDuration]) >= 0 &&
						CMTimeCompare(videoMinFrameDurationOverride, [range maxFrameDuration]) <= 0)
						supported = YES;
		if (!supported)
			[NSException raise: NSInvalidArgumentException format: @"The device does not support this frame duration"];
	}
	@synchronized (self)
	{
		if (state)
			state->minFrameDurationOverride = videoMinFrameDurationOverride;
	}
}

- (BOOL)isLockedVideoFrameDurationSupported
{
	return NO;
}

- (CMTime)activeLockedVideoFrameDuration
{
	return kCMTimeInvalid;
}

- (void)setActiveLockedVideoFrameDuration:(CMTime)activeLockedVideoFrameDuration
{
	if (!CMTIME_IS_VALID(activeLockedVideoFrameDuration))
		return;
	[NSException raise: NSInvalidArgumentException format: @"Frame duration locking is unavailable"];
}

- (BOOL)isExternalSyncSupported
{
	return NO;
}

- (void)followExternalSyncDevice:(AVExternalSyncDevice *)externalSyncDevice videoFrameDuration:(CMTime)frameDuration delegate:(id <AVExternalSyncDeviceDelegate> _Nullable)delegate
{
	[NSException raise: NSInvalidArgumentException format: @"External sync is unavailable"];
}

- (CMTime)activeExternalSyncVideoFrameDuration
{
	return kCMTimeInvalid;
}

- (AVExternalSyncDevice *)externalSyncDevice
{
	return nil;
}

- (void)unfollowExternalSyncDevice
{
	// No external sync device is attached.
}

- (BOOL)isMultichannelAudioModeSupported:(AVCaptureMultichannelAudioMode)multichannelAudioMode
{
	return multichannelAudioMode == AVCaptureMultichannelAudioModeNone;
}

- (AVCaptureMultichannelAudioMode)multichannelAudioMode
{
	return AVCaptureMultichannelAudioModeNone;
}

- (void)setMultichannelAudioMode:(AVCaptureMultichannelAudioMode)multichannelAudioMode
{
	if (multichannelAudioMode == AVCaptureMultichannelAudioModeNone)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Multichannel audio mode is unavailable"];
}

- (BOOL)isWindNoiseRemovalSupported
{
	return NO;
}

- (BOOL)isWindNoiseRemovalEnabled
{
	return NO;
}

- (void)setWindNoiseRemovalEnabled:(BOOL)windNoiseRemovalEnabled
{
	if (!windNoiseRemovalEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Wind noise removal is unavailable"];
}

- (BOOL)isAudioZoomSupported
{
	return NO;
}

- (BOOL)isAudioZoomEnabled
{
	return NO;
}

- (void)setAudioZoomEnabled:(BOOL)audioZoomEnabled
{
	if (!audioZoomEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Audio zoom is unavailable"];
}

- (BOOL)isCinematicVideoCaptureSupported
{
	return NO;
}

- (BOOL)isCinematicVideoCaptureEnabled
{
	return NO;
}

- (void)setCinematicVideoCaptureEnabled:(BOOL)cinematicVideoCaptureEnabled
{
	if (!cinematicVideoCaptureEnabled)
		return;
	[NSException raise: NSInvalidArgumentException format: @"Cinematic video is unavailable"];
}

- (float)simulatedAperture
{
	return 0;
}

- (void)setSimulatedAperture:(float)simulatedAperture
{
	[NSException raise: NSInvalidArgumentException format: @"Simulated aperture is unavailable"];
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
