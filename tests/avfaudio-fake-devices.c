// Copyright (C) 2026 Darling developers
//
// Helper for avfaudio-sink-node-capture: a dylib to insert with DYLD_INSERT_LIBRARIES. It replaces the
// calls with which AVAudioEngine finds the input device, records and plays, so that the test needs no
// audio device or server and opens no microphone. The test says when the device has recorded something.
// dyld applies __interpose tuples of inserted libraries only, not of the main program.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

enum { fakeDevice = 4711, maxBuffers = 16 };

typedef struct FakeQueue {
	AudioQueueInputCallback callback; // NULL for output
	void *ctx;
	AudioStreamBasicDescription format;
	AudioQueueBufferRef pending[maxBuffers];
	int count;
	int running, disposed;
	pthread_mutex_t lock; // for the fields
	pthread_mutex_t calling; // held during a callback: dispose waits for it
} FakeQueue;

double fakeInputRate = 48000;
unsigned fakeInputChannels = 1; // 0: there is no input device
int fakeInputsCreated, fakeInputsAlive;
static FakeQueue *input; // the newest

static OSStatus getSize(AudioObjectID object, const AudioObjectPropertyAddress *address, UInt32 qualifierSize,
	const void *qualifier, UInt32 *size)
{
	if (object != fakeDevice || address->mSelector != kAudioDevicePropertyStreamConfiguration)
		return kAudioHardwareUnknownPropertyError;
	*size = sizeof(AudioBufferList);
	return noErr;
}

static OSStatus getData(AudioObjectID object, const AudioObjectPropertyAddress *address, UInt32 qualifierSize,
	const void *qualifier, UInt32 *size, void *data)
{
	if (object == kAudioObjectSystemObject && address->mSelector == kAudioHardwarePropertyDefaultInputDevice)
		*(AudioObjectID *)data = fakeInputChannels ? fakeDevice : kAudioObjectUnknown;
	else if (object == fakeDevice && address->mSelector == kAudioDevicePropertyNominalSampleRate)
		*(Float64 *)data = fakeInputRate;
	else if (object == fakeDevice && address->mSelector == kAudioDevicePropertyStreamConfiguration)
		*(AudioBufferList *)data = (AudioBufferList){ 1, { { fakeInputChannels, 0, NULL } } };
	else
		return kAudioHardwareUnknownPropertyError;
	return noErr;
}

static OSStatus newQueue(const AudioStreamBasicDescription *format, AudioQueueInputCallback callback, void *ctx,
	AudioQueueRef *out)
{
	FakeQueue *queue = calloc(1, sizeof(FakeQueue));
	queue->callback = callback;
	queue->ctx = ctx;
	queue->format = *format;
	pthread_mutex_init(&queue->lock, NULL);
	pthread_mutex_init(&queue->calling, NULL);
	*out = (AudioQueueRef)queue;
	return noErr;
}

static OSStatus newInput(const AudioStreamBasicDescription *format, AudioQueueInputCallback callback, void *ctx,
	CFRunLoopRef runLoop, CFStringRef mode, UInt32 flags, AudioQueueRef *out)
{
	newQueue(format, callback, ctx, out);
	__atomic_store_n(&input, (FakeQueue *)*out, __ATOMIC_SEQ_CST);
	__atomic_add_fetch(&fakeInputsCreated, 1, __ATOMIC_SEQ_CST);
	__atomic_add_fetch(&fakeInputsAlive, 1, __ATOMIC_SEQ_CST);
	return noErr;
}

// The played buffers never come back: nothing here depends on the output.
static OSStatus newOutput(const AudioStreamBasicDescription *format, AudioQueueOutputCallback callback, void *ctx,
	CFRunLoopRef runLoop, CFStringRef mode, UInt32 flags, AudioQueueRef *out)
{
	return newQueue(format, NULL, ctx, out);
}

static OSStatus allocateBuffer(AudioQueueRef ref, UInt32 size, AudioQueueBufferRef *out)
{
	AudioQueueBuffer *buffer = calloc(1, sizeof(AudioQueueBuffer));
	buffer->mAudioData = calloc(1, size);
	*(UInt32 *)&buffer->mAudioDataBytesCapacity = size;
	*out = buffer;
	return noErr;
}

static OSStatus enqueueBuffer(AudioQueueRef ref, AudioQueueBufferRef buffer, UInt32 count,
	const AudioStreamPacketDescription *descriptions)
{
	FakeQueue *queue = (FakeQueue *)ref;
	pthread_mutex_lock(&queue->lock);
	const int full = queue->count == maxBuffers;
	if (!full)
		queue->pending[queue->count++] = buffer;
	pthread_mutex_unlock(&queue->lock);
	return full ? kAudioQueueErr_InvalidBuffer : noErr;
}

static OSStatus setRunning(AudioQueueRef ref, int running)
{
	FakeQueue *queue = (FakeQueue *)ref;
	pthread_mutex_lock(&queue->lock);
	queue->running = running;
	pthread_mutex_unlock(&queue->lock);
	return noErr;
}

static OSStatus start(AudioQueueRef ref, const AudioTimeStamp *time) { return setRunning(ref, 1); }
static OSStatus pauseQueue(AudioQueueRef ref) { return setRunning(ref, 0); }
static OSStatus stop(AudioQueueRef ref, Boolean immediate) { return setRunning(ref, 0); }

// The memory stays allocated, so that a use after dispose is seen in disposed and not as a crash.
static OSStatus dispose(AudioQueueRef ref, Boolean immediate)
{
	FakeQueue *queue = (FakeQueue *)ref;
	setRunning(ref, 0);
	pthread_mutex_lock(&queue->calling);
	queue->disposed = 1;
	pthread_mutex_unlock(&queue->calling);
	if (queue->callback)
		__atomic_sub_fetch(&fakeInputsAlive, 1, __ATOMIC_SEQ_CST);
	return noErr;
}

// Fills the next buffer on a thread of its own, as a queue without a run loop does. Channel c of
// frame n of the recording is (n + 1) / 65536, negated in every second channel. Returns the frames
// that were recorded: 0 if the queue is not running or has no buffer.
typedef struct Recording { FakeQueue *queue; int64_t time; unsigned frames; } Recording;

static void *record(void *arg)
{
	Recording *recording = arg;
	FakeQueue *queue = recording->queue;
	pthread_mutex_lock(&queue->calling);
	pthread_mutex_lock(&queue->lock);
	AudioQueueBufferRef buffer = NULL;
	if (queue->running && !queue->disposed && queue->count)
	{
		buffer = queue->pending[0];
		memmove(queue->pending, queue->pending + 1, --queue->count * sizeof(queue->pending[0]));
	}
	pthread_mutex_unlock(&queue->lock);
	if (buffer)
	{
		const unsigned channels = queue->format.mChannelsPerFrame;
		const unsigned frames = buffer->mAudioDataBytesCapacity / queue->format.mBytesPerFrame;
		float *samples = buffer->mAudioData;
		for (unsigned f = 0; f < frames; f++)
			for (unsigned c = 0; c < channels; c++)
				samples[f * channels + c] = (recording->time + f + 1) / 65536.0f * (c & 1 ? -1 : 1);
		buffer->mAudioDataByteSize = frames * queue->format.mBytesPerFrame;
		AudioTimeStamp time = { .mSampleTime = recording->time, .mHostTime = 1, .mFlags =
			kAudioTimeStampSampleTimeValid | kAudioTimeStampHostTimeValid };
		queue->callback(queue->ctx, (AudioQueueRef)queue, buffer, &time, 0, NULL);
		recording->frames = frames;
	}
	pthread_mutex_unlock(&queue->calling);
	return NULL;
}

unsigned fakeInputRecord(int64_t time)
{
	Recording recording = { __atomic_load_n(&input, __ATOMIC_SEQ_CST), time, 0 };
	if (!recording.queue)
		return 0;
	pthread_t thread;
	pthread_create(&thread, NULL, record, &recording);
	pthread_join(thread, NULL);
	return recording.frames;
}

#define DYLD_INTERPOSE(_replacement, _replacee) \
	__attribute__((used)) static struct { const void *replacement; const void *replacee; } _interpose_##_replacee \
	__attribute__((section("__DATA,__interpose"))) = { (const void *)(unsigned long)&_replacement, (const void *)(unsigned long)&_replacee };
DYLD_INTERPOSE(getSize, AudioObjectGetPropertyDataSize)
DYLD_INTERPOSE(getData, AudioObjectGetPropertyData)
DYLD_INTERPOSE(newInput, AudioQueueNewInput)
DYLD_INTERPOSE(newOutput, AudioQueueNewOutput)
DYLD_INTERPOSE(allocateBuffer, AudioQueueAllocateBuffer)
DYLD_INTERPOSE(enqueueBuffer, AudioQueueEnqueueBuffer)
DYLD_INTERPOSE(start, AudioQueueStart)
DYLD_INTERPOSE(pauseQueue, AudioQueuePause)
DYLD_INTERPOSE(stop, AudioQueueStop)
DYLD_INTERPOSE(dispose, AudioQueueDispose)
