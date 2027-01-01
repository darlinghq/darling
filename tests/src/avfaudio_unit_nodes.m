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

// The handler is called once, not on the calling thread, with a unit of the class that stands for the
// component's type, or with an error where there is no such component.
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
			BOOL made = [unit isKindOfClass:[AVAudioUnitEffect class]]
				&& unit.audioComponentDescription.componentSubType == kAudioUnitSubType_Delay;
			BOOL failed = unit == nil && error != nil;
			if ((made || failed) && ![NSThread isMainThread])
				atomic_store(&good, 1);
			dispatch_semaphore_signal(done);
		}];
	CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
	usleep(100000);
	CHECK(atomic_load(&calls) == 1);
	CHECK(atomic_load(&good) == 1);
	dispatch_release(done);
}

// The values a new unit has, as documented for each property.
static void testDefaults(void)
{
	AVAudioUnitDelay* delay = [[[AVAudioUnitDelay alloc] init] autorelease];
	CHECK(delay.delayTime == 1 && delay.feedback == 50 && delay.lowPassCutoff == 15000 && delay.wetDryMix == 100);
	AVAudioUnitDistortion* distortion = [[[AVAudioUnitDistortion alloc] init] autorelease];
	CHECK(distortion.preGain == -6 && distortion.wetDryMix == 50);
	AVAudioUnitTimePitch* pitch = [[[AVAudioUnitTimePitch alloc] init] autorelease];
	CHECK(pitch.rate == 1 && pitch.pitch == 0 && pitch.overlap == 8);
	AVAudioUnitEQ* eq = [[[AVAudioUnitEQ alloc] initWithNumberOfBands:3] autorelease];
	CHECK(eq.bands.count == 3 && eq.globalGain == 0);
	CHECK(eq.bands.firstObject.bypass);
	AudioComponentDescription description = { kAudioUnitType_Effect, kAudioUnitSubType_Delay,
		kAudioUnitManufacturer_Apple, 0, 0 };
	AVAudioUnitEffect* effect = [[[AVAudioUnitEffect alloc] initWithAudioComponentDescription:description] autorelease];
	CHECK(effect.audioComponentDescription.componentSubType == kAudioUnitSubType_Delay);
	CHECK(![effect loadAudioUnitPresetAtURL:[NSURL fileURLWithPath:@"/nonexistent"] error:NULL]);
}

static void testConnectionPoints(void)
{
	AVAudioEngine* engine = [[[AVAudioEngine alloc] init] autorelease];
	AVAudioUnitDelay* delay = [[[AVAudioUnitDelay alloc] init] autorelease];
	AVAudioUnitReverb* reverb = [[[AVAudioUnitReverb alloc] init] autorelease];
	[engine attachNode:delay];
	[engine attachNode:reverb];
	AVAudioConnectionPoint* to = [[[AVAudioConnectionPoint alloc] initWithNode:reverb bus:0] autorelease];
	CHECK(to.node == reverb && to.bus == 0);
	[engine connect:delay toConnectionPoints:@[to] fromBus:0 format:nil];
	NSArray<AVAudioConnectionPoint*>* points = [engine outputConnectionPointsForNode:delay outputBus:0];
	CHECK(points.count == 1 && points.firstObject.node == reverb);
	CHECK([engine inputConnectionPointForNode:reverb inputBus:0].node == delay);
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
		testDefaults();
		testConnectionPoints();
		testSourceThroughDelay();
	}

	if (g_failures == 0 && !g_skipped)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
