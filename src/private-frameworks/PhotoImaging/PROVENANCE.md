# PhotoImaging.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52082252281](https://github.com/cristim/darling/actions/runs/52082252281).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905). Not imported, only measured as superclasses: `PIAdjustmentController`, `PICompositionExporterOptions` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `PIApertureRedEyeAdjustmentKey`, `PIAutoLoopAdjustmentKey`, `PICapturedPortraitMajorVersionKey`, `PICinematicAudioAdjustmentKey`, `PICinematicAudioRenderingStyleOriginal`, `PICropAdjustmentKey`, `PICurvePointsBKey`, `PICurvePointsGKey`, `PICurvePointsRKey`, `PICurvesAdjustmentKey`, `PIDefinitionAdjustmentKey`, `PIDepthAdjustmentKey`, `PIDepthApertureKey`, `PIDepthFocusRectKey`, `PIDepthGlassesMatteAllowedKey`, `PIDepthInfoKey`, `PIEffect3DAdjustmentKey`, `PIEffectAdjustmentKey`, `PIInpaintAdjustmentKey`, `PIInpaintMasksAdjustmentKey`, `PILevelsAdjustmentKey`, `PILivePhotoKeyFrameAdjustmentKey`, `PIMuteAdjustmentKey`, `PINoiseReductionAdjustmentKey`, `PIOrientationAdjustmentKey`, `PIPortraitAdjustmentKey`, `PIPortraitDisableStageKey`, `PIPortraitInfoKey`, `PIPortraitSpillMatteAllowedKey`, `PIPortraitTapToFocusEnabledKey`, `PIPortraitVideoAdjustmentKey`, `PIRawAdjustmentKey`, `PIRawNoiseReductionAdjustmentKey`, `PIRedEyeAdjustmentKey`, `PIRetouchAdjustmentKey`, `PISelectiveColorAdjustmentKey`, `PISemanticStyleAdjustmentKey`, `PISemanticStyleCastNone`, `PISemanticStyleCastStandard`, `PISharpenAdjustmentKey`, `PISlomoAdjustmentKey`, `PISmartBWAdjustmentKey`, `PISmartColorAdjustmentKey`, `PISmartToneAdjustmentKey`, `PISourceAdjustmentKey`, `PITrimAdjustmentKey`, `PIVignetteAdjustmentKey`, `PIWhiteBalanceAdjustmentKey` | guessed; macOS only told that the guesses are equal, [run 52082252281](https://github.com/cristim/darling/actions/runs/52082252281) |
| Text of `PICurvePointsLKey` | unknown, 14 characters. It is not equal to our guess, so here it is the name of the constant |
| `PIAutoLoopFlavorFromString` | 1, 2 and 3 for three guessed texts, 0 for nil and two others, [run 52082252281](https://github.com/cristim/darling/actions/runs/52082252281). Whether there are more flavors is not known |
| `PIAutoLoopFlavorProducesOnlyVideo`, `PISemanticStyleCastIsEqual` | measured, [run 52082252281](https://github.com/cristim/darling/actions/runs/52082252281) |
| `PISemanticStyleIsRenderSupported` | NO when it is called without arguments. The log of that run was deleted because it also held eight extra bytes that were read after a constant. That it has none is a guess |
| `PIAutoLoopRecipeGetTimeRangeForFlavor` | unknown, it logs and returns NULL. If the result is a structure, as the name suggests, nothing is written there |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
