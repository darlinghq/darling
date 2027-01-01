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

#import <AVFoundation/AVAssetReaderOutput.h>

@class AVAssetTrack;

// Video: with a pixel format in the output settings (kCVPixelBufferPixelFormatTypeKey) the samples are decoded
// into image buffers of that format, at the track's size. Without output settings the samples are the compressed
// ones, with their format description. Audio is delivered compressed; audio decoding is not implemented.
@interface AVAssetReaderTrackOutput : AVAssetReaderOutput {
@private
	id _trackOutputInternal;
}

+ (nonnull instancetype)assetReaderTrackOutputWithTrack:(nonnull AVAssetTrack *)track outputSettings:(nullable NSDictionary<NSString *, id> *)outputSettings;
- (nonnull instancetype)initWithTrack:(nonnull AVAssetTrack *)track outputSettings:(nullable NSDictionary<NSString *, id> *)outputSettings;

@property (nonatomic, readonly) AVAssetTrack *track;
@property (nonatomic, readonly) NSDictionary<NSString *, id> *outputSettings;

@end
