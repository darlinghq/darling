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

#import "AVPlaybackPrivate.h"
#import <AVFoundation/AVPlayerItemTrackInternal.h>
#import <darling-stub-forwarding.h>

@implementation AVPlayerItemTrack

- (instancetype)init
{
    if ((self = [super init])) {
        _playerItemTrack = [[AVPlayerItemTrackInternal alloc] init];
        _playerItemTrack->enabled = YES;
    }
    return self;
}

- (instancetype)_initWithAssetTrack:(AVAssetTrack *)assetTrack
{
    if ((self = [self init]))
        _playerItemTrack->assetTrack = [assetTrack retain];
    return self;
}

- (void)dealloc
{
    [_playerItemTrack release];
    [super dealloc];
}

- (AVAssetTrack *)assetTrack { return _playerItemTrack->assetTrack; }

- (BOOL)isEnabled { return _playerItemTrack->enabled; }
- (void)setEnabled:(BOOL)enabled { _playerItemTrack->enabled = enabled; }

- (void)_setItem:(AVPlayerItem *)item { _playerItemTrack->item = item; }

// Possibly unlike macOS (not verified there): the value is the asset track's nominal rate, not a measured
// one, and it does not follow the playback rate; whether a disabled track reads 0 is not verified either.
// A track that is not video has no frame rate, so it reads 0 as well.
- (float)currentVideoFrameRate
{
    AVPlayerItem *item = _playerItemTrack->item;
    AVPlayer *player = item ? [item _internal]->player : nil;
    if (!_playerItemTrack->enabled || [player timeControlStatus] != AVPlayerTimeControlStatusPlaying)
        return 0.0f;
    return [_playerItemTrack->assetTrack nominalFrameRate];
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
