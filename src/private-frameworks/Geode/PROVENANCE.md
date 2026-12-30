# Geode.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52100410735](https://github.com/cristim/darling/actions/runs/52100410735),
[run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003),
[run 52101967407](https://github.com/cristim/darling/actions/runs/52101967407).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905). Not imported, only measured as superclasses: `DGBrushStroke`, `DGImageBuffer`, `IPAOperation` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `IPAPhotoEffectOperation_Input_EffectIntensity`, `IPAPhotoEffectOperation_Input_EffectNumber`, `IPAPhotoEffectOperation_Input_EffectVersion`, `kDGAttributeHidden`, `kDGAttributeInterfaceType`, `kDGAttributeMenuLabelKeys`, `kDGAttributeTypeMaster`, `kDGInterfaceCustomView`, `kDGInterfaceMenu`, `kDGInterfaceSlider`, `kDGLevelsInputBlackDstBlue`, `kDGLevelsInputBlackDstGreen`, `kDGLevelsInputBlackDstRed`, `kDGLevelsInputBlackDstRGB`, `kDGLevelsInputBlackSrcBlue`, `kDGLevelsInputBlackSrcGreen`, `kDGLevelsInputBlackSrcRed`, `kDGLevelsInputBlackSrcRGB`, `kDGLevelsInputHilightDstBlue`, `kDGLevelsInputHilightDstGreen`, `kDGLevelsInputHilightDstRed`, `kDGLevelsInputHilightDstRGB`, `kDGLevelsInputHilightSrcBlue`, `kDGLevelsInputHilightSrcGreen`, `kDGLevelsInputHilightSrcRed`, `kDGLevelsInputHilightSrcRGB`, `kDGLevelsInputMidDstBlue`, `kDGLevelsInputMidDstGreen`, `kDGLevelsInputMidDstRed`, `kDGLevelsInputMidDstRGB`, `kDGLevelsInputMidSrcBlue`, `kDGLevelsInputMidSrcGreen`, `kDGLevelsInputMidSrcRed`, `kDGLevelsInputMidSrcRGB`, `kDGLevelsInputMode`, `kDGLevelsInputShadowDstBlue`, `kDGLevelsInputShadowDstGreen`, `kDGLevelsInputShadowDstRed`, `kDGLevelsInputShadowDstRGB`, `kDGLevelsInputShadowSrcBlue`, `kDGLevelsInputShadowSrcGreen`, `kDGLevelsInputShadowSrcRed`, `kDGLevelsInputShadowSrcRGB`, `kDGLevelsInputWhiteDstBlue`, `kDGLevelsInputWhiteDstGreen`, `kDGLevelsInputWhiteDstRed`, `kDGLevelsInputWhiteDstRGB`, `kDGLevelsInputWhiteSrcBlue`, `kDGLevelsInputWhiteSrcGreen`, `kDGLevelsInputWhiteSrcRed`, `kDGLevelsInputWhiteSrcRGB`, `kDGOperationIdentifier_Definition2`, `kDGOperationIdentifier_RAWReduceNoise`, `kDGOperationIdentifier_VignetteEffect`, `kDGOperationSmartTone_InputLocalLight`, `kDGOperationWhiteBalance_InputColorType`, `kDGOperationWhiteBalance_InputFaceWarmth`, `kDGOperationWhiteBalance_InputGrayWarmth`, `kDGOperationWhiteBalance_InputTemperature`, `kDGOperationWhiteBalance_InputTint`, `kDGOperationWhiteBalance_WarmTemp`, `kDGOperationWhiteBalance_WarmTint`, `kDGRedEyeInputSizeKey`, `PAImagingErrorDomain` | guessed; macOS only told that the guesses are equal, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905), [run 52100410735](https://github.com/cristim/darling/actions/runs/52100410735) and [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003) |
| Texts of `kDGOperationIdentifier_Color`, `kDGOperationIdentifier_Curves`, `kDGOperationIdentifier_Levels`, `kDGOperationIdentifier_NoiseReduction`, `kDGOperationIdentifier_ProEdgeSharpen`, `kDGOperationIdentifier_RawDecode`, `kDGOperationIdentifier_RedEye`, `kDGOperationIdentifier_SelectiveColor`, `PANonLocalizedErrorKey` | read from the exported constants on macOS 26.7.3 |
| `CGPointOffset`, `CGRectScale`, `CGVectorScale` | measured; the order of the arguments was checked on arm64 with macOS 27.3 |
| `roundDGCurvePoint` | measured with six numbers, [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003) |
| `kDGFormatI8` | 4 bytes were read by its symbol from the read-only constants, [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003). That it is an `int` is a guess |
| `DGZeroRect` | guess, from its name |
| `kDGAttributeMax`, `kDGAttributeMin`, `kDGAttributeSliderMax`, `kDGAttributeSliderMin` | nil after the framework is loaded, [run 52100898003](https://github.com/cristim/darling/actions/runs/52100898003). Their type is a guess, and what sets them is not known |
| `DGIntersectionRect`, `DGUnionRect` | left out: the type of their rectangles is not known |
| The other functions | unknown, they log and return NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
