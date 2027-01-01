/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <AVFAudio/AVAudioInputNode.h>
#import <AVFAudio/AVAudioFormat.h>
#import <CoreAudio/CoreAudio.h>
#import "AVFAudioStub.h"
#include <stdlib.h>

// The sample rate and channel count of the default input device. A format that has neither says that
// there is no input.
static AVAudioFormat *hardwareFormat(void)
{
	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMain };
	AudioObjectID device = kAudioObjectUnknown;
	Float64 rate = 0;
	UInt32 channels = 0;
	UInt32 size = sizeof(device);
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) == noErr
			&& device != kAudioObjectUnknown)
	{
		address.mScope = kAudioObjectPropertyScopeInput;
		address.mSelector = kAudioDevicePropertyNominalSampleRate;
		size = sizeof(rate);
		if (AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &rate) != noErr)
			rate = 0;

		address.mSelector = kAudioDevicePropertyStreamConfiguration;
		size = 0;
		AudioBufferList *list = NULL;
		if (AudioObjectGetPropertyDataSize(device, &address, 0, NULL, &size) == noErr && size >= sizeof(UInt32)
				&& (list = calloc(1, size))
				&& AudioObjectGetPropertyData(device, &address, 0, NULL, &size, list) == noErr)
		{
			for (UInt32 i = 0; i < list->mNumberBuffers; i++)
				channels += list->mBuffers[i].mNumberChannels;
		}
		free(list);
	}
	AVAudioFormat *format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:rate channels:channels];
	return [format ? format : [[AVAudioFormat alloc] init] autorelease];
}

@implementation AVAudioInputNode

- (NSUInteger)numberOfInputs
{
	return 1;
}

- (NSUInteger)numberOfOutputs
{
	return 1;
}

- (AVAudioFormat *)inputFormatForBus:(AVAudioNodeBus)bus
{
	return bus == 0 ? hardwareFormat() : nil;
}

// The format the node is connected with; until then the hardware's, as the node converts nothing.
- (AVAudioFormat *)outputFormatForBus:(AVAudioNodeBus)bus
{
	AVAudioFormat *format = [super outputFormatForBus:bus];
	return format ? format : [self inputFormatForBus:bus];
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
