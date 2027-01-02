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

#import "AVPlaybackPrivate.h"
#import <AVFoundation/AVTime.h>
#import <AVFoundation/AVURLAsset.h>
#import <darling-stub-forwarding.h>

@implementation AVPlayerItem

+ (instancetype)playerItemWithURL:(NSURL *)URL
{
    return [[[self alloc] initWithURL:URL] autorelease];
}

+ (instancetype)playerItemWithAsset:(AVAsset *)asset
{
    return [[[self alloc] initWithAsset:asset] autorelease];
}

- (instancetype)initWithURL:(NSURL *)URL
{
    return [self initWithAsset:[AVURLAsset URLAssetWithURL:URL options:nil]];
}

- (instancetype)initWithAsset:(AVAsset *)asset
{
    if ((self = [super init])) {
        _playerItem = [[AVPlayerItemInternal alloc] init];
        _playerItem->asset = [asset retain];
        _playerItem->status = AVPlayerItemStatusUnknown;
        _playerItem->outputs = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    for (AVPlayerItemOutput *output in [[_playerItem->outputs copy] autorelease])
        [self removeOutput:output];
    [_playerItem->tracks makeObjectsPerformSelector:@selector(_setItem:) withObject:nil];
    [_playerItem->tracks release];
    [_playerItem->audioTimePitchAlgorithm release];
    [_playerItem release];
    [super dealloc];
}

- (AVPlayerItemInternal *)_internal { return _playerItem; }

- (void)_setStatus:(AVPlayerItemStatus)status error:(NSError *)error
{
    for (NSString *key in @[ @"duration", @"presentationSize", @"tracks" ])
        [self willChangeValueForKey:key];
    [self willChangeValueForKey:@"status"];
    [self willChangeValueForKey:@"error"];
    [self willChangeValueForKey:@"playbackLikelyToKeepUp"];
    [self willChangeValueForKey:@"playbackBufferFull"];
    [self willChangeValueForKey:@"playbackBufferEmpty"];
    [self willChangeValueForKey:@"loadedTimeRanges"];
    [self willChangeValueForKey:@"seekableTimeRanges"];
    _playerItem->status = status;
    NSError *oldError = _playerItem->error;
    _playerItem->error = [error retain];
    [oldError release];
    [self didChangeValueForKey:@"seekableTimeRanges"];
    [self didChangeValueForKey:@"loadedTimeRanges"];
    [self didChangeValueForKey:@"playbackBufferEmpty"];
    [self didChangeValueForKey:@"playbackBufferFull"];
    [self didChangeValueForKey:@"playbackLikelyToKeepUp"];
    [self didChangeValueForKey:@"error"];
    [self didChangeValueForKey:@"status"];
    for (NSString *key in @[ @"tracks", @"presentationSize", @"duration" ])
        [self didChangeValueForKey:key];
}

- (AVPlayerItemStatus)status { return (AVPlayerItemStatus)_playerItem->status; }
- (NSError *)error { return _playerItem->error; }
- (AVAsset *)asset { return _playerItem->asset; }
// The properties of an item do not wait for a remote asset: until it is loaded, they have no value.
- (BOOL)_assetIsLoaded
{
    AVAsset *asset = _playerItem->asset;
    return ![asset isKindOfClass:[AVURLAsset class]] || [(AVURLAsset *)asset _isLoaded];
}

- (CMTime)duration { return [self _assetIsLoaded] ? [_playerItem->asset duration] : kCMTimeIndefinite; }
- (CGSize)presentationSize { return [self _assetIsLoaded] ? [_playerItem->asset naturalSize] : CGSizeZero; }
- (BOOL)isPlaybackLikelyToKeepUp { return _playerItem->status == AVPlayerItemStatusReadyToPlay; }
- (BOOL)isPlaybackBufferFull { return _playerItem->status == AVPlayerItemStatusReadyToPlay; }
- (BOOL)isPlaybackBufferEmpty { return _playerItem->status != AVPlayerItemStatusReadyToPlay; }

- (NSArray<NSValue *> *)_availableTimeRanges
{
    if (_playerItem->status != AVPlayerItemStatusReadyToPlay)
        return [NSArray array];
    CMTime dur = [self duration];
    if (!CMTIME_IS_NUMERIC(dur) || CMTimeCompare(dur, kCMTimeZero) <= 0)
        return [NSArray array];
    return [NSArray arrayWithObject:[NSValue valueWithCMTimeRange:CMTimeRangeMake(kCMTimeZero, dur)]];
}

- (NSArray<NSValue *> *)loadedTimeRanges { return [self _availableTimeRanges]; }
- (NSArray<NSValue *> *)seekableTimeRanges
{
    AVPlayer *player = _playerItem->player;
    return !player || [[player _internal] canSeek] ? [self _availableTimeRanges] : [NSArray array];
}
// The tracks follow the tracks of the asset, one for each. They are made on first use, once the asset has
// tracks, and then stay the same objects, so that a change of -[AVPlayerItemTrack setEnabled:] persists.
- (NSArray<AVPlayerItemTrack *> *)tracks
{
    @synchronized (self) {
        if (!_playerItem->tracks) {
            if (![self _assetIsLoaded])
                return [NSArray array];
            NSMutableArray *itemTracks = [NSMutableArray array];
            for (AVAssetTrack *assetTrack in [_playerItem->asset tracks]) {
                AVPlayerItemTrack *itemTrack = [[AVPlayerItemTrack alloc] _initWithAssetTrack:assetTrack];
                [itemTrack _setItem:self];
                [itemTracks addObject:itemTrack];
                [itemTrack release];
            }
            if ([itemTracks count] == 0)
                return [NSArray array];
            _playerItem->tracks = [itemTracks copy];
        }
        return _playerItem->tracks;
    }
}
- (NSArray<AVPlayerItemOutput *> *)outputs { return [[_playerItem->outputs copy] autorelease]; }

// QUIRK: any string is accepted and read back as given, also one that is not an algorithm; nil restores the
// default, Spectral. The audio is processed with the algorithm the string names (an unknown one plays like
// Spectral, the deprecated LowQualityZeroLatency like TimeDomain).
// Not documented. Evidence: black-box observation on macOS 26.7.3 x86_64 and 10.14.4 (tier 2).
// Test: tests/avplayer-playback.m, "audioTimePitchAlgorithm".
- (AVAudioTimePitchAlgorithm)audioTimePitchAlgorithm
{
    NSString *value;
    @synchronized (self) {
        value = [[_playerItem->audioTimePitchAlgorithm retain] autorelease];
    }
    return value ?: AVAudioTimePitchAlgorithmSpectral;
}

- (void)setAudioTimePitchAlgorithm:(AVAudioTimePitchAlgorithm)algorithm
{
    @synchronized (self) {
        if (_playerItem->audioTimePitchAlgorithm != algorithm && ![_playerItem->audioTimePitchAlgorithm isEqualToString:algorithm]) {
            [_playerItem->audioTimePitchAlgorithm release];
            _playerItem->audioTimePitchAlgorithm = [algorithm copy];
        }
    }
    AVPlayer *player = _playerItem->player;
    if (player)
        [[player _internal] updateAudioTimePitchAlgorithm];
}

- (CMTime)currentTime
{
    AVPlayer *player = _playerItem->player;
    return player ? [player currentTime] : kCMTimeZero;
}

- (void)seekToTime:(CMTime)time
{
    [self seekToTime:time completionHandler:nil];
}

- (void)seekToTime:(CMTime)time completionHandler:(void (^)(BOOL finished))completionHandler
{
    AVPlayer *player = _playerItem->player;
    if (player) {
        [player seekToTime:time completionHandler:completionHandler];
    } else if (completionHandler) {
        void (^handler)(BOOL) = [completionHandler copy];
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{ handler(NO); [handler release]; });
    }
}

- (void)seekToTime:(CMTime)time toleranceBefore:(CMTime)toleranceBefore toleranceAfter:(CMTime)toleranceAfter
{
    [self seekToTime:time completionHandler:nil];
}

- (void)seekToTime:(CMTime)time toleranceBefore:(CMTime)toleranceBefore toleranceAfter:(CMTime)toleranceAfter completionHandler:(void (^)(BOOL finished))completionHandler
{
    [self seekToTime:time completionHandler:completionHandler];
}

- (void)stepByCount:(NSInteger)stepCount
{
    float rate = 30.0f;
    if (![self _assetIsLoaded])
        return;
    for (AVAssetTrack *track in [_playerItem->asset tracksWithMediaType:AVMediaTypeVideo]) {
        if ([track nominalFrameRate] > 0) {
            rate = [track nominalFrameRate];
            break;
        }
    }
    double seconds = CMTimeGetSeconds([self currentTime]) + (double)stepCount / rate;
    double duration = CMTimeGetSeconds([self duration]);
    if (seconds < 0)
        seconds = 0;
    if (duration > 0 && seconds > duration)
        seconds = duration;
    [self seekToTime:CMTimeMakeWithSeconds(seconds, 1000000)];
}

- (void)addOutput:(AVPlayerItemOutput *)output
{
    if ([output isKindOfClass:[AVPlayerItemVideoOutput class]] && ![_playerItem->outputs containsObject:output]) {
        [_playerItem->outputs addObject:output];
        [(AVPlayerItemVideoOutput *)output _setItem:self];
    }
}

- (void)removeOutput:(AVPlayerItemOutput *)output
{
    if ([_playerItem->outputs containsObject:output]) {
        [(AVPlayerItemVideoOutput *)output _setItem:nil];
        [_playerItem->outputs removeObject:output];
    }
}

- (AVKeyValueStatus)statusOfValueForKey:(NSString *)key error:(NSError **)outError
{
    return AVPlaybackStatusOfKey(self, key, outError);
}

- (void)loadValuesAsynchronouslyForKeys:(NSArray<NSString *> *)keys completionHandler:(void (^)(void))handler
{
    AVPlaybackLoadKeys(keys, handler);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
