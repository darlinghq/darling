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

#import <AVFoundation/AVCaptureConnection.h>
#import <AVFoundation/AVCaptureAudioChannel.h>
#import <AVFoundation/AVCaptureVideoPreviewLayer.h>
#import "DarlingCaptureGraph.h"
#import <objc/runtime.h>
#import <darling-stub-forwarding.h>
#import "camera/DarlingCameraBackend.h"
#import "audio/DarlingAudioCapture.h"

static char connectionSessionKey, activeKey, deliveryEnabledKey, audioChannelsKey, audioChannelCountKey;

static char connectionInputsKey, connectionOutputKey, connectionPreviewKey, videoPreferencesKey;

__attribute__((visibility("hidden")))
@interface DarlingConnectionVideoPreferences : NSObject
{
@public
	BOOL manualMirroring;
	AVCaptureVideoStabilizationMode stabilizationMode;
}
@end

DARLING_PRIVATE_CAPTURE_CLASS(DarlingConnectionVideoPreferences);

@implementation DarlingConnectionVideoPreferences
@end

static DarlingConnectionVideoPreferences *videoPreferences(AVCaptureConnection *connection)
{
	@synchronized (connection)
	{
		DarlingConnectionVideoPreferences *preferences = objc_getAssociatedObject(connection, &videoPreferencesKey);
		if (!preferences)
		{
			preferences = [[[DarlingConnectionVideoPreferences alloc] init] autorelease];
			objc_setAssociatedObject(connection, &videoPreferencesKey, preferences, OBJC_ASSOCIATION_RETAIN);
		}
		return preferences;
	}
}

@implementation AVCaptureConnection

+ (instancetype)connectionWithInputPorts:(NSArray<AVCaptureInputPort *> *)ports output:(AVCaptureOutput *)output
{
	return [[[self alloc] initWithInputPorts: ports output: output] autorelease];
}

+ (instancetype)connectionWithInputPort:(AVCaptureInputPort *)port videoPreviewLayer:(AVCaptureVideoPreviewLayer *)layer
{
	return [[[self alloc] initWithInputPort: port videoPreviewLayer: layer] autorelease];
}

- (instancetype)initWithInputPorts:(NSArray<AVCaptureInputPort *> *)ports output:(AVCaptureOutput *)output
{
	if ((self = [super init]))
	{
		objc_setAssociatedObject(self, &kDarlingCapturePortsKey, ports, OBJC_ASSOCIATION_COPY);
		// Ports refer to their inputs weakly.
		NSMutableArray *inputs = [NSMutableArray array];
		for (AVCaptureInputPort *port in ports)
			if ([port input])
				[inputs addObject: [port input]];
		objc_setAssociatedObject(self, &connectionInputsKey, inputs, OBJC_ASSOCIATION_RETAIN);
		DarlingCaptureSetWeakLink(self, &connectionOutputKey, output);
	}
	return self;
}

- (instancetype)initWithInputPort:(AVCaptureInputPort *)port videoPreviewLayer:(AVCaptureVideoPreviewLayer *)layer
{
	if ((self = [self initWithInputPorts: @[port] output: [layer darling_previewOutput]]))
		DarlingCaptureSetWeakLink(self, &connectionPreviewKey, layer);
	return self;
}

- (AVCaptureVideoPreviewLayer *)videoPreviewLayer
{
	return DarlingCaptureWeakLink(self, &connectionPreviewKey);
}

- (AVCaptureOutput *)darling_output
{
	return DarlingCaptureWeakLink(self, &connectionOutputKey);
}

- (AVCaptureSession *)darling_session
{
	return DarlingCaptureWeakLink(self, &connectionSessionKey);
}

- (CMVideoDimensions)darling_videoDimensions
{
	AVCaptureInputPort *port = [[self videoPorts] firstObject];
	CMFormatDescriptionRef description = [port formatDescription];
	if (!description || CMFormatDescriptionGetMediaType(description) != kCMMediaType_Video)
		return (CMVideoDimensions){0};
	return CMVideoFormatDescriptionGetDimensions(description);
}

- (BOOL)isEnabled
{
	id value = objc_getAssociatedObject(self, &kDarlingCaptureEnabledKey);
	return value ? [value boolValue] : YES;
}

- (void)setEnabled:(BOOL)enabled
{
	objc_setAssociatedObject(self, &kDarlingCaptureEnabledKey,
		[NSNumber numberWithBool: enabled], OBJC_ASSOCIATION_RETAIN);
	[DarlingCaptureWeakLink(self, &connectionSessionKey) darling_captureEnabledChanged];
}

- (NSArray *)inputPorts
{
	return objc_getAssociatedObject(self, &kDarlingCapturePortsKey) ?: [NSArray array];
}

- (AVCaptureOutput *)output
{
	return [self videoPreviewLayer] ? nil : [self darling_output];
}
- (BOOL)isActive { return [objc_getAssociatedObject(self, &activeKey) boolValue]; }

- (void)darling_setSession:(AVCaptureSession *)session
{
	DarlingCaptureSetWeakLink(self, &connectionSessionKey, session);
}

- (void)darling_setActive:(BOOL)active
{
	objc_setAssociatedObject(self, &activeKey, [NSNumber numberWithBool: active], OBJC_ASSOCIATION_RETAIN);
}

- (void)darling_commitEnabled
{
	BOOL enabled = [self isEnabled];
	for (AVCaptureInputPort *port in [self inputPorts])
		enabled = enabled && [port isEnabled];
	objc_setAssociatedObject(self, &deliveryEnabledKey, [NSNumber numberWithBool: enabled], OBJC_ASSOCIATION_RETAIN);
}

- (BOOL)darling_deliveryEnabled
{
	return [objc_getAssociatedObject(self, &deliveryEnabledKey) boolValue];
}

- (NSArray *)audioChannels
{
	NSNumber *negotiated = objc_getAssociatedObject(self, &audioChannelCountKey);
	if (negotiated)
		return [self darling_audioChannelsWithCount: [negotiated unsignedIntegerValue]];
	AVCaptureInputPort *port = [[self inputPorts] firstObject];
	if (![[port mediaType] isEqualToString: AVMediaTypeAudio])
		return [NSArray array];
	const AudioStreamBasicDescription *format = CMAudioFormatDescriptionGetStreamBasicDescription([port formatDescription]);
	if (!format)
		return [NSArray array];
	AVCaptureAudioDataOutput *output = (AVCaptureAudioDataOutput *)[self output];
	AudioStreamBasicDescription delivered = output ? [output darling_formatForNative: format] : *format;
	return [self darling_audioChannelsWithCount: delivered.mChannelsPerFrame];
}

- (void)darling_setAudioChannelCount:(NSUInteger)count
{
	objc_setAssociatedObject(self, &audioChannelCountKey,
		count ? [NSNumber numberWithUnsignedInteger: count] : nil, OBJC_ASSOCIATION_RETAIN);
}

- (NSArray *)darling_audioChannelsWithCount:(NSUInteger)count
{
	@synchronized (self)
	{
		NSArray *channels = objc_getAssociatedObject(self, &audioChannelsKey);
		if (!channels || channels.count != count)
		{
			NSMutableArray *updated = [NSMutableArray arrayWithCapacity: count];
			for (NSUInteger index = 0; index < count; ++index)
			{
				AVCaptureAudioChannel *channel = index < channels.count ? [channels objectAtIndex: index]
					: [[[AVCaptureAudioChannel alloc] init] autorelease];
				[updated addObject: channel];
			}
			channels = [[updated copy] autorelease];
			objc_setAssociatedObject(self, &audioChannelsKey, channels, OBJC_ASSOCIATION_RETAIN);
		}
		return channels;
	}
}

- (NSArray<AVCaptureInputPort *> *)videoPorts
{
	NSMutableArray *ports = [NSMutableArray array];
	for (AVCaptureInputPort *port in objc_getAssociatedObject(self, &kDarlingCapturePortsKey))
	{
		if ([[port darling_mediaType] isEqualToString: AVMediaTypeVideo])
			[ports addObject: port];
	}
	return ports;
}

- (BOOL)isVideoMirroringSupported { return NO; }
- (BOOL)isVideoMirrored { return NO; }

- (void)setVideoMirrored:(BOOL)videoMirrored
{
	if (videoMirrored)
		[NSException raise: NSInvalidArgumentException format: @"Video mirroring is unavailable"];
}

- (BOOL)automaticallyAdjustsVideoMirroring
{
	@synchronized (self) { return !videoPreferences(self)->manualMirroring; }
}

- (void)setAutomaticallyAdjustsVideoMirroring:(BOOL)automaticallyAdjustsVideoMirroring
{
	@synchronized (self) { videoPreferences(self)->manualMirroring = !automaticallyAdjustsVideoMirroring; }
}

- (BOOL)isVideoRotationAngleSupported:(CGFloat)videoRotationAngle
{
	return videoRotationAngle == 0 && [[self videoPorts] count] != 0;
}

- (CGFloat)videoRotationAngle { return 0; }

- (void)setVideoRotationAngle:(CGFloat)videoRotationAngle
{
	if (![self isVideoRotationAngleSupported: videoRotationAngle])
		[NSException raise: NSInvalidArgumentException format: @"Unsupported video rotation angle"];
}

- (BOOL)isVideoOrientationSupported { return NO; }
// GUESS: the pictures of the camera are passed on unrotated, which is rotation angle 0, the angle of landscape right.
// The setters below accept the value that the property has anyway and refuse any other.
- (AVCaptureVideoOrientation)videoOrientation { return AVCaptureVideoOrientationLandscapeRight; }

- (void)setVideoOrientation:(AVCaptureVideoOrientation)videoOrientation
{
	if (videoOrientation != AVCaptureVideoOrientationLandscapeRight)
		[NSException raise: NSInvalidArgumentException format: @"Video orientation is unavailable"];
}

- (BOOL)isVideoFieldModeSupported { return NO; }
- (AVVideoFieldMode)videoFieldMode { return AVVideoFieldModeBoth; }

- (void)setVideoFieldMode:(AVVideoFieldMode)videoFieldMode
{
	if (videoFieldMode != AVVideoFieldModeBoth)
		[NSException raise: NSInvalidArgumentException format: @"Video field conversion is unavailable"];
}

- (BOOL)isVideoMinFrameDurationSupported { return NO; }
- (BOOL)isVideoMaxFrameDurationSupported { return NO; }
- (CMTime)videoMinFrameDuration { return kCMTimeInvalid; }
- (CMTime)videoMaxFrameDuration { return kCMTimeInvalid; }

- (void)setVideoMinFrameDuration:(CMTime)videoMinFrameDuration
{
	if (CMTIME_IS_VALID(videoMinFrameDuration))
		[NSException raise: NSInvalidArgumentException format: @"Connection minimum frame duration is unavailable"];
}

- (void)setVideoMaxFrameDuration:(CMTime)videoMaxFrameDuration
{
	if (CMTIME_IS_VALID(videoMaxFrameDuration))
		[NSException raise: NSInvalidArgumentException format: @"Connection maximum frame duration is unavailable"];
}

- (CGFloat)videoMaxScaleAndCropFactor { return 1; }
- (CGFloat)videoScaleAndCropFactor { return 1; }

- (void)setVideoScaleAndCropFactor:(CGFloat)videoScaleAndCropFactor
{
	if (videoScaleAndCropFactor != 1)
		[NSException raise: NSRangeException format: @"Video scale and crop factor must be 1"];
}

- (AVCaptureVideoStabilizationMode)preferredVideoStabilizationMode
{
	@synchronized (self) { return videoPreferences(self)->stabilizationMode; }
}

- (void)setPreferredVideoStabilizationMode:(AVCaptureVideoStabilizationMode)preferredVideoStabilizationMode
{
	if (preferredVideoStabilizationMode < AVCaptureVideoStabilizationModeAuto ||
		preferredVideoStabilizationMode > AVCaptureVideoStabilizationModeLowLatency)
		[NSException raise: NSInvalidArgumentException format: @"Invalid video stabilization preference"];
	@synchronized (self) { videoPreferences(self)->stabilizationMode = preferredVideoStabilizationMode; }
}

- (AVCaptureVideoStabilizationMode)activeVideoStabilizationMode { return AVCaptureVideoStabilizationModeOff; }
- (BOOL)isVideoStabilizationSupported { return NO; }
- (BOOL)isVideoStabilizationEnabled { return NO; }

- (BOOL)enablesVideoStabilizationWhenAvailable
{
	@synchronized (self) { return videoPreferences(self)->stabilizationMode != AVCaptureVideoStabilizationModeOff; }
}

- (void)setEnablesVideoStabilizationWhenAvailable:(BOOL)enablesVideoStabilizationWhenAvailable
{
	@synchronized (self)
	{
		videoPreferences(self)->stabilizationMode = enablesVideoStabilizationWhenAvailable
			? AVCaptureVideoStabilizationModeAuto : AVCaptureVideoStabilizationModeOff;
	}
}

- (BOOL)isCameraIntrinsicMatrixDeliverySupported { return NO; }
- (BOOL)isCameraIntrinsicMatrixDeliveryEnabled { return NO; }

- (void)setCameraIntrinsicMatrixDeliveryEnabled:(BOOL)cameraIntrinsicMatrixDeliveryEnabled
{
	if (cameraIntrinsicMatrixDeliveryEnabled)
		[NSException raise: NSInvalidArgumentException format: @"Camera intrinsic matrix delivery is unavailable"];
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
