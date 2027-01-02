// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#import <AVFoundation/AVCaptureDeviceInput.h>
#import <AVFoundation/AVCaptureSession.h>
#import <AVFoundation/AVCaptureVideoDataOutput.h>
#import <AVFoundation/AVCaptureVideoPreviewLayer.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#import <objc/runtime.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL %d: %s\n", __LINE__, #test); ++failures; } } while (0)

static void checkSelectors(void)
{
	static const struct {
		const char *className;
		const char *selector;
		BOOL classMethod;
	} cases[] = {
		{"AVCaptureConnection", "connectionWithInputPort:videoPreviewLayer:", YES},
		{"AVCaptureConnection", "connectionWithInputPorts:output:", YES},
		{"AVCaptureConnection", "activeVideoStabilizationMode", NO},
		{"AVCaptureConnection", "automaticallyAdjustsVideoMirroring", NO},
		{"AVCaptureConnection", "enablesVideoStabilizationWhenAvailable", NO},
		{"AVCaptureConnection", "initWithInputPort:videoPreviewLayer:", NO},
		{"AVCaptureConnection", "initWithInputPorts:output:", NO},
		{"AVCaptureConnection", "isCameraIntrinsicMatrixDeliveryEnabled", NO},
		{"AVCaptureConnection", "isCameraIntrinsicMatrixDeliverySupported", NO},
		{"AVCaptureConnection", "isVideoFieldModeSupported", NO},
		{"AVCaptureConnection", "isVideoMaxFrameDurationSupported", NO},
		{"AVCaptureConnection", "isVideoMinFrameDurationSupported", NO},
		{"AVCaptureConnection", "isVideoMirrored", NO},
		{"AVCaptureConnection", "isVideoMirroringSupported", NO},
		{"AVCaptureConnection", "isVideoOrientationSupported", NO},
		{"AVCaptureConnection", "isVideoRotationAngleSupported:", NO},
		{"AVCaptureConnection", "isVideoStabilizationEnabled", NO},
		{"AVCaptureConnection", "isVideoStabilizationSupported", NO},
		{"AVCaptureConnection", "preferredVideoStabilizationMode", NO},
		{"AVCaptureConnection", "setAutomaticallyAdjustsVideoMirroring:", NO},
		{"AVCaptureConnection", "setCameraIntrinsicMatrixDeliveryEnabled:", NO},
		{"AVCaptureConnection", "setEnablesVideoStabilizationWhenAvailable:", NO},
		{"AVCaptureConnection", "setPreferredVideoStabilizationMode:", NO},
		{"AVCaptureConnection", "setVideoFieldMode:", NO},
		{"AVCaptureConnection", "setVideoMaxFrameDuration:", NO},
		{"AVCaptureConnection", "setVideoMinFrameDuration:", NO},
		{"AVCaptureConnection", "setVideoMirrored:", NO},
		{"AVCaptureConnection", "setVideoOrientation:", NO},
		{"AVCaptureConnection", "setVideoRotationAngle:", NO},
		{"AVCaptureConnection", "setVideoScaleAndCropFactor:", NO},
		{"AVCaptureConnection", "videoFieldMode", NO},
		{"AVCaptureConnection", "videoMaxFrameDuration", NO},
		{"AVCaptureConnection", "videoMaxScaleAndCropFactor", NO},
		{"AVCaptureConnection", "videoMinFrameDuration", NO},
		{"AVCaptureConnection", "videoOrientation", NO},
		{"AVCaptureConnection", "videoPreviewLayer", NO},
		{"AVCaptureConnection", "videoRotationAngle", NO},
		{"AVCaptureConnection", "videoScaleAndCropFactor", NO},
		{"AVCaptureDevice", "centerStageControlMode", YES},
		{"AVCaptureDevice", "extrinsicMatrixFromDevice:toDevice:", YES},
		{"AVCaptureDevice", "isBackgroundReplacementEnabled", YES},
		{"AVCaptureDevice", "isCenterStageEnabled", YES},
		{"AVCaptureDevice", "isEdgeLightActive", YES},
		{"AVCaptureDevice", "isEdgeLightEnabled", YES},
		{"AVCaptureDevice", "isPortraitEffectEnabled", YES},
		{"AVCaptureDevice", "isStudioLightEnabled", YES},
		{"AVCaptureDevice", "reactionEffectGesturesEnabled", YES},
		{"AVCaptureDevice", "reactionEffectsEnabled", YES},
		{"AVCaptureDevice", "setCenterStageControlMode:", YES},
		{"AVCaptureDevice", "setCenterStageEnabled:", YES},
		{"AVCaptureDevice", "activeColorSpace", NO},
		{"AVCaptureDevice", "activeDepthDataFormat", NO},
		{"AVCaptureDevice", "activeDepthDataMinFrameDuration", NO},
		{"AVCaptureDevice", "activeInputSource", NO},
		{"AVCaptureDevice", "activeMaxExposureDuration", NO},
		{"AVCaptureDevice", "activePrimaryConstituentDevice", NO},
		{"AVCaptureDevice", "activePrimaryConstituentDeviceRestrictedSwitchingBehaviorConditions", NO},
		{"AVCaptureDevice", "activePrimaryConstituentDeviceSwitchingBehavior", NO},
		{"AVCaptureDevice", "autoFocusRangeRestriction", NO},
		{"AVCaptureDevice", "automaticallyAdjustsFaceDrivenAutoExposureEnabled", NO},
		{"AVCaptureDevice", "automaticallyAdjustsFaceDrivenAutoFocusEnabled", NO},
		{"AVCaptureDevice", "automaticallyAdjustsVideoHDREnabled", NO},
		{"AVCaptureDevice", "automaticallyEnablesLowLightBoostWhenAvailable", NO},
		{"AVCaptureDevice", "availableReactionTypes", NO},
		{"AVCaptureDevice", "cameraLensSmudgeDetectionInterval", NO},
		{"AVCaptureDevice", "cameraLensSmudgeDetectionStatus", NO},
		{"AVCaptureDevice", "canPerformReactionEffects", NO},
		{"AVCaptureDevice", "cancelVideoZoomRamp", NO},
		{"AVCaptureDevice", "centerStageRectOfInterest", NO},
		{"AVCaptureDevice", "chromaticityValuesForDeviceWhiteBalanceGains:", NO},
		{"AVCaptureDevice", "cinematicVideoCaptureSceneMonitoringStatuses", NO},
		{"AVCaptureDevice", "companionDeskViewCamera", NO},
		{"AVCaptureDevice", "constituentDevices", NO},
		{"AVCaptureDevice", "defaultRectForExposurePointOfInterest:", NO},
		{"AVCaptureDevice", "defaultRectForFocusPointOfInterest:", NO},
		{"AVCaptureDevice", "deviceWhiteBalanceGains", NO},
		{"AVCaptureDevice", "deviceWhiteBalanceGainsForChromaticityValues:", NO},
		{"AVCaptureDevice", "deviceWhiteBalanceGainsForTemperatureAndTintValues:", NO},
		{"AVCaptureDevice", "displayVideoZoomFactorMultiplier", NO},
		{"AVCaptureDevice", "dualCameraSwitchOverVideoZoomFactor", NO},
		{"AVCaptureDevice", "dynamicAspectRatio", NO},
		{"AVCaptureDevice", "dynamicDimensions", NO},
		{"AVCaptureDevice", "exposureDuration", NO},
		{"AVCaptureDevice", "exposureMode", NO},
		{"AVCaptureDevice", "exposurePointOfInterest", NO},
		{"AVCaptureDevice", "exposureRectOfInterest", NO},
		{"AVCaptureDevice", "exposureTargetBias", NO},
		{"AVCaptureDevice", "exposureTargetOffset", NO},
		{"AVCaptureDevice", "fallbackPrimaryConstituentDevices", NO},
		{"AVCaptureDevice", "flashMode", NO},
		{"AVCaptureDevice", "focusMode", NO},
		{"AVCaptureDevice", "focusPointOfInterest", NO},
		{"AVCaptureDevice", "focusRectOfInterest", NO},
		{"AVCaptureDevice", "grayWorldDeviceWhiteBalanceGains", NO},
		{"AVCaptureDevice", "hasFlash", NO},
		{"AVCaptureDevice", "hasTorch", NO},
		{"AVCaptureDevice", "inputSources", NO},
		{"AVCaptureDevice", "isAdjustingExposure", NO},
		{"AVCaptureDevice", "isAdjustingFocus", NO},
		{"AVCaptureDevice", "isAdjustingWhiteBalance", NO},
		{"AVCaptureDevice", "isAutoFocusRangeRestrictionSupported", NO},
		{"AVCaptureDevice", "isAutoVideoFrameRateEnabled", NO},
		{"AVCaptureDevice", "isBackgroundReplacementActive", NO},
		{"AVCaptureDevice", "isCameraLensSmudgeDetectionEnabled", NO},
		{"AVCaptureDevice", "isCenterStageActive", NO},
		{"AVCaptureDevice", "isCenterStageRectOfInterestSupported", NO},
		{"AVCaptureDevice", "isContinuityCamera", NO},
		{"AVCaptureDevice", "isExposureModeSupported:", NO},
		{"AVCaptureDevice", "isExposurePointOfInterestSupported", NO},
		{"AVCaptureDevice", "isExposureRectOfInterestSupported", NO},
		{"AVCaptureDevice", "isFaceDrivenAutoExposureEnabled", NO},
		{"AVCaptureDevice", "isFaceDrivenAutoFocusEnabled", NO},
		{"AVCaptureDevice", "isFlashActive", NO},
		{"AVCaptureDevice", "isFlashAvailable", NO},
		{"AVCaptureDevice", "isFlashModeSupported:", NO},
		{"AVCaptureDevice", "isFocusModeSupported:", NO},
		{"AVCaptureDevice", "isFocusPointOfInterestSupported", NO},
		{"AVCaptureDevice", "isFocusRectOfInterestSupported", NO},
		{"AVCaptureDevice", "isFollowingExternalSyncDevice", NO},
		{"AVCaptureDevice", "isGeometricDistortionCorrectionEnabled", NO},
		{"AVCaptureDevice", "isGeometricDistortionCorrectionSupported", NO},
		{"AVCaptureDevice", "isGlobalToneMappingEnabled", NO},
		{"AVCaptureDevice", "isLockingFocusWithCustomLensPositionSupported", NO},
		{"AVCaptureDevice", "isLockingWhiteBalanceWithCustomDeviceGainsSupported", NO},
		{"AVCaptureDevice", "isLowLightBoostEnabled", NO},
		{"AVCaptureDevice", "isLowLightBoostSupported", NO},
		{"AVCaptureDevice", "isPortraitEffectActive", NO},
		{"AVCaptureDevice", "isRampingVideoZoom", NO},
		{"AVCaptureDevice", "isSmoothAutoFocusEnabled", NO},
		{"AVCaptureDevice", "isSmoothAutoFocusSupported", NO},
		{"AVCaptureDevice", "isStudioLightActive", NO},
		{"AVCaptureDevice", "isSubjectAreaChangeMonitoringEnabled", NO},
		{"AVCaptureDevice", "isTorchActive", NO},
		{"AVCaptureDevice", "isTorchAvailable", NO},
		{"AVCaptureDevice", "isTorchModeSupported:", NO},
		{"AVCaptureDevice", "isVideoFrameDurationLocked", NO},
		{"AVCaptureDevice", "isVideoHDREnabled", NO},
		{"AVCaptureDevice", "isVirtualDevice", NO},
		{"AVCaptureDevice", "isWhiteBalanceModeSupported:", NO},
		{"AVCaptureDevice", "lensAperture", NO},
		{"AVCaptureDevice", "lensPosition", NO},
		{"AVCaptureDevice", "linkedDevices", NO},
		{"AVCaptureDevice", "maxAvailableVideoZoomFactor", NO},
		{"AVCaptureDevice", "maxExposureTargetBias", NO},
		{"AVCaptureDevice", "maxWhiteBalanceGain", NO},
		{"AVCaptureDevice", "minAvailableVideoZoomFactor", NO},
		{"AVCaptureDevice", "minExposureRectOfInterestSize", NO},
		{"AVCaptureDevice", "minExposureTargetBias", NO},
		{"AVCaptureDevice", "minFocusRectOfInterestSize", NO},
		{"AVCaptureDevice", "minSupportedExternalSyncFrameDuration", NO},
		{"AVCaptureDevice", "minSupportedLockedVideoFrameDuration", NO},
		{"AVCaptureDevice", "minimumFocusDistance", NO},
		{"AVCaptureDevice", "nominalFocalLengthIn35mmFilm", NO},
		{"AVCaptureDevice", "performEffectForReaction:", NO},
		{"AVCaptureDevice", "primaryConstituentDeviceRestrictedSwitchingBehaviorConditions", NO},
		{"AVCaptureDevice", "primaryConstituentDeviceSwitchingBehavior", NO},
		{"AVCaptureDevice", "rampToVideoZoomFactor:withRate:", NO},
		{"AVCaptureDevice", "reactionEffectsInProgress", NO},
		{"AVCaptureDevice", "setActiveColorSpace:", NO},
		{"AVCaptureDevice", "setActiveDepthDataFormat:", NO},
		{"AVCaptureDevice", "setActiveDepthDataMinFrameDuration:", NO},
		{"AVCaptureDevice", "setActiveInputSource:", NO},
		{"AVCaptureDevice", "setActiveMaxExposureDuration:", NO},
		{"AVCaptureDevice", "setAutoFocusRangeRestriction:", NO},
		{"AVCaptureDevice", "setAutoVideoFrameRateEnabled:", NO},
		{"AVCaptureDevice", "setAutomaticallyAdjustsFaceDrivenAutoExposureEnabled:", NO},
		{"AVCaptureDevice", "setAutomaticallyAdjustsFaceDrivenAutoFocusEnabled:", NO},
		{"AVCaptureDevice", "setAutomaticallyAdjustsVideoHDREnabled:", NO},
		{"AVCaptureDevice", "setAutomaticallyEnablesLowLightBoostWhenAvailable:", NO},
		{"AVCaptureDevice", "setCameraLensSmudgeDetectionEnabled:detectionInterval:", NO},
		{"AVCaptureDevice", "setCenterStageRectOfInterest:", NO},
		{"AVCaptureDevice", "setCinematicVideoFixedFocusAtPoint:focusMode:", NO},
		{"AVCaptureDevice", "setCinematicVideoTrackingFocusAtPoint:focusMode:", NO},
		{"AVCaptureDevice", "setCinematicVideoTrackingFocusWithDetectedObjectID:focusMode:", NO},
		{"AVCaptureDevice", "setDynamicAspectRatio:completionHandler:", NO},
		{"AVCaptureDevice", "setExposureMode:", NO},
		{"AVCaptureDevice", "setExposureModeCustomWithDuration:ISO:completionHandler:", NO},
		{"AVCaptureDevice", "setExposurePointOfInterest:", NO},
		{"AVCaptureDevice", "setExposureRectOfInterest:", NO},
		{"AVCaptureDevice", "setExposureTargetBias:completionHandler:", NO},
		{"AVCaptureDevice", "setFaceDrivenAutoExposureEnabled:", NO},
		{"AVCaptureDevice", "setFaceDrivenAutoFocusEnabled:", NO},
		{"AVCaptureDevice", "setFallbackPrimaryConstituentDevices:", NO},
		{"AVCaptureDevice", "setFlashMode:", NO},
		{"AVCaptureDevice", "setFocusMode:", NO},
		{"AVCaptureDevice", "setFocusModeLockedWithLensPosition:completionHandler:", NO},
		{"AVCaptureDevice", "setFocusPointOfInterest:", NO},
		{"AVCaptureDevice", "setFocusRectOfInterest:", NO},
		{"AVCaptureDevice", "setGeometricDistortionCorrectionEnabled:", NO},
		{"AVCaptureDevice", "setGlobalToneMappingEnabled:", NO},
		{"AVCaptureDevice", "setPrimaryConstituentDeviceSwitchingBehavior:restrictedSwitchingBehaviorConditions:", NO},
		{"AVCaptureDevice", "setSmoothAutoFocusEnabled:", NO},
		{"AVCaptureDevice", "setSubjectAreaChangeMonitoringEnabled:", NO},
		{"AVCaptureDevice", "setTorchMode:", NO},
		{"AVCaptureDevice", "setTorchModeOnWithLevel:error:", NO},
		{"AVCaptureDevice", "setTransportControlsPlaybackMode:speed:", NO},
		{"AVCaptureDevice", "setVideoHDREnabled:", NO},
		{"AVCaptureDevice", "setVideoZoomFactor:", NO},
		{"AVCaptureDevice", "setWhiteBalanceMode:", NO},
		{"AVCaptureDevice", "setWhiteBalanceModeLockedWithDeviceWhiteBalanceGains:completionHandler:", NO},
		{"AVCaptureDevice", "setWhiteBalanceModeLockedWithDeviceWhiteBalanceTemperatureAndTintValues:completionHandler:", NO},
		{"AVCaptureDevice", "smartFramingMonitor", NO},
		{"AVCaptureDevice", "spatialCaptureDiscomfortReasons", NO},
		{"AVCaptureDevice", "supportedFallbackPrimaryConstituentDevices", NO},
		{"AVCaptureDevice", "supportsAVCaptureSessionPreset:", NO},
		{"AVCaptureDevice", "temperatureAndTintValuesForDeviceWhiteBalanceGains:", NO},
		{"AVCaptureDevice", "torchLevel", NO},
		{"AVCaptureDevice", "torchMode", NO},
		{"AVCaptureDevice", "transportControlsPlaybackMode", NO},
		{"AVCaptureDevice", "transportControlsSpeed", NO},
		{"AVCaptureDevice", "transportControlsSupported", NO},
		{"AVCaptureDevice", "videoZoomFactor", NO},
		{"AVCaptureDevice", "virtualDeviceSwitchOverVideoZoomFactors", NO},
		{"AVCaptureDevice", "whiteBalanceMode", NO},
		{"AVCaptureDeviceFormat", "autoFocusSystem", NO},
		{"AVCaptureDeviceFormat", "defaultSimulatedAperture", NO},
		{"AVCaptureDeviceFormat", "geometricDistortionCorrectedVideoFieldOfView", NO},
		{"AVCaptureDeviceFormat", "highResolutionStillImageDimensions", NO},
		{"AVCaptureDeviceFormat", "isAutoVideoFrameRateSupported", NO},
		{"AVCaptureDeviceFormat", "isBackgroundReplacementSupported", NO},
		{"AVCaptureDeviceFormat", "isCameraLensSmudgeDetectionSupported", NO},
		{"AVCaptureDeviceFormat", "isCenterStageSupported", NO},
		{"AVCaptureDeviceFormat", "isCinematicVideoCaptureSupported", NO},
		{"AVCaptureDeviceFormat", "isEdgeLightSupported", NO},
		{"AVCaptureDeviceFormat", "isGlobalToneMappingSupported", NO},
		{"AVCaptureDeviceFormat", "isHighPhotoQualitySupported", NO},
		{"AVCaptureDeviceFormat", "isHighestPhotoQualitySupported", NO},
		{"AVCaptureDeviceFormat", "isPortraitEffectSupported", NO},
		{"AVCaptureDeviceFormat", "isPortraitEffectsMatteStillImageDeliverySupported", NO},
		{"AVCaptureDeviceFormat", "isSmartFramingSupported", NO},
		{"AVCaptureDeviceFormat", "isSpatialVideoCaptureSupported", NO},
		{"AVCaptureDeviceFormat", "isStudioLightSupported", NO},
		{"AVCaptureDeviceFormat", "isVideoBinned", NO},
		{"AVCaptureDeviceFormat", "isVideoHDRSupported", NO},
		{"AVCaptureDeviceFormat", "isVideoStabilizationModeSupported:", NO},
		{"AVCaptureDeviceFormat", "isVideoStabilizationSupported", NO},
		{"AVCaptureDeviceFormat", "maxExposureDuration", NO},
		{"AVCaptureDeviceFormat", "maxISO", NO},
		{"AVCaptureDeviceFormat", "maxSimulatedAperture", NO},
		{"AVCaptureDeviceFormat", "minExposureDuration", NO},
		{"AVCaptureDeviceFormat", "minISO", NO},
		{"AVCaptureDeviceFormat", "minSimulatedAperture", NO},
		{"AVCaptureDeviceFormat", "reactionEffectsSupported", NO},
		{"AVCaptureDeviceFormat", "secondaryNativeResolutionZoomFactors", NO},
		{"AVCaptureDeviceFormat", "supportedDepthDataFormats", NO},
		{"AVCaptureDeviceFormat", "supportedDynamicAspectRatios", NO},
		{"AVCaptureDeviceFormat", "supportedMaxPhotoDimensions", NO},
		{"AVCaptureDeviceFormat", "supportedVideoZoomFactorsForDepthDataDelivery", NO},
		{"AVCaptureDeviceFormat", "supportedVideoZoomRangesForDepthDataDelivery", NO},
		{"AVCaptureDeviceFormat", "systemRecommendedExposureBiasRange", NO},
		{"AVCaptureDeviceFormat", "systemRecommendedVideoZoomRange", NO},
		{"AVCaptureDeviceFormat", "unsupportedCaptureOutputClasses", NO},
		{"AVCaptureDeviceFormat", "videoFieldOfView", NO},
		{"AVCaptureDeviceFormat", "videoFieldOfViewForAspectRatio:geometricDistortionCorrected:", NO},
		{"AVCaptureDeviceFormat", "videoFrameRateRangeForBackgroundReplacement", NO},
		{"AVCaptureDeviceFormat", "videoFrameRateRangeForCenterStage", NO},
		{"AVCaptureDeviceFormat", "videoFrameRateRangeForCinematicVideo", NO},
		{"AVCaptureDeviceFormat", "videoFrameRateRangeForPortraitEffect", NO},
		{"AVCaptureDeviceFormat", "videoFrameRateRangeForReactionEffectsInProgress", NO},
		{"AVCaptureDeviceFormat", "videoFrameRateRangeForStudioLight", NO},
		{"AVCaptureDeviceFormat", "videoMaxZoomFactor", NO},
		{"AVCaptureDeviceFormat", "videoMaxZoomFactorForCenterStage", NO},
		{"AVCaptureDeviceFormat", "videoMaxZoomFactorForCinematicVideo", NO},
		{"AVCaptureDeviceFormat", "videoMaxZoomFactorForDepthDataDelivery", NO},
		{"AVCaptureDeviceFormat", "videoMinZoomFactorForCenterStage", NO},
		{"AVCaptureDeviceFormat", "videoMinZoomFactorForCinematicVideo", NO},
		{"AVCaptureDeviceFormat", "videoMinZoomFactorForDepthDataDelivery", NO},
		{"AVCaptureDeviceFormat", "videoZoomFactorUpscaleThreshold", NO},
		{"AVCaptureDeviceFormat", "zoomFactorsOutsideOfVideoZoomRangesForDepthDeliverySupported", NO},
		{"AVCaptureDeviceInput", "activeExternalSyncVideoFrameDuration", NO},
		{"AVCaptureDeviceInput", "activeLockedVideoFrameDuration", NO},
		{"AVCaptureDeviceInput", "externalSyncDevice", NO},
		{"AVCaptureDeviceInput", "followExternalSyncDevice:videoFrameDuration:delegate:", NO},
		{"AVCaptureDeviceInput", "isAudioZoomEnabled", NO},
		{"AVCaptureDeviceInput", "isAudioZoomSupported", NO},
		{"AVCaptureDeviceInput", "isCinematicVideoCaptureEnabled", NO},
		{"AVCaptureDeviceInput", "isCinematicVideoCaptureSupported", NO},
		{"AVCaptureDeviceInput", "isExternalSyncSupported", NO},
		{"AVCaptureDeviceInput", "isLockedVideoFrameDurationSupported", NO},
		{"AVCaptureDeviceInput", "isMultichannelAudioModeSupported:", NO},
		{"AVCaptureDeviceInput", "isWindNoiseRemovalEnabled", NO},
		{"AVCaptureDeviceInput", "isWindNoiseRemovalSupported", NO},
		{"AVCaptureDeviceInput", "multichannelAudioMode", NO},
		{"AVCaptureDeviceInput", "portsWithMediaType:sourceDeviceType:sourceDevicePosition:", NO},
		{"AVCaptureDeviceInput", "setActiveLockedVideoFrameDuration:", NO},
		{"AVCaptureDeviceInput", "setAudioZoomEnabled:", NO},
		{"AVCaptureDeviceInput", "setCinematicVideoCaptureEnabled:", NO},
		{"AVCaptureDeviceInput", "setMultichannelAudioMode:", NO},
		{"AVCaptureDeviceInput", "setSimulatedAperture:", NO},
		{"AVCaptureDeviceInput", "setUnifiedAutoExposureDefaultsEnabled:", NO},
		{"AVCaptureDeviceInput", "setVideoMinFrameDurationOverride:", NO},
		{"AVCaptureDeviceInput", "setWindNoiseRemovalEnabled:", NO},
		{"AVCaptureDeviceInput", "simulatedAperture", NO},
		{"AVCaptureDeviceInput", "unfollowExternalSyncDevice", NO},
		{"AVCaptureDeviceInput", "unifiedAutoExposureDefaultsEnabled", NO},
		{"AVCaptureDeviceInput", "videoMinFrameDurationOverride", NO},
		{"AVCaptureInputPort", "sourceDevicePosition", NO},
		{"AVCaptureInputPort", "sourceDeviceType", NO},
		{"AVCaptureOutput", "isDeferredStartEnabled", NO},
		{"AVCaptureOutput", "isDeferredStartSupported", NO},
		{"AVCaptureOutput", "metadataOutputRectOfInterestForRect:", NO},
		{"AVCaptureOutput", "rectForMetadataOutputRectOfInterest:", NO},
		{"AVCaptureOutput", "setDeferredStartEnabled:", NO},
		{"AVCaptureOutput", "transformedMetadataObjectForMetadataObject:connection:", NO},
		{"AVCaptureVideoPreviewLayer", "layerWithSessionWithNoConnection:", YES},
		{"AVCaptureVideoPreviewLayer", "automaticallyAdjustsMirroring", NO},
		{"AVCaptureVideoPreviewLayer", "captureDevicePointOfInterestForPoint:", NO},
		{"AVCaptureVideoPreviewLayer", "initWithSessionWithNoConnection:", NO},
		{"AVCaptureVideoPreviewLayer", "isDeferredStartEnabled", NO},
		{"AVCaptureVideoPreviewLayer", "isDeferredStartSupported", NO},
		{"AVCaptureVideoPreviewLayer", "isMirrored", NO},
		{"AVCaptureVideoPreviewLayer", "isMirroringSupported", NO},
		{"AVCaptureVideoPreviewLayer", "isOrientationSupported", NO},
		{"AVCaptureVideoPreviewLayer", "isPreviewing", NO},
		{"AVCaptureVideoPreviewLayer", "metadataOutputRectOfInterestForRect:", NO},
		{"AVCaptureVideoPreviewLayer", "pointForCaptureDevicePointOfInterest:", NO},
		{"AVCaptureVideoPreviewLayer", "rectForMetadataOutputRectOfInterest:", NO},
		{"AVCaptureVideoPreviewLayer", "setAutomaticallyAdjustsMirroring:", NO},
		{"AVCaptureVideoPreviewLayer", "setDeferredStartEnabled:", NO},
		{"AVCaptureVideoPreviewLayer", "setMirrored:", NO},
		{"AVCaptureVideoPreviewLayer", "setSessionWithNoConnection:", NO},
		{"AVCaptureVideoPreviewLayer", "transformedMetadataObjectForMetadataObject:", NO},
	};
	for (NSUInteger index = 0; index < sizeof(cases) / sizeof(*cases); ++index)
	{
		Class cls = NSClassFromString([NSString stringWithUTF8String: cases[index].className]);
		SEL selector = sel_registerName(cases[index].selector);
		BOOL present = cases[index].classMethod ? [cls respondsToSelector: selector] :
			[cls instancesRespondToSelector: selector];
		if (!present)
		{
			printf("FAIL %s %s\n", cases[index].className, cases[index].selector);
			++failures;
		}
	}
}

@interface CaptureCapabilityObserver : NSObject
{
@public
	NSUInteger changes;
}
@end

@implementation CaptureCapabilityObserver
- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object
	change:(NSDictionary *)change context:(void *)context
{
	++changes;
}
@end

static void checkException(void (^action)(void), NSString *expected)
{
	@try
	{
		action();
		CHECK(expected == nil);
	}
	@catch (NSException *exception)
	{
		CHECK([exception.name isEqualToString: expected]);
	}
}

static void checkSessionPreferences(AVCaptureSession *session)
{
	static const struct {
		NSString *key;
		const char *setter;
	} preferences[] = {
		{@"automaticallyConfiguresCaptureDeviceForWideColor", "setAutomaticallyConfiguresCaptureDeviceForWideColor:"},
		{@"usesApplicationAudioSession", "setUsesApplicationAudioSession:"},
		{@"automaticallyConfiguresApplicationAudioSession", "setAutomaticallyConfiguresApplicationAudioSession:"},
	};
	CaptureCapabilityObserver *observer = [[[CaptureCapabilityObserver alloc] init] autorelease];
	for (NSUInteger index = 0; index < sizeof(preferences) / sizeof(*preferences); ++index)
	{
		NSString *key = preferences[index].key;
		SEL getter = NSSelectorFromString(key);
		SEL setter = sel_registerName(preferences[index].setter);
		BOOL (*get)(id, SEL) = (void *)[session methodForSelector: getter];
		CHECK(get(session, getter));
		observer->changes = 0;
		[session addObserver: observer forKeyPath: key options: 0 context: NULL];
		// Looked up now: key-value observing replaces the setter.
		void (*set)(id, SEL, BOOL) = (void *)[session methodForSelector: setter];
		checkException(^{ set(session, setter, NO); }, nil);
		CHECK(!get(session, getter));
		CHECK(observer->changes == 1);
		[session removeObserver: observer forKeyPath: key];
	}
}

static BOOL boolValue(id object, const char *name)
{
	SEL selector = sel_registerName(name);
	BOOL (*get)(id, SEL) = (void *)[object methodForSelector: selector];
	return get(object, selector);
}

// Values that macOS 27.3 has.
static void checkConstants(void)
{
	CHECK(AVCaptureMaxAvailableTorchLevel == FLT_MAX && AVCaptureLensPositionCurrent == FLT_MAX);
	CHECK(AVCaptureExposureTargetBiasCurrent == FLT_MAX);
	CHECK(AVCaptureExposureDurationCurrent.flags == 0 && AVCaptureExposureDurationCurrent.timescale == 0);
	CHECK(AVCaptureWhiteBalanceGainsCurrent.redGain == 0 && AVCaptureWhiteBalanceGainsCurrent.blueGain == 0);
	CHECK(AVCaptureWhiteBalanceTemperatureAndTintValuesFluorescent.temperature == 4000);
	CHECK(AVCaptureWhiteBalanceTemperatureAndTintValuesDaylight.temperature == 5500);
	CHECK([AVCaptureAspectRatio16x9 isEqualToString: @"AVCaptureAspectRatio16x9"]);
	CHECK([AVCaptureDeviceTypeBuiltInDuoCamera isEqualToString: @"AVCaptureDeviceTypeBuiltInDualCamera"]);
}

static void checkWithoutCamera(void)
{
	static const char *off[] = {
		"isCenterStageEnabled", "isPortraitEffectEnabled", "isStudioLightEnabled",
		"isBackgroundReplacementEnabled", "isEdgeLightEnabled", "isEdgeLightActive",
		"reactionEffectGesturesEnabled",
	};
	Class deviceClass = [AVCaptureDevice class];
	for (NSUInteger index = 0; index < sizeof(off) / sizeof(*off); ++index)
		CHECK(!boolValue(deviceClass, off[index]));
	CHECK(boolValue(deviceClass, "reactionEffectsEnabled"));
	CHECK([AVCaptureDevice activeMicrophoneMode] == AVCaptureMicrophoneModeStandard);
	CHECK([AVCaptureDevice preferredMicrophoneMode] == AVCaptureMicrophoneModeStandard);
	CHECK([AVCaptureDevice centerStageControlMode] == AVCaptureCenterStageControlModeUser);
	SEL setCenterStage = sel_registerName("setCenterStageEnabled:");
	void (*set)(id, SEL, BOOL) = (void *)[deviceClass methodForSelector: setCenterStage];
	checkException(^{ set(deviceClass, setCenterStage, YES); }, NSInvalidArgumentException);
	[AVCaptureDevice setCenterStageControlMode: AVCaptureCenterStageControlModeApp];
	checkException(^{ set(deviceClass, setCenterStage, YES); }, nil);
	CHECK(boolValue(deviceClass, "isCenterStageEnabled"));
	checkException(^{ set(deviceClass, setCenterStage, NO); }, nil);
	[AVCaptureDevice setCenterStageControlMode: AVCaptureCenterStageControlModeUser];

	AVCaptureSession *session = [[[AVCaptureSession alloc] init] autorelease];
	checkSessionPreferences(session);
	AVCaptureVideoDataOutput *output = [[[AVCaptureVideoDataOutput alloc] init] autorelease];
	AVCaptureVideoPreviewLayer *preview = [AVCaptureVideoPreviewLayer layerWithSessionWithNoConnection: session];
	CHECK(preview.session == session && preview.connection == nil);
	CHECK(session.outputs.count == 0);
	CHECK(CGPointEqualToPoint([preview captureDevicePointOfInterestForPoint: CGPointMake(10, 20)], CGPointZero));

	SEL supported = sel_registerName("isDeferredStartSupported");
	SEL enabled = sel_registerName("isDeferredStartEnabled");
	SEL setEnabled = sel_registerName("setDeferredStartEnabled:");
	for (id target in @[output, preview])
	{
		BOOL (*getSupported)(id, SEL) = (void *)[target methodForSelector: supported];
		BOOL (*getEnabled)(id, SEL) = (void *)[target methodForSelector: enabled];
		void (*setStart)(id, SEL, BOOL) = (void *)[target methodForSelector: setEnabled];
		CHECK(!getSupported(target, supported));
		CHECK(!getEnabled(target, enabled));
		checkException(^{ setStart(target, setEnabled, NO); }, nil);
		checkException(^{ setStart(target, setEnabled, YES); }, NSInvalidArgumentException);
	}
}

// A preview layer gets pictures, both with the connection that its session makes and with one that is added by hand.
static void checkPreview(AVCaptureDevice *device, BOOL manual)
{
	AVCaptureSession *session = [[[AVCaptureSession alloc] init] autorelease];
	AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice: device error: NULL];
	AVCaptureVideoPreviewLayer *preview;
	if (manual)
	{
		[session addInputWithNoConnections: input];
		preview = [AVCaptureVideoPreviewLayer layerWithSessionWithNoConnection: session];
		[session addConnection: [AVCaptureConnection connectionWithInputPort: [input.ports firstObject]
			videoPreviewLayer: preview]];
	}
	else
	{
		[session addInput: input];
		preview = [AVCaptureVideoPreviewLayer layerWithSession: session];
	}
	preview.frame = CGRectMake(0, 0, 100, 100);
	[session startRunning];
	CHECK(preview.connection.videoPreviewLayer == preview && preview.connection.output == nil);
	NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow: 5];
	while (!preview.contents && [deadline timeIntervalSinceNow] > 0)
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.05]];
	CHECK(preview.contents != nil);
	// The middle of the layer is the middle of the picture.
	CGPoint middle = [preview captureDevicePointOfInterestForPoint: CGPointMake(50, 50)];
	CHECK(middle.x == 0.5 && middle.y == 0.5);
	[session stopRunning];
	preview.session = nil;
}

static void checkCamera(AVCaptureDevice *device)
{
	CHECK(device.connected);
	CHECK(!device.suspended);
	CHECK(device.linkedDevices.count == 0);
	CHECK(device.inputSources.count == 0);
	CHECK(device.activeInputSource == nil);
	CHECK(!device.hasFlash && !device.hasTorch);
	CHECK(![device isFocusModeSupported: AVCaptureFocusModeAutoFocus]);
	CHECK(![device isExposureModeSupported: AVCaptureExposureModeAutoExpose]);
	CHECK(![device isWhiteBalanceModeSupported: AVCaptureWhiteBalanceModeAutoWhiteBalance]);
	CHECK([device supportsAVCaptureSessionPreset: AVCaptureSessionPresetInputPriority]);

	AVCaptureDeviceFormat *format = device.activeFormat;
	CHECK(format != nil);
	CHECK(!format.centerStageSupported && !format.portraitEffectSupported && !boolValue(format, "isVideoHDRSupported"));
	CHECK(!format.reactionEffectsSupported);
	CHECK(!CMTIME_IS_VALID(device.minSupportedLockedVideoFrameDuration));

	static const char *fixedZoom = "setVideoZoomFactor:";
	SEL zoom = sel_registerName(fixedZoom);
	void (*setZoom)(id, SEL, CGFloat) = (void *)[device methodForSelector: zoom];
	checkException(^{ setZoom(device, zoom, 1); }, NSGenericException);
	checkException(^{ device.focusMode = AVCaptureFocusModeAutoFocus; }, NSGenericException);

	NSError *error = nil;
	BOOL locked = [device lockForConfiguration: &error];
	CHECK(locked);
	if (!locked)
		return;
	checkException(^{ setZoom(device, zoom, 1); }, nil);
	checkException(^{ setZoom(device, zoom, 2); }, NSRangeException);
	checkException(^{ device.focusMode = AVCaptureFocusModeAutoFocus; }, NSInvalidArgumentException);
	// The mode that the camera has anyway is accepted.
	checkException(^{ device.focusMode = AVCaptureFocusModeLocked; }, nil);
	__block unsigned handled = 0;
	SEL bias = sel_registerName("setExposureTargetBias:completionHandler:");
	void (*setBias)(id, SEL, float, void (^)(CMTime)) = (void *)[device methodForSelector: bias];
	checkException(^{ setBias(device, bias, 0, ^(CMTime time) { ++handled; }); }, nil);
	checkException(^{ setBias(device, bias, 1, ^(CMTime time) { ++handled; }); }, NSRangeException);
	CHECK(handled == 0);
	NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow: 2];
	while (!handled && [deadline timeIntervalSinceNow] > 0)
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
	CHECK(handled == 1);
	// The lock belongs to the device, not to the thread that took it.
	dispatch_group_t group = dispatch_group_create();
	dispatch_group_async(group, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		checkException(^{ setZoom(device, zoom, 1); }, nil);
	});
	dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
	dispatch_release(group);
	[device unlockForConfiguration];
	checkException(^{ setZoom(device, zoom, 1); }, NSGenericException);

	AVCaptureSession *session = [[[AVCaptureSession alloc] init] autorelease];
	AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice: device error: &error];
	CHECK(input && input.ports.count == 1);
	if (!input.ports.count)
		return;
	[session addInputWithNoConnections: input];

	AVCaptureVideoDataOutput *output = [[[AVCaptureVideoDataOutput alloc] init] autorelease];
	[session addOutputWithNoConnections: output];
	CHECK(session.connections.count == 0);
	AVCaptureConnection *connection = [AVCaptureConnection connectionWithInputPorts: input.ports output: output];
	CHECK(connection.output == output && [connection.inputPorts isEqualToArray: input.ports]);
	CHECK([session canAddConnection: connection]);
	[session addConnection: connection];
	CHECK([output.connections firstObject] == connection);

	AVCaptureVideoPreviewLayer *preview = [AVCaptureVideoPreviewLayer layerWithSessionWithNoConnection: session];
	AVCaptureConnection *previewConnection = [AVCaptureConnection connectionWithInputPort: [input.ports firstObject]
		videoPreviewLayer: preview];
	CHECK(previewConnection.videoPreviewLayer == preview && previewConnection.output == nil);
	CHECK([session canAddConnection: previewConnection]);
	[session addConnection: previewConnection];
	CHECK(preview.connection == previewConnection);
	[preview setSessionWithNoConnection: session];
	CHECK(preview.connection == nil && session.connections.count == 1);
	[session removeConnection: connection];
	CHECK(output.connections.count == 0);

	checkPreview(device, NO);
	checkPreview(device, YES);
}

// --camera: also take pictures from the default camera. ctest runs the test without it, and then no camera is looked for.
int main(int argc, char **argv)
{
	@autoreleasepool
	{
		checkSelectors();
		if (failures)
			return EXIT_FAILURE;
		checkConstants();
		checkWithoutCamera();
		AVCaptureDevice *camera = argc > 1 && !strcmp(argv[1], "--camera")
			? [AVCaptureDevice defaultDeviceWithMediaType: AVMediaTypeVideo] : nil;
		if (camera)
			checkCamera(camera);
		else
			puts("no camera: skipped part");
	}
	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
