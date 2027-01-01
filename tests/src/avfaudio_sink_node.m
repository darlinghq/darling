// CFLAGS: -framework Foundation -framework AVFAudio -framework CoreAudio
// Copyright (C) 2026 Darling developers
//
// AVAudioSinkNode (macOS SDK, AVFAudio/AVAudioSinkNode.h): its buses and formats, and that a sink
// node receives nothing in manual rendering mode, as documented. No audio device is used. What a
// sink node receives from the input device is in tests/avfaudio-sink-node-capture.m.
#import <AVFAudio/AVFAudio.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static AVAudioSourceNode* newSource(int* calls)
{
	return [[AVAudioSourceNode alloc] initWithRenderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frames, AudioBufferList* output) {
			(*calls)++;
			for (UInt32 b = 0; b < output->mNumberBuffers; b++)
				for (UInt32 f = 0; f < output->mBuffers[b].mDataByteSize / sizeof(float); f++)
					((float*) output->mBuffers[b].mData)[f] = 0.5f;
			return noErr;
		}];
}

static BOOL connectRaises(AVAudioEngine* engine, AVAudioNode* from, AVAudioNode* to, AVAudioFormat* format)
{
	@try
	{
		[engine connect:from to:to format:format];
	}
	@catch (NSException* exception)
	{
		CHECK([exception.name isEqualToString:@"com.apple.coreaudio.avfaudio"]);
		return YES;
	}
	return NO;
}

int main(void)
{
	alarm(20);
	@autoreleasepool {
		__block int received = 0;
		static int pulled, played;
		AVAudioSinkNode* sink = [[AVAudioSinkNode alloc] initWithReceiverBlock:
			^OSStatus(const AudioTimeStamp* timestamp, AVAudioFrameCount frames, const AudioBufferList* input) {
				received++;
				return noErr;
			}];
		CHECK(sink != nil);
		CHECK([[AVAudioSinkNode alloc] init] == nil);
		CHECK([sink isKindOfClass:[AVAudioNode class]]);
		CHECK(sink.numberOfInputs == 1);
		CHECK(sink.numberOfOutputs == 0);
		CHECK(sink.engine == nil);
		AVAudioFormat* format = [sink inputFormatForBus:0];
		CHECK(format.sampleRate == 44100);
		CHECK(format.channelCount == 2);
		CHECK(format.commonFormat == AVAudioPCMFormatFloat32);
		CHECK(!format.interleaved);

		// Manual rendering mode comes first, so that the engine never opens a device.
		AVAudioEngine* engine = [[AVAudioEngine alloc] init];
		AVAudioFormat* render = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:2];
		NSError* error = nil;
		if (![engine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline format:render
				maximumFrameCount:4096 error:&error])
		{
			printf("FAIL: no manual rendering mode\n");
			return 1;
		}
		AVAudioSourceNode* toSink = newSource(&pulled);
		AVAudioSourceNode* toMixer = newSource(&played);
		[engine attachNode:sink];
		[engine attachNode:toSink];
		[engine attachNode:toMixer];
		CHECK(sink.engine == engine);

		// There is no output bus to connect.
		CHECK(connectRaises(engine, sink, engine.mainMixerNode, render));
		CHECK(!connectRaises(engine, toMixer, engine.mainMixerNode, render));
		CHECK(!connectRaises(engine, toSink, sink, render));
		CHECK([[sink inputFormatForBus:0] isEqual:render]);
		CHECK(sink.numberOfInputs == 1);
		CHECK(sink.numberOfOutputs == 0);

		CHECK([engine startAndReturnError:&error]);
		AVAudioPCMBuffer* buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:render frameCapacity:4096];
		for (int i = 0; i < 3; i++)
			CHECK([engine renderOffline:512 toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusSuccess);
		CHECK(buffer.floatChannelData[0][100] == 0.5f);
		CHECK(played == 3);
		CHECK(pulled == 0);
		CHECK(received == 0);

		[engine stop];
		[engine detachNode:sink];
		CHECK(sink.engine == nil);
		[engine release];
		[sink release];
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
