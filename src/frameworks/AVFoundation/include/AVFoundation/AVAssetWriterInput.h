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
#import <AVFoundation/AVMediaFormat.h>

typedef NSString * AVAssetWriterInputMediaDataLocation;

extern AVAssetWriterInputMediaDataLocation const AVAssetWriterInputMediaDataLocationBeforeMainMediaDataNotInterleaved API_AVAILABLE(macos(10.13));
extern AVAssetWriterInputMediaDataLocation const AVAssetWriterInputMediaDataLocationInterleavedWithMainMediaData API_AVAILABLE(macos(10.13));
extern AVAssetWriterInputMediaDataLocation const AVAssetWriterInputMediaDataLocationSparselyInterleavedWithMainMediaData API_AVAILABLE(macos(26.0));

// An input takes the media of one track. For video, outputSettings holds AVVideoCodecKey (AVVideoCodecTypeH264
// or AVVideoCodecTypeHEVC), AVVideoWidthKey, AVVideoHeightKey and optionally AVVideoCompressionPropertiesKey
// (AVVideoAverageBitRateKey, AVVideoMaxKeyFrameIntervalKey, AVVideoAllowFrameReorderingKey); samples with an image
// buffer are then encoded. With nil outputSettings, samples that are already compressed H.264 or HEVC are
// written as they are.
@interface AVAssetWriterInput : NSObject {
@private
	id _internal;
}

+ (instancetype)assetWriterInputWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings;
- (nonnull instancetype)initWithMediaType:(nonnull AVMediaType)mediaType outputSettings:(nullable NSDictionary<NSString *, id> *)outputSettings;
// The hint describes the samples that will be appended. The video size is taken from it when outputSettings has neither width nor height.
+ (instancetype)assetWriterInputWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings
	sourceFormatHint:(CMFormatDescriptionRef)sourceFormatHint;
- (instancetype)initWithMediaType:(AVMediaType)mediaType outputSettings:(NSDictionary<NSString *, id> *)outputSettings
	sourceFormatHint:(CMFormatDescriptionRef)sourceFormatHint;

@property (nonatomic, readonly) AVMediaType mediaType;
@property (nonatomic, readonly) NSDictionary<NSString *, id> *outputSettings;
@property (nonatomic, readonly) CMFormatDescriptionRef sourceFormatHint;
@property (nonatomic) BOOL expectsMediaDataInRealTime;
// A preference, which cannot be set once writing has started. The writer interleaves every track whatever it says.
@property (nonatomic, copy) AVAssetWriterInputMediaDataLocation mediaDataLocation API_AVAILABLE(macos(10.13));
@property (nonatomic) CGAffineTransform transform;
@property (nonatomic) CMTimeScale mediaTimeScale;
@property (nonatomic, readonly, getter=isReadyForMoreMediaData) BOOL readyForMoreMediaData;

- (void)requestMediaDataWhenReadyOnQueue:(dispatch_queue_t)queue usingBlock:(void (^)(void))block;
- (BOOL)appendSampleBuffer:(CMSampleBufferRef)sampleBuffer;
- (void)markAsFinished;

@end
