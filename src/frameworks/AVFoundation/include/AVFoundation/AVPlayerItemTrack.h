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

#include <Foundation/Foundation.h>

@class AVAssetTrack;
@class AVPlayerItemTrackInternal;

extern NSString * const AVPlayerItemTrackVideoFieldModeDeinterlaceFields API_AVAILABLE(macos(10.10));

@interface AVPlayerItemTrack : NSObject {
@private
    AVPlayerItemTrackInternal *_playerItemTrack;
}

// The track of the item's asset that this track plays.
@property (nonatomic, readonly) AVAssetTrack *assetTrack;
// Whether the track is enabled, YES for a new one. The state is kept; AVPlayer does not yet leave a
// disabled track out of the playback.
@property (nonatomic, assign, getter=isEnabled) BOOL enabled;
// The frame rate, in frames per second, of the video this track is playing right now: the nominal frame
// rate of its asset track while the item plays (its player's timeControlStatus is Playing) and the track
// is enabled. 0 for a track that is not video, is disabled, or whose item is not playing.
@property (nonatomic, readonly) float currentVideoFrameRate;

@end
