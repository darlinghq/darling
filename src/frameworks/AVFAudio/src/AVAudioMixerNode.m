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

#import <AVFAudio/AVAudioMixerNode.h>
#import "AVAudioNodeInternal.h"

@implementation AVAudioMixerNode

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	AVAudioNodeSetFormat(self, NO, 0, AVAudioDefaultStereoFormat(48000.0));
	return self;
}

- (float)outputVolume
{
	return [self volume];
}

- (void)setOutputVolume:(float)outputVolume
{
	[self setVolume:outputVolume];
}

- (AVAudioNodeBus)nextAvailableInputBus
{
	AVAudioNodeImpl *impl = AVAudioNodeGetImpl(self);
	if (!impl)
		return 0;
	pthread_mutex_lock(&impl->lock);
	AVAudioNodeBus bus = impl->nextInputBus++;
	pthread_mutex_unlock(&impl->lock);
	return bus;
}

@end
