// CFLAGS: -framework Foundation -framework AudioToolbox -framework AVFAudio
/*
 * AUAudioUnit, AUAudioUnitBus and AUAudioUnitBusArray (AudioToolbox, macOS 10.11+).
 *
 * A registered subclass is found as a component, instantiated and rendered with
 * scheduled parameter changes and MIDI events; busses, observers and state; and
 * version 2 units (generic output, dynamics processor) through AUAudioUnit and
 * AUAudioUnitV2Bridge. Exit status is 0 when every check passed.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <AudioToolbox/AudioToolbox.h>
#import <AudioToolbox/AUAudioUnitImplementation.h>
#import <AVFAudio/AVFAudio.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) do { \
	if (cond) printf("PASS %s\n", #cond); \
	else { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } \
} while (0)

enum { N = 64 };

// Mono effect: output = input * gain; parameter address 0 is the gain.
@interface GainUnit : AUAudioUnit {
	AUAudioUnitBusArray *_in, *_out;
	float _gain;
@public
	BOOL _rejectFormat;
	AUMIDIEvent _midi[2]; // the last two rendered, the newest last
}
@end

@implementation GainUnit

- (instancetype)initWithComponentDescription:(AudioComponentDescription)description options:(AudioComponentInstantiationOptions)options error:(NSError **)error
{
	self = [super initWithComponentDescription:description options:options error:error];
	if (self) {
		AVAudioFormat *format = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100 channels:1] autorelease];
		AUAudioUnitBus *in = [[[AUAudioUnitBus alloc] initWithFormat:format error:NULL] autorelease];
		AUAudioUnitBus *out = [[[AUAudioUnitBus alloc] initWithFormat:format error:NULL] autorelease];

		in.maximumChannelCount = 2;
		_in = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeInput busses:@[in]];
		_out = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeOutput busses:@[out]];
		_gain = 1;
		self.parameterTree = [AUParameterTree createTreeWithChildren:@[[AUParameterTree createParameterWithIdentifier:@"gain"
			name:@"Gain" address:0 min:0 max:1000 unit:kAudioUnitParameterUnit_LinearGain unitName:nil flags:0
			valueStrings:nil dependentParameters:nil]]];
	}
	return self;
}

- (void)dealloc
{
	[_in release];
	[_out release];
	[super dealloc];
}

- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)error
{
	if (![super allocateRenderResourcesAndReturnError:error])
		return NO;
	if (_rejectFormat)
		[self setRenderResourcesAllocated:NO];
	return !_rejectFormat;
}

- (AUAudioUnitBusArray *)inputBusses { return _in; }
- (AUAudioUnitBusArray *)outputBusses { return _out; }

- (AUInternalRenderBlock)internalRenderBlock
{
	float *gain = &_gain;
	AUMIDIEvent *midi = _midi;

	return [[^OSStatus(AudioUnitRenderActionFlags *flags, const AudioTimeStamp *ts, AUAudioFrameCount frames,
		NSInteger bus, AudioBufferList *data, const AURenderEvent *event, AURenderPullInputBlock pull) {
		OSStatus status = pull ? pull(flags, ts, frames, 0, data) : kAudioUnitErr_NoConnection;
		float *samples = data->mBuffers[0].mData;

		for (AUAudioFrameCount i = 0; status == noErr && i < frames; i++) {
			while (event && event->head.eventSampleTime <= (AUEventSampleTime) ts->mSampleTime + i) {
				if (event->head.eventType == AURenderEventMIDI)
				{
					midi[0] = midi[1];
					midi[1] = event->MIDI;
				}
				else
					*gain = event->parameter.value;
				event = event->head.next;
			}
			samples[i] *= *gain;
		}
		return status;
	} copy] autorelease];
}

@end

static OSStatus renderOnce(AURenderBlock render, AURenderPullInputBlock pull, double time, AUAudioFrameCount frames, float *left, float *right)
{
	struct { AudioBufferList list; AudioBuffer second; } buffers;
	AudioTimeStamp ts = { 0 };
	AudioUnitRenderActionFlags flags = 0;

	ts.mFlags = kAudioTimeStampSampleTimeValid;
	ts.mSampleTime = time;
	buffers.list.mNumberBuffers = right ? 2 : 1;
	for (int i = 0; i < 2; i++) {
		AudioBuffer *buffer = i ? &buffers.second : &buffers.list.mBuffers[0];

		buffer->mNumberChannels = 1;
		buffer->mDataByteSize = frames * sizeof(float);
		buffer->mData = i ? right : left;
	}
	return render(&flags, &ts, frames, 0, &buffers.list, pull);
}

// A version 2 unit wrapped by a subclass.
@interface BridgeUnit : AUAudioUnitV2Bridge {
@public
	BOOL _rejectFormat, _refuseChanges;
}
@end
@implementation BridgeUnit
- (BOOL)shouldChangeToFormat:(AVAudioFormat *)format forBus:(AUAudioUnitBus *)bus
{
	return !_refuseChanges;
}
- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)error
{
	if (![super allocateRenderResourcesAndReturnError:error])
		return NO;
	if (_rejectFormat)
		[self setRenderResourcesAllocated:NO];
	return !_rejectFormat;
}
@end

static BOOL canaryDeallocated;

@interface Canary : NSObject
@end
@implementation Canary
- (void)dealloc
{
	canaryDeallocated = YES;
	[super dealloc];
}
@end

@interface Watcher : NSObject {
@public
	int changes;
}
@end
@implementation Watcher
- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	changes++;
}
@end

static void testBusses(AudioComponentDescription d)
{
	AUAudioUnit *unit = [[[AUAudioUnit alloc] initWithComponentDescription:d options:0 error:NULL] autorelease];
	Watcher *watcher = [[[Watcher alloc] init] autorelease];
	AUAudioUnitBus *old = [[unit.inputBusses[0] retain] autorelease];
	AUAudioUnitBus *a = [[[AUAudioUnitBus alloc] initWithFormat:old.format error:NULL] autorelease];
	AUAudioUnitBus *b = [[[AUAudioUnitBus alloc] initWithFormat:old.format error:NULL] autorelease];
	AUAudioUnitBusArray *busses = unit.inputBusses;

	[busses addObserverToAllBusses:watcher forKeyPath:@"enabled" options:0 context:NULL];
	[busses replaceBusses:@[a, b]];
	old.enabled = NO;
	a.enabled = NO;
	b.enabled = NO;
	CHECK(watcher->changes == 2 && old.ownerAudioUnit == nil);
	NSUInteger seen = 0;
	for (AUAudioUnitBus *bus in busses)
		CHECK(bus.index == seen++ && bus.ownerAudioUnit == unit);
	CHECK(seen == 2);
	[busses removeObserver:watcher fromAllBussesForKeyPath:@"enabled" context:NULL];

	a.supportedChannelLayoutTags = @[@1];
	CHECK([a.supportedChannelLayoutTags isEqual:@[@1]]);
}

static void testState(AudioComponentDescription d)
{
	AUAudioUnit *unit = [[[AUAudioUnit alloc] initWithComponentDescription:d options:0 error:NULL] autorelease];
	AUParameter *gain = [unit.parameterTree parameterWithAddress:0];

	gain.value = 3;
	NSDictionary *state = unit.fullState;
	gain.value = 5;
	unit.fullState = state;
	CHECK(gain.value == 3);

	NSMutableDictionary *other = [[state mutableCopy] autorelease];
	other[@"subtype"] = @1;
	gain.value = 5;
	unit.fullState = other;
	CHECK(gain.value == 5);
}

static void testMIDI(AURenderPullInputBlock pull)
{
	AudioComponentDescription d = { kAudioUnitType_MusicDevice, 'gain', 'Drlg', 0, 0 };
	[AUAudioUnit registerSubclass:[GainUnit class] asComponentDescription:d name:@"Darling: Test Instrument" version:1];
	GainUnit *unit = [[[GainUnit alloc] initWithComponentDescription:d options:0 error:NULL] autorelease];
	const uint8_t note[] = { 0x90, 60, 100 };
	float samples[N];

	unit.maximumFramesToRender = N;
	CHECK([unit allocateRenderResourcesAndReturnError:NULL]);
	unit.scheduleMIDIEventBlock(8, 1, sizeof(note), note);
	CHECK(renderOnce(unit.renderBlock, pull, 0, N, samples, NULL) == noErr);
	CHECK(unit->_midi[1].eventSampleTime == 8 && unit->_midi[1].cable == 1 && unit->_midi[1].length == 3);
	CHECK(memcmp(unit->_midi[1].data, note, sizeof(note)) == 0);
	unit.scheduleMIDIEventBlock(AUEventSampleTimeImmediate + 5, 0, sizeof(note), note);
	CHECK(renderOnce(unit.renderBlock, pull, N, N, samples, NULL) == noErr);
	CHECK(unit->_midi[1].eventSampleTime == N + 5);

	const uint8_t notes[] = { 0x90, 62, 90, 0x90, 64, 80 };
	unit.scheduleMIDIEventBlock(2 * N, 0, sizeof(notes), notes);
	CHECK(renderOnce(unit.renderBlock, pull, 2 * N, N, samples, NULL) == noErr);
	CHECK(unit->_midi[0].length == 3 && unit->_midi[0].data[1] == 62);
	CHECK(unit->_midi[1].length == 3 && unit->_midi[1].data[1] == 64);
}

static void testLongName(void)
{
	AudioComponentDescription d = { kAudioUnitType_Effect, 'long', 'Drlg', 0, 0 };
	NSString *name = [@"Darling: " stringByPaddingToLength:300 withString:@"n" startingAtIndex:0];

	[AUAudioUnit registerSubclass:[GainUnit class] asComponentDescription:d name:name version:1];
	AUAudioUnit *unit = [[[AUAudioUnit alloc] initWithComponentDescription:d options:0 error:NULL] autorelease];
	CHECK([unit.componentName isEqualToString:name] && unit.component != NULL);
}

static void testSubclass(AURenderPullInputBlock pull)
{
	AudioComponentDescription d = { kAudioUnitType_Effect, 'gain', 'Drlg', 0, 0 };
	[AUAudioUnit registerSubclass:[GainUnit class] asComponentDescription:d name:@"Darling: Test Gain" version:7];

	AudioComponent component = AudioComponentFindNext(NULL, &d);
	CHECK(component != NULL);

	NSError *error = nil;
	AUAudioUnit *unit = [[[AUAudioUnit alloc] initWithComponentDescription:d options:0 error:&error] autorelease];
	CHECK([unit isKindOfClass:[GainUnit class]] && error == nil);
	CHECK([unit.audioUnitName isEqualToString:@"Test Gain"] && [unit.manufacturerName isEqualToString:@"Darling"]);
	CHECK(unit.componentVersion == 7);

	__block AUAudioUnit *async = nil;
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	[AUAudioUnit instantiateWithComponentDescription:d options:0 completionHandler:^(AUAudioUnit *u, NSError *e) {
		async = [u retain];
		dispatch_semaphore_signal(done);
	}];
	CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
	CHECK([async isKindOfClass:[GainUnit class]]);
	[async release];
	dispatch_release(done);

	AUAudioUnitBus *in = unit.inputBusses[0];
	CHECK(unit.inputBusses.count == 1 && in.ownerAudioUnit == unit && in.busType == AUAudioUnitBusTypeInput);
	CHECK(![unit.inputBusses setBusCount:2 error:&error] && error.code == kAudioUnitErr_PropertyNotWritable);
	AVAudioFormat *wide = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100 channels:4] autorelease];
	CHECK(![in setFormat:wide error:&error] && error.code == kAudioUnitErr_FormatNotSupported);

	float samples[N];
	AURenderBlock render = unit.renderBlock;
	CHECK(renderOnce(render, pull, 0, N, samples, NULL) == kAudioUnitErr_Uninitialized);
	unit.maximumFramesToRender = N;
	CHECK([unit allocateRenderResourcesAndReturnError:&error] && unit.renderResourcesAllocated);
	CHECK(![in setFormat:in.format error:&error] && error.code == kAudioUnitErr_Initialized);
	CHECK(renderOnce(render, pull, 0, N + 1, samples, NULL) == kAudioUnitErr_TooManyFramesToProcess);

	__block int before = 0, after = 0;
	NSInteger token = [unit tokenByAddingRenderObserver:^(AudioUnitRenderActionFlags flags, const AudioTimeStamp *ts, AUAudioFrameCount frames, NSInteger bus) {
		if (flags & kAudioUnitRenderAction_PreRender) before++;
		if (flags & kAudioUnitRenderAction_PostRender) after++;
	}];

	// One change at frame 8 of the second cycle and one now, scheduled out of order.
	unit.scheduleParameterBlock(N + 8, 0, 0, 3);
	unit.scheduleParameterBlock(AUEventSampleTimeImmediate, 0, 0, 2);
	CHECK(renderOnce(render, pull, 0, N, samples, NULL) == noErr);
	CHECK(samples[0] == 2 && samples[N - 1] == 2);
	CHECK(renderOnce(render, pull, N, N, samples, NULL) == noErr);
	CHECK(samples[7] == 2 && samples[8] == 3);
	CHECK(before == 2 && after == 2);
	[unit removeRenderObserver:token];
	CHECK(renderOnce(render, pull, 2 * N, N, samples, NULL) == noErr && before == 2);

	// More changes than the queue holds; the ones that fit are applied.
	for (int i = 0; i < 1000; i++)
		unit.scheduleParameterBlock(AUEventSampleTimeImmediate, 0, 0, i);
	CHECK(renderOnce(render, pull, 3 * N, N, samples, NULL) == noErr && samples[0] == 255);

	[unit deallocateRenderResources];
	CHECK(renderOnce(render, pull, 0, N, samples, NULL) == kAudioUnitErr_Uninitialized);
	CHECK(unit.scheduleMIDIEventBlock == nil);

	Canary *canary = [[Canary alloc] init];
	token = [unit tokenByAddingRenderObserver:^(AudioUnitRenderActionFlags flags, const AudioTimeStamp *ts, AUAudioFrameCount frames, NSInteger bus) {
		[canary description];
	}];
	[canary release];
	CHECK(!canaryDeallocated);
	[unit removeRenderObserver:token];
	CHECK(canaryDeallocated);

	// Also with render resources allocated, when no render is running.
	canaryDeallocated = NO;
	canary = [[Canary alloc] init];
	CHECK([unit allocateRenderResourcesAndReturnError:NULL]);
	token = [unit tokenByAddingRenderObserver:^(AudioUnitRenderActionFlags flags, const AudioTimeStamp *ts, AUAudioFrameCount frames, NSInteger bus) {
		[canary description];
	}];
	[canary release];
	[unit removeRenderObserver:token];
	CHECK(canaryDeallocated);
	[unit deallocateRenderResources];

	((GainUnit *) unit)->_rejectFormat = YES;
	CHECK(![unit allocateRenderResourcesAndReturnError:NULL] && !unit.renderResourcesAllocated);
	CHECK(renderOnce(render, pull, 0, N, samples, NULL) == kAudioUnitErr_Uninitialized);

	testBusses(d);
	testState(d);
}

static void testVersion2(AURenderPullInputBlock pull)
{
	NSError *error = nil;
	AudioComponentDescription output = { kAudioUnitType_Output, kAudioUnitSubType_GenericOutput, kAudioUnitManufacturer_Apple, 0, 0 };
	AUAudioUnit *unit = [[[AUAudioUnit alloc] initWithComponentDescription:output error:&error] autorelease];
	CHECK(unit != nil);
	CHECK(unit.inputBusses.count == 1 && unit.outputBusses.count == 1);
	CHECK(unit.outputBusses[0].format.channelCount == 2);
	CHECK([unit allocateRenderResourcesAndReturnError:&error]);

	float left[N], right[N];
	CHECK(renderOnce(unit.renderBlock, pull, 0, N, left, right) == noErr);
	CHECK(left[5] == 1 && right[N - 1] == 1);
	CHECK(renderOnce(unit.renderBlock, nil, N, N, left, right) == kAudioUnitErr_NoConnection);
	[unit deallocateRenderResources];

	AudioComponentDescription dynamics = { kAudioUnitType_Effect, kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple, 0, 0 };
	unit = [[[AUAudioUnit alloc] initWithComponentDescription:dynamics error:&error] autorelease];
	CHECK(unit.parameterTree.allParameters.count == 7);
	AUParameter *threshold = [unit.parameterTree parameterWithAddress:kDynamicsProcessorParam_Threshold];
	CHECK(threshold.value == -15 && threshold.minValue == -100 && threshold.maxValue == 20);
	threshold.value = -20;
	NSDictionary *state = unit.fullState;
	CHECK(state != nil);
	threshold.value = 0;
	unit.fullState = state;
	CHECK(threshold.value == -20);
	CHECK([unit.parameterTree parameterWithID:kDynamicsProcessorParam_Threshold scope:kAudioUnitScope_Global element:0] == threshold);
	CHECK(unit.scheduleMIDIEventBlock == nil);

	CHECK([unit isKindOfClass:[AUAudioUnitV2Bridge class]]);
	AudioUnit v2 = ((AUAudioUnitV2Bridge *) unit).audioUnit;
	AudioUnitParameterValue value = 0;
	CHECK([unit allocateRenderResourcesAndReturnError:&error]);
	unit.scheduleParameterBlock(AUEventSampleTimeImmediate, N / 2, kDynamicsProcessorParam_Threshold, -30);
	CHECK(renderOnce(unit.renderBlock, pull, 0, N, left, right) == noErr);
	CHECK(AudioUnitGetParameter(v2, kDynamicsProcessorParam_Threshold, kAudioUnitScope_Global, 0, &value) == noErr && value == -30);
	// The scheduled change did not go through the parameter.
	CHECK([unit.parameterTree parameterWithAddress:kDynamicsProcessorParam_Threshold].value == -30);

	BridgeUnit *bridge = [[[BridgeUnit alloc] initWithComponentDescription:dynamics options:0 error:&error] autorelease];
	CHECK([bridge isMemberOfClass:[BridgeUnit class]] && bridge.audioUnit != NULL);
	CHECK(bridge.parameterTree.allParameters.count == 7);

	bridge->_rejectFormat = YES;
	CHECK(![bridge allocateRenderResourcesAndReturnError:&error] && !bridge.renderResourcesAllocated);
	[bridge deallocateRenderResources];
	AVAudioFormat *format = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:2] autorelease];
	CHECK([bridge.inputBusses[0] setFormat:format error:&error]);
	CHECK([bridge.outputBusses[0] setFormat:format error:&error]);
	bridge->_rejectFormat = NO;
	CHECK([bridge allocateRenderResourcesAndReturnError:&error]);
	CHECK(renderOnce(bridge.renderBlock, pull, 0, N, left, right) == noErr);
	[bridge deallocateRenderResources];
}

// A format the bridge refuses does not reach the audio unit.
static void testRefusedFormat(void)
{
	AudioComponentDescription d = { kAudioUnitType_Effect, kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple, 0, 0 };
	BridgeUnit *bridge = [[[BridgeUnit alloc] initWithComponentDescription:d options:0 error:NULL] autorelease];
	AudioStreamBasicDescription before = { 0 }, after = { 0 };
	UInt32 size = sizeof(before);
	AVAudioFormat *format = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:22050 channels:2] autorelease];

	CHECK(AudioUnitGetProperty(bridge.audioUnit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &before, &size) == noErr);
	bridge->_refuseChanges = YES;
	CHECK(![bridge.inputBusses[0] setFormat:format error:NULL]);
	CHECK(AudioUnitGetProperty(bridge.audioUnit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &after, &size) == noErr);
	CHECK(before.mSampleRate != 22050 && after.mSampleRate == before.mSampleRate);
}

// A registered subclass's placeholder neither hides a real component nor is opened by the bridge.
static void testPlaceholders(void)
{
	AudioComponentDescription d = { kAudioUnitType_Effect, kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple, 0, 0 };
	[AUAudioUnit registerSubclass:[BridgeUnit class] asComponentDescription:d name:@"Darling: Test Bridge" version:0xffffffff];

	AudioComponentInstance instance = NULL;
	CHECK(AudioComponentInstanceNew(AudioComponentFindNext(NULL, &d), &instance) == noErr);
	AudioComponentInstanceDispose(instance);

	AUAudioUnit *unit = [[[AUAudioUnit alloc] initWithComponentDescription:d options:0 error:NULL] autorelease];
	CHECK([unit isMemberOfClass:[BridgeUnit class]] && ((BridgeUnit *) unit).audioUnit != NULL);

	AudioComponentDescription alone = { kAudioUnitType_Effect, 'alon', 'Drlg', 0, 0 };
	[AUAudioUnit registerSubclass:[GainUnit class] asComponentDescription:alone name:@"Darling: Alone" version:1];
	NSError *error = nil;
	AUAudioUnit *none = [[[AUAudioUnitV2Bridge alloc] initWithComponentDescription:alone options:0 error:&error] autorelease];
	CHECK(none == nil && error.code == -3000);
}

// A host may keep a bus or an array longer than the unit.
static void testKeptBus(void)
{
	AudioComponentDescription d = { kAudioUnitType_Effect, kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple, 0, 0 };
	AUAudioUnitBusArray *busses = nil;
	AUAudioUnitBus *bus = nil;

	@autoreleasepool {
		AUAudioUnit *unit = [[AUAudioUnit alloc] initWithComponentDescription:d options:0 error:NULL];
		busses = [unit.inputBusses retain];
		bus = [busses[0] retain];
		CHECK(bus.ownerAudioUnit == unit);
		[unit release];
	}
	CHECK(busses.ownerAudioUnit == nil && bus.ownerAudioUnit == nil);
	AVAudioFormat *format = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:22050 channels:2] autorelease];
	CHECK([bus setFormat:format error:NULL] && bus.format.sampleRate == 22050);
	[busses release];
	[bus release];
}

static AUAudioUnit *instantiate(AudioComponentDescription d)
{
	__block AUAudioUnit *unit = nil;
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	[AUAudioUnit instantiateWithComponentDescription:d options:0 completionHandler:^(AUAudioUnit *u, NSError *e) {
		unit = [u retain];
		dispatch_semaphore_signal(done);
	}];
	CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
	dispatch_release(done);
	return [unit autorelease];
}

// A wildcard description becomes that of the component found.
static void testWildcard(void)
{
	AudioComponentDescription output = { kAudioUnitType_Output, kAudioUnitSubType_GenericOutput, 0, 0, 0 };
	AUAudioUnit *units[] = { [[[AUAudioUnit alloc] initWithComponentDescription:output options:0 error:NULL] autorelease], instantiate(output) };
	for (int i = 0; i < 2; i++)
		CHECK(units[i].componentDescription.componentManufacturer == kAudioUnitManufacturer_Apple);

	AudioComponentDescription d = { kAudioUnitType_MusicDevice, 'wild', 'Drlg', 0, 0 };
	[AUAudioUnit registerSubclass:[GainUnit class] asComponentDescription:d name:@"Darling: Wild" version:1];
	d.componentType = 0;
	AUAudioUnit *instruments[] = { [[[AUAudioUnit alloc] initWithComponentDescription:d options:0 error:NULL] autorelease], instantiate(d) };
	for (int i = 0; i < 2; i++) {
		CHECK(instruments[i].componentDescription.componentType == kAudioUnitType_MusicDevice);
		CHECK(instruments[i].musicDeviceOrEffect);
		CHECK([instruments[i].fullState[@"type"] unsignedIntValue] == kAudioUnitType_MusicDevice);
	}
}

// A state with a value of the wrong type is refused.
static void testMalformedState(void)
{
	AudioComponentDescription d = { kAudioUnitType_Effect, kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple, 0, 0 };
	AUAudioUnit *unit = [[[AUAudioUnit alloc] initWithComponentDescription:d options:0 error:NULL] autorelease];
	AudioUnit v2 = ((AUAudioUnitV2Bridge *) unit).audioUnit;
	AUParameter *threshold = [unit.parameterTree parameterWithAddress:kDynamicsProcessorParam_Threshold];
	threshold.value = -20;
	NSDictionary *state = unit.fullState;
	threshold.value = -30;

	NSDictionary *wrong = @{ @"version": @"wrong", @"type": @"wrong", @"subtype": @"wrong", @"manufacturer": @"wrong",
		@"data": @"wrong", @"name": @1, @"render-quality": @"wrong", @"cpu-load": @"wrong", @"element-name": @{ @"0": @{ @"0": @1 } } };
	for (NSString *key in wrong) {
		NSMutableDictionary *bad = [[state mutableCopy] autorelease];
		bad[key] = wrong[key];
		CFPropertyListRef plist = (CFPropertyListRef) bad;
		CHECK(AudioUnitSetProperty(v2, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &plist, sizeof(plist)) == kAudioUnitErr_InvalidPropertyValue);
		unit.fullState = bad;
		CHECK(threshold.value == -30);
	}
}

// A wildcard that finds a registered bridge subclass opens the registered component. Runs first, so that the
// subclass is the first registered effect.
static void testWildcardBridge(void)
{
	AudioComponentDescription d = { kAudioUnitType_Effect, kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple, 0, 0 };
	[AUAudioUnit registerSubclass:[BridgeUnit class] asComponentDescription:d name:@"Darling: Wildcard Bridge" version:1];

	AudioComponentDescription effect = { kAudioUnitType_Effect, 0, 0, 0, 0 }, opened = { 0 };
	AUAudioUnit *unit = [[[AUAudioUnit alloc] initWithComponentDescription:effect options:0 error:NULL] autorelease];
	CHECK([unit isMemberOfClass:[BridgeUnit class]]);
	CHECK(AudioComponentGetDescription(AudioComponentInstanceGetComponent(((BridgeUnit *) unit).audioUnit), &opened) == noErr);
	CHECK(opened.componentSubType == kAudioUnitSubType_DynamicsProcessor);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	alarm(60);
	@autoreleasepool {
		// Every input sample is 1.
		AURenderPullInputBlock pull = ^OSStatus(AudioUnitRenderActionFlags *flags, const AudioTimeStamp *ts,
			AUAudioFrameCount frames, NSInteger bus, AudioBufferList *data) {
			for (UInt32 b = 0; b < data->mNumberBuffers; b++)
				for (AUAudioFrameCount i = 0; i < frames; i++)
					((float *) data->mBuffers[b].mData)[i] = 1;
			return noErr;
		};

		testWildcardBridge();
		testSubclass(pull);
		testMIDI(pull);
		testLongName();
		testVersion2(pull);
		testRefusedFormat();
		testPlaceholders();
		testKeptBus();
		testWildcard();
		testMalformedState();
	}
	printf("%s\n", failures ? "FAILED" : "ALL PASSED");
	return failures != 0;
}
