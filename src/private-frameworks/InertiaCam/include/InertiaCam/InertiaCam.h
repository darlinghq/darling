/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef _INERTIACAM_H_
#define _INERTIACAM_H_

#import <Foundation/Foundation.h>

#ifdef __cplusplus
extern "C" {
#endif

/* String constants (56 symbols; exact values from Rung 4 black-box guest probe) */
extern NSString *const ICErrorDomain;
extern NSString *const IC_ANALYTICS_SOURCETYPE_LIVEPHOTO;
extern NSString *const IC_ANALYTICS_SOURCETYPE_OTHERVIDEO;
extern NSString *const IC_A_CALC_4DOF_POSES;
extern NSString *const IC_A_COLLECT_FEATURE_POINTS;
extern NSString *const IC_A_CONVERTED_FROM_BOUNDS;
extern NSString *const IC_A_CROP_RECT;
extern NSString *const IC_A_DISABLE_GPU_STABILIZATION;
extern NSString *const IC_A_FLIP_Y_COORDS;
extern NSString *const IC_A_FRAMEINSTRUCTIONS;
extern NSString *const IC_A_FRAMETRANSFORM_HOMOGRAPHY;
extern NSString *const IC_A_FRAMETRANSFORM_RAWTIME;
extern NSString *const IC_A_HOMOGRAPHIES_INVERTED;
extern NSString *const IC_A_HOMOGRAPHIES_MAP_TO_REFERENCE;
extern NSString *const IC_A_INPUT_IMAGE_BOUNDS;
extern NSString *const IC_A_LOOP_CLOSURE_PTS;
extern NSString *const IC_A_OPTIMIZE_FOR_MEMORY;
extern NSString *const IC_A_PREROLL_FRAME_COUNT;
extern NSString *const IC_A_REQUESTED_CROP_RECT;
extern NSString *const IC_A_RESULT_DELEGATE;
extern NSString *const IC_A_SOURCE_SIZE;
extern NSString *const IC_A_STAT_FRAME_COUNT;
extern NSString *const IC_A_STAT_FRAME_MATCH_CONFIDENCE;
extern NSString *const IC_A_STAT_MOVIE_DIMENSIONS;
extern NSString *const IC_A_TRIM_DURATION;
extern NSString *const IC_A_TRIM_START_TIME;
extern NSString *const IC_C_CROP_ASPECT_RATIO;
extern NSString *const IC_C_CROP_FRACTION;
extern NSString *const IC_C_DISABLE_CROP;
extern NSString *const IC_C_DISABLE_GAUSSIAN;
extern NSString *const IC_C_FIRST_INDEX;
extern NSString *const IC_C_FREE_ASPECT_RATIO;
extern NSString *const IC_C_KERNEL_LENGTH;
extern NSString *const IC_C_L1_CENTER_TARGETS;
extern NSString *const IC_C_L1_DISABLE_AREA_CONSTRAINT;
extern NSString *const IC_C_L1_DISABLE_SIDELENGTH_CONSTRAINT;
extern NSString *const IC_C_L1_PATH_CONSTRAINTS;
extern NSString *const IC_C_L1_SALIENT_RECTS;
extern NSString *const IC_C_L1_USE_4DOF_POSES;
extern NSString *const IC_C_L1_WINDOW_LENGTH;
extern NSString *const IC_C_L1_WINDOW_STRIDE;
extern NSString *const IC_C_LAST_INDEX;
extern NSString *const IC_C_MOTION_BLUR_VECTOR;
extern NSString *const IC_C_REF_INDEX;
extern NSString *const IC_D_CALC_TRIPOD_CONFIDENCE;
extern NSString *const IC_D_HOMOGRAPHY_METRICS;
extern NSString *const IC_D_L1_CONSTRAINT_VIOLATIONS;
extern NSString *const IC_D_L1_CORRECTION_MAGNITUDE;
extern NSString *const IC_D_L1_CROP_CONSTRAINT_VIOLATION;
extern NSString *const IC_D_L1_FIRST_DERIV;
extern NSString *const IC_D_L1_OBJECTIVE;
extern NSString *const IC_D_L1_SALIENCY_CONSTRAINT_VIOLATION;
extern NSString *const IC_D_L1_SECOND_DERIV;
extern NSString *const IC_D_L1_SMOOTHNESS_METRICS;
extern NSString *const IC_D_L1_THIRD_DERIV;
extern NSString *const IC_D_PER_FRAME_FEATURES;

/* Non-ObjC data symbols (GUESS: kind, size, and contents UNKNOWN) */
extern const unsigned char inertiaCamMetalLibStart[1];
extern const unsigned char inertiaCamMetalLibEnd[1];

/* C functions (all 36 signatures and semantics UNKNOWN; conservative GUESS stubs) */
void *CreateCorrectionHomographiesWithNewImageCoordinates(void);
void *ICAnalysisAddFrame(void);
void *ICAnalysisInit(void);
void *ICAnalysisStopAndGetResult(void);
void *ICAnalyzeInputMotion(void);
void *ICCalcCanDoTripod(void);
void *ICCalcCinematicL1AddData(void);
void *ICCalcCinematicL1Corrections(void);
void *ICCalcCinematicL1Init(void);
void *ICCalcCinematicL1StopAndGetResult(void);
void *ICCalcPassThruCorrections(void);
void *ICCalcSmoothingCorrections(void);
void *ICCalcTripodCorrections(void);
void *ICChangeCorrectionsForDimensions(void);
void *ICCorrectionCopyAndExtend(void);
void *ICCreateCorrectionHomographiesWithNewImageCoordinates(void);
void *ICDebugExpWriteVideoWithHomographies(void);
void *ICDestroyResult(void);
void *ICFillHomographyGaps(void);
void *ICFillMotionBlurVectorGaps(void);
void *ICGetAnalysisConfidence(void);
void *ICGetAnomalyScore(void);
void *ICGetCoordinateShiftedHomographies(void);
void *ICGetCorrectionResultCropData(void);
void *ICGetCorrectionsResultOptionalData(void);
void *ICGetIdentityHomographies(void);
void *ICGetRecordIndexForTime(void);
void *ICGetResultConfidence(void);
void *ICGetResultFramePresentationTimes(void);
void *ICGetResultHomographies(void);
void *ICGetResultOptionalData(void);
void *ICGetResultStats(void);
void *ICLiveAnalysisApplyFrameCorrection(void);
void *ICStoreAnalyticsViaDodML(void);
void *ICSynthesizeAnalysis(void);
void *ICSynthesizeCorrections(void);

#ifdef __cplusplus
}
#endif

/*
 * Objective-C class ICFlowControlBasic (super=NSObject, LP64 instanceSize=24
 * from Rung 4 probe). Both exported ivars use @public void * (GUESS types) so
 * LP64 emits both _OBJC_IVAR_ symbols and totals 8 + 8 + 8 = 24 bytes.
 */
__attribute__((visibility("default")))
@interface ICFlowControlBasic : NSObject {
@public
	void *reportProgress;
	void *shouldBeCanceled;
}
@end

#endif /* _INERTIACAM_H_ */
