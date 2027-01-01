/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef ARKITFOUNDATION_H
#define ARKITFOUNDATION_H

#import <Foundation/Foundation.h>

#ifndef ARKITFOUNDATION_EXPORT
#define ARKITFOUNDATION_EXPORT __attribute__((visibility("default")))
#endif

extern ARKITFOUNDATION_EXPORT NSString * const ARDeviceWornStatusResourceKey;
extern ARKITFOUNDATION_EXPORT NSString * const ARGazeCoachingResourceKey;
extern ARKITFOUNDATION_EXPORT NSString * const ARGazeDataSharedResourceKey;

/* GUESS: upstream version symbol values were not probed; placeholder values. */
extern ARKITFOUNDATION_EXPORT const double ARKitFoundationVersionNumber;
extern ARKITFOUNDATION_EXPORT const unsigned char ARKitFoundationVersionString[];

/* GUESS: exact signatures, parameter counts, and return types unknown;
 * _ARGazeDataDictionaryClassesSet kind (function vs data) unconfirmed;
 * *GetSize returning 0 vs non-zero allocation size unknown. */
#ifdef __cplusplus
extern "C" {
#endif
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoDataToDictionary(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoGetDeviceToCompositorHomographySource(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoGetDeviceToEye(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoGetEyeClampNormal(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoGetEyeClampOrigin(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoGetHomographyMitigationNearToFarModeFactor(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoGetHomographyMitigationWasApplied(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoSetDeviceToCompositorHomographySource(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoSetDeviceToEye(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoSetEyeClampNormal(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoSetEyeClampOrigin(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoSetHomographyMitigationNearToFarModeFactor(void);
extern ARKITFOUNDATION_EXPORT void *ARAdaptiveRegistrationInfoSetHomographyMitigationWasApplied(void);
extern ARKITFOUNDATION_EXPORT void *ARDictionaryToAdaptiveRegistrationInfo(void);

extern ARKITFOUNDATION_EXPORT void *ARCoachingSuggestionAsString(void);
extern ARKITFOUNDATION_EXPORT void *ARDeviceWornAlloc(void);
extern ARKITFOUNDATION_EXPORT void *ARDeviceWornCopy(void);
extern ARKITFOUNDATION_EXPORT void *ARDeviceWornFree(void);
extern ARKITFOUNDATION_EXPORT void *ARDeviceWornGetSize(void);
extern ARKITFOUNDATION_EXPORT void *ARDeviceWornGetStatus(void);

extern ARKITFOUNDATION_EXPORT void *AREyeCopy(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetCorneaToLensDistance(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEntrancePupilCenter(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyeOpenness(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyePositionStatus(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyeRelief(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyeReliefFiltered(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyeTrackingLossDuration(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyeballCenter(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyeballCenterFiltered(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyeballCenterOffset(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetEyeballCenterOffsetFiltered(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetFilteredEyeRelief(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetFilteredEyeballCenter(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetFilteredEyeballCenterOffset(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetFilteredTotalEyeRelief(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeDirection(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeEyeType(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeOrigin(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazePerceivedDirection(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazePerceivedOrigin(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeSmarterPerceivedDirection(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeSmarterPerceivedOrigin(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeTrackingState(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeTrackingStateReason(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeUncertainty(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetGazeValidity(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetHasContactLensDrifted(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetIsEnrolled(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetLatencyState(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetPupilCenter(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetPupilDiameter(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetPupilSizeCategory(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetSize(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetTimestamp(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetTotalEyeRelief(void);
extern ARKITFOUNDATION_EXPORT void *AREyeGetTotalEyeReliefFiltered(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetEyeOpenness(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetEyeRelief(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetEyeTrackingLossDuration(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetEyeType(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetEyeballCenter(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetEyeballCenterOffset(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetGazeDirection(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetGazeOrigin(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetGazeSmarterPerceivedDirection(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetGazeSmarterPerceivedOrigin(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetGazeTrackingState(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetGazeTrackingStateReason(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetGazeUncertainty(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetGazeValidity(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetLatencyState(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetPupilCenter(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetPupilDiameter(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetTimestamp(void);
extern ARKITFOUNDATION_EXPORT void *AREyeSetTotalEyeRelief(void);

extern ARKITFOUNDATION_EXPORT void *ARGazeCoachingAlloc(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeCoachingCopy(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeCoachingDataIsEqual(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeCoachingFree(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeCoachingGetPrimaryCoachingSuggestion(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeCoachingGetSize(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeCoachingGetVerticalCoachingSuggestion(void);

extern ARKITFOUNDATION_EXPORT void *ARGazeAlloc(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeAllocWithDictionary(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeCopy(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeDataDictionaryClassesSet(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeFree(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetAccessibilityMode(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetAdaptiveRegistrationInfo(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetBinocularGazeDirection(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetBinocularGazeOrigin(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetBinocularGazePerceivedDirection(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetBinocularGazePerceivedOrigin(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetBinocularGazeTrackingState(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetBinocularGazeUncertainty(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetBinocularGazeValidity(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetEyeRefForEye(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetFrameId(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetIODFiltered(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetIsClipOnDetected(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetIsDeviceOnHead(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetIsEnrolled(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetIsEyeBoxCoachingEyeModelAsserted(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetIsIODRefinementEyeModelAsserted(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetIsNominalEyeModelAsserted(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetMotionState(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetPreferredCamera(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetSize(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetUpdateTimestamp(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetUsedCamera(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeGetWorldFromDevice(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetAccessibilityMode(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetAllTimestamps(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetBinocularGazeDirection(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetBinocularGazeOrigin(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetBinocularGazeTrackingState(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetBinocularGazeUncertainty(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetBinocularGazeValidity(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetEyeDataForEye(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetFrameId(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetNominalValues(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetNominalValuesWithIOD(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetPreferredCamera(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetUpdateTimestamp(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetUsedCamera(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeSetWorldFromDevice(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeToDictionary(void);
extern ARKITFOUNDATION_EXPORT void *ARGazeUpdateWithDictionary(void);

extern ARKITFOUNDATION_EXPORT void *ARInstrumentsValueFromConciseClipOnState(void);
extern ARKITFOUNDATION_EXPORT void *NSStringFromConciseClipOnState(void);
extern ARKITFOUNDATION_EXPORT void *NSStringFromEyePupilSizeCategory(void);
extern ARKITFOUNDATION_EXPORT void *NSStringFromGazeAccessibilityMode(void);
extern ARKITFOUNDATION_EXPORT void *NSStringFromGazeCameraType(void);
extern ARKITFOUNDATION_EXPORT void *NSStringFromGazeLatencyState(void);
extern ARKITFOUNDATION_EXPORT void *NSStringFromGazeMotionState(void);
extern ARKITFOUNDATION_EXPORT void *NSStringFromGazeTrackingState(void);
extern ARKITFOUNDATION_EXPORT void *NSStringFromGazeTrackingStateReason(void);
#ifdef __cplusplus
}
#endif

ARKITFOUNDATION_EXPORT
@interface ARClipOnSystemState : NSObject
@end

ARKITFOUNDATION_EXPORT
@interface ARGazeCalibrationPointResult : NSObject
@end

ARKITFOUNDATION_EXPORT
@interface ARGazeEnrollmentFeedbackResult : NSObject
@end

ARKITFOUNDATION_EXPORT
@interface ARGazeEnrollmentFixationCandidate : NSObject
@end

ARKITFOUNDATION_EXPORT
@interface ARGazeEnrollmentFixationCandidateResult : NSObject
@end

ARKITFOUNDATION_EXPORT
@interface ARGazeEnrollmentPointResult : NSObject
@end

ARKITFOUNDATION_EXPORT
@interface ARGazeValidationPointResult : NSObject
@end

#endif
