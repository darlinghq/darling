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

#import <AVFAudio/AVAudioSinkNode.h>
#import "AVAudioNodeInternal.h"
#include <Block.h>

@implementation AVAudioSinkNode

// A sink node cannot be made without a receiver block.
- (instancetype)init
{
	[self release];
	return nil;
}

- (instancetype)initWithReceiverBlock:(AVAudioSinkNodeReceiverBlock)block
{
	if (!(self = [super init]))
		return nil;
	AVAudioNodeGetImpl(self)->receiverBlock = Block_copy(block);
	// The format until the node is connected. There is no output bus.
	AVAudioNodeSetFormat(self, YES, 0, AVAudioDefaultStereoFormat(44100.0));
	return self;
}

@end
