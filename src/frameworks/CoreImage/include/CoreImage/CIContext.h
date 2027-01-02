/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Darling Developers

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
#include <CoreVideo/CVPixelBuffer.h>
#include <CoreGraphics/CoreGraphics.h>

@class CIImage;
typedef int CIFormat;

extern NSString *const kCIContextOutputPremultiplied;

@interface CIContext : NSObject {
    CGContextRef _cgContext;
}

+ (CIContext *) contextWithCGContext: (CGContextRef) cgContext options: (NSDictionary *) options;
- (void) drawImage: (CIImage *) image atPoint: (CGPoint) point fromRect: (CGRect) fromRect;
- (void) drawImage: (CIImage *) image inRect: (CGRect) inRect fromRect: (CGRect) fromRect;
- (void) render: (CIImage *) image toBitmap: (void *) data rowBytes: (ptrdiff_t) rowBytes bounds: (CGRect) bounds format: (CIFormat) format colorSpace: (CGColorSpaceRef) colorSpace;

+ (CIContext *) context;
+ (CIContext *) contextWithOptions: (NSDictionary *) options;
// Renders on the CPU; the options are ignored.
- (instancetype) initWithOptions: (NSDictionary *) options;
// The part of the image inside rect (origin at the bottom left, clipped to the image's extent), as a new image the caller
// releases; NULL when nothing is left.
- (CGImageRef) createCGImage: (CIImage *) image fromRect: (CGRect) rect CF_RETURNS_RETAINED;
- (void) render: (CIImage *) image toCVPixelBuffer: (CVPixelBufferRef) buffer;
- (void) render: (CIImage *) image toCVPixelBuffer: (CVPixelBufferRef) buffer bounds: (CGRect) bounds colorSpace: (CGColorSpaceRef) colorSpace;
// The image encoded as a PNG, TIFF, JPEG or HEIF file, rendered in the given colour space and pixel format (8-bit
// RGBA, ARGB, BGRA, ABGR, or L8 with a monochrome colour space); nil when it cannot be. A JPEG or HEIF file honours
// kCGImageDestinationLossyCompressionQuality in the options; the other options are ignored.
- (NSData *) PNGRepresentationOfImage: (CIImage *) image format: (CIFormat) format colorSpace: (CGColorSpaceRef) colorSpace options: (NSDictionary *) options;
- (NSData *) TIFFRepresentationOfImage: (CIImage *) image format: (CIFormat) format colorSpace: (CGColorSpaceRef) colorSpace options: (NSDictionary *) options;
- (NSData *) JPEGRepresentationOfImage: (CIImage *) image colorSpace: (CGColorSpaceRef) colorSpace options: (NSDictionary *) options;
- (NSData *) HEIFRepresentationOfImage: (CIImage *) image format: (CIFormat) format colorSpace: (CGColorSpaceRef) colorSpace options: (NSDictionary *) options;

@end

// Values: black-box observation on macOS 26.1 (Build 25B78). A program printed each constant that the
// public CoreImage SDK headers export. No Apple binary or private source was read.
extern NSString *const kCIContextAllowLowPower;
extern NSString *const kCIContextCacheIntermediates;
extern NSString *const kCIContextCVMetalTextureCache;
extern NSString *const kCIContextHighQualityDownsample;
extern NSString *const kCIContextMemoryLimit;
extern NSString *const kCIContextName;
extern NSString *const kCIContextPriorityRequestLow;
extern NSString *const kCIContextWorkingFormat;
extern NSString *const kCIImageRepresentationAVDepthData;
extern NSString *const kCIImageRepresentationAVPortraitEffectsMatte;
extern NSString *const kCIImageRepresentationAVSemanticSegmentationMattes;
extern NSString *const kCIImageRepresentationDepthImage;
extern NSString *const kCIImageRepresentationDisparityImage;
extern NSString *const kCIImageRepresentationHDRGainMapAsRGB;
extern NSString *const kCIImageRepresentationHDRGainMapImage;
extern NSString *const kCIImageRepresentationHDRImage;
extern NSString *const kCIImageRepresentationPortraitEffectsMatteImage;
extern NSString *const kCIImageRepresentationSemanticSegmentationGlassesMatteImage;
extern NSString *const kCIImageRepresentationSemanticSegmentationHairMatteImage;
extern NSString *const kCIImageRepresentationSemanticSegmentationSkinMatteImage;
extern NSString *const kCIImageRepresentationSemanticSegmentationSkyMatteImage;
extern NSString *const kCIImageRepresentationSemanticSegmentationTeethMatteImage;
extern NSString *const kCIContextOutputColorSpace;
extern NSString *const kCIContextUseSoftwareRenderer;
extern NSString *const kCIContextWorkingColorSpace;
