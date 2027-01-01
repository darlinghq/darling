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

#import <AVFAudio/AVAudioFile.h>
#import <AVFAudio/AVAudioPlayerNode.h>
#import <AVFAudio/AVAudioPCMBuffer.h>
#import "AVAudioNodeInternal.h"
#import "AVFAudioStub.h"
#include <Block.h>
#include <dispatch/dispatch.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>

#define AE_LOG_ONCE(...) \
	do { static dispatch_once_t once; dispatch_once(&once, ^{ NSLog(__VA_ARGS__); }); } while (0)

enum { kChunkFrames = 32768 };

// A part of a file, read in two chunks that take turns: one plays while the other is filled.
typedef struct AEPlayerStream {
	ExtAudioFileRef file; // only the reader queue uses it once the item is queued
	float **data[2]; // of each chunk, the samples of each channel
	AVAudioFrameCount frames[2]; // 0 while the chunk waits to be filled
	SInt64 left; // frames still to be read
	unsigned current; // the chunk to play
	unsigned filling; // the chunk to fill
	bool ended; // nothing more will be read
} AEPlayerStream;

struct AEPlayerCore;

// One scheduled buffer or part of a file. The buffer's pointers and length are taken when it is scheduled, so the
// render sends no messages for them; the samples are not copied.
// GUESS: a frameLength changed after scheduling has no effect.
typedef struct AEPlayerItem {
	struct AEPlayerItem *next;
	struct AEPlayerCore *core; // counted
	AVAudioPCMBuffer *buffer; // retained
	AEPlayerStream *stream; // NULL for a buffer
	AVAudioNodeCompletionHandler handler; // copied, may be nil
	float *const *data; // NULL for a buffer that is not float32
	NSUInteger stride;
	AVAudioChannelCount channels;
	AVAudioFrameCount frames;
	bool loops;
	bool refused; // dropped without being played
} AEPlayerItem;

// Owned by the node and its items. The render block holds a plain pointer to it: a render holds the
// node through the engine's snapshot.
typedef struct AEPlayerCore {
	_Atomic int references;
	dispatch_queue_t handlers; // serial
	dispatch_queue_t reader; // serial, reads files; never waits for the handlers
	pthread_cond_t filled; // a chunk was filled, or its file ended
	pthread_mutex_t lock; // guards everything below; no other lock is taken while it is held
	AEPlayerItem *head, *tail; // the head is playing
	AVAudioFrameCount offset; // next frame of the head
	bool playing;
	bool formatRefused;
	bool offline; // the render can wait for a file
} AEPlayerCore;

static void AEPlayerRelease(AEPlayerCore *core)
{
	if (atomic_fetch_sub(&core->references, 1) != 1)
		return;
	dispatch_release(core->handlers);
	dispatch_release(core->reader);
	pthread_cond_destroy(&core->filled);
	pthread_mutex_destroy(&core->lock);
	free(core);
}

static void AEPlayerStreamFree(AEPlayerStream *stream)
{
	if (stream->file)
		ExtAudioFileDispose(stream->file);
	for (int i = 0; i < 2; i++)
	{
		if (stream->data[i])
			free(stream->data[i][0]);
		free(stream->data[i]);
	}
	free(stream);
}

// On the reader queue. Fills the next chunk.
static void AEPlayerFill(void *context)
{
	AEPlayerItem *item = context;
	AEPlayerCore *core = item->core;
	AEPlayerStream *stream = item->stream;
	pthread_mutex_lock(&core->lock);
	const bool ended = stream->ended;
	pthread_mutex_unlock(&core->lock);
	if (ended)
		return;

	// The render does not look at this chunk before its frame count is set.
	float **data = stream->data[stream->filling];
	const UInt32 wanted = (UInt32)MIN(stream->left, kChunkFrames);
	UInt32 done = 0;
	OSStatus status = noErr;
	AudioBufferList *list = malloc(offsetof(AudioBufferList, mBuffers) + item->channels * sizeof(AudioBuffer));
	if (!list)
		status = kAudio_MemFullError;
	while (status == noErr && done < wanted)
	{
		UInt32 count = wanted - done;
		list->mNumberBuffers = item->channels;
		for (AVAudioChannelCount c = 0; c < item->channels; c++)
			list->mBuffers[c] = (AudioBuffer) { 1, count * (UInt32)sizeof(float), data[c] + done };
		status = ExtAudioFileRead(stream->file, &count, list);
		if (status != noErr || count == 0)
			break;
		done += count;
	}
	free(list);
	if (status != noErr)
		NSLog(@"AVAudioPlayerNode: reading a file failed (%d), the rest of it is not played", (int)status);

	pthread_mutex_lock(&core->lock);
	stream->left -= done;
	stream->ended = done < wanted || stream->left == 0;
	stream->frames[stream->filling] = done;
	stream->filling ^= 1;
	pthread_cond_broadcast(&core->filled);
	pthread_mutex_unlock(&core->lock);
}

static void AEPlayerNothing(void *context)
{
}

// On the handler queue, with no lock held. The only place where a handler is called or a buffer
// released, both of which run the program's code.
static void AEPlayerItemDone(void *context)
{
	AEPlayerItem *item = context;
	if (item->stream)
	{
		// A chunk may still be being filled. No new one is asked for once the item has left the queue.
		dispatch_sync_f(item->core->reader, NULL, AEPlayerNothing);
		AEPlayerStreamFree(item->stream);
	}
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
		AEPlayerRelease(item->core);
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
			AEPlayerStream *stream = item->stream;
			if (stream)
			{
				item->data = stream->data[stream->current];
				item->frames = stream->frames[stream->current];
				if (item->frames == 0 && !stream->ended)
				{
					// The file was not read in time: silence, but never in an offline render.
					if (!core->offline)
						break;
					pthread_cond_wait(&core->filled, &core->lock); // stop can empty the queue meanwhile
					continue;
				}
			}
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
				if (stream)
				{
					stream->frames[stream->current] = 0;
					stream->current ^= 1;
					if (!stream->ended)
						dispatch_async_f(core->reader, item, AEPlayerFill);
					else if (stream->frames[stream->current] == 0)
						AEPlayerFinish(core, AEPlayerPop(core));
				}
				else if (!item->loops)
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
	{
		core->handlers = dispatch_queue_create("org.darlinghq.AVAudioPlayerNode.handlers", NULL);
		core->reader = dispatch_queue_create("org.darlinghq.AVAudioPlayerNode.reader", NULL);
	}
	if (!core || !core->handlers || !core->reader)
	{
		if (core && core->handlers)
			dispatch_release(core->handlers);
		if (core && core->reader)
			dispatch_release(core->reader);
		free(core);
		[self release];
		return nil;
	}
	core->references = 1;
	pthread_cond_init(&core->filled, NULL);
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
	}
	[super dealloc]; // releases the render block
	if (core)
		AEPlayerRelease(core); // the dropped items keep it until their handlers have run
}

static AEPlayerItem *AEPlayerItemCreate(AEPlayerCore *core, AVAudioNodeCompletionHandler handler)
{
	AEPlayerItem *item = calloc(1, sizeof(AEPlayerItem));
	if (!item)
	{
		AE_LOG_ONCE(@"AVAudioPlayerNode: out of memory, nothing is scheduled");
		return NULL;
	}
	atomic_fetch_add(&core->references, 1);
	item->core = core;
	item->handler = handler ? Block_copy(handler) : nil;
	return item;
}

// Lock held.
static void AEPlayerAppend(AEPlayerCore *core, AEPlayerItem *item)
{
	if (core->tail)
		core->tail->next = item;
	else
		core->head = item;
	core->tail = item;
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
	AEPlayerItem *item = AEPlayerItemCreate(core, completionHandler);
	if (!item)
		return;
	item->buffer = [buffer retain];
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
		AEPlayerAppend(core, item);
	pthread_mutex_unlock(&core->lock);
}

- (void)scheduleFile:(AVAudioFile *)file atTime:(AVAudioTime *)when
	completionHandler:(AVAudioNodeCompletionHandler)completionHandler
{
	[self _scheduleFile:file from:0 count:file.length atTime:when completionHandler:completionHandler];
}

- (void)scheduleSegment:(AVAudioFile *)file startingFrame:(AVAudioFramePosition)startFrame
	frameCount:(AVAudioFrameCount)numberFrames atTime:(AVAudioTime *)when
	completionHandler:(AVAudioNodeCompletionHandler)completionHandler
{
	[self _scheduleFile:file from:startFrame count:numberFrames atTime:when completionHandler:completionHandler];
}

// The file is opened again, so its framePosition stays and it can be scheduled more than once. It is read
// in the format that the player's output has now, which converts the sample rate and the channels.
// GUESS: a part that cannot be read plays nothing, and its handler is called at its turn.
- (void)_scheduleFile:(AVAudioFile *)file from:(AVAudioFramePosition)start count:(SInt64)count
	atTime:(AVAudioTime *)when completionHandler:(AVAudioNodeCompletionHandler)completionHandler
{
	if (!file)
	{
		AE_LOG_ONCE(@"AVAudioPlayerNode: scheduling a nil file does nothing");
		return;
	}
	if (when)
		AE_LOG_ONCE(@"AVAudioPlayerNode: the time at which a file is scheduled is ignored");

	AEPlayerCore *core = _private;
	AEPlayerItem *item = AEPlayerItemCreate(core, completionHandler);
	if (!item)
		return;

	AVAudioFormat *output = [self outputFormatForBus:0];
	if (output.sampleRate <= 0 || output.channelCount == 0)
		output = file.processingFormat;
	const double fileRate = file.processingFormat.sampleRate;
	AVAudioFormat *format = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:output.sampleRate
		channels:output.channelCount] autorelease];
	item->channels = output.channelCount;
	item->stride = 1;

	AEPlayerStream *stream = item->stream = calloc(1, sizeof(AEPlayerStream));
	OSStatus status = stream ? noErr : kAudio_MemFullError;
	for (int i = 0; status == noErr && i < 2; i++)
	{
		stream->data[i] = calloc(item->channels, sizeof(float *));
		float *samples = stream->data[i] ? calloc((size_t)item->channels * kChunkFrames, sizeof(float)) : NULL;
		if (!samples)
			status = kAudio_MemFullError;
		else
			for (AVAudioChannelCount c = 0; c < item->channels; c++)
				stream->data[i][c] = samples + (size_t)c * kChunkFrames;
	}
	if (status == noErr && (start < 0 || !format || fileRate <= 0))
		status = kAudio_ParamError;
	if (status == noErr)
		status = ExtAudioFileOpenURL((CFURLRef)file.url, &stream->file);
	if (status == noErr)
		status = ExtAudioFileSetProperty(stream->file, kExtAudioFileProperty_ClientDataFormat,
			sizeof(AudioStreamBasicDescription), format.streamDescription);
	if (status == noErr && start > 0)
		status = ExtAudioFileSeek(stream->file, start);
	if (status == noErr)
		stream->left = (SInt64)ceil(count * format.sampleRate / fileRate);
	else
		NSLog(@"AVAudioPlayerNode: %@ cannot be played (%d)", file.url.lastPathComponent, (int)status);

	pthread_mutex_lock(&core->lock);
	if (!stream)
		AEPlayerFinish(core, item);
	else
	{
		stream->ended = stream->left <= 0;
		AEPlayerAppend(core, item);
		for (int i = 0; i < 2 && !stream->ended; i++)
			dispatch_async_f(core->reader, item, AEPlayerFill);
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

- (void)_setOffline:(BOOL)offline
{
	AEPlayerCore *core = _private;
	pthread_mutex_lock(&core->lock);
	core->offline = offline;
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
