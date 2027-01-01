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

#import <AVFAudio/AVAudioSourceNode.h>
#import "AVAudioNodeInternal.h"
#include <Block.h>

@implementation AVAudioSourceNode

- (instancetype)initWithRenderBlock:(AVAudioSourceNodeRenderBlock)block
{
	if ((self = [self initWithFormat:AVAudioDefaultStereoFormat(48000.0) renderBlock:block]))
	{
		// No format was given: the block renders in the format the node is connected with.
		AVAudioNodeImpl *impl = AVAudioNodeGetImpl(self);
		[impl->blockFormat release];
		impl->blockFormat = nil;
	}
	return self;
}

- (instancetype)initWithFormat:(AVAudioFormat *)format renderBlock:(AVAudioSourceNodeRenderBlock)block
{
	if (!format || !block)
	{
		[self release];
		return nil;
	}
	if (!(self = [super init]))
		return nil;

	AVAudioNodeImpl *impl = AVAudioNodeGetImpl(self);
	if (!impl)
	{
		[self release];
		return nil;
	}
	impl->renderBlock = Block_copy(block);
	if (!impl->renderBlock)
	{
		[self release];
		return nil;
	}
	impl->blockFormat = [format retain];
	AVAudioNodeSetFormat(self, NO, 0, format);
	return self;
}

@end
