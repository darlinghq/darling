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

#import <Foundation/Foundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreGraphics/CoreGraphics.h>

@class AVAsset;

typedef NSString *AVAssetImageGeneratorApertureMode NS_STRING_ENUM;
extern AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeCleanAperture;
extern AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeProductionAperture;
extern AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeEncodedPixels;

typedef NS_ENUM(NSInteger, AVAssetImageGeneratorResult) {
	AVAssetImageGeneratorSucceeded = 0,
	AVAssetImageGeneratorFailed = 1,
	AVAssetImageGeneratorCancelled = 2,
};

typedef void (^AVAssetImageGeneratorCompletionHandler)(CMTime requestedTime, CGImageRef image, CMTime actualTime,
	AVAssetImageGeneratorResult result, NSError *error);

// Makes still images of the first video track of a local media file.
@interface AVAssetImageGenerator : NSObject {
@private
	id _priv;
}

+ (instancetype)assetImageGeneratorWithAsset:(AVAsset *)asset;
- (instancetype)initWithAsset:(AVAsset *)asset;

@property (nonatomic, readonly) AVAsset *asset;
// Whether the images are turned by the track's preferredTransform. Default NO.
@property (nonatomic) BOOL appliesPreferredTrackTransform;
// The largest size of an image; the image is scaled down to fit, keeping its aspect ratio, and never scaled up.
// Default CGSizeZero: the size of the track's pixels.
@property (nonatomic) CGSize maximumSize;
// Default nil. Recorded only: the pixels are always the encoded ones (no clean aperture is available).
@property (nonatomic, copy) AVAssetImageGeneratorApertureMode apertureMode;
// How far from the requested time the frame of an image may be. Default kCMTimePositiveInfinity, which lets the
// generator pick the nearest keyframe, the cheapest frame to decode; kCMTimeZero asks for the frame shown at the
// requested time.
@property (nonatomic) CMTime requestedTimeToleranceBefore;
@property (nonatomic) CMTime requestedTimeToleranceAfter;

// The image is returned retained (release it); NULL with *outError set when there is none. *actualTime is the
// presentation time of the frame, or kCMTimeInvalid on failure.
- (CGImageRef)copyCGImageAtTime:(CMTime)requestedTime actualTime:(CMTime *)actualTime error:(NSError **)outError CF_RETURNS_RETAINED;
// Calls the handler once per time, in order, on a private queue; the image is valid during the call.
- (void)generateCGImagesAsynchronouslyForTimes:(NSArray<NSValue *> *)requestedTimes completionHandler:(AVAssetImageGeneratorCompletionHandler)handler;
// The times not yet generated are reported to their handlers as AVAssetImageGeneratorCancelled.
- (void)cancelAllCGImageGeneration;

@end

extern NSString *const AVAssetImageGeneratorDynamicRangePolicyMatchSource;

typedef NSString * AVAssetImageGeneratorDynamicRangePolicy;

extern AVAssetImageGeneratorDynamicRangePolicy const AVAssetImageGeneratorDynamicRangePolicyForceSDR API_AVAILABLE(macos(15.0));
