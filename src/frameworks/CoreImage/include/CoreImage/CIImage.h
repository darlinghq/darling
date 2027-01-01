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
#include <CoreGraphics/CoreGraphics.h>
#include <CoreVideo/CVPixelBuffer.h>
#include <ImageIO/CGImageProperties.h>
#include <IOSurface/IOSurfaceRef.h>

extern NSString *const kCIImageColorSpace;

@class CIColor;
@class CIImageNode;

typedef int CIFormat;

extern const CIFormat kCIFormatARGB8;
extern const CIFormat kCIFormatRGBA8;
extern const CIFormat kCIFormatBGRA8;
extern const CIFormat kCIFormatABGR8;
extern const CIFormat kCIFormatRGBAh;
extern const CIFormat kCIFormatRGBA16;
extern const CIFormat kCIFormatRGBAf;

@interface CIImage : NSObject {
    /* Named as <QuartzCore/CIImage.h> names it, so a subclass built against either
       header finds the ivar. See the commit body. */
    CGImageRef _cgImage;
    /* Where the extent starts; a transform can move it. */
    CGPoint _origin;
    /* Transforms take the nearest pixel instead of blending. */
    BOOL _samplesNearest;
    /* Set for an image that is computed when it is rendered (generators and what is made from them). */
    CIImageNode *_node;
}

+ (CIImage *) emptyImage;
+ (CIImage *) imageWithCGImage: (CGImageRef) cgImage;
// Only 32BGRA buffers are supported (premultiplied alpha); any other format gives nil.
+ (CIImage *) imageWithCVPixelBuffer: (CVPixelBufferRef) pixelBuffer;
- initWithCVPixelBuffer: (CVPixelBufferRef) pixelBuffer;
// A copy of a single-plane surface with 8-bit BGRA, RGBA, ARGB or ABGR pixels, or nil. Of the options only
// kCIImageColorSpace is honoured (sRGB by default).
+ (CIImage *) imageWithIOSurface: (IOSurfaceRef) surface;
+ (CIImage *) imageWithIOSurface: (IOSurfaceRef) surface options: (NSDictionary *) options;
- (instancetype) initWithIOSurface: (IOSurfaceRef) surface;
- (instancetype) initWithIOSurface: (IOSurfaceRef) surface options: (NSDictionary *) options;
// The first image of a file URL, or nil. Of the options only kCIImageApplyOrientationProperty is honoured.
+ (CIImage *) imageWithContentsOfURL: (NSURL *) url;
+ (CIImage *) imageWithContentsOfURL: (NSURL *) url options: (NSDictionary *) options;
- (instancetype) initWithContentsOfURL: (NSURL *) url;
- (instancetype) initWithContentsOfURL: (NSURL *) url options: (NSDictionary *) options;
// An image of one colour with an infinite extent.
+ (CIImage *) imageWithColor: (CIColor *) color;
- (instancetype) initWithColor: (CIColor *) color;
- (CIImage *) imageByCroppingToRect: (CGRect) rect;
- (CIImage *) imageByCompositingOverImage: (CIImage *) background;

// The output of the filter of that name with its defaults, the given parameters and this image as input; nil if
// there is no such filter.
- (CIImage *) imageByApplyingFilter: (NSString *) filterName;
- (CIImage *) imageByApplyingFilter: (NSString *) filterName withInputParameters: (NSDictionary *) parameters;
- (CIImage *) imageByApplyingGaussianBlurWithSigma: (double) sigma;
// The pixels of the edges go on outwards without end.
- (CIImage *) imageByClampingToExtent;
- (CIImage *) imageByPremultiplyingAlpha;
- (CIImage *) imageByUnpremultiplyingAlpha;
// The part inside the extent, made opaque.
- (CIImage *) imageBySettingAlphaOneInExtent: (CGRect) extent;

// The pixels this image is made of; NULL for the empty image and for an infinite one.
- (CGImageRef) CGImage;
// Orientation values use the TIFF/EXIF numbering (1 to 8), as CGImagePropertyOrientation does.
- (CIImage *) imageByApplyingCGOrientation: (int) orientation;
- (CIImage *) imageByApplyingTransform: (CGAffineTransform) transform;
- (CIImage *) imageBySamplingNearest;
- (CIImage *) imageBySamplingLinear;

- initWithCGImage: (CGImageRef) cgImage;
- initWithCVPixelBuffer: (CVPixelBufferRef) pixelBuffer;

- (CGRect) extent;

// Orientation values use the TIFF/EXIF numbering also used by ImageIO.
- (CIImage *) imageByApplyingOrientation: (int) orientation;

@end

// Values: black-box observation on macOS 26.1 (Build 25B78). A program printed each constant that the
// public CoreImage SDK headers export. No Apple binary or private source was read.
extern const CIFormat kCIFormatA16;
extern const CIFormat kCIFormatA8;
extern const CIFormat kCIFormatAf;
extern const CIFormat kCIFormatAh;
extern const CIFormat kCIFormatL16;
extern const CIFormat kCIFormatL8;
extern const CIFormat kCIFormatLA16;
extern const CIFormat kCIFormatLA8;
extern const CIFormat kCIFormatLAf;
extern const CIFormat kCIFormatLAh;
extern const CIFormat kCIFormatLf;
extern const CIFormat kCIFormatLh;
extern const CIFormat kCIFormatR16;
extern const CIFormat kCIFormatR8;
extern const CIFormat kCIFormatRf;
extern const CIFormat kCIFormatRG16;
extern const CIFormat kCIFormatRG8;
extern const CIFormat kCIFormatRGB10;
extern const CIFormat kCIFormatRGBX16;
extern const CIFormat kCIFormatRGBX8;
extern const CIFormat kCIFormatRGBXf;
extern const CIFormat kCIFormatRGBXh;
extern const CIFormat kCIFormatRGf;
extern const CIFormat kCIFormatRGh;
extern const CIFormat kCIFormatRh;
extern NSString *const kCIImageApplyCleanAperture;
extern NSString *const kCIImageApplyOrientationProperty;
extern NSString *const kCIImageAutoAdjustCrop;
extern NSString *const kCIImageAutoAdjustEnhance;
extern NSString *const kCIImageAutoAdjustFeatures;
extern NSString *const kCIImageAutoAdjustLevel;
extern NSString *const kCIImageAutoAdjustRedEye;
extern NSString *const kCIImageAuxiliaryDepth;
extern NSString *const kCIImageAuxiliaryDisparity;
extern NSString *const kCIImageAuxiliaryHDRGainMap;
extern NSString *const kCIImageAuxiliaryPortraitEffectsMatte;
extern NSString *const kCIImageAuxiliarySemanticSegmentationGlassesMatte;
extern NSString *const kCIImageAuxiliarySemanticSegmentationHairMatte;
extern NSString *const kCIImageAuxiliarySemanticSegmentationSkinMatte;
extern NSString *const kCIImageAuxiliarySemanticSegmentationSkyMatte;
extern NSString *const kCIImageAuxiliarySemanticSegmentationTeethMatte;
extern NSString *const kCIImageCacheImmediately;
extern NSString *const kCIImageContentAverageLightLevel;
extern NSString *const kCIImageContentHeadroom;
extern NSString *const kCIImageExpandToHDR;
extern NSString *const kCIImageGenerateFlexGTC;
extern NSString *const kCIImageNearestSampling;
extern NSString *const kCIImageProperties;
extern NSString *const kCIImageTextureFormat;
extern NSString *const kCIImageTextureTarget;
extern NSString *const kCIImageToneMapHDRtoSDR;
