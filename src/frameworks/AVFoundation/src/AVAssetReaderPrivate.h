/*
 This file is part of Darling.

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

#import <AVFoundation/AVAssetReader.h>
#import <AVFoundation/AVAssetReaderOutput.h>
#import <AVFoundation/AVAssetReaderTrackOutput.h>
#import "AVPlaybackEngine.h"

// Private to AVFoundation: what AVAssetReader and its outputs exchange.

@interface AVAssetReader (Private)
// The next packet of the output's track, read from the file on demand (the packets of the other outputs' tracks
// that come first are kept for them). 1 with a packet (the caller frees packet->data), 0 at the end of the
// track, -1 when reading failed or was cancelled.
- (int)_readPacket:(AVPEPacket *)packet forOutput:(AVAssetReaderOutput *)output;
// The format description of the output's track, with the decoder configuration; the caller releases it.
- (CFTypeRef)_copyFormatDescriptionForOutput:(AVAssetReaderOutput *)output;
// The output has delivered its last sample; the reader completes when all of them have.
- (void)_outputDidFinish:(AVAssetReaderOutput *)output;
- (void)_failWithMessage:(NSString *)message;
// Where the output's samples come from in the file: the track, the time added to the samples' times in the file to
// give the output's times, and the part of the file that is used (invalid: all of it). Differs from the output's own track
// for a track of an AVComposition.
- (CMPersistentTrackID)_fileTrackIDForOutput:(AVAssetReaderOutput *)output;
- (CMTime)_timeShiftForOutput:(AVAssetReaderOutput *)output;
- (CMTimeRange)_sourceRangeForOutput:(AVAssetReaderOutput *)output;
@end

@interface AVAssetReaderOutput (Private)
- (void)_setReader:(AVAssetReader *)reader; // not retained
- (CMPersistentTrackID)_trackID;
@end
