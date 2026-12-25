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

#import <AVFAudio/AVAudioPlayerNode.h>
#import <AVFAudio/AVAudioPCMBuffer.h>
#import "AVAudioNodeInternal.h"
#import "AVFAudioStub.h"
#include <Block.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>

#define AE_LOG_ONCE(...) \
	do { static dispatch_once_t once; dispatch_once(&once, ^{ NSLog(__VA_ARGS__); }); } while (0)

// One scheduled buffer. The buffer's pointers and length are taken when it is scheduled, so the
// render sends no messages for them; the samples are not copied.
// GUESS: a frameLength changed after scheduling has no effect.
typedef struct AEPlayerItem {
	struct AEPlayerItem *next;
	AVAudioPCMBuffer *buffer; // retained
	AVAudioNodeCompletionHandler handler; // copied, may be nil
	float *const *data; // NULL for a buffer that is not float32
	NSUInteger stride;
	AVAudioChannelCount channels;
	AVAudioFrameCount frames;
	bool loops;
	bool refused; // dropped without being played
} AEPlayerItem;

// Owned by the node alone. The render block holds a plain pointer to it: a render holds the node
// through the engine's snapshot.
typedef struct AEPlayerCore {
	pthread_mutex_t lock; // guards everything below; no other lock is taken while it is held
	dispatch_queue_t handlers; // serial
	AEPlayerItem *head, *tail; // the head is playing
	AVAudioFrameCount offset; // next frame of the head
	bool playing;
	bool formatRefused;
} AEPlayerCore;

// On the handler queue, with no lock held. The only place where a handler is called or a buffer
// released, both of which run the program's code.
static void AEPlayerItemDone(void *context)
{
	AEPlayerItem *item = context;
	@autoreleasepool
	{
		if (item->refused && !item->data)
			AE_LOG_ONCE(@"AVAudioPlayerNode: a buffer that is not float32 is not played");
		else if (item->refused)
			AE_LOG_ONCE(@"AVAudioPlayerNode: a buffer whose channel count differs from the player's output is not played");
		if (item->handler)
		{
			item->handler();
			Block_release(item->handler);
		}
		[item->buffer release];
		free(item);
	}
}

static void AEPlayerLogFormat(void *context)
{
	AE_LOG_ONCE(@"AVAudioPlayerNode: a player connected in a format that is not float32 is silent");
}

// Lock held. Handlers run in the order of these calls.
static void AEPlayerFinish(AEPlayerCore *core, AEPlayerItem *item)
{
	dispatch_async_f(core->handlers, item, AEPlayerItemDone);
}

// Lock held, the queue is not empty.
static AEPlayerItem *AEPlayerPop(AEPlayerCore *core)
{
	AEPlayerItem *item = core->head;
	core->head = item->next;
	if (!core->head)
		core->tail = NULL;
	core->offset = 0;
	return item;
}

// Lock held. macOS calls the handlers of dropped buffers in no fixed order; here it is the scheduling
// order.
static void AEPlayerClear(AEPlayerCore *core)
{
	while (core->head)
		AEPlayerFinish(core, AEPlayerPop(core));
}

// The player's source block. The engine has zeroed the buffers, so what is not written is silent.
static OSStatus AEPlayerRender(AEPlayerCore *core, BOOL *isSilence, AVAudioFrameCount frames,
	AudioBufferList *output)
{
	const UInt32 buffers = output->mNumberBuffers;
	const UInt32 channels = buffers > 1 ? buffers : output->mBuffers[0].mNumberChannels;
	const UInt32 step = buffers > 1 ? 1 : channels; // samples from a frame to the next in the output
	AVAudioFrameCount done = 0;

	pthread_mutex_lock(&core->lock);
	// GUESS: a player connected in a format that is not float32 is silent and consumes nothing.
	if (output->mBuffers[0].mDataByteSize != (size_t)frames * step * sizeof(float))
	{
		if (!core->formatRefused)
		{
			core->formatRefused = true;
			dispatch_async_f(core->handlers, NULL, AEPlayerLogFormat);
		}
	}
	else
	{
		while (core->playing && core->head && done < frames)
		{
			AEPlayerItem *item = core->head;
			// GUESS: a buffer with another channel count is dropped, and its handler called.
			// GUESS: a buffer of zero frames is consumed at once. With Loops macOS 26.7.3 crashes at
			// the next render; here it is consumed too.
			if (item->frames == 0 || item->channels != channels)
			{
				item->refused = item->channels != channels;
				AEPlayerFinish(core, AEPlayerPop(core));
				continue;
			}
			const AVAudioFrameCount left = item->frames - core->offset;
			const AVAudioFrameCount count = frames - done < left ? frames - done : left;
			for (UInt32 c = 0; c < channels; c++)
			{
				float *to = buffers > 1 ? (float *)output->mBuffers[c].mData
					: (float *)output->mBuffers[0].mData + c;
				const float *from = item->data[c] + (size_t)core->offset * item->stride;
				for (AVAudioFrameCount i = 0; i < count; i++)
					to[(size_t)(done + i) * step] = from[(size_t)i * item->stride];
			}
			done += count;
			core->offset += count;
			if (core->offset == item->frames)
			{
				core->offset = 0;
				if (!item->loops)
					AEPlayerFinish(core, AEPlayerPop(core));
			}
		}
	}
	pthread_mutex_unlock(&core->lock);
	*isSilence = done == 0;
	return noErr;
}

static float clampValue(float value, float low, float high)
{
	if (value < low)
	{
		return low;
	}
	if (value > high)
	{
		return high;
	}
	return value;
}

@implementation AVAudioPlayerNode

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_rate = 1.0f;

	AEPlayerCore *core = calloc(1, sizeof(AEPlayerCore));
	if (core)
		core->handlers = dispatch_queue_create("org.darlinghq.AVAudioPlayerNode.handlers", NULL);
	if (!core || !core->handlers)
	{
		free(core);
		[self release];
		return nil;
	}
	pthread_mutex_init(&core->lock, NULL);
	_private = core;

	// The block captures the C pointer, never self, which would retain the node in its own block.
	AVAudioNodeGetImpl(self)->renderBlock = Block_copy(^OSStatus(BOOL *isSilence,
		const AudioTimeStamp *timestamp, AVAudioFrameCount frames, AudioBufferList *output) {
		return AEPlayerRender(core, isSilence, frames, output);
	});
	if (!AVAudioNodeGetImpl(self)->renderBlock)
	{
		[self release];
		return nil;
	}
	return self;
}

// No engine call and no wait here: this can run under the engine's lock or on the handler queue.
- (void)dealloc
{
	AEPlayerCore *core = _private;
	if (core)
	{
		pthread_mutex_lock(&core->lock);
		AEPlayerClear(core);
		pthread_mutex_unlock(&core->lock);
		// The queue lives until the handlers on it have run.
		dispatch_release(core->handlers);
		pthread_mutex_destroy(&core->lock);
	}
	[super dealloc]; // releases the render block
	free(core);
}

- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer completionHandler:(AVAudioNodeCompletionHandler)completionHandler
{
	[self scheduleBuffer:buffer atTime:nil options:0 completionHandler:completionHandler];
}

// QUIRK: a buffer is taken before the engine runs, and one behind a looping buffer waits until
// stop. Black-box observation of macOS 26.7.3, offline rendering. Test: order() and loop() in
// avfaudio_player_node_playback.m.
// GUESS: a buffer is also taken while the node is not connected.
- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer atTime:(AVAudioTime *)when
	options:(AVAudioPlayerNodeBufferOptions)options completionHandler:(AVAudioNodeCompletionHandler)completionHandler
{
	if (!buffer)
	{
		AE_LOG_ONCE(@"AVAudioPlayerNode: scheduleBuffer: with a nil buffer does nothing");
		return;
	}
	AEPlayerCore *core = _private;
	AEPlayerItem *item = calloc(1, sizeof(AEPlayerItem));
	if (!item)
	{
		AE_LOG_ONCE(@"AVAudioPlayerNode: out of memory, a buffer is not scheduled");
		return;
	}
	item->buffer = [buffer retain];
	item->handler = completionHandler ? Block_copy(completionHandler) : nil;
	item->data = buffer.floatChannelData;
	item->stride = buffer.stride;
	item->channels = buffer.format.channelCount;
	item->frames = buffer.frameLength;
	item->loops = (options & AVAudioPlayerNodeBufferLoops) != 0;

	// Player time is not implemented: the buffer follows the ones already scheduled.
	if (when)
		AE_LOG_ONCE(@"AVAudioPlayerNode: the time of scheduleBuffer:atTime: is ignored");
	// GUESS: until interrupting is implemented, such a buffer is queued like any other.
	if (options & (AVAudioPlayerNodeBufferInterrupts | AVAudioPlayerNodeBufferInterruptsAtLoop))
		AE_LOG_ONCE(@"AVAudioPlayerNode: a buffer with an Interrupts option is queued and does not interrupt");

	pthread_mutex_lock(&core->lock);
	// GUESS: a buffer that is not float32 is dropped, and its handler called.
	if (!item->data)
	{
		item->refused = true;
		AEPlayerFinish(core, item);
	}
	else
	{
		if (core->tail)
			core->tail->next = item;
		else
			core->head = item;
		core->tail = item;
	}
	pthread_mutex_unlock(&core->lock);
}

// QUIRK: play does nothing while the engine is not running (not started, or paused), also once it
// starts later; the queue is kept. Black-box observation of macOS 26.7.3, offline rendering. Test:
// order() and loop() in avfaudio_player_node_playback.m.
- (void)play
{
	// A handler can call this while the engine is being deallocated: the load then gives nil.
	AVAudioEngine *engine = objc_loadWeakRetained(&AVAudioNodeGetImpl(self)->weakEngine);
	const BOOL accepted = [engine isRunning]; // NO also while paused
	if (accepted)
	{
		AEPlayerCore *core = _private;
		pthread_mutex_lock(&core->lock);
		core->playing = true;
		pthread_mutex_unlock(&core->lock);
	}
	[engine release]; // last, with no lock held: this can deallocate the engine and its nodes
}

- (void)pause
{
	AEPlayerCore *core = _private;
	pthread_mutex_lock(&core->lock);
	core->playing = false;
	pthread_mutex_unlock(&core->lock);
}

// Once this returns, no sample of a scheduled buffer is read any more. The handlers may run later:
// macOS may call them on the calling thread, before this returns. Here they stay on the player's
// queue, so that a handler can take a lock that the caller holds.
- (void)stop
{
	AEPlayerCore *core = _private;
	pthread_mutex_lock(&core->lock);
	AEPlayerClear(core);
	core->playing = false;
	pthread_mutex_unlock(&core->lock);
}

// For the engine's stop and reset. isPlaying is left as it is.
- (void)_dropScheduledBuffers
{
	AEPlayerCore *core = _private;
	pthread_mutex_lock(&core->lock);
	AEPlayerClear(core);
	pthread_mutex_unlock(&core->lock);
}

// QUIRK: stays YES when the queue runs empty and when the engine pauses, stops or is reset.
// Black-box observation of macOS 26.7.3, offline rendering. Test: order() and loop() in
// avfaudio_player_node_playback.m.
// GUESS: stays YES also when the node is detached, which keeps the queue.
- (BOOL)isPlaying
{
	AEPlayerCore *core = _private;
	pthread_mutex_lock(&core->lock);
	const BOOL playing = core->playing;
	pthread_mutex_unlock(&core->lock);
	return playing;
}

- (float)pan
{
	return _pan;
}

- (void)setPan:(float)pan
{
	_pan = clampValue(pan, -1.0f, 1.0f);
}

- (float)rate
{
	return _rate;
}

- (void)setRate:(float)rate
{
	_rate = clampValue(rate, 0.5f, 2.0f);
}

- (float)reverbBlend
{
	return _reverbBlend;
}

- (void)setReverbBlend:(float)reverbBlend
{
	_reverbBlend = clampValue(reverbBlend, 0.0f, 1.0f);
}

- (float)obstruction
{
	return _obstruction;
}

- (void)setObstruction:(float)obstruction
{
	_obstruction = clampValue(obstruction, -100.0f, 0.0f);
}

- (float)occlusion
{
	return _occlusion;
}

- (void)setOcclusion:(float)occlusion
{
	_occlusion = clampValue(occlusion, -100.0f, 0.0f);
}

- (AVAudio3DMixingRenderingAlgorithm)renderingAlgorithm
{
	return _renderingAlgorithm;
}

- (void)setRenderingAlgorithm:(AVAudio3DMixingRenderingAlgorithm)renderingAlgorithm
{
	_renderingAlgorithm = renderingAlgorithm;
}

- (AVAudio3DMixingSourceMode)sourceMode
{
	return _sourceMode;
}

- (void)setSourceMode:(AVAudio3DMixingSourceMode)sourceMode
{
	_sourceMode = sourceMode;
}

- (AVAudio3DMixingPointSourceInHeadMode)pointSourceInHeadMode
{
	return _pointSourceInHeadMode;
}

- (void)setPointSourceInHeadMode:(AVAudio3DMixingPointSourceInHeadMode)pointSourceInHeadMode
{
	_pointSourceInHeadMode = pointSourceInHeadMode;
}

- (AVAudio3DPoint)position
{
	return _position;
}

- (void)setPosition:(AVAudio3DPoint)position
{
	_position = position;
}

- (AVAudioMixingDestination *)destinationForMixer:(AVAudioNode *)mixer bus:(AVAudioNodeBus)bus
{
	// Destination objects are not implemented, so the answer is nil for a connected node too.
	return nil;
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
