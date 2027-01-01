/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <CoreImage/CIFilterBuiltins.h>

// A new filter with its defaults, as from +filterWithName:.
#define BUILTIN(method, protocol, filter) \
    + (CIFilter<protocol> *) method { \
        return (CIFilter<protocol> *) [CIFilter filterWithName: @#filter]; \
    }

@implementation CIFilter (CIFilterBuiltins)

BUILTIN(QRCodeGenerator, CIQRCodeGenerator, CIQRCodeGenerator)
BUILTIN(additionCompositingFilter, CICompositeOperation, CIAdditionCompositing)
BUILTIN(areaAverageFilter, CIAreaAverage, CIAreaAverage)
BUILTIN(areaMaximumFilter, CIAreaMaximum, CIAreaMaximum)
BUILTIN(areaMinimumFilter, CIAreaMinimum, CIAreaMinimum)
BUILTIN(blendWithAlphaMaskFilter, CIBlendWithMask, CIBlendWithAlphaMask)
BUILTIN(blendWithMaskFilter, CIBlendWithMask, CIBlendWithMask)
BUILTIN(blendWithRedMaskFilter, CIBlendWithMask, CIBlendWithRedMask)
BUILTIN(boxBlurFilter, CIBoxBlur, CIBoxBlur)
BUILTIN(checkerboardGeneratorFilter, CICheckerboardGenerator, CICheckerboardGenerator)
BUILTIN(colorBlendModeFilter, CICompositeOperation, CIColorBlendMode)
BUILTIN(colorBurnBlendModeFilter, CICompositeOperation, CIColorBurnBlendMode)
BUILTIN(colorClampFilter, CIColorClamp, CIColorClamp)
BUILTIN(colorControlsFilter, CIColorControls, CIColorControls)
BUILTIN(colorCubeFilter, CIColorCube, CIColorCube)
BUILTIN(colorCubeWithColorSpaceFilter, CIColorCubeWithColorSpace, CIColorCubeWithColorSpace)
BUILTIN(colorDodgeBlendModeFilter, CICompositeOperation, CIColorDodgeBlendMode)
BUILTIN(colorInvertFilter, CIColorInvert, CIColorInvert)
BUILTIN(colorMatrixFilter, CIColorMatrix, CIColorMatrix)
BUILTIN(colorMonochromeFilter, CIColorMonochrome, CIColorMonochrome)
BUILTIN(colorPolynomialFilter, CIColorPolynomial, CIColorPolynomial)
BUILTIN(darkenBlendModeFilter, CICompositeOperation, CIDarkenBlendMode)
BUILTIN(differenceBlendModeFilter, CICompositeOperation, CIDifferenceBlendMode)
BUILTIN(exclusionBlendModeFilter, CICompositeOperation, CIExclusionBlendMode)
BUILTIN(exposureAdjustFilter, CIExposureAdjust, CIExposureAdjust)
BUILTIN(falseColorFilter, CIFalseColor, CIFalseColor)
BUILTIN(gammaAdjustFilter, CIGammaAdjust, CIGammaAdjust)
BUILTIN(gaussianBlurFilter, CIGaussianBlur, CIGaussianBlur)
BUILTIN(hardLightBlendModeFilter, CICompositeOperation, CIHardLightBlendMode)
BUILTIN(hueAdjustFilter, CIHueAdjust, CIHueAdjust)
BUILTIN(hueBlendModeFilter, CICompositeOperation, CIHueBlendMode)
BUILTIN(lightenBlendModeFilter, CICompositeOperation, CILightenBlendMode)
BUILTIN(linearGradientFilter, CILinearGradient, CILinearGradient)
BUILTIN(luminosityBlendModeFilter, CICompositeOperation, CILuminosityBlendMode)
BUILTIN(maskToAlphaFilter, CIMaskToAlpha, CIMaskToAlpha)
BUILTIN(maximumComponentFilter, CIMaximumComponent, CIMaximumComponent)
BUILTIN(maximumCompositingFilter, CICompositeOperation, CIMaximumCompositing)
BUILTIN(minimumComponentFilter, CIMinimumComponent, CIMinimumComponent)
BUILTIN(minimumCompositingFilter, CICompositeOperation, CIMinimumCompositing)
BUILTIN(multiplyBlendModeFilter, CICompositeOperation, CIMultiplyBlendMode)
BUILTIN(multiplyCompositingFilter, CICompositeOperation, CIMultiplyCompositing)
BUILTIN(overlayBlendModeFilter, CICompositeOperation, CIOverlayBlendMode)
BUILTIN(radialGradientFilter, CIRadialGradient, CIRadialGradient)
BUILTIN(saturationBlendModeFilter, CICompositeOperation, CISaturationBlendMode)
BUILTIN(screenBlendModeFilter, CICompositeOperation, CIScreenBlendMode)
BUILTIN(sepiaToneFilter, CISepiaTone, CISepiaTone)
BUILTIN(smoothLinearGradientFilter, CISmoothLinearGradient, CISmoothLinearGradient)
BUILTIN(softLightBlendModeFilter, CICompositeOperation, CISoftLightBlendMode)
BUILTIN(sourceAtopCompositingFilter, CICompositeOperation, CISourceAtopCompositing)
BUILTIN(sourceInCompositingFilter, CICompositeOperation, CISourceInCompositing)
BUILTIN(sourceOutCompositingFilter, CICompositeOperation, CISourceOutCompositing)
BUILTIN(sourceOverCompositingFilter, CICompositeOperation, CISourceOverCompositing)
BUILTIN(stripesGeneratorFilter, CIStripesGenerator, CIStripesGenerator)
BUILTIN(whitePointAdjustFilter, CIWhitePointAdjust, CIWhitePointAdjust)

@end
