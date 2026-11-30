/*
 This file is part of Darling.

 Copyright (C) 2025-2026 Darling Developers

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

#import <AVFAudio/AVAudioChannelLayout.h>
#import "AVFAudioStub.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum {
	AVAudioMaxChannelDescriptions = 64
};

static size_t AVAudioLayoutCopySize(AudioChannelLayoutTag tag, UInt32 descCount)
{
	UInt32 count = (tag == kAudioChannelLayoutTag_UseChannelDescriptions) ? descCount : 0;
	return offsetof(AudioChannelLayout, mChannelDescriptions) + (size_t)count * sizeof(AudioChannelDescription);
}

@implementation AVAudioChannelLayout

+ (instancetype)layoutWithLayoutTag:(AudioChannelLayoutTag)layoutTag
{
	return [[[self alloc] initWithLayoutTag:layoutTag] autorelease];
}

+ (instancetype)layoutWithLayout:(const AudioChannelLayout *)layout
{
	return [[[self alloc] initWithLayout:layout] autorelease];
}

- (instancetype)initWithLayoutTag:(AudioChannelLayoutTag)layoutTag
{
	if (layoutTag == kAudioChannelLayoutTag_Unknown ||
		layoutTag == kAudioChannelLayoutTag_UseChannelDescriptions ||
		layoutTag == kAudioChannelLayoutTag_UseChannelBitmap)
	{
		[self release];
		return nil;
	}
	AudioChannelLayout layout = {};
	layout.mChannelLayoutTag = layoutTag;
	return [self initWithLayout:&layout];
}

- (instancetype)initWithLayout:(const AudioChannelLayout *)layout
{
	if (!layout || layout->mNumberChannelDescriptions > AVAudioMaxChannelDescriptions)
	{
		[self release];
		return nil;
	}
	if (!(self = [super init]))
		return nil;

	const size_t copySize = AVAudioLayoutCopySize(layout->mChannelLayoutTag, layout->mNumberChannelDescriptions);
	const size_t allocSize = copySize > sizeof(AudioChannelLayout) ? copySize : sizeof(AudioChannelLayout);
	_layout = calloc(1, allocSize);
	if (!_layout)
	{
		[self release];
		return nil;
	}
	// Copy only header + active descriptions so count == 0 never reads past 12 bytes.
	memcpy(_layout, layout, copySize);
	if (layout->mChannelLayoutTag != kAudioChannelLayoutTag_UseChannelDescriptions)
		_layout->mNumberChannelDescriptions = 0;
	return self;
}

- (void)dealloc
{
	free(_layout);
	_layout = NULL;
	[super dealloc];
}

- (AudioChannelLayoutTag)layoutTag
{
	return _layout ? _layout->mChannelLayoutTag : kAudioChannelLayoutTag_Unknown;
}

- (const AudioChannelLayout *)layout
{
	return _layout;
}

- (AVAudioChannelCount)channelCount
{
	if (!_layout)
		return 0;
	const AudioChannelLayoutTag tag = _layout->mChannelLayoutTag;
	if (tag == kAudioChannelLayoutTag_UseChannelDescriptions)
		return _layout->mNumberChannelDescriptions;
	if (tag == kAudioChannelLayoutTag_UseChannelBitmap)
		return (AVAudioChannelCount)__builtin_popcount(_layout->mChannelBitmap);
	if (tag == kAudioChannelLayoutTag_Unknown)
		return 0;
	return (AVAudioChannelCount)AudioChannelLayoutTag_GetNumberOfChannels(tag);
}

- (BOOL)isEqual:(id)other
{
	if (other == self)
		return YES;
	if (![other isKindOfClass:[AVAudioChannelLayout class]])
		return NO;
	const AudioChannelLayout *o = [(AVAudioChannelLayout *)other layout];
	if (!_layout || !o)
		return _layout == o;
	if (_layout->mChannelLayoutTag != o->mChannelLayoutTag ||
		_layout->mChannelBitmap != o->mChannelBitmap ||
		_layout->mNumberChannelDescriptions != o->mNumberChannelDescriptions)
		return NO;
	if (_layout->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelDescriptions &&
		_layout->mNumberChannelDescriptions > 0)
	{
		return memcmp(_layout->mChannelDescriptions, o->mChannelDescriptions,
			(size_t)_layout->mNumberChannelDescriptions * sizeof(AudioChannelDescription)) == 0;
	}
	return YES;
}

- (NSUInteger)hash
{
	if (!_layout)
		return 0;
	return (NSUInteger)_layout->mChannelLayoutTag ^ ((NSUInteger)_layout->mChannelBitmap << 7) ^ _layout->mNumberChannelDescriptions;
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	if (_layout)
	{
		const size_t len = AVAudioLayoutCopySize(_layout->mChannelLayoutTag, _layout->mNumberChannelDescriptions);
		[coder encodeBytes:(const uint8_t *)_layout length:len forKey:@"AVAudioChannelLayoutData"];
	}
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSUInteger len = 0;
	const uint8_t *bytes = [coder decodeBytesForKey:@"AVAudioChannelLayoutData" returnedLength:&len];
	const size_t hdrSize = offsetof(AudioChannelLayout, mChannelDescriptions);
	if (!bytes || len < hdrSize)
	{
		[self release];
		return nil;
	}
	AudioChannelLayout hdr = {};
	memcpy(&hdr, bytes, hdrSize);
	if (hdr.mNumberChannelDescriptions > AVAudioMaxChannelDescriptions ||
		len < AVAudioLayoutCopySize(hdr.mChannelLayoutTag, hdr.mNumberChannelDescriptions))
	{
		[self release];
		return nil;
	}
	const size_t copySize = AVAudioLayoutCopySize(hdr.mChannelLayoutTag, hdr.mNumberChannelDescriptions);
	AudioChannelLayout *tmp = calloc(1, copySize > sizeof(AudioChannelLayout) ? copySize : sizeof(AudioChannelLayout));
	if (!tmp)
	{
		[self release];
		return nil;
	}
	memcpy(tmp, bytes, copySize);
	self = [self initWithLayout:tmp];
	free(tmp);
	return self;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return AVAudioStubSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	NSLog(@"Stub called: %@ in %@", NSStringFromSelector([anInvocation selector]), [self class]);
}

@end
