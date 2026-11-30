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

#import "AVAssetReaderPrivate.h"

@implementation AVAssetReaderOutput {
	AVAssetReader *_reader; // the reader owns its outputs
	BOOL _alwaysCopies;
}

- (AVMediaType)mediaType { return nil; }
- (BOOL)alwaysCopiesSampleData { return _alwaysCopies; }
- (void)setAlwaysCopiesSampleData:(BOOL)copies { _alwaysCopies = copies; }
- (BOOL)supportsRandomAccess { return NO; }
- (void)markConfigurationAsFinal {}
- (CMSampleBufferRef)copyNextSampleBuffer { return NULL; }

- (void)_setReader:(AVAssetReader *)reader { _reader = reader; }
- (AVAssetReader *)_reader { return _reader; }
- (CMPersistentTrackID)_trackID { return kCMPersistentTrackID_Invalid; }

@end
