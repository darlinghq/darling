// CFLAGS: -framework Foundation -framework AudioToolbox
// Copyright (C) 2026 Lubos Dolezel
//
// AUAudioUnit as the documentation describes it for subclasses: a registered subclass is found by its component
// description, the render block refuses to render before resources are allocated and for more frames than the
// maximum, and otherwise calls the subclass's internal render block. A bus format cannot change while resources
// are allocated. Prints PASS, or FAIL lines with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AudioToolbox/AudioToolbox.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static int renderCalls;

@interface TestUnit : AUAudioUnit
@end

@implementation TestUnit

- (AUInternalRenderBlock)internalRenderBlock
{
	return [[^AUAudioUnitStatus(AudioUnitRenderActionFlags *flags, const AudioTimeStamp *timestamp, AUAudioFrameCount frames,
		NSInteger bus, AudioBufferList *data, const AURenderEvent *events, AURenderPullInputBlock pull) {
		renderCalls++;
		return noErr;
	} copy] autorelease];
}

@end

int main(void)
{
	@autoreleasepool {
		AudioComponentDescription description = { kAudioUnitType_Effect, 'tst1', 'Drlg', 0, 0 };
		[AUAudioUnit registerSubclass: [TestUnit class] asComponentDescription: description name: @"Darling: Test unit" version: 7];

		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		__block AUAudioUnit *found = nil;
		__block NSError *foundError = nil;
		[AUAudioUnit instantiateWithComponentDescription: description options: 0 completionHandler: ^(AUAudioUnit *unit, NSError *error) {
			found = [unit retain];
			foundError = [error retain];
			dispatch_semaphore_signal(done);
		}];
		CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
		CHECK([found isKindOfClass: [TestUnit class]]);
		CHECK(foundError == nil);
		CHECK([[found audioUnitName] isEqualToString: @"Test unit"]);
		CHECK([[found manufacturerName] isEqualToString: @"Darling"]);
		CHECK([found componentVersion] == 7);
		CHECK([found componentDescription].componentSubType == 'tst1');

		// An unregistered description fails with an error and no unit.
		AudioComponentDescription unknown = { kAudioUnitType_Effect, 'none', 'Drlg', 0, 0 };
		__block BOOL unknownFailed = NO;
		[AUAudioUnit instantiateWithComponentDescription: unknown options: 0 completionHandler: ^(AUAudioUnit *unit, NSError *error) {
			unknownFailed = unit == nil && error != nil;
			dispatch_semaphore_signal(done);
		}];
		CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
		CHECK(unknownFailed);

		AURenderBlock render = [found renderBlock];
		AudioUnitRenderActionFlags flags = 0;
		AudioTimeStamp timestamp = { 0 };
		CHECK(![found renderResourcesAllocated]);
		CHECK(render(&flags, &timestamp, 64, 0, NULL, nil) == kAudioUnitErr_Uninitialized);
		CHECK(renderCalls == 0);

		NSError *error = nil;
		CHECK([found allocateRenderResourcesAndReturnError: &error]);
		CHECK([found renderResourcesAllocated]);
		found.maximumFramesToRender = 128;
		CHECK(render(&flags, &timestamp, 64, 0, NULL, nil) == noErr);
		CHECK(renderCalls == 1);
		CHECK(render(&flags, &timestamp, 129, 0, NULL, nil) == kAudioUnitErr_TooManyFramesToProcess);
		CHECK(renderCalls == 1);

		AUAudioUnitBus *bus = [[[AUAudioUnitBus alloc] initWithFormat: nil error: &error] autorelease];
		AUAudioUnitBusArray *busses = [[[AUAudioUnitBusArray alloc] initWithAudioUnit: found busType: AUAudioUnitBusTypeOutput busses: @[ bus ]] autorelease];
		CHECK(busses.count == 1);
		CHECK(busses[0] == bus);
		CHECK(bus.ownerAudioUnit == found);
		CHECK(bus.index == 0);
		CHECK(bus.busType == AUAudioUnitBusTypeOutput);
		CHECK(![bus setFormat: nil error: &error]);

		[found deallocateRenderResources];
		CHECK(![found renderResourcesAllocated]);
		CHECK(render(&flags, &timestamp, 64, 0, NULL, nil) == kAudioUnitErr_Uninitialized);
		CHECK([bus setFormat: nil error: &error]);

		// The base class has no busses of its own.
		CHECK([found inputBusses].count == 0);
		CHECK([found outputBusses].count == 0);
		[found release];
		[foundError release];
	}
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
