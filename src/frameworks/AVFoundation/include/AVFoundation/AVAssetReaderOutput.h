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

@interface AVAssetReaderOutput : NSObject {
@private
	id _internal;
}

@property (nonatomic, readonly) AVMediaType mediaType;
@property (nonatomic) BOOL alwaysCopiesSampleData;
@property (nonatomic, readonly) BOOL supportsRandomAccess;

// The next sample buffer in presentation order for decoded video, in decode order for compressed samples; NULL
// at the end of the media or when reading failed or was cancelled (see the reader's status). The caller releases it.
- (CMSampleBufferRef)copyNextSampleBuffer CF_RETURNS_RETAINED;
- (void)markConfigurationAsFinal;

@end
