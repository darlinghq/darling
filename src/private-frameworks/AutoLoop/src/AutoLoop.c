/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * Clean-room minimal stub for AutoLoop.framework (73 exported C symbols).
 * Pure C using CFSTR(...) for the 21 probed string constants and minimal
 * zero-returning functions for the 52 unprobed exports. No Objective-C,
 * Foundation, logging, or other framework dependencies.
 */

#include <AutoLoop/AutoLoop.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>

#define AUTOLOOP_EXPORT __attribute__((visibility("default")))
#define AUTOLOOP_STUB(name) \
	AUTOLOOP_EXPORT intptr_t name(void) { return 0; }

/*
 * 21 string constants.
 * Names and client bindings come from static metadata; values come from a
 * Darling guest black-box runtime probe via UTF8String. Exact C qualifier
 * (NSString * const vs CFStringRef const vs mutable pointer) is GUESS.
 */
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_ERROR = CFSTR("ErrorCode");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_FRAMETRANSFORM_GAPBRIDGE = CFSTR("gapBridge");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_FRAMETRANSFORM_HOMOGRAPHY = CFSTR("homography");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_FRAMETRANSFORM_RAWTIME = CFSTR("rawTime");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_MIN_VERSION = CFSTR("MinVersion");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_NORMSTABILIZE = CFSTR("NormStabilizeInstructions");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_NORMSTAB_FRAMEDUR = CFSTR("outputFrameDur");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_NORMSTAB_FRAMEINSTRUCTIONS = CFSTR("frameInstructions");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_NORMSTAB_STABCROP = CFSTR("stabCropRect");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_NORMSTAB_STABRESULT = CFSTR("stabilizeResult");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_PARAMS = CFSTR("Params");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_PARAM_ENERGY = CFSTR("loopEnergy");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_PARAM_FADE = CFSTR("loopFadeLen");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_PARAM_FLAVOR = CFSTR("loopFlavor");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_PARAM_PERIOD = CFSTR("loopPeriod");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_PARAM_START = CFSTR("loopStart");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LAR_KEY_VERSION = CFSTR("Version");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LA_FLAVOR_AUTOLOOP = CFSTR("AutoLoop");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LA_FLAVOR_BOUNCE = CFSTR("Bounce");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LA_FLAVOR_LONGEXP = CFSTR("LongExposure");
AUTOLOOP_EXPORT const CFStringRef AUTOLOOP_LA_FLAVOR_NORMSTABILIZE = CFSTR("Stabilize");

/*
 * 52 unprobed exports (static metadata by elimination).
 * GUESS: function vs data classification, parameter lists, return types, and
 * return values are unknown. Returning intptr_t 0 clears the return register
 * without logging; see PROVENANCE.md for status-code, NULL, bool, and ABI
 * risks.
 */
AUTOLOOP_STUB(alGatingResultsDestroy)
AUTOLOOP_STUB(alGetFadeDuration)
AUTOLOOP_STUB(alGetLoopPeriod)
AUTOLOOP_STUB(alGetLoopStart)
/* Spelling preserves upstream export typo ("Numer", missing 'b'). */
AUTOLOOP_STUB(alGetNumerOfFrames)
AUTOLOOP_STUB(alInterpolateMetadataForGap)
AUTOLOOP_STUB(alLoopRecipeDestroy)
AUTOLOOP_STUB(alLoopRecipeFromDictionary)
AUTOLOOP_STUB(alLoopRecipeToDict)
AUTOLOOP_STUB(alRender)
AUTOLOOP_STUB(alStabilizeParamsDestroy)
AUTOLOOP_STUB(alStabilizeParamsFromDictionary)
AUTOLOOP_STUB(alStabilizeParamsToDict)
AUTOLOOP_STUB(autoloopErrorCodeToString)
AUTOLOOP_STUB(autoloopSettingsDestroy)
AUTOLOOP_STUB(autoloopSettingsSetDisableStabilizationGPU)
AUTOLOOP_STUB(autoloopSettingsSetGating)
AUTOLOOP_STUB(autoloopSettingsSetGatingFeaturesProviderCallback)
AUTOLOOP_STUB(autoloopSettingsSetLongerBounce)
AUTOLOOP_STUB(autoloopSettingsSetOptimizeForMemoryUse)
AUTOLOOP_STUB(autoloopSettingsSetPointOfInterestAndTrim)
AUTOLOOP_STUB(autoloopSettingsSetRecipeProviderCallback)
AUTOLOOP_STUB(buildLoopRecipeDictFromLiveAnalysisDict)
AUTOLOOP_STUB(createAutoLoopSettingsForAsset)
AUTOLOOP_STUB(createBundleDefaultGatingClassifierURL)
AUTOLOOP_STUB(createGIFFromVideo)
AUTOLOOP_STUB(createGatingDetailString)
AUTOLOOP_STUB(create_default_internal_autoloopSettings)
AUTOLOOP_STUB(extractGatingDecision)
AUTOLOOP_STUB(extractGatingResult)
AUTOLOOP_STUB(getFlavor)
AUTOLOOP_STUB(getGatingOptionFlagsForDiagnostics)
AUTOLOOP_STUB(getGatingOptionFlagsForSuggestions)
AUTOLOOP_STUB(getGatingResult)
AUTOLOOP_STUB(getMinimumSafeInputDuration)
AUTOLOOP_STUB(get_autoloopSettings_forAsset)
AUTOLOOP_STUB(get_default_autoloopSettings)
AUTOLOOP_STUB(liveAnalysisResultCopyRecipe)
AUTOLOOP_STUB(liveAnalysisResultDestroy)
AUTOLOOP_STUB(liveAnalysisResultFromDictionary)
AUTOLOOP_STUB(liveAnalysisResultToDictionary)
AUTOLOOP_STUB(renderGIF)
AUTOLOOP_STUB(renderStabilizedVideo)
AUTOLOOP_STUB(runAutoLoopPipeline)
AUTOLOOP_STUB(runAutoLoopRender)
AUTOLOOP_STUB(runAutoLoopStabilize)
AUTOLOOP_STUB(runLiveAnalysisPipeline)
AUTOLOOP_STUB(runPingPongRender)
AUTOLOOP_STUB(validateAutoLoopSettings)
AUTOLOOP_STUB(validateInputVideoAndGetDuration)
AUTOLOOP_STUB(validateLiveAnalysisDictionaryFormatAndVersion)
AUTOLOOP_STUB(validateLiveAnalysisDictionaryVersion)

#undef AUTOLOOP_STUB
#undef AUTOLOOP_EXPORT
