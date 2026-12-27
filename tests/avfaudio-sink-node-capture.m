// Copyright (C) 2026 Darling developers
//
// What an AVAudioSinkNode receives while an AVAudioEngine renders to and from a device. The devices
// are those of avfaudio-fake-devices.c, so nothing is recorded and no audio server is needed:
//   guest-cc.sh -o libavfaudio-fake-devices.dylib tests/avfaudio-fake-devices.c -dynamiclib -framework AudioToolbox -framework CoreAudio -framework CoreFoundation
//   guest-cc.sh -o avfaudio-sink-node-capture tests/avfaudio-sink-node-capture.m -framework Foundation -framework AVFAudio -framework CoreAudio
//   DYLD_INSERT_LIBRARIES=.../libavfaudio-fake-devices.dylib avfaudio-sink-node-capture
// Without the library the test stops before it starts an engine.
#import <AVFAudio/AVFAudio.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static double* rate;
static unsigned* channels;
static int* created;
static int* alive;
static unsigned (*record)(int64_t time);

static int g_calls;
static int64_t g_time; // the expected sample time of the next call
static void (^g_inBlock)(void);

static AVAudioSinkNode* newSink(void)
{
	return [[AVAudioSinkNode alloc] initWithReceiverBlock:
		^OSStatus(const AudioTimeStamp* timestamp, AVAudioFrameCount frames, const AudioBufferList* input) {
			g_calls++;
			CHECK(timestamp->mFlags & kAudioTimeStampSampleTimeValid);
			CHECK(timestamp->mSampleTime == g_time);
			CHECK(input->mNumberBuffers == *channels);
			int wrong = 0;
			for (UInt32 c = 0; c < input->mNumberBuffers; c++)
			{
				CHECK(input->mBuffers[c].mNumberChannels == 1);
				CHECK(input->mBuffers[c].mDataByteSize == frames * sizeof(float));
				const float* samples = input->mBuffers[c].mData;
				for (AVAudioFrameCount f = 0; f < frames; f++)
					wrong += samples[f] != (g_time + f + 1) / 65536.0f * (c & 1 ? -1 : 1);
			}
			CHECK(wrong == 0);
			if (g_inBlock)
				g_inBlock();
			return noErr;
		}];
}

// One recorded buffer: YES if the block was called once for it.
static BOOL receives(int64_t time)
{
	const int before = g_calls;
	g_time = time;
	record(time);
	return g_calls == before + 1;
}

static BOOL waitForNoInput(void)
{
	for (int i = 0; i < 200 && __atomic_load_n(alive, __ATOMIC_SEQ_CST); i++)
		usleep(10000);
	return __atomic_load_n(alive, __ATOMIC_SEQ_CST) == 0;
}

static void delivery(unsigned count)
{
	*channels = count;
	AVAudioEngine* engine = [[AVAudioEngine alloc] init];
	AVAudioSinkNode* sink = newSink();
	AVAudioFormat* format = [engine.inputNode outputFormatForBus:0];
	CHECK(engine.inputNode.numberOfInputs == 1 && engine.inputNode.numberOfOutputs == 1);
	CHECK(format.sampleRate == *rate && format.channelCount == count && format.isStandard);
	CHECK([[engine.inputNode inputFormatForBus:0] isEqual:format]);
	[engine attachNode:sink];
	[engine connect:engine.inputNode to:sink format:format];
	CHECK([[sink inputFormatForBus:0] isEqual:format]);
	const int createdBefore = *created;
	CHECK(*alive == 0);

	NSError* error = nil;
	CHECK([engine startAndReturnError:&error]);
	CHECK(*alive == 1);
	// More than there are buffers: each comes back to the queue.
	for (int i = 0; i < 40; i++)
		CHECK(receives(i * 512));

	[engine pause];
	CHECK(!receives(0));
	CHECK([engine startAndReturnError:&error]);
	CHECK(receives(512));

	// Another connection leaves the recording alone.
	AVAudioMixerNode* mixer = [[[AVAudioMixerNode alloc] init] autorelease];
	[engine attachNode:mixer];
	[engine connect:mixer to:engine.mainMixerNode format:nil];
	CHECK(*created == createdBefore + 1);
	CHECK(receives(1024));

	// The connections can change while the engine runs.
	[engine disconnectNodeInput:sink];
	CHECK(*alive == 0);
	CHECK(!receives(0));
	[engine connect:engine.inputNode to:sink format:nil];
	CHECK(*alive == 1);
	CHECK(receives(0));
	[engine detachNode:sink];
	CHECK(*alive == 0);
	[engine attachNode:sink];
	[engine connect:engine.inputNode to:sink format:nil];
	CHECK(receives(0));

	[engine stop];
	CHECK(*alive == 0);
	CHECK(!receives(0));
	CHECK([engine startAndReturnError:&error]);
	CHECK(receives(0));
	[engine release];
	CHECK(*alive == 0);
	[sink release];
}

// A receiver block may call the engine, also while another thread stops it.
static void* stopper(void* engine)
{
	[(AVAudioEngine*) engine stop];
	return NULL;
}

static void fromTheBlock(void)
{
	for (int i = 0; i < 4; i++)
	{
		__block AVAudioEngine* engine = [[AVAudioEngine alloc] init];
		__block pthread_t thread;
		AVAudioSinkNode* sink = newSink();
		[engine attachNode:sink];
		[engine connect:engine.inputNode to:sink format:nil];
		CHECK([engine startAndReturnError:NULL]);
		g_inBlock = ^{
			if (i == 0)
				[engine stop];
			else if (i == 1)
				[engine disconnectNodeOutput:engine.inputNode];
			else if (i == 2)
			{
				[engine release];
				engine = nil;
			}
			else
			{
				pthread_create(&thread, NULL, stopper, engine);
				usleep(100000);
				[engine stop];
			}
		};
		CHECK(receives(0));
		g_inBlock = nil;
		if (i == 3)
			pthread_join(thread, NULL);
		CHECK(!receives(512));
		CHECK(waitForNoInput());
		if (i != 1)
			CHECK(!engine.isRunning);
		[engine release];
		[sink release];
	}
}

static BOOL startFails(AVAudioEngine* engine, OSStatus code)
{
	NSError* error = nil;
	return ![engine startAndReturnError:&error] && error.code == code && !engine.isRunning && *alive == 0;
}

static void errors(void)
{
	*channels = 1;
	AVAudioEngine* engine = [[AVAudioEngine alloc] init];
	AVAudioSinkNode* sink = newSink();
	[engine attachNode:sink];

	// The input chain converts nothing. GUESS: the code of this error and of those below.
	AVAudioFormat* other = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:*rate / 2 channels:1] autorelease];
	[engine connect:engine.inputNode to:sink format:other];
	CHECK(startFails(engine, kAudioUnitErr_FormatNotSupported));

	// Not in the input chain.
	AVAudioMixerNode* mixer = [[[AVAudioMixerNode alloc] init] autorelease];
	[engine attachNode:mixer];
	[engine connect:mixer to:sink format:nil];
	CHECK(startFails(engine, kAudioUnitErr_NoConnection));

	// No input device.
	*channels = 0;
	[engine disconnectNodeOutput:engine.inputNode];
	CHECK([engine.inputNode inputFormatForBus:0].sampleRate == 0);
	CHECK([engine.inputNode inputFormatForBus:0].channelCount == 0);
	[engine connect:engine.inputNode to:sink format:[engine.inputNode inputFormatForBus:0]];
	CHECK(startFails(engine, kAudioQueueErr_InvalidDevice));

	// The engine is usable again without the sink node.
	[engine disconnectNodeInput:sink];
	CHECK([engine startAndReturnError:NULL]);
	CHECK(*alive == 0);
	[engine stop];
	[engine release];
	[sink release];
}

int main(void)
{
	alarm(30);
	rate = dlsym(RTLD_DEFAULT, "fakeInputRate");
	channels = dlsym(RTLD_DEFAULT, "fakeInputChannels");
	created = dlsym(RTLD_DEFAULT, "fakeInputsCreated");
	alive = dlsym(RTLD_DEFAULT, "fakeInputsAlive");
	record = dlsym(RTLD_DEFAULT, "fakeInputRecord");
	if (!rate || !channels || !created || !alive || !record)
	{
		printf("FAIL: the fake devices are not loaded\n");
		return 1;
	}
	@autoreleasepool {
		// An odd rate shows that the engine asks the fake device and not a real one.
		*rate = 47123;
		if ([[[[AVAudioEngine alloc] init] autorelease].inputNode inputFormatForBus:0].sampleRate != 47123)
		{
			printf("FAIL: the input node does not have the format of the fake device\n");
			return 1;
		}
		delivery(1);
		delivery(2);
		*rate = 48000;
		delivery(3);
		*channels = 1;
		fromTheBlock();
		errors();
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
