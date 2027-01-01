// CFLAGS: -framework Foundation -framework AVFAudio -framework CoreAudio
// Copyright (C) 2026 Darling developers
//
// connect:to:format: into a mixer node calls connect:to:fromBus:toBus:format: with the mixer's
// nextAvailableInputBus, the first unconnected input bus (macOS SDK, AVFAudio/AVAudioEngine.h,
// AVAudioMixerNode.h and AVAudioEnvironmentNode.h). Each source gets its own sample rate, so the
// format of an input bus tells which source is on it. The engine is never started: no audio
// device is needed.
#import <AVFAudio/AVFAudio.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static AVAudioNodeBus g_toBus;

@interface RecordingEngine : AVAudioEngine
@end

@implementation RecordingEngine

- (void)connect:(AVAudioNode*)node1 to:(AVAudioNode*)node2 fromBus:(AVAudioNodeBus)bus1 toBus:(AVAudioNodeBus)bus2 format:(AVAudioFormat*)format
{
	g_toBus = bus2;
	[super connect:node1 to:node2 fromBus:bus1 toBus:bus2 format:format];
}

@end

static AVAudioSourceNode* attachSource(AVAudioEngine* engine)
{
	AVAudioSourceNode* source = [[[AVAudioSourceNode alloc] initWithRenderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frames, AudioBufferList* output) {
			*isSilence = YES;
			return noErr;
		}] autorelease];
	[engine attachNode:source];
	return source;
}

static AVAudioFormat* formatWithRate(double rate)
{
	return [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:rate channels:2] autorelease];
}

int main(void)
{
	@autoreleasepool {
		AVAudioEngine* engine = [[[AVAudioEngine alloc] init] autorelease];
		AVAudioMixerNode* mixer = [[[AVAudioMixerNode alloc] init] autorelease];
		AVAudioMixerNode* other = [[[AVAudioMixerNode alloc] init] autorelease];
		[engine attachNode:mixer];
		[engine attachNode:other];
		AVAudioSourceNode* a = attachSource(engine);
		AVAudioSourceNode* b = attachSource(engine);
		AVAudioSourceNode* c = attachSource(engine);

		CHECK(mixer.nextAvailableInputBus == 0);
		[engine connect:a to:mixer format:formatWithRate(44100)];
		CHECK(mixer.nextAvailableInputBus == 1);
		[engine connect:b to:mixer format:formatWithRate(22050)];
		CHECK([mixer inputFormatForBus:0].sampleRate == 44100);
		CHECK([mixer inputFormatForBus:1].sampleRate == 22050);
		CHECK(mixer.nextAvailableInputBus == 2);
		CHECK(mixer.nextAvailableInputBus == 2);
		CHECK(other.nextAvailableInputBus == 0);

		// The same source again moves to the next free bus and leaves its old one.
		[engine connect:a to:mixer format:formatWithRate(32000)];
		CHECK([mixer inputFormatForBus:2].sampleRate == 32000);
		CHECK(mixer.nextAvailableInputBus == 0);

		// A freed bus is used again.
		[engine connect:c to:mixer format:formatWithRate(16000)];
		CHECK([mixer inputFormatForBus:0].sampleRate == 16000);
		CHECK(mixer.nextAvailableInputBus == 3);
		[engine disconnectNodeInput:mixer bus:1];
		CHECK(mixer.nextAvailableInputBus == 1);
		[engine connect:b to:mixer format:formatWithRate(22050)];
		CHECK(mixer.nextAvailableInputBus == 3);
		[engine disconnectNodeOutput:b];
		CHECK(mixer.nextAvailableInputBus == 1);

		// An explicit bus is taken as given and leaves the lower free bus available.
		[engine connect:a to:mixer fromBus:0 toBus:5 format:formatWithRate(8000)];
		CHECK([mixer inputFormatForBus:5].sampleRate == 8000);
		CHECK(mixer.nextAvailableInputBus == 1);
		[engine connect:b to:mixer format:formatWithRate(11025)];
		CHECK([mixer inputFormatForBus:1].sampleRate == 11025);
		CHECK(mixer.nextAvailableInputBus == 2);

		[engine disconnectNodeInput:mixer];
		CHECK(mixer.nextAvailableInputBus == 0);

		// An environment node is a mixer node too.
		AVAudioEnvironmentNode* environment = [[[AVAudioEnvironmentNode alloc] init] autorelease];
		[engine attachNode:environment];
		[engine connect:a to:environment format:formatWithRate(44100)];
		[engine connect:b to:environment format:formatWithRate(22050)];
		CHECK([environment inputFormatForBus:0].sampleRate == 44100);
		CHECK([environment inputFormatForBus:1].sampleRate == 22050);
		CHECK(environment.nextAvailableInputBus == 2);
		CHECK(environment.nextAvailableInputBus == 2);

		// The short method goes through the long one, so a subclass sees the bus.
		AVAudioEngine* recording = [[[RecordingEngine alloc] init] autorelease];
		AVAudioMixerNode* recorded = [[[AVAudioMixerNode alloc] init] autorelease];
		[recording attachNode:recorded];
		[recording connect:attachSource(recording) to:recorded format:formatWithRate(44100)];
		[recording connect:attachSource(recording) to:recorded format:formatWithRate(22050)];
		CHECK(g_toBus == 1);
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
