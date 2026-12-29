/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>

static const char *const kDefaultPath =
	"/System/Library/PrivateFrameworks/InertiaCam.framework/Versions/A/InertiaCam";

struct StringExpectation {
	const char *sym;
	const char *value;
};

static const struct StringExpectation kStrings[] = {
	{ "ICErrorDomain", "InertiaCamErrorDomain" },
	{ "IC_ANALYTICS_SOURCETYPE_LIVEPHOTO", "analytics sourcetype livephoto" },
	{ "IC_ANALYTICS_SOURCETYPE_OTHERVIDEO", "analytics sourcetype othervideo" },
	{ "IC_A_CALC_4DOF_POSES", "calculate 4dof camera poses" },
	{ "IC_A_COLLECT_FEATURE_POINTS", "analysis collect feature points" },
	{ "IC_A_CONVERTED_FROM_BOUNDS", "convertedFromInputBounds" },
	{ "IC_A_CROP_RECT", "stabCropRect" },
	{ "IC_A_DISABLE_GPU_STABILIZATION", "analysis disable gpu stabilization" },
	{ "IC_A_FLIP_Y_COORDS", "flip y coordinates" },
	{ "IC_A_FRAMEINSTRUCTIONS", "frameInstructions" },
	{ "IC_A_FRAMETRANSFORM_HOMOGRAPHY", "homography" },
	{ "IC_A_FRAMETRANSFORM_RAWTIME", "rawTime" },
	{ "IC_A_HOMOGRAPHIES_INVERTED", "homographies are inverted" },
	{ "IC_A_HOMOGRAPHIES_MAP_TO_REFERENCE", "homographies map to reference" },
	{ "IC_A_INPUT_IMAGE_BOUNDS", "inputBounds" },
	{ "IC_A_LOOP_CLOSURE_PTS", "analysis loop closure points" },
	{ "IC_A_OPTIMIZE_FOR_MEMORY", "analysis optimize for memory" },
	{ "IC_A_PREROLL_FRAME_COUNT", "analysis preroll frame count" },
	{ "IC_A_REQUESTED_CROP_RECT", "requested crop rect conversion" },
	{ "IC_A_RESULT_DELEGATE", "ic result delegate" },
	{ "IC_A_SOURCE_SIZE", "sourceSize" },
	{ "IC_A_STAT_FRAME_COUNT", "analysis result frame count" },
	{ "IC_A_STAT_FRAME_MATCH_CONFIDENCE", "analysis frame match confidence" },
	{ "IC_A_STAT_MOVIE_DIMENSIONS", "analysis result movie dimensions" },
	{ "IC_A_TRIM_DURATION", "analysis trim duration" },
	{ "IC_A_TRIM_START_TIME", "analysis trim start time" },
	{ "IC_C_CROP_ASPECT_RATIO", "stabilize crop aspect ratio" },
	{ "IC_C_CROP_FRACTION", "stabilize crop fraction" },
	{ "IC_C_DISABLE_CROP", "stabilize disable crop" },
	{ "IC_C_DISABLE_GAUSSIAN", "stabilize should disable gaussian" },
	{ "IC_C_FIRST_INDEX", "stabilize first index" },
	{ "IC_C_FREE_ASPECT_RATIO", "stabilize free aspect ratio" },
	{ "IC_C_KERNEL_LENGTH", "stabilize kernel length" },
	{ "IC_C_L1_CENTER_TARGETS", "center targets" },
	{ "IC_C_L1_DISABLE_AREA_CONSTRAINT", "l1 disable area constraint" },
	{ "IC_C_L1_DISABLE_SIDELENGTH_CONSTRAINT", "l1 disable sidelength constraint" },
	{ "IC_C_L1_PATH_CONSTRAINTS", "l1 path constraints" },
	{ "IC_C_L1_SALIENT_RECTS", "salient rects" },
	{ "IC_C_L1_USE_4DOF_POSES", "l1 use 4dof camera poses" },
	{ "IC_C_L1_WINDOW_LENGTH", "l1 window length" },
	{ "IC_C_L1_WINDOW_STRIDE", "l1 window stride" },
	{ "IC_C_LAST_INDEX", "stabilize last index" },
	{ "IC_C_MOTION_BLUR_VECTOR", "corrections motion blur vector" },
	{ "IC_C_REF_INDEX", "stabilize reference frame index" },
	{ "IC_D_CALC_TRIPOD_CONFIDENCE", "tripod calc confidence" },
	{ "IC_D_HOMOGRAPHY_METRICS", "data homography metrics" },
	{ "IC_D_L1_CONSTRAINT_VIOLATIONS", "l1 constraint violations" },
	{ "IC_D_L1_CORRECTION_MAGNITUDE", "l1 correction magnitude" },
	{ "IC_D_L1_CROP_CONSTRAINT_VIOLATION", "l1 crop constraint violation" },
	{ "IC_D_L1_FIRST_DERIV", "l1 first derivative" },
	{ "IC_D_L1_OBJECTIVE", "l1 objective" },
	{ "IC_D_L1_SALIENCY_CONSTRAINT_VIOLATION", "l1 saliency constraint violation" },
	{ "IC_D_L1_SECOND_DERIV", "l1 second derivative" },
	{ "IC_D_L1_SMOOTHNESS_METRICS", "l1 smoothness metrics" },
	{ "IC_D_L1_THIRD_DERIV", "l1 third derivative" },
	{ "IC_D_PER_FRAME_FEATURES", "data features per frame" },
};

/* Checked for dlsym != NULL only; never dereferenced or called */
static const char *const kOpaqueSymbols[] = {
	"inertiaCamMetalLibStart",
	"inertiaCamMetalLibEnd",
	"CreateCorrectionHomographiesWithNewImageCoordinates",
	"ICAnalysisAddFrame",
	"ICAnalysisInit",
	"ICAnalysisStopAndGetResult",
	"ICAnalyzeInputMotion",
	"ICCalcCanDoTripod",
	"ICCalcCinematicL1AddData",
	"ICCalcCinematicL1Corrections",
	"ICCalcCinematicL1Init",
	"ICCalcCinematicL1StopAndGetResult",
	"ICCalcPassThruCorrections",
	"ICCalcSmoothingCorrections",
	"ICCalcTripodCorrections",
	"ICChangeCorrectionsForDimensions",
	"ICCorrectionCopyAndExtend",
	"ICCreateCorrectionHomographiesWithNewImageCoordinates",
	"ICDebugExpWriteVideoWithHomographies",
	"ICDestroyResult",
	"ICFillHomographyGaps",
	"ICFillMotionBlurVectorGaps",
	"ICGetAnalysisConfidence",
	"ICGetAnomalyScore",
	"ICGetCoordinateShiftedHomographies",
	"ICGetCorrectionResultCropData",
	"ICGetCorrectionsResultOptionalData",
	"ICGetIdentityHomographies",
	"ICGetRecordIndexForTime",
	"ICGetResultConfidence",
	"ICGetResultFramePresentationTimes",
	"ICGetResultHomographies",
	"ICGetResultOptionalData",
	"ICGetResultStats",
	"ICLiveAnalysisApplyFrameCorrection",
	"ICStoreAnalyticsViaDodML",
	"ICSynthesizeAnalysis",
	"ICSynthesizeCorrections",
};

static void *lookup_sym(void *handle, const char *name, int *failures)
{
	(void)dlerror();
	void *sym = dlsym(handle, name);
	const char *err = dlerror();
	if (err != NULL || sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err != NULL ? err : "NULL");
		(*failures)++;
		return NULL;
	}
	return sym;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	int failures = 0;

	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown");
		return 1;
	}

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(kOpaqueSymbols) / sizeof(kOpaqueSymbols[0]); i++) {
			(void)lookup_sym(handle, kOpaqueSymbols[i], &failures);
		}

		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); i++) {
			void *sym = lookup_sym(handle, kStrings[i].sym, &failures);
			if (sym == NULL) {
				continue;
			}
			NSString *val = *(NSString *const *)sym;
			NSString *expected = [NSString stringWithUTF8String:kStrings[i].value];
			BOOL isStr = (val != nil && [val isKindOfClass:[NSString class]]);
			if (!isStr || ![val isEqualToString:expected]) {
				const char *got = isStr ? [val UTF8String] : NULL;
				fprintf(stderr, "FAIL: %s got=%s expected=%s\n",
					kStrings[i].sym,
					val == nil ? "nil" : (got != NULL ? got : (isStr ? "<non-utf8>" : "<non-NSString>")),
					kStrings[i].value);
				failures++;
			}
		}

#if defined(__OBJC2__) || defined(__LP64__)
		(void)lookup_sym(handle, "OBJC_CLASS_$_ICFlowControlBasic", &failures);
		(void)lookup_sym(handle, "OBJC_METACLASS_$_ICFlowControlBasic", &failures);
		(void)lookup_sym(handle, "OBJC_IVAR_$_ICFlowControlBasic.reportProgress", &failures);
		(void)lookup_sym(handle, "OBJC_IVAR_$_ICFlowControlBasic.shouldBeCanceled", &failures);
#endif

		Class cls = objc_getClass("ICFlowControlBasic");
		Class nsobject = objc_getClass("NSObject");
		if (cls == Nil) {
			fprintf(stderr, "FAIL: missing class ICFlowControlBasic\n");
			failures++;
		} else {
			if (nsobject == Nil || class_getSuperclass(cls) != nsobject) {
				fprintf(stderr, "FAIL: ICFlowControlBasic superclass mismatch\n");
				failures++;
			}
			size_t actualSize = class_getInstanceSize(cls);
#if defined(__LP64__)
			size_t expectedSize = 24;
#else
			size_t expectedSize = 3 * sizeof(void *);
#endif
			if (actualSize != expectedSize) {
				fprintf(stderr, "FAIL: ICFlowControlBasic instanceSize got=%zu expected=%zu\n",
					actualSize, expectedSize);
				failures++;
			}
			Ivar r = class_getInstanceVariable(cls, "reportProgress");
			Ivar c = class_getInstanceVariable(cls, "shouldBeCanceled");
			if (r == NULL || c == NULL) {
				fprintf(stderr, "FAIL: ICFlowControlBasic missing ivar\n");
				failures++;
			} else {
				ptrdiff_t ro = ivar_getOffset(r);
				ptrdiff_t co = ivar_getOffset(c);
				ptrdiff_t lo = (ptrdiff_t)sizeof(id);
				ptrdiff_t hi = (ptrdiff_t)(actualSize - sizeof(void *));
				if (ro == co || ro < lo || ro > hi || co < lo || co > hi) {
					fprintf(stderr, "FAIL: ICFlowControlBasic ivar offsets ro=%td co=%td range=[%td,%td]\n",
						ro, co, lo, hi);
					failures++;
				}
			}
		}
	}

	(void)dlerror();
	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose failed: %s\n", err != NULL ? err : "unknown");
		failures++;
	}

	if (failures != 0) {
		return 1;
	}

	printf("PASS: inertiacam_test\n");
	return 0;
}
