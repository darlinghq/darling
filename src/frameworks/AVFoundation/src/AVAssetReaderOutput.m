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

// The instance variables live in this object, reached through the one instance variable the class has on
// macOS: the 32-bit Objective-C ABI does not allow them in the @implementation, and an application's
// subclass expects the instance size of macOS.
@interface _AVAssetReaderOutputState : NSObject {
@public
	AVAssetReader *_reader; // the reader owns its outputs
	BOOL _alwaysCopies;
}
@end
@implementation _AVAssetReaderOutputState
@end

#define STATE(self_) ((_AVAssetReaderOutputState *)(self_)->_internal)

@implementation AVAssetReaderOutput

- (instancetype)init
{
	self = [super init];
	if (self != nil)
		_internal = [[_AVAssetReaderOutputState alloc] init];
	return self;
}

- (void)dealloc
{
	[_internal release];
	[super dealloc];
}

- (AVMediaType)mediaType { return nil; }
- (BOOL)alwaysCopiesSampleData { return STATE(self)->_alwaysCopies; }
- (void)setAlwaysCopiesSampleData:(BOOL)copies { STATE(self)->_alwaysCopies = copies; }
- (BOOL)supportsRandomAccess { return NO; }
- (void)markConfigurationAsFinal {}
- (CMSampleBufferRef)copyNextSampleBuffer { return NULL; }

- (void)_setReader:(AVAssetReader *)reader { STATE(self)->_reader = reader; }
- (AVAssetReader *)_reader { return STATE(self)->_reader; }
- (CMPersistentTrackID)_trackID { return kCMPersistentTrackID_Invalid; }

@end
