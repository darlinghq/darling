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

#import <AVFAudio/AVAudioEngine.h>
#import <AVFAudio/AVAudioConnectionPoint.h>
#import <AVFAudio/AVAudioInputNode.h>
#import <AVFAudio/AVAudioOutputNode.h>
#import <AVFAudio/AVAudioMixerNode.h>
#import <AVFAudio/AVAudioEnvironmentNode.h>
#import <AVFAudio/AVAudioSinkNode.h>
#import <AVFAudio/AVAudioSourceNode.h>
#import <AVFAudio/AVAudioPCMBuffer.h>
#import "AVAudioNodeInternal.h"
#import "AVFAudioStub.h"
#include <Block.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

NSString *const AVAudioEngineConfigurationChangeNotification = @"AVAudioEngineConfigurationChangeNotification";

enum {
	AEBufferCount = 6,
	AEBufferFrames = 1024,
	AEWorkerTickMs = 10,
	AEMaxGainNodes = 4,
	AERateChunk = 4096,
	AECaptureFrames = 512 // short, for a low latency
};

typedef struct AEConnection {
	AVAudioNode *src;
	AVAudioNodeBus srcBus;
	AVAudioNode *dst;
	AVAudioNodeBus dstBus;
	AVAudioFormat *format;
} AEConnection;

// Converts one source to the render rate. Only the items of snapshots hold references, so a
// rebuild cannot dispose a converter that a render is using.
typedef struct AERateConverter {
	_Atomic uint32_t refcount;
	AudioConverterRef converter;
	AudioStreamBasicDescription input; // the source's format
	double outputRate;
	void *scratch; // AERateChunk frames of the input format, all channels
} AERateConverter;

typedef struct AESourceItem {
	AVAudioNode *node; // a source node or a player: whatever has a render block
	AVAudioNodeImpl *nodeImpl;
	AVAudioFormat *format;
	AVAudioSourceNodeRenderBlock renderBlock;
	uint32_t channels;
	BOOL interleaved; // interleaved and commonFormat describe what AEMix reads
	AVAudioCommonFormat commonFormat;
	AERateConverter *rate; // NULL for a source at the render rate
	AVAudioNode *gainNodes[AEMaxGainNodes];
	AVAudioNodeImpl *gainImpls[AEMaxGainNodes];
	size_t gainCount;
} AESourceItem;

typedef struct AESnapshot {
	_Atomic uint32_t refcount;
	size_t count;
	AESourceItem *items;
} AESnapshot;

// Records from the default input device for the sink node that is connected to the input node.
typedef struct AECapture {
	const void *impl; // the engine's, only compared: a receiver block may release the engine
	const AVAudioNode *sink; // only compared, too
	AVAudioSinkNodeReceiverBlock block;
	AudioStreamBasicDescription format; // of the connection: float32, one buffer for each channel
	AudioQueueRef queue;
	_Atomic bool stopped; // the block is not called any more
	float *samples; // AECaptureFrames of the first channel, then of the second, ...
	AudioBufferList *list;
} AECapture;

typedef struct AVEngineImpl {
	pthread_mutex_t engineLock;
	pthread_mutex_t renderLock;
	pthread_mutex_t bufLock;
	pthread_cond_t bufCond;
	pthread_cond_t stopCond;

	AVAudioOutputNode *outputNode;
	AVAudioInputNode *inputNode;
	AVAudioMixerNode *mainMixerNode;
	NSMutableSet<AVAudioNode *> *nodes;
	AEConnection *connections;
	size_t connCount;
	size_t connCap;

	BOOL running;
	bool session;
	bool stopping;
	bool hasWorker;
	bool exitWorker;
	double sampleRate;
	AudioQueueRef queue;
	AudioQueueBufferRef buffers[AEBufferCount];
	bool busy[AEBufferCount];
	pthread_t worker;
	AESnapshot *snapshot;
	AECapture *capture; // guarded by engineLock

	// Manual rendering. manualLock is recursive and is taken before engineLock. It serialises
	// renderOffline, stop, reset, enable and disable, and guards rendering. engineLock guards the rest.
	pthread_mutex_t manualLock;
	bool manual;
	bool rendering;
	AVAudioFormat *manualFormat;
	AVAudioFrameCount manualMax;
	int64_t manualSampleTime;
} AVEngineImpl;

// On the stack of a worker thread, or of the capture's callback thread during a callback.
typedef struct AEWorkerState {
	AVEngineImpl *impl;
	bool stopped; // stop has returned on this thread: no further source block is called
	bool orphaned; // stopped by its own thread, so no longer the engine's worker
} AEWorkerState;

static pthread_key_t AEWorkerKey;
static pthread_once_t AEWorkerKeyOnce = PTHREAD_ONCE_INIT;

static void AEMakeWorkerKey(void)
{
	pthread_key_create(&AEWorkerKey, NULL);
}

static bool AEOnOwnWorker(const AVEngineImpl *impl)
{
	const AEWorkerState *worker = pthread_getspecific(AEWorkerKey);
	return worker && worker->impl == impl && !worker->orphaned;
}

static AESnapshot *AESnapshotRetain(AESnapshot *snap)
{
	if (snap)
		atomic_fetch_add_explicit(&snap->refcount, 1, memory_order_relaxed);
	return snap;
}

static uint32_t AEBufferCountOf(const AudioStreamBasicDescription *asbd)
{
	return (asbd->mFormatFlags & kAudioFormatFlagIsNonInterleaved) ? asbd->mChannelsPerFrame : 1;
}

static void AERateRelease(AERateConverter *rate)
{
	if (!rate || atomic_fetch_sub_explicit(&rate->refcount, 1, memory_order_acq_rel) != 1)
		return;
	if (rate->converter)
		AudioConverterDispose(rate->converter);
	free(rate->scratch);
	free(rate);
}

static AERateConverter *AERateCreate(const AudioStreamBasicDescription *input, double outputRate)
{
	AERateConverter *rate = calloc(1, sizeof(AERateConverter));
	if (!rate)
		return NULL;
	atomic_init(&rate->refcount, 1);
	rate->input = *input;
	rate->outputRate = outputRate;
	rate->scratch = malloc((size_t)AERateChunk * input->mBytesPerFrame * AEBufferCountOf(input));
	AVAudioFormat *output = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:outputRate
		channels:input->mChannelsPerFrame];
	if (!rate->scratch || !output || AudioConverterNew(input, output.streamDescription, &rate->converter) != noErr)
	{
		AERateRelease(rate);
		rate = NULL;
	}
	[output release];
	return rate;
}

// The converter of the same node in the previous snapshot, so that its filter state carries over.
static AERateConverter *AERateReuse(const AESnapshot *previous, AVAudioNode *node,
	const AudioStreamBasicDescription *input, double outputRate)
{
	for (size_t i = 0; previous && i < previous->count; i++)
	{
		const AESourceItem *item = &previous->items[i];
		if (item->node == node && item->rate && item->rate->outputRate == outputRate
				&& memcmp(&item->rate->input, input, sizeof(*input)) == 0)
		{
			atomic_fetch_add_explicit(&item->rate->refcount, 1, memory_order_relaxed);
			return item->rate;
		}
	}
	return NULL;
}

static void AESnapshotRelease(AESnapshot *snap)
{
	if (!snap)
		return;
	if (atomic_fetch_sub_explicit(&snap->refcount, 1, memory_order_acq_rel) == 1)
	{
		for (size_t i = 0; i < snap->count; i++)
		{
			AESourceItem *item = &snap->items[i];
			for (size_t g = 0; g < item->gainCount; g++)
				[item->gainNodes[g] release];
			if (item->renderBlock)
				Block_release(item->renderBlock);
			AERateRelease(item->rate);
			[item->format release];
			[item->node release];
		}
		free(snap->items);
		free(snap);
	}
}

static void AEBufferDone(void *ctx, AudioQueueRef queue, AudioQueueBufferRef buffer)
{
	AVEngineImpl *impl = ctx;
	pthread_mutex_lock(&impl->bufLock);
	for (int i = 0; i < AEBufferCount; i++)
	{
		if (impl->buffers[i] == buffer)
			impl->busy[i] = false;
	}
	pthread_cond_broadcast(&impl->bufCond);
	pthread_mutex_unlock(&impl->bufLock);
}

static float AEReadSample(const AudioBufferList *abl, BOOL interleaved, AVAudioCommonFormat fmt,
	uint32_t ch, uint32_t c, uint32_t f)
{
	const void *ptr = interleaved ? abl->mBuffers[0].mData : abl->mBuffers[c].mData;
	const size_t idx = interleaved ? ((size_t)f * ch + c) : (size_t)f;
	if (fmt == AVAudioPCMFormatFloat32)
		return ((const float *)ptr)[idx];
	return (float)((const int16_t *)ptr)[idx] * (1.0f / 32768.0f);
}

// Asks the source for frames at its own rate. NO if it failed or has only silence.
static bool AEPull(AESourceItem *item, uint32_t frames, AudioBufferList *abl)
{
	pthread_mutex_lock(&item->nodeImpl->lock);
	int64_t sampleTime = item->nodeImpl->sampleTime;
	item->nodeImpl->sampleTime = sampleTime + frames;
	pthread_mutex_unlock(&item->nodeImpl->lock);

	AudioTimeStamp ts = {};
	ts.mSampleTime = (Float64)sampleTime;
	ts.mHostTime = mach_absolute_time();
	ts.mRateScalar = 1.0;
	ts.mFlags = kAudioTimeStampSampleTimeValid | kAudioTimeStampHostTimeValid | kAudioTimeStampRateScalarValid;

	BOOL isSilence = NO;
	return item->renderBlock(&isSilence, &ts, frames, abl) == noErr && !isSilence;
}

typedef struct AERatePull {
	AESourceItem *item;
	const bool *stopped; // as in AEMix
} AERatePull;

// The converter's input. A source never ends, and zero frames would mean the end of the stream,
// so silence and errors are delivered as zeros.
static OSStatus AERateInput(AudioConverterRef converter, UInt32 *ioNumberDataPackets, AudioBufferList *ioData,
	AudioStreamPacketDescription **outDataPacketDescription, void *userData)
{
	const AERatePull *pull = userData;
	AESourceItem *item = pull->item;
	const AudioStreamBasicDescription *input = &item->rate->input;
	const uint32_t frames = *ioNumberDataPackets < AERateChunk ? *ioNumberDataPackets : AERateChunk;
	const uint32_t buffers = AEBufferCountOf(input);
	const UInt32 bytes = frames * input->mBytesPerFrame;
	uint8_t *scratch = item->rate->scratch;

	ioData->mNumberBuffers = buffers;
	for (uint32_t c = 0; c < buffers; c++)
	{
		ioData->mBuffers[c].mNumberChannels = input->mChannelsPerFrame / buffers;
		ioData->mBuffers[c].mDataByteSize = bytes;
		ioData->mBuffers[c].mData = scratch + (size_t)c * bytes;
	}
	memset(scratch, 0, (size_t)buffers * bytes);

	// The converter may ask again after the block has stopped the engine: it is not called then.
	const bool sound = !(pull->stopped && *pull->stopped) && AEPull(item, frames, ioData);

	// The block may have shortened a buffer or pointed it at memory of its own.
	ioData->mNumberBuffers = buffers;
	for (uint32_t c = 0; c < buffers; c++)
	{
		uint8_t *to = scratch + (size_t)c * bytes;
		const void *from = ioData->mBuffers[c].mData;
		UInt32 got = 0;
		if (sound && from)
			got = ioData->mBuffers[c].mDataByteSize < bytes ? ioData->mBuffers[c].mDataByteSize : bytes;
		if (got && from != to)
			memmove(to, from, got);
		memset(to + got, 0, bytes - got);
		ioData->mBuffers[c].mData = to;
		ioData->mBuffers[c].mDataByteSize = bytes;
	}
	*ioNumberDataPackets = frames;
	return noErr;
}

// Mixes at most AEBufferFrames frames into out, as interleaved stereo.
static void AEMix(AESnapshot *snap, float *out, uint32_t frames, const bool *stopped)
{
	memset(out, 0, (size_t)frames * 2 * sizeof(float));

	if (snap)
	{
		float scratch[AEBufferFrames * 8];
		struct {
			UInt32 mNumberBuffers;
			AudioBuffer mBuffers[8];
		} ablStorage;
		AudioBufferList *abl = (AudioBufferList *)&ablStorage;

		// No further source block is called once one of them has stopped the engine.
		for (size_t i = 0; i < snap->count && !(stopped && *stopped); i++)
		{
			AESourceItem *item = &snap->items[i];
			const uint32_t ch = item->channels;
			const uint32_t bps = (item->commonFormat == AVAudioPCMFormatFloat32) ? 4 : 2;
			if (!item->renderBlock || ch == 0 || ch > 8)
				continue;

			if (item->interleaved)
			{
				const UInt32 byteCap = frames * ch * bps;
				abl->mNumberBuffers = 1;
				abl->mBuffers[0].mNumberChannels = ch;
				abl->mBuffers[0].mDataByteSize = byteCap;
				abl->mBuffers[0].mData = scratch;
				memset(scratch, 0, byteCap);
			}
			else
			{
				const UInt32 byteCap = frames * bps;
				abl->mNumberBuffers = ch;
				for (uint32_t c = 0; c < ch; c++)
				{
					abl->mBuffers[c].mNumberChannels = 1;
					abl->mBuffers[c].mDataByteSize = byteCap;
					abl->mBuffers[c].mData = (uint8_t *)scratch + (size_t)c * byteCap;
					memset(abl->mBuffers[c].mData, 0, byteCap);
				}
			}

			if (item->rate)
			{
				// The buffer sizes, set above, then say how much came out, also after a failure.
				UInt32 packets = frames;
				AERatePull pull = { item, stopped };
				AudioConverterFillComplexBuffer(item->rate->converter, AERateInput, &pull, &packets, abl, NULL);
			}
			else if (!AEPull(item, frames, abl))
				continue;

			float gain = atomic_load_explicit(&item->nodeImpl->volume, memory_order_relaxed);
			for (size_t g = 0; g < item->gainCount; g++)
				gain *= atomic_load_explicit(&item->gainImpls[g]->volume, memory_order_relaxed);
			if (gain <= 0.0f)
				continue;

			uint32_t validFrames = frames;
			if (item->interleaved)
			{
				if (!abl->mBuffers[0].mData)
				{
					validFrames = 0;
				}
				else
				{
					const uint32_t cap = frames * ch * bps;
					const uint32_t got = abl->mBuffers[0].mDataByteSize > cap ? cap : abl->mBuffers[0].mDataByteSize;
					validFrames = got / (ch * bps);
				}
			}
			else
			{
				const uint32_t cap = frames * bps;
				for (uint32_t c = 0; c < ch; c++)
				{
					if (!abl->mBuffers[c].mData)
					{
						validFrames = 0;
						break;
					}
					const uint32_t got = abl->mBuffers[c].mDataByteSize > cap ? cap : abl->mBuffers[c].mDataByteSize;
					const uint32_t cf = got / bps;
					if (cf < validFrames)
						validFrames = cf;
				}
			}

			for (uint32_t f = 0; f < validFrames; f++)
			{
				const float s0 = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 0, f);
				float l = s0;
				float r = s0;
				if (ch == 2)
				{
					r = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 1, f);
				}
				else if (ch >= 3 && ch < 6)
				{
					r = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 1, f);
					const float s2 = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 2, f);
					if (ch == 3)
					{
						l += 0.70710678f * s2;
						r += 0.70710678f * s2;
					}
					else
					{
						const float s3 = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 3, f);
						l += 0.70710678f * s2;
						r += 0.70710678f * s3;
					}
				}
				else if (ch >= 6)
				{
					r = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 1, f);
					const float cCh = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 2, f);
					const float ls = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 4, f);
					const float rs = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 5, f);
					l += 0.70710678f * cCh + 0.70710678f * ls;
					r += 0.70710678f * cCh + 0.70710678f * rs;
					if (ch >= 8)
					{
						const float lb = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 6, f);
						const float rb = AEReadSample(abl, item->interleaved, item->commonFormat, ch, 7, f);
						l += 0.70710678f * lb;
						r += 0.70710678f * rb;
					}
				}
				out[f * 2 + 0] += l * gain;
				out[f * 2 + 1] += r * gain;
			}
		}
	}
}

static void AEFillBuffer(AESnapshot *snap, AudioQueueBufferRef buf, uint32_t frames, const bool *stopped)
{
	AEMix(snap, (float *)buf->mAudioData, frames, stopped);
	buf->mAudioDataByteSize = frames * 2 * sizeof(float);
}

static void *AEWorker(void *arg)
{
	AVEngineImpl *impl = arg;
	bool first = true;
	// After a stop on this thread the engine may be gone: the thread then owns the queue and
	// must not touch impl again.
	AEWorkerState state = { .impl = impl };
	AudioQueueRef queue = NULL;
	pthread_setspecific(AEWorkerKey, &state);

	for (;;)
	{
		pthread_mutex_lock(&impl->bufLock);
		// No wait before the first fill: the queue has already started and has nothing to play.
		if (!first && !impl->exitWorker)
		{
			struct timespec until;
			clock_gettime(CLOCK_REALTIME, &until);
			until.tv_nsec += AEWorkerTickMs * 1000000L;
			if (until.tv_nsec >= 1000000000L)
			{
				until.tv_sec++;
				until.tv_nsec -= 1000000000L;
			}
			pthread_cond_timedwait(&impl->bufCond, &impl->bufLock, &until);
		}
		first = false;
		if (impl->exitWorker)
		{
			pthread_mutex_unlock(&impl->bufLock);
			break;
		}
		queue = impl->queue;
		AudioQueueBufferRef freeBufs[AEBufferCount];
		int freeIdx[AEBufferCount];
		int nFree = 0;
		for (int i = 0; i < AEBufferCount; i++)
		{
			if (!impl->busy[i] && impl->buffers[i])
			{
				impl->busy[i] = true;
				freeBufs[nFree] = impl->buffers[i];
				freeIdx[nFree] = i;
				nFree++;
			}
		}
		pthread_mutex_unlock(&impl->bufLock);

		if (nFree == 0 || !queue)
			continue;

		pthread_mutex_lock(&impl->renderLock);
		AESnapshot *snap = AESnapshotRetain(impl->snapshot);
		pthread_mutex_unlock(&impl->renderLock);

		// Without a pool here, what a source block autoreleases would live until the thread ends,
		// when it no longer counts as the engine's worker.
		@autoreleasepool
		{
			for (int k = 0; k < nFree; k++)
			{
				pthread_mutex_lock(&impl->bufLock);
				const bool exiting = impl->exitWorker;
				pthread_mutex_unlock(&impl->bufLock);
				if (exiting)
					break;

				AEFillBuffer(snap, freeBufs[k], AEBufferFrames, &state.stopped);
				if (state.orphaned)
					break;
				if (AudioQueueEnqueueBuffer(queue, freeBufs[k], 0, NULL) != noErr)
				{
					pthread_mutex_lock(&impl->bufLock);
					impl->busy[freeIdx[k]] = false;
					pthread_mutex_unlock(&impl->bufLock);
				}
			}
			AESnapshotRelease(snap);
		}
		// Releasing the snapshot or the pool can release the last reference to the engine, which
		// stops it on this thread.
		if (state.orphaned)
			break;
	}
	if (state.orphaned)
		AudioQueueDispose(queue, true);
	return NULL;
}

static void AECaptured(void *ctx, AudioQueueRef queue, AudioQueueBufferRef buffer, const AudioTimeStamp *start,
	UInt32 packets, const AudioStreamPacketDescription *descriptions)
{
	AECapture *capture = ctx;
	const uint32_t channels = capture->format.mChannelsPerFrame;
	const uint32_t frames = buffer->mAudioDataByteSize / (channels * sizeof(float));
	if (frames == 0 || atomic_load(&capture->stopped))
		return;

	const float *in = buffer->mAudioData;
	AudioBufferList *list = capture->list;
	list->mNumberBuffers = channels;
	for (uint32_t c = 0; c < channels; c++)
	{
		float *out = channels == 1 ? buffer->mAudioData : capture->samples + (size_t)c * AECaptureFrames;
		if (channels > 1)
		{
			for (uint32_t f = 0; f < frames; f++)
				out[f] = in[f * channels + c];
		}
		list->mBuffers[c] = (AudioBuffer){ 1, frames * sizeof(float), out };
	}

	// The block may call back into the engine, as a source block may on the worker.
	AEWorkerState state = { .impl = (AVEngineImpl *)capture->impl };
	pthread_setspecific(AEWorkerKey, &state);
	@autoreleasepool
	{
		capture->block(start, frames, list);
	}
	pthread_setspecific(AEWorkerKey, NULL);
	if (!atomic_load(&capture->stopped))
		AudioQueueEnqueueBuffer(queue, buffer, 0, NULL);
}

static void AECaptureFree(void *ctx)
{
	AECapture *capture = ctx;
	// Waits for a callback in progress.
	if (capture->queue)
		AudioQueueDispose(capture->queue, true);
	if (capture->block)
		Block_release(capture->block);
	free(capture->samples);
	free(capture->list);
	free(capture);
}

// Without engineLock if wait is set, which makes sure that the block is not running afterwards. A
// thread that the block may be running on does not wait.
static void AECaptureRelease(AECapture *capture, bool wait)
{
	if (!capture)
		return;
	atomic_store(&capture->stopped, true);
	if (wait)
		AECaptureFree(capture);
	else
		dispatch_async_f(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), capture, AECaptureFree);
}

static OSStatus AECaptureCreate(const AVEngineImpl *impl, AVAudioNode *sink, AVAudioFormat *format, AECapture **out)
{
	const AudioStreamBasicDescription *hardware = [impl->inputNode inputFormatForBus:0].streamDescription;
	// GUESS: the codes. The documentation asks for an error if there is no input, and rules out a
	// conversion in the input chain.
	if (hardware->mChannelsPerFrame == 0)
		return kAudioQueueErr_InvalidDevice;
	if (memcmp(hardware, format.streamDescription, sizeof(*hardware)) != 0)
		return kAudioUnitErr_FormatNotSupported;

	AECapture *capture = calloc(1, sizeof(AECapture));
	if (!capture)
		return kAudio_MemFullError;
	const uint32_t channels = hardware->mChannelsPerFrame;
	capture->impl = impl;
	capture->sink = sink;
	capture->format = *hardware;
	const AVAudioSinkNodeReceiverBlock block = AVAudioNodeGetImpl(sink)->receiverBlock;
	capture->block = Block_copy(block ? block : ^OSStatus(const AudioTimeStamp *t, AVAudioFrameCount n,
		const AudioBufferList *data) { return noErr; });
	capture->samples = malloc((size_t)channels * AECaptureFrames * sizeof(float));
	capture->list = malloc(offsetof(AudioBufferList, mBuffers) + channels * sizeof(AudioBuffer));

	// A queue records interleaved samples.
	AudioStreamBasicDescription recorded = *hardware;
	recorded.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
	recorded.mBytesPerFrame = recorded.mBytesPerPacket = channels * sizeof(float);
	OSStatus err = capture->samples && capture->list ? noErr : kAudio_MemFullError;
	if (err == noErr)
		err = AudioQueueNewInput(&recorded, AECaptured, capture, NULL, NULL, 0, &capture->queue);
	for (int i = 0; i < AEBufferCount && err == noErr; i++)
	{
		AudioQueueBufferRef buffer;
		err = AudioQueueAllocateBuffer(capture->queue, AECaptureFrames * recorded.mBytesPerFrame, &buffer);
		if (err == noErr)
			err = AudioQueueEnqueueBuffer(capture->queue, buffer, 0, NULL);
	}
	if (err != noErr)
	{
		AECaptureFree(capture);
		return err;
	}
	*out = capture;
	return noErr;
}

// Makes the capture, which is not started here, follow the connections. The caller releases the
// previous one, returned in old.
static OSStatus AERefreshCaptureLocked(AVEngineImpl *impl, AECapture **old)
{
	const AEConnection *input = NULL;
	OSStatus err = noErr;
	for (size_t i = 0; i < impl->connCount; i++)
	{
		const AEConnection *c = &impl->connections[i];
		if (![c->dst isKindOfClass:[AVAudioSinkNode class]])
			continue;
		if (c->src == impl->inputNode)
			input = c;
		else
			// Only the input node itself feeds a sink node so far, not a node between them.
			err = kAudioUnitErr_NoConnection;
	}

	*old = NULL;
	if (err == noErr && input && impl->capture && impl->capture->sink == input->dst
			&& memcmp(&impl->capture->format, input->format.streamDescription, sizeof(impl->capture->format)) == 0)
		return noErr;
	*old = impl->capture;
	impl->capture = NULL;
	if (err == noErr && input)
		err = AECaptureCreate(impl, input->dst, input->format, &impl->capture);
	return err;
}

// previous lends its converters; NULL starts them afresh.
static AESnapshot *AEBuildSnapshot(AVEngineImpl *impl, double renderRate, const AESnapshot *previous)
{
	AESnapshot *snap = calloc(1, sizeof(AESnapshot));
	if (!snap)
		return NULL;
	atomic_init(&snap->refcount, 1);
	for (AVAudioNode *n in impl->nodes)
		if ([n isKindOfClass:[AVAudioPlayerNode class]])
			[(AVAudioPlayerNode *)n _setOffline:impl->manual];
	if (!impl->outputNode || impl->connCount == 0)
		return snap;

	// BFS backward from outputNode; map each visited node pointer to its downstream node.
	NSMutableArray<AVAudioNode *> *queue = [NSMutableArray arrayWithObject:impl->outputNode];
	NSMutableSet<AVAudioNode *> *visited = [NSMutableSet setWithObject:impl->outputNode];
	NSMutableDictionary<NSValue *, AVAudioNode *> *downstream = [NSMutableDictionary dictionary];

	for (NSUInteger q = 0; q < [queue count]; q++)
	{
		AVAudioNode *dst = [queue objectAtIndex:q];
		for (size_t i = 0; i < impl->connCount; i++)
		{
			if (impl->connections[i].dst == dst && ![visited containsObject:impl->connections[i].src])
			{
				AVAudioNode *src = impl->connections[i].src;
				[visited addObject:src];
				[downstream setObject:dst forKey:[NSValue valueWithPointer:src]];
				[queue addObject:src];
			}
		}
	}

	size_t cap = 0;
	for (AVAudioNode *n in visited)
	{
		const AVAudioNodeImpl *nImpl = AVAudioNodeGetImpl(n);
		if (nImpl && nImpl->renderBlock)
			cap++;
	}
	if (cap == 0)
		return snap;

	snap->items = calloc(cap, sizeof(AESourceItem));
	if (!snap->items)
		return snap;

	for (AVAudioNode *n in visited)
	{
		AVAudioNodeImpl *nImpl = AVAudioNodeGetImpl(n);
		if (!nImpl || !nImpl->renderBlock)
			continue;
		// A block given its format keeps it; else the block renders in the connection's format.
		AVAudioFormat *fmt = nImpl->blockFormat ? nImpl->blockFormat : [n outputFormatForBus:0];
		if (!fmt)
			continue;
		const AVAudioCommonFormat cf = fmt.commonFormat;
		const uint32_t ch = fmt.channelCount;
		if ((cf != AVAudioPCMFormatFloat32 && cf != AVAudioPCMFormatInt16) || ch == 0 || ch > 8)
		{
			static dispatch_once_t once;
			dispatch_once(&once, ^{
				// The caller holds engineLock and may be a source block: log from another thread.
				dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
					NSLog(@"AVAudioEngine: a source in the format %@ is not rendered", fmt);
				});
			});
			continue;
		}

		AERateConverter *rate = NULL;
		if (fmt.sampleRate != renderRate)
		{
			rate = AERateReuse(previous, n, fmt.streamDescription, renderRate);
			if (!rate)
				rate = AERateCreate(fmt.streamDescription, renderRate);
			if (!rate)
			{
				static dispatch_once_t once;
				dispatch_once(&once, ^{
					NSLog(@"AVAudioEngine: no sample rate converter for %@, the source is silent", fmt);
				});
				continue;
			}
		}

		AESourceItem *item = &snap->items[snap->count++];
		item->node = [n retain];
		item->nodeImpl = nImpl;
		item->format = [fmt retain];
		item->renderBlock = Block_copy(nImpl->renderBlock);
		item->channels = ch;
		item->rate = rate;
		item->interleaved = rate ? NO : fmt.interleaved;
		item->commonFormat = rate ? AVAudioPCMFormatFloat32 : cf;

		AVAudioNode *cur = [downstream objectForKey:[NSValue valueWithPointer:n]];
		while (cur && item->gainCount < AEMaxGainNodes)
		{
			if ([cur isKindOfClass:[AVAudioMixerNode class]] || [cur isKindOfClass:[AVAudioEnvironmentNode class]])
			{
				AVAudioNodeImpl *gImpl = AVAudioNodeGetImpl(cur);
				if (gImpl)
				{
					item->gainNodes[item->gainCount] = [cur retain];
					item->gainImpls[item->gainCount] = gImpl;
					item->gainCount++;
				}
			}
			cur = [downstream objectForKey:[NSValue valueWithPointer:cur]];
		}
	}
	return snap;
}

static void AEAttachLocked(AVEngineImpl *impl, AVAudioEngine *engine, AVAudioNode *node)
{
	if (!node)
		return;
	AVAudioNodeImpl *nImpl = AVAudioNodeGetImpl(node);
	if (!nImpl)
		return;
	pthread_mutex_lock(&nImpl->lock);
	if (nImpl->engine && nImpl->engine != engine)
	{
		pthread_mutex_unlock(&nImpl->lock);
		return;
	}
	nImpl->engine = engine;
	// A callback may attach a node while the engine is being deallocated; objc_storeWeak would abort.
	objc_storeWeakOrNil(&nImpl->weakEngine, engine);
	pthread_mutex_unlock(&nImpl->lock);
	[impl->nodes addObject:node];
}

static AVAudioOutputNode *AEOutputNodeLocked(AVEngineImpl *impl, AVAudioEngine *engine)
{
	if (!impl->outputNode)
	{
		impl->outputNode = [[AVAudioOutputNode alloc] init];
		AEAttachLocked(impl, engine, impl->outputNode);
	}
	return impl->outputNode;
}

static void AERemoveConnectionsMatching(AVEngineImpl *impl, AVAudioNode *node, BOOL checkSrc, BOOL checkDst,
	BOOL matchBus, AVAudioNodeBus bus)
{
	size_t writeIdx = 0;
	for (size_t i = 0; i < impl->connCount; i++)
	{
		AEConnection *c = &impl->connections[i];
		const BOOL hitSrc = checkSrc && c->src == node && (!matchBus || c->srcBus == bus);
		const BOOL hitDst = checkDst && c->dst == node && (!matchBus || c->dstBus == bus);
		if (hitSrc || hitDst)
		{
			[c->src release];
			[c->dst release];
			[c->format release];
		}
		else
		{
			if (writeIdx != i)
				impl->connections[writeIdx] = *c;
			writeIdx++;
		}
	}
	impl->connCount = writeIdx;
}

static void AERefreshSnapshotLocked(AVEngineImpl *impl, const AESnapshot *previous)
{
	if (!impl->session)
		return;
	AESnapshot *next = AEBuildSnapshot(impl, impl->sampleRate, previous);
	pthread_mutex_lock(&impl->renderLock);
	AESnapshot *old = impl->snapshot;
	impl->snapshot = next;
	pthread_mutex_unlock(&impl->renderLock);
	AESnapshotRelease(old);
}

// After a change of the connections. The caller passes the result to AECaptureRelease once it has
// unlocked engineLock: the receiver block may be waiting for it.
static AECapture *AERefreshLocked(AVEngineImpl *impl)
{
	AERefreshSnapshotLocked(impl, impl->snapshot);
	// Manual rendering uses no device, and a sink node receives nothing in it.
	if (!impl->session || impl->manual)
		return NULL;
	AECapture *old;
	OSStatus err = AERefreshCaptureLocked(impl, &old);
	if (err == noErr && impl->capture && impl->running)
		err = AudioQueueStart(impl->capture->queue, NULL);
	if (err != noErr)
	{
		// The caller holds engineLock and may be a source block: log from another thread.
		dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
			NSLog(@"AVAudioEngine: the sink node receives no input, error %d", (int)err);
		});
	}
	return old;
}

static void AEDisconnect(AVEngineImpl *impl, AVAudioNode *node, BOOL isInput, BOOL matchBus, AVAudioNodeBus bus)
{
	if (!node)
		return;
	pthread_mutex_lock(&impl->engineLock);
	AERemoveConnectionsMatching(impl, node, !isInput, isInput, matchBus, bus);
	AECapture *capture = AERefreshLocked(impl);
	pthread_mutex_unlock(&impl->engineLock);
	AECaptureRelease(capture, !AEOnOwnWorker(impl));
}

static void AEConnectLocked(AVEngineImpl *impl, AVAudioEngine *engine, AVAudioNode *node1, AVAudioNode *node2,
	AVAudioNodeBus bus1, AVAudioNodeBus bus2, AVAudioFormat *format, BOOL replaceSourceBus)
{
	if (!node1 || !node2)
		return;
	if (![impl->nodes containsObject:node1] || ![impl->nodes containsObject:node2])
		return;

	AVAudioFormat *resolved = format ? format : [node1 outputFormatForBus:bus1];
	if (!resolved)
		resolved = [node2 inputFormatForBus:bus2];
	if (!resolved)
		resolved = [AEOutputNodeLocked(impl, engine) outputFormatForBus:0];

	if (replaceSourceBus)
		AERemoveConnectionsMatching(impl, node1, YES, NO, YES, bus1);
	AERemoveConnectionsMatching(impl, node2, NO, YES, YES, bus2);

	if (impl->connCount == impl->connCap)
	{
		const size_t nextCap = impl->connCap ? impl->connCap * 2 : 8;
		AEConnection *grown = realloc(impl->connections, nextCap * sizeof(AEConnection));
		if (!grown)
			return;
		impl->connections = grown;
		impl->connCap = nextCap;
	}
	impl->connections[impl->connCount++] = (AEConnection){
		.src = [node1 retain],
		.srcBus = bus1,
		.dst = [node2 retain],
		.dstBus = bus2,
		.format = [resolved retain],
	};

	if (resolved)
	{
		AVAudioNodeSetFormat(node1, NO, bus1, resolved);
		AVAudioNodeSetFormat(node2, YES, bus2, resolved);
	}
}

// GUESS: manual rendering errors are in NSOSStatusErrorDomain.
static void AESetError(NSError **outError, OSStatus code)
{
	if (outError)
		*outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:code userInfo:nil];
}

static void AEResetTimelineLocked(AVEngineImpl *impl)
{
	impl->manualSampleTime = 0;
	for (AVAudioNode *n in impl->nodes)
		[n reset];
}

// QUIRK: engine stop and reset drop what the players have queued and call the handlers; pause does
// not. isPlaying stays. Black-box observation of macOS 26.7.3, offline rendering. Test: loop() in
// avfaudio_player_node_playback.m.
static void AEDropPlayersLocked(AVEngineImpl *impl)
{
	for (AVAudioNode *n in impl->nodes)
	{
		if ([n isKindOfClass:[AVAudioPlayerNode class]])
			[(AVAudioPlayerNode *)n _dropScheduledBuffers];
	}
}

@implementation AVAudioEngine

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	AVEngineImpl *impl = calloc(1, sizeof(AVEngineImpl));
	if (!impl)
	{
		[self release];
		return nil;
	}
	pthread_once(&AEWorkerKeyOnce, AEMakeWorkerKey);
	pthread_mutex_init(&impl->engineLock, NULL);
	pthread_mutex_init(&impl->renderLock, NULL);
	pthread_mutex_init(&impl->bufLock, NULL);
	pthread_cond_init(&impl->bufCond, NULL);
	pthread_cond_init(&impl->stopCond, NULL);
	pthread_mutexattr_t recursive;
	pthread_mutexattr_init(&recursive);
	pthread_mutexattr_settype(&recursive, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&impl->manualLock, &recursive);
	pthread_mutexattr_destroy(&recursive);
	impl->nodes = [[NSMutableSet alloc] init];
	impl->sampleRate = 48000.0;
	_impl = impl;
	return self;
}

- (void)dealloc
{
	[self stop];
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	_impl = NULL;
	if (impl)
	{
		pthread_mutex_lock(&impl->engineLock);
		for (AVAudioNode *n in impl->nodes)
		{
			AVAudioNodeImpl *nImpl = AVAudioNodeGetImpl(n);
			if (nImpl)
			{
				pthread_mutex_lock(&nImpl->lock);
				nImpl->engine = nil;
				pthread_mutex_unlock(&nImpl->lock);
			}
		}
		for (size_t i = 0; i < impl->connCount; i++)
		{
			[impl->connections[i].src release];
			[impl->connections[i].dst release];
			[impl->connections[i].format release];
		}
		free(impl->connections);
		[impl->nodes release];
		[impl->mainMixerNode release];
		[impl->inputNode release];
		[impl->outputNode release];
		[impl->manualFormat release];
		pthread_mutex_unlock(&impl->engineLock);

		pthread_cond_destroy(&impl->stopCond);
		pthread_cond_destroy(&impl->bufCond);
		pthread_mutex_destroy(&impl->bufLock);
		pthread_mutex_destroy(&impl->renderLock);
		pthread_mutex_destroy(&impl->engineLock);
		pthread_mutex_destroy(&impl->manualLock);
		free(impl);
	}
	[super dealloc];
}

- (AVAudioOutputNode *)outputNode
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AVAudioOutputNode *node = AEOutputNodeLocked(impl, self);
	pthread_mutex_unlock(&impl->engineLock);
	return node;
}

- (AVAudioInputNode *)inputNode
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	if (!impl->inputNode)
	{
		impl->inputNode = [[AVAudioInputNode alloc] init];
		AEAttachLocked(impl, self, impl->inputNode);
	}
	AVAudioInputNode *node = impl->inputNode;
	pthread_mutex_unlock(&impl->engineLock);
	return node;
}

- (AVAudioMixerNode *)mainMixerNode
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	if (!impl->mainMixerNode)
	{
		impl->mainMixerNode = [[AVAudioMixerNode alloc] init];
		AEAttachLocked(impl, self, impl->mainMixerNode);
		AVAudioOutputNode *outNode = AEOutputNodeLocked(impl, self);
		// GUESS: in manual rendering mode the default connection has the render format's sample rate.
		AVAudioFormat *format = impl->manual ? AVAudioDefaultStereoFormat(impl->manualFormat.sampleRate) : nil;
		AEConnectLocked(impl, self, impl->mainMixerNode, outNode, 0, 0, format, YES);
	}
	AVAudioMixerNode *node = impl->mainMixerNode;
	pthread_mutex_unlock(&impl->engineLock);
	return node;
}

- (BOOL)isRunning
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	BOOL running = impl->running;
	pthread_mutex_unlock(&impl->engineLock);
	return running;
}

- (NSSet<AVAudioNode *> *)attachedNodes
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	NSSet *copy = [[impl->nodes copy] autorelease];
	pthread_mutex_unlock(&impl->engineLock);
	return copy;
}

- (void)attachNode:(AVAudioNode *)node
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AEAttachLocked(impl, self, node);
	pthread_mutex_unlock(&impl->engineLock);
}

- (void)detachNode:(AVAudioNode *)node
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	if (!node)
		return;
	AECapture *capture = NULL;
	pthread_mutex_lock(&impl->engineLock);
	if (node == impl->outputNode || node == impl->inputNode || node == impl->mainMixerNode)
	{
		pthread_mutex_unlock(&impl->engineLock);
		return;
	}
	if ([impl->nodes containsObject:node])
	{
		AVAudioNodeImpl *nImpl = AVAudioNodeGetImpl(node);
		if (nImpl)
		{
			pthread_mutex_lock(&nImpl->lock);
			nImpl->engine = nil;
			objc_storeWeak(&nImpl->weakEngine, nil);
			pthread_mutex_unlock(&nImpl->lock);
		}
		AERemoveConnectionsMatching(impl, node, YES, YES, NO, 0);
		[impl->nodes removeObject:node];
		capture = AERefreshLocked(impl);
	}
	pthread_mutex_unlock(&impl->engineLock);
	AECaptureRelease(capture, !AEOnOwnWorker(impl));
}

- (void)connect:(AVAudioNode *)node1 to:(AVAudioNode *)node2 format:(AVAudioFormat *)format
{
	AVAudioNodeBus bus2 = 0;
	if ([node2 isKindOfClass:[AVAudioMixerNode class]] || [node2 isKindOfClass:[AVAudioEnvironmentNode class]])
		bus2 = [(id)node2 nextAvailableInputBus];
	[self connect:node1 to:node2 fromBus:0 toBus:bus2 format:format];
}

- (void)connect:(AVAudioNode *)node1 to:(AVAudioNode *)node2 fromBus:(AVAudioNodeBus)bus1 toBus:(AVAudioNodeBus)bus2 format:(AVAudioFormat *)format
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	// The exception has this name on macOS 26.7.3. Test: avfaudio_sink_node.m.
	if ([node1 isKindOfClass:[AVAudioSinkNode class]])
		[NSException raise:@"com.apple.coreaudio.avfaudio" format:@"%@ has no output to connect", node1];
	pthread_mutex_lock(&impl->engineLock);
	AEConnectLocked(impl, self, node1, node2, bus1, bus2, format, YES);
	AECapture *capture = AERefreshLocked(impl);
	pthread_mutex_unlock(&impl->engineLock);
	AECaptureRelease(capture, !AEOnOwnWorker(impl));
}

- (void)connect:(AVAudioNode *)sourceNode toConnectionPoints:(NSArray<AVAudioConnectionPoint *> *)destNodes fromBus:(AVAudioNodeBus)sourceBus format:(AVAudioFormat *)format
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	if ([sourceNode isKindOfClass:[AVAudioSinkNode class]])
		[NSException raise:@"com.apple.coreaudio.avfaudio" format:@"%@ has no output to connect", sourceNode];
	pthread_mutex_lock(&impl->engineLock);
	BOOL first = YES;
	for (AVAudioConnectionPoint *pt in destNodes)
	{
		if (pt.node)
		{
			AEConnectLocked(impl, self, sourceNode, pt.node, sourceBus, pt.bus, format, first);
			first = NO;
		}
	}
	AECapture *capture = AERefreshLocked(impl);
	pthread_mutex_unlock(&impl->engineLock);
	AECaptureRelease(capture, !AEOnOwnWorker(impl));
}

- (NSArray<AVAudioConnectionPoint *> *)outputConnectionPointsForNode:(AVAudioNode *)node outputBus:(AVAudioNodeBus)bus
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	NSMutableArray<AVAudioConnectionPoint *> *result = [NSMutableArray array];
	pthread_mutex_lock(&impl->engineLock);
	for (size_t i = 0; i < impl->connCount; i++)
	{
		if (impl->connections[i].src == node && impl->connections[i].srcBus == bus)
		{
			AVAudioConnectionPoint *pt = [[AVAudioConnectionPoint alloc] initWithNode:impl->connections[i].dst bus:impl->connections[i].dstBus];
			[result addObject:pt];
			[pt release];
		}
	}
	pthread_mutex_unlock(&impl->engineLock);
	return result;
}

- (AVAudioConnectionPoint *)inputConnectionPointForNode:(AVAudioNode *)node inputBus:(AVAudioNodeBus)bus
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	AVAudioConnectionPoint *result = nil;
	pthread_mutex_lock(&impl->engineLock);
	for (size_t i = 0; i < impl->connCount; i++)
	{
		if (impl->connections[i].dst == node && impl->connections[i].dstBus == bus)
		{
			result = [[[AVAudioConnectionPoint alloc] initWithNode:impl->connections[i].src bus:impl->connections[i].srcBus] autorelease];
			break;
		}
	}
	pthread_mutex_unlock(&impl->engineLock);
	return result;
}

- (AVAudioNodeBus)_freeInputBusOfNode:(AVAudioNode *)node
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AVAudioNodeBus bus = 0;
	for (size_t i = 0; i < impl->connCount;)
	{
		if (impl->connections[i].dst == node && impl->connections[i].dstBus == bus)
		{
			bus++;
			i = 0;
		}
		else
			i++;
	}
	pthread_mutex_unlock(&impl->engineLock);
	return bus;
}

- (void)disconnectNodeInput:(AVAudioNode *)node
{
	AEDisconnect((AVEngineImpl *)_impl, node, YES, NO, 0);
}

- (void)disconnectNodeInput:(AVAudioNode *)node bus:(AVAudioNodeBus)bus
{
	AEDisconnect((AVEngineImpl *)_impl, node, YES, YES, bus);
}

- (void)disconnectNodeOutput:(AVAudioNode *)node
{
	AEDisconnect((AVEngineImpl *)_impl, node, NO, NO, 0);
}

- (void)disconnectNodeOutput:(AVAudioNode *)node bus:(AVAudioNodeBus)bus
{
	AEDisconnect((AVEngineImpl *)_impl, node, NO, YES, bus);
}

- (void)prepare
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AVAudioOutputNode *outNode = AEOutputNodeLocked(impl, self);
	// A session renders at the rate it was started with, and manual mode at its format's rate.
	if (!impl->session && !impl->manual)
		impl->sampleRate = AVAudioOutputNodeSampleRate(outNode);
	pthread_mutex_unlock(&impl->engineLock);
}

- (BOOL)startAndReturnError:(NSError **)outError
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	while (impl->stopping)
	{
		// The thread that is stopping may be waiting for this worker to end.
		if (AEOnOwnWorker(impl))
		{
			pthread_mutex_unlock(&impl->engineLock);
			// GUESS: start fails here; the error code is the one of a failed thread creation.
			if (outError)
				*outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:-1 userInfo:nil];
			return NO;
		}
		pthread_cond_wait(&impl->stopCond, &impl->engineLock);
	}
	if (impl->running)
	{
		pthread_mutex_unlock(&impl->engineLock);
		return YES;
	}
	if (impl->session)
	{
		// A manual rendering session has no queue.
		OSStatus err = impl->queue ? AudioQueueStart(impl->queue, NULL) : noErr;
		if (err == noErr && impl->capture)
			err = AudioQueueStart(impl->capture->queue, NULL);
		if (err == noErr)
			impl->running = YES;
		else if (outError)
			*outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:err userInfo:nil];
		pthread_mutex_unlock(&impl->engineLock);
		return err == noErr;
	}
	if (impl->manual)
	{
		// GUESS: the manual timeline and the nodes' sample times continue after stop and start.
		impl->sampleRate = impl->manualFormat.sampleRate;
		impl->session = true;
		impl->running = YES;
		AERefreshSnapshotLocked(impl, NULL);
		pthread_mutex_unlock(&impl->engineLock);
		return YES;
	}

	AECapture *old; // NULL: there is no capture outside a session
	OSStatus err = AERefreshCaptureLocked(impl, &old);
	if (err != noErr)
	{
		pthread_mutex_unlock(&impl->engineLock);
		AESetError(outError, err);
		return NO;
	}

	AVAudioOutputNode *outNode = AEOutputNodeLocked(impl, self);
	const double sr = AVAudioOutputNodeSampleRate(outNode);
	AESnapshot *snap = AEBuildSnapshot(impl, sr, NULL);

	AudioStreamBasicDescription qfmt = {};
	qfmt.mSampleRate = sr;
	qfmt.mFormatID = kAudioFormatLinearPCM;
	qfmt.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
	qfmt.mChannelsPerFrame = 2;
	qfmt.mBitsPerChannel = 32;
	qfmt.mFramesPerPacket = 1;
	qfmt.mBytesPerFrame = qfmt.mBytesPerPacket = 8;

	AudioQueueRef queue = NULL;
	err = AudioQueueNewOutput(&qfmt, AEBufferDone, impl, NULL, NULL, 0, &queue);
	if (err != noErr || !queue)
	{
		AESnapshotRelease(snap);
		AECaptureRelease(impl->capture, false);
		impl->capture = NULL;
		if (outError)
			*outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:(err != noErr ? err : -1) userInfo:nil];
		pthread_mutex_unlock(&impl->engineLock);
		return NO;
	}

	for (int i = 0; i < AEBufferCount; i++)
	{
		err = AudioQueueAllocateBuffer(queue, AEBufferFrames * 8, &impl->buffers[i]);
		if (err != noErr)
			goto fail;
	}

	pthread_mutex_lock(&impl->bufLock);
	impl->exitWorker = false;
	for (int i = 0; i < AEBufferCount; i++)
		impl->busy[i] = false;
	pthread_mutex_unlock(&impl->bufLock);

	pthread_mutex_lock(&impl->renderLock);
	AESnapshot *oldSnap = impl->snapshot;
	impl->snapshot = snap;
	pthread_mutex_unlock(&impl->renderLock);
	AESnapshotRelease(oldSnap);
	snap = NULL;

	impl->queue = queue;
	impl->sampleRate = sr;

	// The queue starts empty and the worker fills every buffer: a source block may call back into
	// the engine, so it must not run while engineLock is held.
	err = AudioQueueStart(queue, NULL);
	if (err == noErr && impl->capture)
		err = AudioQueueStart(impl->capture->queue, NULL);
	if (err == noErr && pthread_create(&impl->worker, NULL, AEWorker, impl) == 0)
	{
		impl->hasWorker = true;
		impl->session = true;
		impl->running = YES;
		pthread_mutex_unlock(&impl->engineLock);
		return YES;
	}
	if (err == noErr)
		err = -1;

fail:
	AudioQueueStop(queue, true);
	AudioQueueDispose(queue, true);
	impl->queue = NULL;
	AECaptureRelease(impl->capture, false);
	impl->capture = NULL;
	memset(impl->buffers, 0, sizeof(impl->buffers));
	pthread_mutex_lock(&impl->renderLock);
	AESnapshot *s = impl->snapshot;
	impl->snapshot = NULL;
	pthread_mutex_unlock(&impl->renderLock);
	AESnapshotRelease(s);
	AESnapshotRelease(snap);
	if (outError)
		*outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:err userInfo:nil];
	pthread_mutex_unlock(&impl->engineLock);
	return NO;
}

- (void)pause
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	if (impl->session && impl->running)
	{
		if (impl->queue)
			AudioQueuePause(impl->queue);
		if (impl->capture)
			AudioQueuePause(impl->capture->queue);
		impl->running = NO;
	}
	pthread_mutex_unlock(&impl->engineLock);
}

- (void)stop
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	if (!impl)
		return;
	// Waits for a render on another thread; a source block of the render may call this.
	// Another stop may hold manualLock while it joins this worker. A device session has no offline
	// render to wait for.
	const bool own = AEOnOwnWorker(impl);
	if (!own)
		pthread_mutex_lock(&impl->manualLock);
	pthread_mutex_lock(&impl->engineLock);
	while (impl->stopping)
	{
		// As in start: the own worker must not wait. The other stop finishes the work.
		if (own)
		{
			pthread_mutex_unlock(&impl->engineLock);
			((AEWorkerState *)pthread_getspecific(AEWorkerKey))->stopped = true;
			return;
		}
		pthread_cond_wait(&impl->stopCond, &impl->engineLock);
	}
	impl->running = NO;
	if (!impl->session)
	{
		pthread_mutex_unlock(&impl->engineLock);
		if (!own)
			pthread_mutex_unlock(&impl->manualLock);
		return;
	}
	impl->stopping = true;
	pthread_mutex_lock(&impl->bufLock);
	impl->exitWorker = true;
	pthread_cond_broadcast(&impl->bufCond);
	pthread_mutex_unlock(&impl->bufLock);

	const bool hasWorker = impl->hasWorker;
	const pthread_t worker = impl->worker;
	const AudioQueueRef queue = impl->queue;
	impl->hasWorker = false;
	impl->session = false;
	impl->queue = NULL;
	memset(impl->buffers, 0, sizeof(impl->buffers));
	AECapture *capture = impl->capture;
	impl->capture = NULL;

	pthread_mutex_lock(&impl->renderLock);
	AESnapshot *snap = impl->snapshot;
	impl->snapshot = NULL;
	pthread_mutex_unlock(&impl->renderLock);

	pthread_mutex_unlock(&impl->engineLock);

	// Called from a source block: the worker cannot join itself, and it still writes to a buffer of
	// the queue. It disposes the queue itself once the block has returned.
	const bool onOwnWorker = hasWorker && pthread_equal(worker, pthread_self());
	if (own)
	{
		AEWorkerState *state = pthread_getspecific(AEWorkerKey);
		state->stopped = true;
		state->orphaned = true;
	}
	if (onOwnWorker)
		pthread_detach(worker);
	else if (hasWorker)
		pthread_join(worker, NULL);
	if (queue)
	{
		// No callback of this queue runs after this returns, so none can reach a freed engine.
		AudioQueueStop(queue, true);
		if (!onOwnWorker)
			AudioQueueDispose(queue, true);
	}

	pthread_mutex_lock(&impl->engineLock);
	AEDropPlayersLocked(impl);
	impl->stopping = false;
	pthread_cond_broadcast(&impl->stopCond);
	pthread_mutex_unlock(&impl->engineLock);
	if (!own)
		pthread_mutex_unlock(&impl->manualLock);
	// After stopping is over: releasing a node can run a dealloc that calls stop.
	AESnapshotRelease(snap);
	AECaptureRelease(capture, !own);
}

- (void)reset
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	// As in stop. Read before stop below, which orphans the worker.
	const bool own = AEOnOwnWorker(impl);
	if (!own)
		pthread_mutex_lock(&impl->manualLock);
	// In manual rendering mode the engine keeps running and its timeline goes back to 0.
	if (![self isInManualRenderingMode])
		[self stop];
	pthread_mutex_lock(&impl->engineLock);
	AEResetTimelineLocked(impl);
	// There was no stop above in manual rendering mode, and it did nothing if the engine was not running.
	// GUESS for a stopped engine: only the reset of a running one in manual mode was seen on macOS.
	AEDropPlayersLocked(impl);
	AERefreshSnapshotLocked(impl, NULL);
	pthread_mutex_unlock(&impl->engineLock);
	if (!own)
		pthread_mutex_unlock(&impl->manualLock);
}

- (BOOL)enableManualRenderingMode:(AVAudioEngineManualRenderingMode)mode format:(AVAudioFormat *)pcmFormat
	maximumFrameCount:(AVAudioFrameCount)maximumFrameCount error:(NSError **)outError
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	// The engine's own worker: another stop may hold manualLock while it joins it. A device session is
	// never in manual mode.
	if (AEOnOwnWorker(impl))
	{
		AESetError(outError, AVAudioEngineManualRenderingErrorInitialized);
		return NO;
	}
	pthread_mutex_lock(&impl->manualLock);
	pthread_mutex_lock(&impl->engineLock);
	OSStatus err = noErr;
	if (impl->session)
		err = AVAudioEngineManualRenderingErrorInitialized;
	// GUESS: realtime mode is refused this way; it needs manualRenderingBlock, which is not implemented.
	else if (mode != AVAudioEngineManualRenderingModeOffline)
		err = AVAudioEngineManualRenderingErrorInvalidMode;
	// GUESS: the codes for a format or a frame count that is not taken. The mixer only makes float32 stereo.
	else if (pcmFormat.commonFormat != AVAudioPCMFormatFloat32 || pcmFormat.channelCount != 2)
		err = kAudioUnitErr_FormatNotSupported;
	else if (maximumFrameCount == 0)
		err = kAudio_ParamError;
	else
	{
		[pcmFormat retain];
		[impl->manualFormat release];
		impl->manualFormat = pcmFormat;
		impl->manualMax = maximumFrameCount;
		impl->manual = true;
		AVAudioOutputNode *outNode = AEOutputNodeLocked(impl, self);
		AVAudioNodeSetFormat(outNode, YES, 0, pcmFormat);
		AVAudioNodeSetFormat(outNode, NO, 0, pcmFormat);
		AEResetTimelineLocked(impl);
	}
	pthread_mutex_unlock(&impl->engineLock);
	pthread_mutex_unlock(&impl->manualLock);
	if (err != noErr)
		AESetError(outError, err);
	return err == noErr;
}

- (void)disableManualRenderingMode
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	// As in enable: there is nothing to disable on the engine's own worker.
	if (AEOnOwnWorker(impl))
		return;
	pthread_mutex_lock(&impl->manualLock);
	if ([self isInManualRenderingMode])
	{
		pthread_mutex_lock(&impl->engineLock);
		// A manual session has no queue and no worker. Ending it here leaves no gap for a start on another thread.
		impl->running = NO;
		impl->session = false;
		pthread_mutex_lock(&impl->renderLock);
		AESnapshot *snap = impl->snapshot;
		impl->snapshot = NULL;
		pthread_mutex_unlock(&impl->renderLock);
		impl->manual = false;
		[impl->manualFormat release];
		impl->manualFormat = nil;
		impl->manualMax = 0;
		AVAudioFormat *deviceFormat = AVAudioDefaultStereoFormat(48000.0);
		AVAudioNodeSetFormat(impl->outputNode, YES, 0, deviceFormat);
		AVAudioNodeSetFormat(impl->outputNode, NO, 0, deviceFormat);
		AEResetTimelineLocked(impl);
		pthread_mutex_unlock(&impl->engineLock);
		AESnapshotRelease(snap);
	}
	pthread_mutex_unlock(&impl->manualLock);
}

- (AVAudioEngineManualRenderingStatus)renderOffline:(AVAudioFrameCount)numberOfFrames
	toBuffer:(AVAudioPCMBuffer *)buffer error:(NSError **)outError
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	// As in enable.
	if (AEOnOwnWorker(impl))
	{
		buffer.frameLength = 0;
		AESetError(outError, AVAudioEngineManualRenderingErrorInvalidMode);
		return AVAudioEngineManualRenderingStatusError;
	}
	pthread_mutex_lock(&impl->manualLock);
	// The lock is recursive: rendering is only seen set by a source block of the render in progress.
	// GUESS: such a call is answered with CannotDoInCurrentContext.
	if (impl->rendering)
	{
		buffer.frameLength = 0;
		pthread_mutex_unlock(&impl->manualLock);
		return AVAudioEngineManualRenderingStatusCannotDoInCurrentContext;
	}

	pthread_mutex_lock(&impl->engineLock);
	OSStatus err = noErr;
	AVAudioFormat *format = buffer.format;
	AESnapshot *snap = NULL;
	if (!impl->manual)
		err = AVAudioEngineManualRenderingErrorInvalidMode;
	else if (!impl->running)
		err = AVAudioEngineManualRenderingErrorNotRunning;
	// GUESS: the codes for a buffer of another format or too small, and for too many frames.
	else if (format.commonFormat != impl->manualFormat.commonFormat
			|| format.sampleRate != impl->manualFormat.sampleRate
			|| format.channelCount != impl->manualFormat.channelCount
			|| format.interleaved != impl->manualFormat.interleaved)
		err = kAudioUnitErr_FormatNotSupported;
	else if (numberOfFrames > impl->manualMax)
		err = kAudioUnitErr_TooManyFramesToProcess;
	else if (numberOfFrames > buffer.frameCapacity)
		err = kAudio_ParamError;
	else
	{
		pthread_mutex_lock(&impl->renderLock);
		snap = AESnapshotRetain(impl->snapshot);
		pthread_mutex_unlock(&impl->renderLock);
	}
	// Source blocks run without engineLock: they may call back into the engine.
	pthread_mutex_unlock(&impl->engineLock);

	if (err != noErr)
	{
		buffer.frameLength = 0;
		pthread_mutex_unlock(&impl->manualLock);
		AESetError(outError, err);
		return AVAudioEngineManualRenderingStatusError;
	}

	impl->rendering = true;
	float *const *channels = buffer.floatChannelData;
	const NSUInteger stride = buffer.stride;
	float mix[AEBufferFrames * 2];
	for (AVAudioFrameCount done = 0; done < numberOfFrames;)
	{
		const AVAudioFrameCount left = numberOfFrames - done;
		const uint32_t chunk = left < AEBufferFrames ? left : AEBufferFrames;
		AEMix(snap, mix, chunk, NULL);
		for (uint32_t f = 0; f < chunk; f++)
		{
			channels[0][(done + f) * stride] = mix[f * 2 + 0];
			channels[1][(done + f) * stride] = mix[f * 2 + 1];
		}
		done += chunk;
	}
	impl->rendering = false;
	AESnapshotRelease(snap);

	pthread_mutex_lock(&impl->engineLock);
	// A source block may have left manual rendering mode.
	if (impl->manual)
		impl->manualSampleTime += numberOfFrames;
	pthread_mutex_unlock(&impl->engineLock);
	buffer.frameLength = numberOfFrames;
	pthread_mutex_unlock(&impl->manualLock);
	return AVAudioEngineManualRenderingStatusSuccess;
}

- (BOOL)isInManualRenderingMode
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	const BOOL manual = impl->manual;
	pthread_mutex_unlock(&impl->engineLock);
	return manual;
}

// GUESS: outside manual rendering mode too the answer is Offline, the only mode there is.
- (AVAudioEngineManualRenderingMode)manualRenderingMode
{
	return AVAudioEngineManualRenderingModeOffline;
}

- (AVAudioFormat *)manualRenderingFormat
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	AVAudioFormat *format = [impl->manualFormat retain];
	pthread_mutex_unlock(&impl->engineLock);
	// Outside manual rendering mode: a format with no rate and no channels.
	if (!format)
		format = [[AVAudioFormat alloc] init];
	return [format autorelease];
}

- (AVAudioFrameCount)manualRenderingMaximumFrameCount
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	const AVAudioFrameCount frames = impl->manualMax;
	pthread_mutex_unlock(&impl->engineLock);
	return frames;
}

- (AVAudioFramePosition)manualRenderingSampleTime
{
	AVEngineImpl *impl = (AVEngineImpl *)_impl;
	pthread_mutex_lock(&impl->engineLock);
	const AVAudioFramePosition time = impl->manualSampleTime;
	pthread_mutex_unlock(&impl->engineLock);
	return time;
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
