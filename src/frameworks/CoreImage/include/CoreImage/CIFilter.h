/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#include <Foundation/Foundation.h>

extern NSString *const kCIInputAngleKey;
extern NSString *const kCIInputBackgroundImageKey;
extern NSString *const kCIInputBrightnessKey;
extern NSString *const kCIInputColorKey;
extern NSString *const kCIInputContrastKey;
extern NSString *const kCIInputEVKey;
extern NSString *const kCIInputExtentKey;
extern NSString *const kCIInputImageKey;
extern NSString *const kCIInputIntensityKey;
extern NSString *const kCIInputSaturationKey;
extern NSString *const kCIInputRadiusKey;
extern NSString *const kCIInputScaleKey;
extern NSString *const kCIInputAspectRatioKey;
extern NSString *const kCIAttributeFilterCategories;
extern NSString *const kCICategoryColorEffect;
extern NSString *const kCICategoryInterlaced;
extern NSString *const kCICategoryNonSquarePixels;
extern NSString *const kCICategoryStillImage;
extern NSString *const kCICategoryVideo;
extern NSString *const kCIOutputImageKey;
extern NSString *const kCIApplyOptionDefinition;

extern NSString *const kCIAttributeClass;
extern NSString *const kCIAttributeDefault;
extern NSString *const kCIAttributeDisplayName;
extern NSString *const kCIAttributeFilterDisplayName;
extern NSString *const kCIAttributeFilterName;
extern NSString *const kCIAttributeIdentity;
extern NSString *const kCIAttributeMax;
extern NSString *const kCIAttributeMin;
extern NSString *const kCIAttributeSliderMin;
extern NSString *const kCIAttributeSliderMax;
extern NSString *const kCIAttributeType;

extern NSString *const kCIAttributeTypeAngle;
extern NSString *const kCIAttributeTypeBoolean;
extern NSString *const kCIAttributeTypeDistance;
extern NSString *const kCIAttributeTypeOffset;
extern NSString *const kCIAttributeTypePosition;
extern NSString *const kCIAttributeTypePosition3;
extern NSString *const kCIAttributeTypeRectangle;
extern NSString *const kCIAttributeTypeScalar;
extern NSString *const kCIAttributeTypeTime;

extern NSString *const kCICategoryCompositeOperation;
extern NSString *const kCICategoryGenerator;
extern NSString *const kCICategoryGradient;
extern NSString *const kCICategoryReduction;
extern NSString *const kCICategoryTransition;

@class CIImage;
@protocol CIFilterConstructor;

@interface CIFilter : NSObject <NSSecureCoding, NSCopying>
{
@private
    void *_priv[8];
}

// The filter of that name; nil for one that is not implemented.
+ (CIFilter *) filterWithName: (NSString *) name;
+ (CIFilter *) filterWithName: (NSString *) name withInputParameters: (NSDictionary *) parameters;
// The names of the filters that are in all of the categories, sorted; of every filter for no category.
+ (NSArray<NSString *> *) filterNamesInCategory: (NSString *) category;
+ (NSArray<NSString *> *) filterNamesInCategories: (NSArray<NSString *> *) categories;
// NO leaves the input parameters without values, YES is what +filterWithName: does.
+ (CIFilter *) filterWithName: (NSString *) name setDefaults: (BOOL) setDefaults;
// +filterWithName: then asks the constructor, which is retained, for the filters of that name.
+ (void) registerFilterName: (NSString *) name
                constructor: (id<CIFilterConstructor>) constructor
            classAttributes: (NSDictionary<NSString *, id> *) attributes;
// Nil for a filter that has no output (the base class).
@property (nonatomic, readonly) CIImage *outputImage;

// The name a filter has in the key paths of a layer, "filters.<name>.<key>"; at first that of its class.
@property (atomic, readwrite, copy) NSString *name;
// Whether Core Animation applies the filter. Core Image itself does not look at it.
@property (getter=isEnabled) BOOL enabled;

@property (nonatomic, readonly) NSArray<NSString *> *inputKeys;
@property (nonatomic, readonly) NSArray<NSString *> *outputKeys;
@property (nonatomic, readonly) NSDictionary<NSString *, id> *attributes;

- (void) setDefaults;

@end

// Values: black-box observation on macOS 26.1 (Build 25B78). A program printed each constant that the
// public CoreImage SDK headers export. No Apple binary or private source was read.
extern NSString *const kCIApplyOptionColorSpace;
extern NSString *const kCIApplyOptionExtent;
extern NSString *const kCIApplyOptionUserInfo;
extern NSString *const kCIAttributeDescription;
extern NSString *const kCIAttributeFilterAvailable_iOS;
extern NSString *const kCIAttributeFilterAvailable_Mac;
extern NSString *const kCIAttributeName;
extern NSString *const kCIAttributeReferenceDocumentation;
extern NSString *const kCIAttributeTypeColor;
extern NSString *const kCIAttributeTypeCount;
extern NSString *const kCIAttributeTypeGradient;
extern NSString *const kCIAttributeTypeImage;
extern NSString *const kCIAttributeTypeInteger;
extern NSString *const kCIAttributeTypeOpaqueColor;
extern NSString *const kCIAttributeTypeTransform;
extern NSString *const kCICategoryBlur;
extern NSString *const kCICategoryBuiltIn;
extern NSString *const kCICategoryColorAdjustment;
extern NSString *const kCICategoryDistortionEffect;
extern NSString *const kCICategoryFilterGenerator;
extern NSString *const kCICategoryGeometryAdjustment;
extern NSString *const kCICategoryHalftoneEffect;
extern NSString *const kCICategoryHighDynamicRange;
extern NSString *const kCICategorySharpen;
extern NSString *const kCICategoryStylize;
extern NSString *const kCICategoryTileEffect;
extern NSString *const kCIDynamicRangeConstrainedHigh;
extern NSString *const kCIDynamicRangeHigh;
extern NSString *const kCIDynamicRangeStandard;
extern NSString *const kCIInputAmountKey;
extern NSString *const kCIInputBacksideImageKey;
extern NSString *const kCIInputBiasKey;
extern NSString *const kCIInputBiasVectorKey;
extern NSString *const kCIInputCenterKey;
extern NSString *const kCIInputColor0Key;
extern NSString *const kCIInputColor1Key;
extern NSString *const kCIInputColorSpaceKey;
extern NSString *const kCIInputCountKey;
extern NSString *const kCIInputDepthImageKey;
extern NSString *const kCIInputDisparityImageKey;
extern NSString *const kCIInputExtrapolateKey;
extern NSString *const kCIInputGradientImageKey;
extern NSString *const kCIInputMaskImageKey;
extern NSString *const kCIInputMatteImageKey;
extern NSString *const kCIInputPaletteImageKey;
extern NSString *const kCIInputPerceptualKey;
extern NSString *const kCIInputPoint0Key;
extern NSString *const kCIInputPoint1Key;
extern NSString *const kCIInputRadius0Key;
extern NSString *const kCIInputRadius1Key;
extern NSString *const kCIInputRefractionKey;
extern NSString *const kCIInputShadingImageKey;
extern NSString *const kCIInputSharpnessKey;
extern NSString *const kCIInputTargetImageKey;
extern NSString *const kCIInputThresholdKey;
extern NSString *const kCIInputTimeKey;
extern NSString *const kCIInputTransformKey;
extern NSString *const kCIInputVersionKey;
extern NSString *const kCIInputWeightsKey;
extern NSString *const kCIInputWidthKey;
extern NSString *const kCIUIParameterSet;
extern NSString *const kCIUISetAdvanced;
extern NSString *const kCIUISetBasic;
extern NSString *const kCIUISetDevelopment;
extern NSString *const kCIUISetIntermediate;
