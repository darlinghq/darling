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
#import <AVFoundation/AVCaptureDeviceFormat.h>
#import <darling-stub-forwarding.h>
#import "audio/DarlingAudioCapture.h"
#import "camera/DarlingCameraBackend.h"

@implementation AVCaptureDeviceFormat

- (CMFormatDescriptionRef)formatDescription
{
	return DarlingAudioFormatDescription(self) ?: [self darling_videoFormatDescription];
}

- (NSArray *)videoSupportedFrameRateRanges
{
	return DarlingAudioFormatDescription(self) ? [NSArray array] : [self darling_frameRateRanges];
}

// The cameras of the host deliver no wide color.
- (NSArray<NSNumber *> *)supportedColorSpaces {
    return DarlingAudioFormatDescription(self) ? [NSArray array] : @[ @(AVCaptureColorSpace_sRGB) ];
}

- (BOOL)isMultiCamSupported {
    return NO;
}

// GUESS: return zero when the source has no field-of-view data.
- (float)videoFieldOfView
{
	return 0;
}

- (BOOL)isVideoBinned
{
	return NO;
}

- (BOOL)isVideoStabilizationModeSupported:(AVCaptureVideoStabilizationMode)videoStabilizationMode
{
	return NO;
}

- (BOOL)isVideoStabilizationSupported
{
	return NO;
}

- (CGFloat)videoMaxZoomFactor
{
	return 1;
}

- (CGFloat)videoZoomFactorUpscaleThreshold
{
	return 1;
}

- (AVZoomRange *)systemRecommendedVideoZoomRange
{
	return nil;
}

- (CMTime)minExposureDuration
{
	return kCMTimeInvalid;
}

- (CMTime)maxExposureDuration
{
	return kCMTimeInvalid;
}

- (AVExposureBiasRange *)systemRecommendedExposureBiasRange
{
	return nil;
}

- (float)minISO
{
	return 0;
}

- (float)maxISO
{
	return 0;
}

- (BOOL)isGlobalToneMappingSupported
{
	return NO;
}

- (BOOL)isVideoHDRSupported
{
	return NO;
}

// GUESS: a camera takes no still pictures larger than its video.
- (CMVideoDimensions)highResolutionStillImageDimensions
{
	CMFormatDescriptionRef description = [self formatDescription];
	if (!description || CMFormatDescriptionGetMediaType(description) != kCMMediaType_Video)
		return (CMVideoDimensions){0, 0};
	return CMVideoFormatDescriptionGetDimensions(description);
}

- (BOOL)isHighPhotoQualitySupported
{
	return NO;
}

- (BOOL)isHighestPhotoQualitySupported
{
	return NO;
}

- (AVCaptureAutoFocusSystem)autoFocusSystem
{
	return AVCaptureAutoFocusSystemNone;
}

// GUESS: zoom factors, apertures and the like of a feature that a format lacks are 0.
- (CGFloat)videoMinZoomFactorForDepthDataDelivery
{
	return 0;
}

- (CGFloat)videoMaxZoomFactorForDepthDataDelivery
{
	return 0;
}

- (NSArray<NSNumber *> *)supportedVideoZoomFactorsForDepthDataDelivery
{
	return @[];
}

- (NSArray<AVZoomRange *> *)supportedVideoZoomRangesForDepthDataDelivery
{
	return @[];
}

- (BOOL)zoomFactorsOutsideOfVideoZoomRangesForDepthDeliverySupported
{
	return NO;
}

- (NSArray<AVCaptureDeviceFormat *> *)supportedDepthDataFormats
{
	return @[];
}

- (NSArray<Class> *)unsupportedCaptureOutputClasses
{
	return @[];
}

- (NSArray<NSValue *> *)supportedMaxPhotoDimensions
{
	return @[];
}

- (NSArray<NSNumber *> *)secondaryNativeResolutionZoomFactors
{
	return @[];
}

- (BOOL)isAutoVideoFrameRateSupported
{
	return NO;
}

- (BOOL)isPortraitEffectsMatteStillImageDeliverySupported
{
	return NO;
}

- (BOOL)isSpatialVideoCaptureSupported
{
	return NO;
}

- (float)geometricDistortionCorrectedVideoFieldOfView
{
	return 0;
}

- (BOOL)isCenterStageSupported
{
	return NO;
}

- (CGFloat)videoMinZoomFactorForCenterStage
{
	return 0;
}

- (CGFloat)videoMaxZoomFactorForCenterStage
{
	return 0;
}

- (AVFrameRateRange *)videoFrameRateRangeForCenterStage
{
	return nil;
}

- (BOOL)isPortraitEffectSupported
{
	return NO;
}

- (AVFrameRateRange *)videoFrameRateRangeForPortraitEffect
{
	return nil;
}

- (BOOL)isStudioLightSupported
{
	return NO;
}

- (AVFrameRateRange *)videoFrameRateRangeForStudioLight
{
	return nil;
}

- (BOOL)reactionEffectsSupported
{
	return NO;
}

- (AVFrameRateRange *)videoFrameRateRangeForReactionEffectsInProgress
{
	return nil;
}

- (BOOL)isBackgroundReplacementSupported
{
	return NO;
}

- (AVFrameRateRange *)videoFrameRateRangeForBackgroundReplacement
{
	return nil;
}

- (BOOL)isEdgeLightSupported
{
	return NO;
}

- (BOOL)isCinematicVideoCaptureSupported
{
	return NO;
}

- (float)defaultSimulatedAperture
{
	return 0;
}

- (float)minSimulatedAperture
{
	return 0;
}

- (float)maxSimulatedAperture
{
	return 0;
}

- (CGFloat)videoMinZoomFactorForCinematicVideo
{
	return 0;
}

- (CGFloat)videoMaxZoomFactorForCinematicVideo
{
	return 0;
}

- (AVFrameRateRange *)videoFrameRateRangeForCinematicVideo
{
	return nil;
}

- (NSArray<AVCaptureAspectRatio> *)supportedDynamicAspectRatios
{
	return @[];
}

- (float)videoFieldOfViewForAspectRatio:(AVCaptureAspectRatio)aspectRatio geometricDistortionCorrected:(BOOL)geometricDistortionCorrected
{
	return 0;
}

- (BOOL)isSmartFramingSupported
{
	return NO;
}

- (BOOL)isCameraLensSmudgeDetectionSupported
{
	return NO;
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
