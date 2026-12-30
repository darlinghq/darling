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

@class AVAsset;
@class AVAssetReaderOutput;

typedef NS_ENUM(NSInteger, AVAssetReaderStatus) {
	AVAssetReaderStatusUnknown = 0,
	AVAssetReaderStatusReading = 1,
	AVAssetReaderStatusCompleted = 2,
	AVAssetReaderStatusFailed = 3,
	AVAssetReaderStatusCancelled = 4,
};

// Reads the samples of the tracks of a local media file, one AVAssetReaderTrackOutput per track.
@interface AVAssetReader : NSObject {
@private
	id _priv;
}

+ (instancetype)assetReaderWithAsset:(AVAsset *)asset error:(NSError **)outError;
- (instancetype)initWithAsset:(AVAsset *)asset error:(NSError **)outError;

@property (nonatomic, readonly) AVAsset *asset;
@property (nonatomic, readonly) AVAssetReaderStatus status;
@property (nonatomic, readonly) NSError *error;
@property (nonatomic, readonly) NSArray<AVAssetReaderOutput *> *outputs;
// The part of the media to read; the default (invalid) is all of it. Set before startReading.
@property (nonatomic) CMTimeRange timeRange;

- (BOOL)canAddOutput:(AVAssetReaderOutput *)output;
- (void)addOutput:(AVAssetReaderOutput *)output NS_SWIFT_NAME(add(_:));
- (BOOL)startReading;
- (void)cancelReading;

@end
