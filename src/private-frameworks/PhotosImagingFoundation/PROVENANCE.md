# PhotosImagingFoundation.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52099801055](https://github.com/cristim/darling/actions/runs/52099801055),
[run 52100410735](https://github.com/cristim/darling/actions/runs/52100410735),
[run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003),
[run 52101967407](https://github.com/cristim/darling/actions/runs/52101967407).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905). Not imported, only measured as superclass: `IPAEditOperation` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `IPALivePhotoAdjustment_AutoLoop_Flavor_AutoLoop`, `IPALivePhotoAdjustment_AutoLoop_Flavor_LongExposure`, `IPALivePhotoAdjustment_AutoLoop_Flavor_Mirror`, `IPALivePhotoAdjustment_AutoLoop_Flavor`, `IPALivePhotoAdjustment_AutoLoop_Identifier`, `IPALivePhotoAdjustment_AutoLoop_Recipe`, `IPALivePhotoAdjustment_HighResolutionFusion_Identifier`, `IPALivePhotoAdjustment_KeyFrame_Identifier`, `IPALivePhotoAdjustment_Mute_Identifier`, `IPAPhotoAdjustment_CinematicDepthEffect_Identifier`, `IPAPhotoAdjustment_Crop_Identifier`, `IPAPhotoAdjustment_DepthEffect_Aperture`, `IPAPhotoAdjustment_DepthEffect_DepthInfo`, `IPAPhotoAdjustment_DepthEffect_FocusRect`, `IPAPhotoAdjustment_DepthEffect_GlassesMatteAllowed`, `IPAPhotoAdjustment_DepthEffect_Identifier`, `IPAPhotoAdjustment_Effect_Identifier`, `IPAPhotoAdjustment_PortraitEffect_Identifier`, `IPAPhotoAdjustment_PortraitEffect_PortraitEffectFilterName`, `IPAPhotoAdjustment_PortraitEffect_PortraitInfo`, `IPAPhotoAdjustment_PortraitEffect_SpillMatteAllowed`, `IPAPhotoAdjustment_PortraitEffect_Strength`, `IPAPhotoAdjustment_RedEyeBB_Identifier`, `IPAPhotoAdjustment_Retouch_Identifier`, `IPAPhotoAdjustment_SloMo_Identifier`, `IPAPhotoAdjustment_SmartBlackAndWhite_Identifier`, `IPAPhotoAdjustment_SmartColor_Identifier`, `IPAPhotoAdjustment_SmartTone_Identifier`, `IPAPhotoAdjustment_SpatialAudio_Identifier`, `IPAPhotoAdjustment_WhiteBalance_Identifier`, `IPAVideoAdjustment_Trim_Identifier`, `IPAVideoAdjustment_Trim_Key_EndTime`, `IPAVideoAdjustment_Trim_Key_StartTime` | guessed; macOS only told that the guesses are equal, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905), [run 52100410735](https://github.com/cristim/darling/actions/runs/52100410735) and [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003) |
| Texts of `IPAAdjustmentOriginator_iOS_Camera`, `IPAAdjustmentOriginator_iOS_Photos`, `IPAAdjustmentOriginator_OSX_Legacy`, `IPAAdjustmentOriginator_OSX_Photos`, `IPAAdjustmentOriginator_Unknown`, `IPADestructiveVideoAdjustmentFormat`, `IPAPhotoAdjustment_PosterFrame_Identifier`, `IPAUnknownAdjustmentFormat`, `IPAVideoLogComponent`, `PAAutoCalculator_Identifier_CurvesGrayscale_v2`, `PAAutoCalculator_Identifier_CurvesSeparateChannels`, `PAAutoCalculator_Identifier_Default`, `PAAutoCalculator_Identifier_LevelsLuminance`, `PAAutoCalculator_Identifier_LevelsRGB` | unknown. They are not equal to our guesses, so here it is the name of the constant |
| Results of the functions | measured with an input at a time changed, [run 52099801055](https://github.com/cristim/darling/actions/runs/52099801055), [run 52100410735](https://github.com/cristim/darling/actions/runs/52100410735) and [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003). The formulas are our own and give these results |
| Order of points, rectangles and numbers in the arguments | guess. It makes no difference on x86_64, where the functions were measured, but it does on arm64 |
| `PAAspectRatioConformWidth`, `PAAspectRatioConformHeight`, `PARectEnforceMinimumSizeAndAspectRatio` with only one zero in the ratio | guess, they ignore the ratio. With two zeros measured, [run 52100410735](https://github.com/cristim/darling/actions/runs/52100410735) and [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003) |
| `IPAOrientationConcat` with a number that is no orientation | aborts on macOS, [run 52100410735](https://github.com/cristim/darling/actions/runs/52100410735). Here it is logged and ignored |
| `IPAOrientationName` | only the lengths were recorded, [run 52099801055](https://github.com/cristim/darling/actions/runs/52099801055). Here the text is our own |
| `PARectResizeByMovingRelativePoint`, point and anchor at the same place | guess, this direction does not change |
| `PAAspectRatioConformWidth`, `PAAspectRatioConformHeight` with a negative size | measured, [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003), and different here: macOS leaves the size as it is or gives no useful number |
| `PFRectCenteredScaleToFit` with an empty rectangle | NaN on macOS, [run 52100410735](https://github.com/cristim/darling/actions/runs/52100410735). Here it stays empty |
| `PFZeroIntSize` | guessed; macOS only told that its 16 bytes are zero, [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003) |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
