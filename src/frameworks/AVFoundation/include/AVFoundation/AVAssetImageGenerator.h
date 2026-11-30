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

typedef NS_ENUM(NSInteger, AVAssetImageGeneratorResult) {
	AVAssetImageGeneratorSucceeded = 0,
	AVAssetImageGeneratorFailed = 1,
	AVAssetImageGeneratorCancelled = 2,
};

typedef void (^AVAssetImageGeneratorCompletionHandler)(CMTime requestedTime, CGImageRef image, CMTime actualTime,
	AVAssetImageGeneratorResult result, NSError *error);

// Video frames of a local file as CGImages: the frame shown at a time (the last one at or before it; the
// first one for a time before the first frame). The frames are decoded from the start of the file, so a time far
// into a long file takes proportionally long, and the time tolerances are not used.
@interface AVAssetImageGenerator : NSObject {
@private
	id _priv;
}

+ (instancetype)assetImageGeneratorWithAsset:(AVAsset *)asset;
- (instancetype)initWithAsset:(AVAsset *)asset;

@property (nonatomic, readonly) AVAsset *asset;
// Zero (the default) is the size of the video; otherwise the image fits inside this size with its aspect ratio kept.
@property (nonatomic) CGSize maximumSize;
@property (nonatomic) BOOL appliesPreferredTrackTransform;
@property (nonatomic) CMTime requestedTimeToleranceBefore;
@property (nonatomic) CMTime requestedTimeToleranceAfter;

// The caller releases the image.
- (CGImageRef)copyCGImageAtTime:(CMTime)requestedTime actualTime:(CMTime *)actualTime error:(NSError **)outError CF_RETURNS_RETAINED;
// The handler is called once for each time, in order, on a background queue.
- (void)generateCGImagesAsynchronouslyForTimes:(NSArray<NSValue *> *)requestedTimes completionHandler:(AVAssetImageGeneratorCompletionHandler)handler;
- (void)cancelAllCGImageGeneration;

@end

extern NSString *const AVAssetImageGeneratorDynamicRangePolicyMatchSource;
