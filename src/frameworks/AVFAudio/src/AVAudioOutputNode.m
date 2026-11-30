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

#import <AVFAudio/AVAudioOutputNode.h>
#import "AVAudioNodeInternal.h"

double AVAudioOutputNodeSampleRate(AVAudioOutputNode *node)
{
	AVAudioNodeImpl *impl = AVAudioNodeGetImpl(node);
	double sr = 48000.0;
	if (!impl)
		return sr;

	pthread_mutex_lock(&impl->lock);
	AVAudioFormat *fmt = [impl->outputFormats objectForKey:@(0)];
	if (fmt && fmt.sampleRate > 0)
		sr = fmt.sampleRate;
	if (impl->audioUnit)
	{
		AudioStreamBasicDescription asbd = {};
		UInt32 size = sizeof(asbd);
		if (AudioUnitGetProperty(impl->audioUnit, kAudioUnitProperty_StreamFormat,
				kAudioUnitScope_Input, 0, &asbd, &size) == noErr && asbd.mSampleRate > 0)
		{
			sr = asbd.mSampleRate;
		}
	}
	pthread_mutex_unlock(&impl->lock);
	return sr;
}

@implementation AVAudioOutputNode

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	AVAudioFormat *fmt = AVAudioDefaultStereoFormat(48000.0);
	AVAudioNodeSetFormat(self, YES, 0, fmt);
	AVAudioNodeSetFormat(self, NO, 0, fmt);
	return self;
}

- (AudioUnit)audioUnit
{
	AVAudioNodeImpl *impl = AVAudioNodeGetImpl(self);
	if (!impl)
		return NULL;
	pthread_mutex_lock(&impl->lock);
	if (!impl->audioUnit)
	{
		AudioComponentDescription desc = {
			kAudioUnitType_Output,
			kAudioUnitSubType_DefaultOutput,
			kAudioUnitManufacturer_Apple,
			0,
			0
		};
		AudioComponent comp = AudioComponentFindNext(NULL, &desc);
		if (comp)
		{
			AudioUnit unit = NULL;
			if (AudioComponentInstanceNew(comp, &unit) == noErr && unit)
			{
				AVAudioFormat *fmt = [impl->outputFormats objectForKey:@(0)];
				if (fmt)
				{
					AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat,
						kAudioUnitScope_Input, 0, fmt.streamDescription, sizeof(AudioStreamBasicDescription));
				}
				impl->audioUnit = unit;
			}
		}
	}
	AudioUnit unit = impl->audioUnit;
	pthread_mutex_unlock(&impl->lock);
	return unit;
}

@end
