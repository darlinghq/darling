/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <InertiaCam/InertiaCam.h>
#include <stddef.h>

#define IC_EXPORT __attribute__((visibility("default")))

/* String constants (56 symbols; exact values from Rung 4 black-box guest probe) */
IC_EXPORT NSString *const ICErrorDomain = @"InertiaCamErrorDomain";
IC_EXPORT NSString *const IC_ANALYTICS_SOURCETYPE_LIVEPHOTO = @"analytics sourcetype livephoto";
IC_EXPORT NSString *const IC_ANALYTICS_SOURCETYPE_OTHERVIDEO = @"analytics sourcetype othervideo";
IC_EXPORT NSString *const IC_A_CALC_4DOF_POSES = @"calculate 4dof camera poses";
IC_EXPORT NSString *const IC_A_COLLECT_FEATURE_POINTS = @"analysis collect feature points";
IC_EXPORT NSString *const IC_A_CONVERTED_FROM_BOUNDS = @"convertedFromInputBounds";
IC_EXPORT NSString *const IC_A_CROP_RECT = @"stabCropRect";
IC_EXPORT NSString *const IC_A_DISABLE_GPU_STABILIZATION = @"analysis disable gpu stabilization";
IC_EXPORT NSString *const IC_A_FLIP_Y_COORDS = @"flip y coordinates";
IC_EXPORT NSString *const IC_A_FRAMEINSTRUCTIONS = @"frameInstructions";
IC_EXPORT NSString *const IC_A_FRAMETRANSFORM_HOMOGRAPHY = @"homography";
IC_EXPORT NSString *const IC_A_FRAMETRANSFORM_RAWTIME = @"rawTime";
IC_EXPORT NSString *const IC_A_HOMOGRAPHIES_INVERTED = @"homographies are inverted";
IC_EXPORT NSString *const IC_A_HOMOGRAPHIES_MAP_TO_REFERENCE = @"homographies map to reference";
IC_EXPORT NSString *const IC_A_INPUT_IMAGE_BOUNDS = @"inputBounds";
IC_EXPORT NSString *const IC_A_LOOP_CLOSURE_PTS = @"analysis loop closure points";
IC_EXPORT NSString *const IC_A_OPTIMIZE_FOR_MEMORY = @"analysis optimize for memory";
IC_EXPORT NSString *const IC_A_PREROLL_FRAME_COUNT = @"analysis preroll frame count";
IC_EXPORT NSString *const IC_A_REQUESTED_CROP_RECT = @"requested crop rect conversion";
IC_EXPORT NSString *const IC_A_RESULT_DELEGATE = @"ic result delegate";
IC_EXPORT NSString *const IC_A_SOURCE_SIZE = @"sourceSize";
IC_EXPORT NSString *const IC_A_STAT_FRAME_COUNT = @"analysis result frame count";
IC_EXPORT NSString *const IC_A_STAT_FRAME_MATCH_CONFIDENCE = @"analysis frame match confidence";
IC_EXPORT NSString *const IC_A_STAT_MOVIE_DIMENSIONS = @"analysis result movie dimensions";
IC_EXPORT NSString *const IC_A_TRIM_DURATION = @"analysis trim duration";
IC_EXPORT NSString *const IC_A_TRIM_START_TIME = @"analysis trim start time";
IC_EXPORT NSString *const IC_C_CROP_ASPECT_RATIO = @"stabilize crop aspect ratio";
IC_EXPORT NSString *const IC_C_CROP_FRACTION = @"stabilize crop fraction";
IC_EXPORT NSString *const IC_C_DISABLE_CROP = @"stabilize disable crop";
IC_EXPORT NSString *const IC_C_DISABLE_GAUSSIAN = @"stabilize should disable gaussian";
IC_EXPORT NSString *const IC_C_FIRST_INDEX = @"stabilize first index";
IC_EXPORT NSString *const IC_C_FREE_ASPECT_RATIO = @"stabilize free aspect ratio";
IC_EXPORT NSString *const IC_C_KERNEL_LENGTH = @"stabilize kernel length";
IC_EXPORT NSString *const IC_C_L1_CENTER_TARGETS = @"center targets";
IC_EXPORT NSString *const IC_C_L1_DISABLE_AREA_CONSTRAINT = @"l1 disable area constraint";
IC_EXPORT NSString *const IC_C_L1_DISABLE_SIDELENGTH_CONSTRAINT = @"l1 disable sidelength constraint";
IC_EXPORT NSString *const IC_C_L1_PATH_CONSTRAINTS = @"l1 path constraints";
IC_EXPORT NSString *const IC_C_L1_SALIENT_RECTS = @"salient rects";
IC_EXPORT NSString *const IC_C_L1_USE_4DOF_POSES = @"l1 use 4dof camera poses";
IC_EXPORT NSString *const IC_C_L1_WINDOW_LENGTH = @"l1 window length";
IC_EXPORT NSString *const IC_C_L1_WINDOW_STRIDE = @"l1 window stride";
IC_EXPORT NSString *const IC_C_LAST_INDEX = @"stabilize last index";
IC_EXPORT NSString *const IC_C_MOTION_BLUR_VECTOR = @"corrections motion blur vector";
IC_EXPORT NSString *const IC_C_REF_INDEX = @"stabilize reference frame index";
IC_EXPORT NSString *const IC_D_CALC_TRIPOD_CONFIDENCE = @"tripod calc confidence";
IC_EXPORT NSString *const IC_D_HOMOGRAPHY_METRICS = @"data homography metrics";
IC_EXPORT NSString *const IC_D_L1_CONSTRAINT_VIOLATIONS = @"l1 constraint violations";
IC_EXPORT NSString *const IC_D_L1_CORRECTION_MAGNITUDE = @"l1 correction magnitude";
IC_EXPORT NSString *const IC_D_L1_CROP_CONSTRAINT_VIOLATION = @"l1 crop constraint violation";
IC_EXPORT NSString *const IC_D_L1_FIRST_DERIV = @"l1 first derivative";
IC_EXPORT NSString *const IC_D_L1_OBJECTIVE = @"l1 objective";
IC_EXPORT NSString *const IC_D_L1_SALIENCY_CONSTRAINT_VIOLATION = @"l1 saliency constraint violation";
IC_EXPORT NSString *const IC_D_L1_SECOND_DERIV = @"l1 second derivative";
IC_EXPORT NSString *const IC_D_L1_SMOOTHNESS_METRICS = @"l1 smoothness metrics";
IC_EXPORT NSString *const IC_D_L1_THIRD_DERIV = @"l1 third derivative";
IC_EXPORT NSString *const IC_D_PER_FRAME_FEATURES = @"data features per frame";

/* Non-ObjC data symbols (GUESS: kind, size, and contents UNKNOWN) */
IC_EXPORT __attribute__((aligned(8))) const unsigned char inertiaCamMetalLibStart[1] = {0};
IC_EXPORT __attribute__((aligned(8))) const unsigned char inertiaCamMetalLibEnd[1] = {0};

/* C functions (all 36 signatures/semantics UNKNOWN; conservative GUESS stubs) */
IC_EXPORT void *CreateCorrectionHomographiesWithNewImageCoordinates(void) { return NULL; }
IC_EXPORT void *ICAnalysisAddFrame(void) { return NULL; }
IC_EXPORT void *ICAnalysisInit(void) { return NULL; }
IC_EXPORT void *ICAnalysisStopAndGetResult(void) { return NULL; }
IC_EXPORT void *ICAnalyzeInputMotion(void) { return NULL; }
IC_EXPORT void *ICCalcCanDoTripod(void) { return NULL; }
IC_EXPORT void *ICCalcCinematicL1AddData(void) { return NULL; }
IC_EXPORT void *ICCalcCinematicL1Corrections(void) { return NULL; }
IC_EXPORT void *ICCalcCinematicL1Init(void) { return NULL; }
IC_EXPORT void *ICCalcCinematicL1StopAndGetResult(void) { return NULL; }
IC_EXPORT void *ICCalcPassThruCorrections(void) { return NULL; }
IC_EXPORT void *ICCalcSmoothingCorrections(void) { return NULL; }
IC_EXPORT void *ICCalcTripodCorrections(void) { return NULL; }
IC_EXPORT void *ICChangeCorrectionsForDimensions(void) { return NULL; }
IC_EXPORT void *ICCorrectionCopyAndExtend(void) { return NULL; }
IC_EXPORT void *ICCreateCorrectionHomographiesWithNewImageCoordinates(void) { return NULL; }
IC_EXPORT void *ICDebugExpWriteVideoWithHomographies(void) { return NULL; }
IC_EXPORT void *ICDestroyResult(void) { return NULL; }
IC_EXPORT void *ICFillHomographyGaps(void) { return NULL; }
IC_EXPORT void *ICFillMotionBlurVectorGaps(void) { return NULL; }
IC_EXPORT void *ICGetAnalysisConfidence(void) { return NULL; }
IC_EXPORT void *ICGetAnomalyScore(void) { return NULL; }
IC_EXPORT void *ICGetCoordinateShiftedHomographies(void) { return NULL; }
IC_EXPORT void *ICGetCorrectionResultCropData(void) { return NULL; }
IC_EXPORT void *ICGetCorrectionsResultOptionalData(void) { return NULL; }
IC_EXPORT void *ICGetIdentityHomographies(void) { return NULL; }
IC_EXPORT void *ICGetRecordIndexForTime(void) { return NULL; }
IC_EXPORT void *ICGetResultConfidence(void) { return NULL; }
IC_EXPORT void *ICGetResultFramePresentationTimes(void) { return NULL; }
IC_EXPORT void *ICGetResultHomographies(void) { return NULL; }
IC_EXPORT void *ICGetResultOptionalData(void) { return NULL; }
IC_EXPORT void *ICGetResultStats(void) { return NULL; }
IC_EXPORT void *ICLiveAnalysisApplyFrameCorrection(void) { return NULL; }
IC_EXPORT void *ICStoreAnalyticsViaDodML(void) { return NULL; }
IC_EXPORT void *ICSynthesizeAnalysis(void) { return NULL; }
IC_EXPORT void *ICSynthesizeCorrections(void) { return NULL; }

@implementation ICFlowControlBasic
@end

#undef IC_EXPORT
