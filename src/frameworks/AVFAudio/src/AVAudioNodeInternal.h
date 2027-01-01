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

#ifndef AVFAUDIO_AVAUDIONODE_INTERNAL_H
#define AVFAUDIO_AVAUDIONODE_INTERNAL_H

#import <AVFAudio/AVAudioEngine.h>
#import <AVFAudio/AVAudioNode.h>
#import <AVFAudio/AVAudioOutputNode.h>
#import <AVFAudio/AVAudioPlayerNode.h>
#import <AVFAudio/AVAudioSinkNode.h>
#import <AVFAudio/AVAudioSourceNode.h>
#import <AVFAudio/AVAudioFormat.h>
#import <AudioToolbox/AudioToolbox.h>
#include <objc/objc-internal.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>

typedef struct AVAudioNodeImpl {
	pthread_mutex_t lock;
	AVAudioEngine *engine; // unretained
	id weakEngine; // the same engine, zeroing: for a call that can race the engine's dealloc
	_Atomic float volume;
	_Atomic float pan;
	NSMutableDictionary<NSNumber *, AVAudioFormat *> *inputFormats;
	NSMutableDictionary<NSNumber *, AVAudioFormat *> *outputFormats;
	AudioUnit audioUnit;
	AVAudioSourceNodeRenderBlock renderBlock;
	AVAudioFormat *blockFormat; // retained; nil if the block follows the connection's format
	AVAudioSinkNodeReceiverBlock receiverBlock;
	int64_t sampleTime;
} AVAudioNodeImpl;

AVAudioNodeImpl *AVAudioNodeGetImpl(AVAudioNode *node);
AVAudioFormat *AVAudioDefaultStereoFormat(double sampleRate);
void AVAudioNodeSetFormat(AVAudioNode *node, BOOL isInput, AVAudioNodeBus bus, AVAudioFormat *format);
double AVAudioOutputNodeSampleRate(AVAudioOutputNode *node);

@interface AVAudioNode (AVAudioNodeInternal)
- (void *)_nodeImpl;
@end

@interface AVAudioEngine (AVAudioEngineInternal)
- (AVAudioNodeBus)_freeInputBusOfNode:(AVAudioNode *)node;
@end

@interface AVAudioPlayerNode (AVAudioPlayerNodeInternal)
// Calls the handlers on the player's queue, so it is safe under the engine's lock.
- (void)_dropScheduledBuffers;
// Whether the render may wait until a file has been read.
- (void)_setOffline:(BOOL)offline;
@end

#endif
