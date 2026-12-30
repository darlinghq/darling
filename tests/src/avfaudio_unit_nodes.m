// CFLAGS: -framework Foundation -framework AVFAudio -framework CoreAudio
// Copyright (C) 2026 Darling developers
//
// The AVAudioUnit subclasses have their documented superclasses
// (https://developer.apple.com/documentation/avfaudio/avaudiounit), so they are audio nodes that
// AVAudioEngine attaches and connects: a source connected through a delay unit is rendered.
// Without an output device the engine does not start: the render part is skipped, without a PASS.
#import <AVFAudio/AVFAudio.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;
static int g_skipped = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void testSuperclasses(void)
{
	CHECK([AVAudioUnit isSubclassOfClass:[AVAudioNode class]]);
	CHECK([AVAudioUnitEffect isSubclassOfClass:[AVAudioUnit class]]);
	CHECK([AVAudioUnitGenerator isSubclassOfClass:[AVAudioUnit class]]);
	CHECK([AVAudioUnitMIDIInstrument isSubclassOfClass:[AVAudioUnit class]]);
	CHECK([AVAudioUnitTimeEffect isSubclassOfClass:[AVAudioUnit class]]);
	CHECK([AVAudioUnitSampler isSubclassOfClass:[AVAudioUnitMIDIInstrument class]]);
	CHECK([AVAudioUnitDelay isSubclassOfClass:[AVAudioUnitEffect class]]);
	CHECK([AVAudioUnitDistortion isSubclassOfClass:[AVAudioUnitEffect class]]);
	CHECK([AVAudioUnitEQ isSubclassOfClass:[AVAudioUnitEffect class]]);
	CHECK([AVAudioUnitReverb isSubclassOfClass:[AVAudioUnitEffect class]]);
	CHECK([AVAudioUnitTimePitch isSubclassOfClass:[AVAudioUnitTimeEffect class]]);
	CHECK([AVAudioUnitVarispeed isSubclassOfClass:[AVAudioUnitTimeEffect class]]);
}

// No unit can be instantiated: the handler is called once with an error, and not on the calling thread.
static void testInstantiate(void)
{
	static atomic_int calls;
	static atomic_int good;
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	AudioComponentDescription description = { kAudioUnitType_Effect, kAudioUnitSubType_Delay,
		kAudioUnitManufacturer_Apple, 0, 0 };
	[AVAudioUnit instantiateWithComponentDescription:description options:0
		completionHandler:^(AVAudioUnit* unit, NSError* error) {
			atomic_fetch_add(&calls, 1);
			if (unit == nil && [error.domain isEqualToString:NSCocoaErrorDomain]
					&& error.code == NSFeatureUnsupportedError && ![NSThread isMainThread])
				atomic_store(&good, 1);
			dispatch_semaphore_signal(done);
		}];
	CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
	usleep(100000);
	CHECK(atomic_load(&calls) == 1);
	CHECK(atomic_load(&good) == 1);
	dispatch_release(done);
}

static void testSourceThroughDelay(void)
{
	static atomic_int renders;
	AVAudioEngine* engine = [[[AVAudioEngine alloc] init] autorelease];
	AVAudioSourceNode* source = [[[AVAudioSourceNode alloc] initWithRenderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frames, AudioBufferList* output) {
			atomic_fetch_add(&renders, 1);
			*isSilence = YES;
			for (UInt32 i = 0; i < output->mNumberBuffers; i++)
				memset(output->mBuffers[i].mData, 0, output->mBuffers[i].mDataByteSize);
			return noErr;
		}] autorelease];
	AVAudioUnitDelay* delay = [[[AVAudioUnitDelay alloc] init] autorelease];
	AVAudioUnitSampler* sampler = [[[AVAudioUnitSampler alloc] init] autorelease];

	[engine attachNode:source];
	[engine attachNode:delay];
	[engine attachNode:sampler];
	CHECK([engine.attachedNodes containsObject:delay]);
	CHECK([engine.attachedNodes containsObject:sampler]);
	CHECK(delay.engine == engine);

	[engine connect:source to:delay format:nil];
	[engine connect:delay to:engine.mainMixerNode format:nil];

	NSError* error = nil;
	if (![engine startAndReturnError:&error])
	{
		printf("SKIP: the engine did not start (%s), rendering not checked\n", [[error description] UTF8String]);
		g_skipped = 1;
		return;
	}
	for (int i = 0; i < 200 && atomic_load(&renders) == 0; i++)
		usleep(10000);
	CHECK(atomic_load(&renders) > 0);
	[engine stop];
}

int main(void)
{
	@autoreleasepool {
		testSuperclasses();
		testInstantiate();
		testSourceThroughDelay();
	}

	if (g_failures == 0 && !g_skipped)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
