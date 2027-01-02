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

#ifndef AVPlaybackPrivate_h
#define AVPlaybackPrivate_h

// Private interfaces between the playback classes of AVFoundation.

#import <AVFoundation/AVAsset.h>
#import <AVFoundation/AVAssetInternal.h>
#import <AVFoundation/AVURLAsset.h>
#import <AVFoundation/AVAssetTrack.h>
#import <AVFoundation/AVAssetTrackInternal.h>
#import <AVFoundation/AVMetadataItem.h>
#import <AVFoundation/AVPlayer.h>
#import <AVFoundation/AVPlayerInternal.h>
#import <AVFoundation/AVPlayerItem.h>
#import <AVFoundation/AVPlayerItemInternal.h>
#import <AVFoundation/AVPlayerItemOutput.h>
#import <AVFoundation/AVPlayerItemTrack.h>
#import <AVFoundation/AVPlayerItemVideoOutput.h>
#import <AVFoundation/AVPlayerItemVideoOutputInternal.h>
#import <AVFoundation/AVPlayerLayer.h>
#import <AVFoundation/AVPlayerLayerInternal.h>
#import <AVFoundation/AVComposition.h>
#import <AVFoundation/AVCompositionTrack.h>
#import <AVFoundation/AVCompositionTrackSegment.h>

AVKeyValueStatus AVPlaybackStatusOfKey(id object, NSString *key, NSError **outError);
void AVPlaybackLoadKeys(NSArray *keys, void (^handler)(void));
BOOL AVPlaybackIsHTTPURL(NSURL *URL);

// A CGImage over the pixels of a 32BGRA pixel buffer, without copying them. NULL if the buffer
// cannot be mapped. The buffer stays locked and retained until the image is released.
CGImageRef AVPlaybackCreateImageFromPixelBuffer(CVPixelBufferRef pixelBuffer);

struct AVPEMedia;

@interface AVAsset (AVPlaybackPrivate)
- (AVAssetInternal *)_internal;
@end

@interface AVURLAsset (AVPlaybackHTTPPrivate)
// NO while a remote asset is not loaded yet; its properties then wait for the server.
- (BOOL)_isLoaded;
- (void)_populateIfNeededFromMedia:(struct AVPEMedia *)media;
@end

@interface AVAsset (AVMetadataPrivate)
// The items of the ISO user data format (the children of moov/udta), in file order; empty if none.
- (NSArray *)_isoUserDataItems;
@end

@interface AVMetadataItem (AVMetadataPrivate)
- (instancetype)_initWithUserDataType:(uint32_t)type payload:(NSData *)payload;
- (AVMetadataItemInternal *)_internal;
- (id)_copyWithClass:(Class)cls zone:(NSZone *)zone;
@end

@interface AVAssetTrack (AVPlaybackPrivate)
- (AVAssetTrackInternal *)_internal;
- (instancetype)_initWithAsset:(AVAsset *)asset
                       trackID:(CMPersistentTrackID)trackID
                     mediaType:(AVMediaType)mediaType
                   naturalSize:(CGSize)naturalSize
              nominalFrameRate:(float)nominalFrameRate
                     timeRange:(CMTimeRange)timeRange
            formatDescriptions:(NSArray *)formatDescriptions;
@end

@interface AVComposition (AVPlaybackPrivate)
// The longest end of the tracks.
- (void)_refreshDuration;
// The file that plays the composition, if the composition is that whole file unchanged.
- (NSURL *)_playbackURL;
- (id)_copyWithClass:(Class)cls;
@end

@interface AVCompositionTrack (AVPlaybackPrivate)
// The segments, in track time; the mutable track edits them in place.
- (NSMutableArray *)_segmentStorage;
// The time range follows from the segments: from zero to the end of the last one.
- (void)_refreshTimeRange;
@end

@interface AVPlayerItem (AVPlaybackPrivate)
- (AVPlayerItemInternal *)_internal;
// Main thread: the item's state after a player took it.
- (void)_setStatus:(AVPlayerItemStatus)status error:(NSError *)error;
@end

@interface AVPlayerItemTrack (AVPlaybackPrivate)
- (instancetype)_initWithAssetTrack:(AVAssetTrack *)assetTrack;
// The item that owns the track; it clears this when it goes away.
- (void)_setItem:(AVPlayerItem *)item;
@end

@interface AVPlayerItemVideoOutput (AVPlaybackPrivate)
- (void)_setItem:(AVPlayerItem *)item;
// The buffer the output hands out for a decoded frame (retained); the frame counts as seen.
- (CVPixelBufferRef)_copyOutputBufferForFrame:(CVPixelBufferRef)frame serial:(uint64_t)serial;
@end

@interface AVPlayer (AVPlaybackPrivate)
- (AVPlayerInternal *)_internal;
- (void)_didPlayToEndWithRate:(float)rate;
@end

@interface AVPlayerLayer (AVPlaybackPrivate)
// Main thread.
- (void)_showImage:(CGImageRef)image;
@end

@interface AVPlayerInternal (Playback)
- (instancetype)initWithPlayer:(AVPlayer *)owner;
// Stops playback and detaches from the player. Idempotent.
- (void)invalidate;
- (void)replaceItem:(AVPlayerItem *)newItem;
- (float)rate;
- (void)setRate:(float)rate;
// Applies the player's volume and muted state to the audio output.
- (void)updateVolume;
// Applies the item's audioTimePitchAlgorithm to the audio output.
- (void)updateAudioTimePitchAlgorithm;
- (NSInteger)timeControlStatus;
- (CMTime)currentTime;
// NO for a remote file whose server only sends it from start to end.
- (BOOL)canSeek;
- (void)seekToTime:(CMTime)time completionHandler:(void (^)(BOOL finished))completionHandler;
- (void)registerLayer:(AVPlayerLayer *)layer;
- (void)unregisterLayer:(AVPlayerLayer *)layer;
// The newest frame as an image or pixel buffer (retained), with its serial number. NULL before the first frame.
- (CGImageRef)copyLatestImage;
- (CVPixelBufferRef)copyLatestPixelBuffer:(uint64_t *)serial;
- (id)addPeriodicObserverWithInterval:(CMTime)interval queue:(dispatch_queue_t)queue block:(void (^)(CMTime))block;
- (id)addBoundaryObserverForTimes:(NSArray<NSValue *> *)times queue:(dispatch_queue_t)queue block:(void (^)(void))block;
- (void)removeTimeObserver:(id)observer;
@end

#endif
