// CFLAGS: -framework Foundation -framework AVFAudio -framework CoreAudio
// Copyright (C) 2026 Darling developers
//
// Offline manual rendering of AVAudioEngine (macOS SDK, AVFAudio/AVAudioEngine.h). A source node
// writes a ramp taken from its sample time, so the rendered samples can be compared exactly. No
// audio device is needed. The alarm makes a deadlock fail instead of hang.
#import <AVFAudio/AVFAudio.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static AVAudioEngine* g_engine;
static BOOL g_stopFromBlock;

static float ramp(int64_t time)
{
	return (float) time / 65536.0f;
}

// The frames of the buffer are the ramp from start on, scaled; the right channel is its negative.
static BOOL isRamp(AVAudioPCMBuffer* buffer, int64_t start, float scale)
{
	float* const* channels = buffer.floatChannelData;
	for (AVAudioFrameCount f = 0; f < buffer.frameLength; f++)
	{
		const float want = ramp(start + f) * scale;
		if (channels[0][f * buffer.stride] != want || channels[1][f * buffer.stride] != -want)
		{
			printf("frame %u: %f %f, expected %f\n", (unsigned) f, channels[0][f * buffer.stride],
				channels[1][f * buffer.stride], want);
			return NO;
		}
	}
	return YES;
}

static void run(BOOL interleaved)
{
	AVAudioEngine* engine = [[[AVAudioEngine alloc] init] autorelease];
	g_engine = engine;
	g_stopFromBlock = NO;
	AVAudioFormat* format = [[[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatFloat32
		sampleRate:48000 channels:2 interleaved:interleaved] autorelease];
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:4097] autorelease];
	NSError* error = nil;

	CHECK(!engine.isInManualRenderingMode);
	CHECK([engine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline format:format
		maximumFrameCount:4096 error:&error]);
	CHECK(engine.isInManualRenderingMode);
	CHECK(engine.manualRenderingMode == AVAudioEngineManualRenderingModeOffline);
	CHECK([engine.manualRenderingFormat isEqual:format]);
	CHECK(engine.manualRenderingMaximumFrameCount == 4096);
	CHECK(engine.manualRenderingSampleTime == 0);

	AVAudioSourceNode* source = [[[AVAudioSourceNode alloc] initWithRenderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frames, AudioBufferList* output) {
			float* left = output->mBuffers[0].mData;
			float* right = output->mBuffers[1].mData;
			for (AVAudioFrameCount f = 0; f < frames; f++)
			{
				left[f] = ramp((int64_t) timestamp->mSampleTime + f);
				right[f] = -left[f];
			}
			if (g_stopFromBlock)
			{
				CHECK(g_engine.isRunning);
				[g_engine stop];
			}
			return noErr;
		}] autorelease];
	[engine attachNode:source];
	[engine connect:source to:engine.mainMixerNode format:nil];

	CHECK([engine renderOffline:16 toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusError);
	CHECK(error.code == AVAudioEngineManualRenderingErrorNotRunning);
	CHECK([engine startAndReturnError:&error]);

	// More than one internal chunk in one call.
	CHECK([engine renderOffline:1500 toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusSuccess);
	CHECK(buffer.frameLength == 1500);
	CHECK(isRamp(buffer, 0, 1.0f));
	CHECK(engine.manualRenderingSampleTime == 1500);

	engine.mainMixerNode.outputVolume = 0.5f;
	CHECK([engine renderOffline:100 toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusSuccess);
	CHECK(buffer.frameLength == 100);
	CHECK(isRamp(buffer, 1500, 0.5f));
	CHECK(engine.manualRenderingSampleTime == 1600);
	engine.mainMixerNode.outputVolume = 1.0f;

	CHECK([engine renderOffline:4097 toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusError);
	CHECK(buffer.frameLength == 0);

	AVAudioPCMBuffer* small = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:8] autorelease];
	small.frameLength = 8;
	CHECK([engine renderOffline:16 toBuffer:small error:&error] == AVAudioEngineManualRenderingStatusError);
	CHECK(small.frameLength == 0);

	AVAudioFormat* monoFormat = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:1] autorelease];
	AVAudioPCMBuffer* mono = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:monoFormat frameCapacity:64] autorelease];
	mono.frameLength = 64;
	CHECK([engine renderOffline:16 toBuffer:mono error:&error] == AVAudioEngineManualRenderingStatusError);
	CHECK(mono.frameLength == 0);

	error = nil;
	CHECK(![engine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline format:format
		maximumFrameCount:4096 error:&error]);
	CHECK(error.code == AVAudioEngineManualRenderingErrorInitialized);

	[engine reset];
	CHECK(engine.isRunning);
	CHECK(engine.manualRenderingSampleTime == 0);
	CHECK([engine renderOffline:64 toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusSuccess);
	CHECK(isRamp(buffer, 0, 1.0f));

	// GUESS: a source block may stop the engine. The header does not say so, and a Mac may block.
	g_stopFromBlock = YES;
	CHECK([engine renderOffline:64 toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusSuccess);
	CHECK(!engine.isRunning);

	[engine disableManualRenderingMode];
	CHECK(!engine.isInManualRenderingMode);
	error = nil;
	CHECK([engine renderOffline:16 toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusError);
	CHECK(error.code == AVAudioEngineManualRenderingErrorInvalidMode);
}

int main(void)
{
	alarm(10);
	@autoreleasepool {
		run(NO);
		run(YES);
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
