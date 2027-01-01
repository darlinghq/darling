/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <ARKitFoundation/ARKitFoundation.h>
#import <darling-stub-forwarding.h>
#include <errno.h>
#include <stdio.h>

#if __has_feature(objc_arc)
#error "ARKitFoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

ARKITFOUNDATION_EXPORT NSString * const ARDeviceWornStatusResourceKey = @"arkit/gaze/device_worn_status_key";
ARKITFOUNDATION_EXPORT NSString * const ARGazeCoachingResourceKey = @"arkit/gaze/coaching_data_key";
ARKITFOUNDATION_EXPORT NSString * const ARGazeDataSharedResourceKey = @"gaze_data_shared_resource";

/* GUESS: upstream version symbol values were not probed; placeholder values. */
ARKITFOUNDATION_EXPORT const double ARKitFoundationVersionNumber = 1.0;
ARKITFOUNDATION_EXPORT const unsigned char ARKitFoundationVersionString[] = "1.0.0";

static void *arkitf_stub_log(const char *sym)
{
	int saved_errno = errno;
	fprintf(stderr, "Stub called: %s (ARKitFoundation)\n", sym);
	errno = saved_errno;
	return NULL;
}

/* GUESS: exact signatures, parameter counts, and return types unknown;
 * _ARGazeDataDictionaryClassesSet kind (function vs data) unconfirmed;
 * *GetSize returning 0 vs non-zero allocation size unknown. */
#define ARKITF_STUB_FN(name) \
	ARKITFOUNDATION_EXPORT void *name(void) { return arkitf_stub_log("_" #name); }

ARKITF_STUB_FN(ARAdaptiveRegistrationInfoDataToDictionary)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoGetDeviceToCompositorHomographySource)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoGetDeviceToEye)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoGetEyeClampNormal)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoGetEyeClampOrigin)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoGetHomographyMitigationNearToFarModeFactor)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoGetHomographyMitigationWasApplied)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoSetDeviceToCompositorHomographySource)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoSetDeviceToEye)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoSetEyeClampNormal)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoSetEyeClampOrigin)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoSetHomographyMitigationNearToFarModeFactor)
ARKITF_STUB_FN(ARAdaptiveRegistrationInfoSetHomographyMitigationWasApplied)
ARKITF_STUB_FN(ARDictionaryToAdaptiveRegistrationInfo)

ARKITF_STUB_FN(ARCoachingSuggestionAsString)
ARKITF_STUB_FN(ARDeviceWornAlloc)
ARKITF_STUB_FN(ARDeviceWornCopy)
ARKITF_STUB_FN(ARDeviceWornFree)
ARKITF_STUB_FN(ARDeviceWornGetSize)
ARKITF_STUB_FN(ARDeviceWornGetStatus)

ARKITF_STUB_FN(AREyeCopy)
ARKITF_STUB_FN(AREyeGetCorneaToLensDistance)
ARKITF_STUB_FN(AREyeGetEntrancePupilCenter)
ARKITF_STUB_FN(AREyeGetEyeOpenness)
ARKITF_STUB_FN(AREyeGetEyePositionStatus)
ARKITF_STUB_FN(AREyeGetEyeRelief)
ARKITF_STUB_FN(AREyeGetEyeReliefFiltered)
ARKITF_STUB_FN(AREyeGetEyeTrackingLossDuration)
ARKITF_STUB_FN(AREyeGetEyeballCenter)
ARKITF_STUB_FN(AREyeGetEyeballCenterFiltered)
ARKITF_STUB_FN(AREyeGetEyeballCenterOffset)
ARKITF_STUB_FN(AREyeGetEyeballCenterOffsetFiltered)
ARKITF_STUB_FN(AREyeGetFilteredEyeRelief)
ARKITF_STUB_FN(AREyeGetFilteredEyeballCenter)
ARKITF_STUB_FN(AREyeGetFilteredEyeballCenterOffset)
ARKITF_STUB_FN(AREyeGetFilteredTotalEyeRelief)
ARKITF_STUB_FN(AREyeGetGazeDirection)
ARKITF_STUB_FN(AREyeGetGazeEyeType)
ARKITF_STUB_FN(AREyeGetGazeOrigin)
ARKITF_STUB_FN(AREyeGetGazePerceivedDirection)
ARKITF_STUB_FN(AREyeGetGazePerceivedOrigin)
ARKITF_STUB_FN(AREyeGetGazeSmarterPerceivedDirection)
ARKITF_STUB_FN(AREyeGetGazeSmarterPerceivedOrigin)
ARKITF_STUB_FN(AREyeGetGazeTrackingState)
ARKITF_STUB_FN(AREyeGetGazeTrackingStateReason)
ARKITF_STUB_FN(AREyeGetGazeUncertainty)
ARKITF_STUB_FN(AREyeGetGazeValidity)
ARKITF_STUB_FN(AREyeGetHasContactLensDrifted)
ARKITF_STUB_FN(AREyeGetIsEnrolled)
ARKITF_STUB_FN(AREyeGetLatencyState)
ARKITF_STUB_FN(AREyeGetPupilCenter)
ARKITF_STUB_FN(AREyeGetPupilDiameter)
ARKITF_STUB_FN(AREyeGetPupilSizeCategory)
ARKITF_STUB_FN(AREyeGetSize)
ARKITF_STUB_FN(AREyeGetTimestamp)
ARKITF_STUB_FN(AREyeGetTotalEyeRelief)
ARKITF_STUB_FN(AREyeGetTotalEyeReliefFiltered)
ARKITF_STUB_FN(AREyeSetEyeOpenness)
ARKITF_STUB_FN(AREyeSetEyeRelief)
ARKITF_STUB_FN(AREyeSetEyeTrackingLossDuration)
ARKITF_STUB_FN(AREyeSetEyeType)
ARKITF_STUB_FN(AREyeSetEyeballCenter)
ARKITF_STUB_FN(AREyeSetEyeballCenterOffset)
ARKITF_STUB_FN(AREyeSetGazeDirection)
ARKITF_STUB_FN(AREyeSetGazeOrigin)
ARKITF_STUB_FN(AREyeSetGazeSmarterPerceivedDirection)
ARKITF_STUB_FN(AREyeSetGazeSmarterPerceivedOrigin)
ARKITF_STUB_FN(AREyeSetGazeTrackingState)
ARKITF_STUB_FN(AREyeSetGazeTrackingStateReason)
ARKITF_STUB_FN(AREyeSetGazeUncertainty)
ARKITF_STUB_FN(AREyeSetGazeValidity)
ARKITF_STUB_FN(AREyeSetLatencyState)
ARKITF_STUB_FN(AREyeSetPupilCenter)
ARKITF_STUB_FN(AREyeSetPupilDiameter)
ARKITF_STUB_FN(AREyeSetTimestamp)
ARKITF_STUB_FN(AREyeSetTotalEyeRelief)

ARKITF_STUB_FN(ARGazeCoachingAlloc)
ARKITF_STUB_FN(ARGazeCoachingCopy)
ARKITF_STUB_FN(ARGazeCoachingDataIsEqual)
ARKITF_STUB_FN(ARGazeCoachingFree)
ARKITF_STUB_FN(ARGazeCoachingGetPrimaryCoachingSuggestion)
ARKITF_STUB_FN(ARGazeCoachingGetSize)
ARKITF_STUB_FN(ARGazeCoachingGetVerticalCoachingSuggestion)

ARKITF_STUB_FN(ARGazeAlloc)
ARKITF_STUB_FN(ARGazeAllocWithDictionary)
ARKITF_STUB_FN(ARGazeCopy)
ARKITF_STUB_FN(ARGazeDataDictionaryClassesSet)
ARKITF_STUB_FN(ARGazeFree)
ARKITF_STUB_FN(ARGazeGetAccessibilityMode)
ARKITF_STUB_FN(ARGazeGetAdaptiveRegistrationInfo)
ARKITF_STUB_FN(ARGazeGetBinocularGazeDirection)
ARKITF_STUB_FN(ARGazeGetBinocularGazeOrigin)
ARKITF_STUB_FN(ARGazeGetBinocularGazePerceivedDirection)
ARKITF_STUB_FN(ARGazeGetBinocularGazePerceivedOrigin)
ARKITF_STUB_FN(ARGazeGetBinocularGazeTrackingState)
ARKITF_STUB_FN(ARGazeGetBinocularGazeUncertainty)
ARKITF_STUB_FN(ARGazeGetBinocularGazeValidity)
ARKITF_STUB_FN(ARGazeGetEyeRefForEye)
ARKITF_STUB_FN(ARGazeGetFrameId)
ARKITF_STUB_FN(ARGazeGetIODFiltered)
ARKITF_STUB_FN(ARGazeGetIsClipOnDetected)
ARKITF_STUB_FN(ARGazeGetIsDeviceOnHead)
ARKITF_STUB_FN(ARGazeGetIsEnrolled)
ARKITF_STUB_FN(ARGazeGetIsEyeBoxCoachingEyeModelAsserted)
ARKITF_STUB_FN(ARGazeGetIsIODRefinementEyeModelAsserted)
ARKITF_STUB_FN(ARGazeGetIsNominalEyeModelAsserted)
ARKITF_STUB_FN(ARGazeGetMotionState)
ARKITF_STUB_FN(ARGazeGetPreferredCamera)
ARKITF_STUB_FN(ARGazeGetSize)
ARKITF_STUB_FN(ARGazeGetUpdateTimestamp)
ARKITF_STUB_FN(ARGazeGetUsedCamera)
ARKITF_STUB_FN(ARGazeGetWorldFromDevice)
ARKITF_STUB_FN(ARGazeSetAccessibilityMode)
ARKITF_STUB_FN(ARGazeSetAllTimestamps)
ARKITF_STUB_FN(ARGazeSetBinocularGazeDirection)
ARKITF_STUB_FN(ARGazeSetBinocularGazeOrigin)
ARKITF_STUB_FN(ARGazeSetBinocularGazeTrackingState)
ARKITF_STUB_FN(ARGazeSetBinocularGazeUncertainty)
ARKITF_STUB_FN(ARGazeSetBinocularGazeValidity)
ARKITF_STUB_FN(ARGazeSetEyeDataForEye)
ARKITF_STUB_FN(ARGazeSetFrameId)
ARKITF_STUB_FN(ARGazeSetNominalValues)
ARKITF_STUB_FN(ARGazeSetNominalValuesWithIOD)
ARKITF_STUB_FN(ARGazeSetPreferredCamera)
ARKITF_STUB_FN(ARGazeSetUpdateTimestamp)
ARKITF_STUB_FN(ARGazeSetUsedCamera)
ARKITF_STUB_FN(ARGazeSetWorldFromDevice)
ARKITF_STUB_FN(ARGazeToDictionary)
ARKITF_STUB_FN(ARGazeUpdateWithDictionary)

ARKITF_STUB_FN(ARInstrumentsValueFromConciseClipOnState)
ARKITF_STUB_FN(NSStringFromConciseClipOnState)
ARKITF_STUB_FN(NSStringFromEyePupilSizeCategory)
ARKITF_STUB_FN(NSStringFromGazeAccessibilityMode)
ARKITF_STUB_FN(NSStringFromGazeCameraType)
ARKITF_STUB_FN(NSStringFromGazeLatencyState)
ARKITF_STUB_FN(NSStringFromGazeMotionState)
ARKITF_STUB_FN(NSStringFromGazeTrackingState)
ARKITF_STUB_FN(NSStringFromGazeTrackingStateReason)

#define ARKITF_FWD_CLASS(Cls) \
	ARKITFOUNDATION_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

ARKITF_FWD_CLASS(ARClipOnSystemState)
ARKITF_FWD_CLASS(ARGazeCalibrationPointResult)
ARKITF_FWD_CLASS(ARGazeEnrollmentFeedbackResult)
ARKITF_FWD_CLASS(ARGazeEnrollmentFixationCandidate)
ARKITF_FWD_CLASS(ARGazeEnrollmentFixationCandidateResult)
ARKITF_FWD_CLASS(ARGazeEnrollmentPointResult)
ARKITF_FWD_CLASS(ARGazeValidationPointResult)
