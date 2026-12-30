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
#import <AVFoundation/AVMediaFormat.h>

@class AVAssetWriterInput;
@class AVMetadataItem;

typedef NS_ENUM(NSInteger, AVAssetWriterStatus) {
	AVAssetWriterStatusUnknown = 0,
	AVAssetWriterStatusWriting = 1,
	AVAssetWriterStatusCompleted = 2,
	AVAssetWriterStatusFailed = 3,
	AVAssetWriterStatusCancelled = 4,
};

// Writes H.264 or HEVC video (encoded with VideoToolbox, or appended already compressed) into an MP4 or
// QuickTime movie file. See AVAssetWriterInput for what an input accepts.
@interface AVAssetWriter : NSObject {
@private
	id _internal;
}

+ (nullable instancetype)assetWriterWithURL:(NSURL *)outputURL fileType:(AVFileType)outputFileType error:(NSError **)outError;
- (nullable instancetype)initWithURL:(NSURL *)outputURL fileType:(AVFileType)outputFileType error:(NSError **)outError NS_SWIFT_NAME(init(outputURL:fileType:));

@property (nonatomic, readonly) NSURL *outputURL;
@property (nonatomic, readonly) AVFileType outputFileType;
@property (nonatomic, readonly) AVAssetWriterStatus status;
@property (nonatomic, readonly) NSError *error;
@property (nonatomic, readonly) NSArray<AVAssetWriterInput *> *inputs;
@property (nonatomic, copy) NSArray<AVMetadataItem *> *metadata;
@property (nonatomic) BOOL shouldOptimizeForNetworkUse;
@property (nonatomic) CMTime movieFragmentInterval;

- (BOOL)canAddInput:(AVAssetWriterInput *)input;
- (void)addInput:(AVAssetWriterInput *)input NS_SWIFT_NAME(add(_:));
- (BOOL)startWriting;
- (void)startSessionAtSourceTime:(CMTime)startTime;
- (void)endSessionAtSourceTime:(CMTime)endTime;
- (void)cancelWriting;
- (void)finishWritingWithCompletionHandler:(void (^)(void))handler;
- (BOOL)finishWriting;

@end
