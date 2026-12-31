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

/* The typed access to the built-in filters that are implemented. */

#import <CoreImage/CIFilter.h>
#import <CoreImage/CIImage.h>
#import <CoreImage/CIColor.h>
#import <CoreImage/CIVector.h>
#import <CoreGraphics/CoreGraphics.h>

@protocol CIFilter <NSObject>
@property (nonatomic, readonly) CIImage *outputImage;
@end

@protocol CIAreaAverage <CIFilter>
@end

@protocol CIAreaMaximum <CIFilter>
@end

@protocol CIAreaMinimum <CIFilter>
@end

@protocol CIBlendWithMask <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic, retain) CIImage *backgroundImage;
@property (nonatomic, retain) CIImage *maskImage;
@end

@protocol CIBoxBlur <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float radius;
@end

@protocol CICheckerboardGenerator <CIFilter>
@property (nonatomic) CGPoint center;
@property (nonatomic, retain) CIColor *color0;
@property (nonatomic, retain) CIColor *color1;
@property (nonatomic) float width;
@property (nonatomic) float sharpness;
@end

@protocol CIColorClamp <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic, retain) CIVector *minComponents;
@property (nonatomic, retain) CIVector *maxComponents;
@end

@protocol CIColorControls <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float saturation;
@property (nonatomic) float brightness;
@property (nonatomic) float contrast;
@end

@protocol CIColorCube <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float cubeDimension;
@property (nonatomic, retain) NSData *cubeData;
@property (nonatomic) bool extrapolate;
@end

@protocol CIColorCubeWithColorSpace <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float cubeDimension;
@property (nonatomic, retain) NSData *cubeData;
@property (nonatomic) bool extrapolate;
@property (nonatomic) CGColorSpaceRef colorSpace;
@end

@protocol CIColorInvert <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@end

@protocol CIColorMatrix <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic, retain) CIVector *RVector;
@property (nonatomic, retain) CIVector *GVector;
@property (nonatomic, retain) CIVector *BVector;
@property (nonatomic, retain) CIVector *AVector;
@property (nonatomic, retain) CIVector *biasVector;
@end

@protocol CIColorMonochrome <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic, retain) CIColor *color;
@property (nonatomic) float intensity;
@end

@protocol CIColorPolynomial <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic, retain) CIVector *redCoefficients;
@property (nonatomic, retain) CIVector *greenCoefficients;
@property (nonatomic, retain) CIVector *blueCoefficients;
@property (nonatomic, retain) CIVector *alphaCoefficients;
@end

@protocol CICompositeOperation <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic, retain) CIImage *backgroundImage;
@end

@protocol CIExposureAdjust <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float EV;
@end

@protocol CIFalseColor <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic, retain) CIColor *color0;
@property (nonatomic, retain) CIColor *color1;
@end

@protocol CIGammaAdjust <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float power;
@end

@protocol CIGaussianBlur <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float radius;
@end

@protocol CIHueAdjust <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float angle;
@end

@protocol CILinearGradient <CIFilter>
@property (nonatomic) CGPoint point0;
@property (nonatomic) CGPoint point1;
@property (nonatomic, retain) CIColor *color0;
@property (nonatomic, retain) CIColor *color1;
@end

@protocol CIMaskToAlpha <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@end

@protocol CIMaximumComponent <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@end

@protocol CIMinimumComponent <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@end

@protocol CIQRCodeGenerator <CIFilter>
@property (nonatomic, retain) NSData *message;
@property (nonatomic, retain) NSString *correctionLevel;
@end

@protocol CIRadialGradient <CIFilter>
@property (nonatomic) CGPoint center;
@property (nonatomic) float radius0;
@property (nonatomic) float radius1;
@property (nonatomic, retain) CIColor *color0;
@property (nonatomic, retain) CIColor *color1;
@end

@protocol CISepiaTone <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic) float intensity;
@end

@protocol CISmoothLinearGradient <CIFilter>
@property (nonatomic) CGPoint point0;
@property (nonatomic) CGPoint point1;
@property (nonatomic, retain) CIColor *color0;
@property (nonatomic, retain) CIColor *color1;
@end

@protocol CIStripesGenerator <CIFilter>
@property (nonatomic) CGPoint center;
@property (nonatomic, retain) CIColor *color0;
@property (nonatomic, retain) CIColor *color1;
@property (nonatomic) float width;
@property (nonatomic) float sharpness;
@end

@protocol CIWhitePointAdjust <CIFilter>
@property (nonatomic, retain) CIImage *inputImage;
@property (nonatomic, retain) CIColor *color;
@end

@interface CIFilter (CIFilterBuiltins)
+ (CIFilter<CIQRCodeGenerator> *) QRCodeGenerator;
+ (CIFilter<CICompositeOperation> *) additionCompositingFilter;
+ (CIFilter<CIAreaAverage> *) areaAverageFilter;
+ (CIFilter<CIAreaMaximum> *) areaMaximumFilter;
+ (CIFilter<CIAreaMinimum> *) areaMinimumFilter;
+ (CIFilter<CIBlendWithMask> *) blendWithAlphaMaskFilter;
+ (CIFilter<CIBlendWithMask> *) blendWithMaskFilter;
+ (CIFilter<CIBlendWithMask> *) blendWithRedMaskFilter;
+ (CIFilter<CIBoxBlur> *) boxBlurFilter;
+ (CIFilter<CICheckerboardGenerator> *) checkerboardGeneratorFilter;
+ (CIFilter<CICompositeOperation> *) colorBlendModeFilter;
+ (CIFilter<CICompositeOperation> *) colorBurnBlendModeFilter;
+ (CIFilter<CIColorClamp> *) colorClampFilter;
+ (CIFilter<CIColorControls> *) colorControlsFilter;
+ (CIFilter<CIColorCube> *) colorCubeFilter;
+ (CIFilter<CIColorCubeWithColorSpace> *) colorCubeWithColorSpaceFilter;
+ (CIFilter<CICompositeOperation> *) colorDodgeBlendModeFilter;
+ (CIFilter<CIColorInvert> *) colorInvertFilter;
+ (CIFilter<CIColorMatrix> *) colorMatrixFilter;
+ (CIFilter<CIColorMonochrome> *) colorMonochromeFilter;
+ (CIFilter<CIColorPolynomial> *) colorPolynomialFilter;
+ (CIFilter<CICompositeOperation> *) darkenBlendModeFilter;
+ (CIFilter<CICompositeOperation> *) differenceBlendModeFilter;
+ (CIFilter<CICompositeOperation> *) exclusionBlendModeFilter;
+ (CIFilter<CIExposureAdjust> *) exposureAdjustFilter;
+ (CIFilter<CIFalseColor> *) falseColorFilter;
+ (CIFilter<CIGammaAdjust> *) gammaAdjustFilter;
+ (CIFilter<CIGaussianBlur> *) gaussianBlurFilter;
+ (CIFilter<CICompositeOperation> *) hardLightBlendModeFilter;
+ (CIFilter<CIHueAdjust> *) hueAdjustFilter;
+ (CIFilter<CICompositeOperation> *) hueBlendModeFilter;
+ (CIFilter<CICompositeOperation> *) lightenBlendModeFilter;
+ (CIFilter<CILinearGradient> *) linearGradientFilter;
+ (CIFilter<CICompositeOperation> *) luminosityBlendModeFilter;
+ (CIFilter<CIMaskToAlpha> *) maskToAlphaFilter;
+ (CIFilter<CIMaximumComponent> *) maximumComponentFilter;
+ (CIFilter<CICompositeOperation> *) maximumCompositingFilter;
+ (CIFilter<CIMinimumComponent> *) minimumComponentFilter;
+ (CIFilter<CICompositeOperation> *) minimumCompositingFilter;
+ (CIFilter<CICompositeOperation> *) multiplyBlendModeFilter;
+ (CIFilter<CICompositeOperation> *) multiplyCompositingFilter;
+ (CIFilter<CICompositeOperation> *) overlayBlendModeFilter;
+ (CIFilter<CIRadialGradient> *) radialGradientFilter;
+ (CIFilter<CICompositeOperation> *) saturationBlendModeFilter;
+ (CIFilter<CICompositeOperation> *) screenBlendModeFilter;
+ (CIFilter<CISepiaTone> *) sepiaToneFilter;
+ (CIFilter<CISmoothLinearGradient> *) smoothLinearGradientFilter;
+ (CIFilter<CICompositeOperation> *) softLightBlendModeFilter;
+ (CIFilter<CICompositeOperation> *) sourceAtopCompositingFilter;
+ (CIFilter<CICompositeOperation> *) sourceInCompositingFilter;
+ (CIFilter<CICompositeOperation> *) sourceOutCompositingFilter;
+ (CIFilter<CICompositeOperation> *) sourceOverCompositingFilter;
+ (CIFilter<CIStripesGenerator> *) stripesGeneratorFilter;
+ (CIFilter<CIWhitePointAdjust> *) whitePointAdjustFilter;
@end
