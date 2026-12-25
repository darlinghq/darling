/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// AUAudioUnit around an instance of a version 2 audio unit: busses, formats,
// parameters, state and rendering all go to the unit.

#ifdef __OBJC2__

#import "AUAudioUnitInternal.h"
#import <AudioToolbox/MusicDevice.h>
#import <dlfcn.h>
#import <stdlib.h>
#import <string.h>

// The messages sent to AVAudioFormat, which lives in AVFAudio.
@interface NSObject (AUAudioUnitV2Format)
- (instancetype)initWithStreamDescription:(const AudioStreamBasicDescription *)description;
- (const AudioStreamBasicDescription *)streamDescription;
@end

// Owns the unit; render blocks and parameter hooks keep it alive.
@interface DarlingAUV2Context : NSObject {
@public
	AudioUnit unit;
	AURenderPullInputBlock pullInput; // set only while rendering
}
@end

@implementation DarlingAUV2Context
- (void)dealloc
{
	if (unit)
		AudioComponentInstanceDispose(unit);
	[super dealloc];
}
@end

// NO with an error in *outError when status is one.
static BOOL AUV2Check(NSError **outError, OSStatus status)
{
	if (status != noErr && outError)
		*outError = statusError(status);
	return status == noErr;
}

static OSStatus AUV2PullInput(void *refCon, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *timestamp, UInt32 bus, UInt32 frames, AudioBufferList *data)
{
	DarlingAUV2Context *context = refCon;

	if (!context->pullInput)
		return kAudioUnitErr_NoConnection;
	return context->pullInput(flags, timestamp, frames, bus, data);
}

static UInt32 AUV2GetUInt32(AudioUnit unit, AudioUnitPropertyID property, AudioUnitScope scope, UInt32 otherwise)
{
	UInt32 value = 0, size = sizeof(value);

	return AudioUnitGetProperty(unit, property, scope, 0, &value, &size) == noErr ? value : otherwise;
}

static NSTimeInterval AUV2GetSeconds(AudioUnit unit, AudioUnitPropertyID property)
{
	Float64 value = 0;
	UInt32 size = sizeof(value);

	return AudioUnitGetProperty(unit, property, kAudioUnitScope_Global, 0, &value, &size) == noErr ? value : 0;
}

static void AUV2SetUInt32(AudioUnit unit, AudioUnitPropertyID property, UInt32 value)
{
	AudioUnitSetProperty(unit, property, kAudioUnitScope_Global, 0, &value, sizeof(value));
}

@interface DarlingAUAudioUnitV2Bus : AUAudioUnitBus {
@public
	DarlingAUV2Context *context;
	AudioUnitScope scope;
}
@end

@implementation DarlingAUAudioUnitV2Bus

- (void)dealloc
{
	[context release];
	[super dealloc];
}

- (BOOL)setFormat:(AVAudioFormat *)format error:(NSError **)outError
{
	if (!format)
		return AUV2Check(outError, kAudioUnitErr_FormatNotSupported);

	// The bus's checks come first, so that a refused format does not reach the unit.
	OSStatus status = [self statusOfFormat: format];

	if (status != noErr)
		return AUV2Check(outError, status);
	status = AudioUnitSetProperty(context->unit, kAudioUnitProperty_StreamFormat, scope, [self index], [(id) format streamDescription], sizeof(AudioStreamBasicDescription));

	if (status != noErr)
		return AUV2Check(outError, status);
	[self storeFormat: format];
	return YES;
}

@end

// nil when the unit has no format there, or AVFAudio cannot be loaded.
static AVAudioFormat *AUV2CopyFormat(AudioUnit unit, AudioUnitScope scope, UInt32 element)
{
	AudioStreamBasicDescription description;
	UInt32 size = sizeof(description);

	if (AudioUnitGetProperty(unit, kAudioUnitProperty_StreamFormat, scope, element, &description, &size) != noErr)
		return nil;

	Class cls = NSClassFromString(@"AVAudioFormat");

	if (!cls) {
		dlopen("/System/Library/Frameworks/AVFAudio.framework/Versions/A/AVFAudio", RTLD_LAZY);
		cls = NSClassFromString(@"AVAudioFormat");
	}
	return (id) [(id) [cls alloc] initWithStreamDescription: &description];
}

// A tree of the unit's global parameters; the address of each is its parameter ID.
static AUParameterTree *AUV2ParameterTree(DarlingAUV2Context *context)
{
	UInt32 size = 0;

	if (AudioUnitGetPropertyInfo(context->unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &size, NULL) != noErr)
		size = 0;

	NSMutableData *list = [NSMutableData dataWithLength: size];
	NSMutableArray *parameters = [NSMutableArray array];
	AudioUnitParameterID *ids = [list mutableBytes];

	if (size && AudioUnitGetProperty(context->unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, ids, &size) != noErr)
		size = 0;

	for (UInt32 i = 0; i < size / sizeof(*ids); i++) {
		AudioUnitParameterInfo info;
		UInt32 infoSize = sizeof(info);

		memset(&info, 0, sizeof(info));
		if (AudioUnitGetProperty(context->unit, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, ids[i], &info, &infoSize) != noErr)
			continue;

		NSString *name = nil;

		if ((info.flags & kAudioUnitParameterFlag_HasCFNameString) && info.cfNameString)
			name = [[(NSString *) info.cfNameString copy] autorelease];
		else
			name = [[[NSString alloc] initWithBytes: info.name length: strnlen(info.name, sizeof(info.name)) encoding: NSUTF8StringEncoding] autorelease];
		if (info.flags & kAudioUnitParameterFlag_CFNameRelease && info.cfNameString)
			CFRelease(info.cfNameString);

		CFArrayRef strings = NULL;
		UInt32 stringsSize = sizeof(strings);

		if (info.unit == kAudioUnitParameterUnit_Indexed
				&& AudioUnitGetProperty(context->unit, kAudioUnitProperty_ParameterValueStrings, kAudioUnitScope_Global, ids[i], &strings, &stringsSize) != noErr)
			strings = NULL;

		AUParameter *parameter = [AUParameterTree createParameterWithIdentifier: [NSString stringWithFormat: @"%u", (unsigned) ids[i]]
			name: name ?: @"" address: ids[i] min: info.minValue max: info.maxValue unit: info.unit
			unitName: info.unit == kAudioUnitParameterUnit_CustomUnit ? (NSString *) info.unitName : nil
			flags: info.flags valueStrings: (NSArray *) strings dependentParameters: nil];
		AudioUnitParameterValue value = info.defaultValue;

		AudioUnitGetParameter(context->unit, ids[i], kAudioUnitScope_Global, 0, &value);
		// Before the hooks exist, so that nothing is written back.
		[parameter setValue: value];
		if (strings)
			CFRelease(strings);
		[parameters addObject: parameter];
	}

	AUParameterTree *tree = [AUParameterTree createTreeWithChildren: parameters];

	[tree markAsVersion2Tree];

	tree.implementorValueObserver = ^(AUParameter *parameter, AUValue value) {
		AudioUnitSetParameter(context->unit, (AudioUnitParameterID) parameter.address, kAudioUnitScope_Global, 0, value, 0);
	};
	tree.implementorValueProvider = ^AUValue(AUParameter *parameter) {
		AudioUnitParameterValue value = 0;

		AudioUnitGetParameter(context->unit, (AudioUnitParameterID) parameter.address, kAudioUnitScope_Global, 0, &value);
		return value;
	};
	return tree;
}

static void AUV2ApplyEvents(AudioUnit unit, const AURenderEvent *event, AUEventSampleTime start)
{
	for (; event; event = event->head.next) {
		UInt32 offset = event->head.eventSampleTime > start ? (UInt32) (event->head.eventSampleTime - start) : 0;

		if (event->head.eventType == AURenderEventMIDI) {
			// The unused data bytes are zero; version 2 units have no cables.
			MusicDeviceMIDIEvent(unit, event->MIDI.data[0], event->MIDI.data[1], event->MIDI.data[2], offset);
			continue;
		}
		if (event->head.eventType != AURenderEventParameter && event->head.eventType != AURenderEventParameterRamp)
			continue;

		const AUParameterEvent *change = &event->parameter;
		AudioUnitParameterID parameter = (AudioUnitParameterID) change->parameterAddress;

		// GUESS: a ramp jumps to its target; AudioUnitScheduleParameters ramps never take effect in the units here.
		AudioUnitSetParameter(unit, parameter, kAudioUnitScope_Global, 0, change->value, offset);
	}
}

// Not forwarded to the unit: musicalContextBlock, transportStateBlock, contextName and a bus's shouldAllocateBuffer
// and contextPresentationLatency are only stored.
@implementation AUAudioUnitV2Bridge {
	DarlingAUV2Context *_context;
	AUAudioUnitBusArray *_inputs;
	AUAudioUnitBusArray *_outputs;
}

- (AUAudioUnitBusArray *)newBussesOfType:(AUAudioUnitBusType)type scope:(AudioUnitScope)scope
{
	UInt32 count = AUV2GetUInt32(_context->unit, kAudioUnitProperty_ElementCount, scope, 0);
	NSMutableArray *busses = [NSMutableArray array];

	for (UInt32 i = 0; i < count; i++) {
		AVAudioFormat *format = AUV2CopyFormat(_context->unit, scope, i);
		DarlingAUAudioUnitV2Bus *bus = [[DarlingAUAudioUnitV2Bus alloc] initWithFormat: format error: NULL];

		bus->context = [_context retain];
		bus->scope = scope;
		[(id) format release];
		[busses addObject: bus];
		[bus release];
	}
	return [[AUAudioUnitBusArray alloc] initWithAudioUnit: self busType: type busses: busses];
}

- (instancetype)initWithComponentDescription:(AudioComponentDescription)description options:(AudioComponentInstantiationOptions)options error:(NSError **)outError
{
	self = [super initWithComponentDescription: description options: options error: outError];
	if (!self)
		return nil;

	AudioUnit unit = NULL;
	// -3000 is invalidComponentID.
	OSStatus status = [super component] ? AudioComponentInstanceNew([super component], &unit) : -3000;

	if (status != noErr) {
		AUV2Check(outError, status);
		[self release];
		return nil;
	}
	_context = [[DarlingAUV2Context alloc] init];
	_context->unit = unit;
	[super setMaximumFramesToRender: AUV2GetUInt32(unit, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, [super maximumFramesToRender])];
	_inputs = [self newBussesOfType: AUAudioUnitBusTypeInput scope: kAudioUnitScope_Input];
	_outputs = [self newBussesOfType: AUAudioUnitBusTypeOutput scope: kAudioUnitScope_Output];
	[self setParameterTree: AUV2ParameterTree(_context)];
	return self;
}

- (void)dealloc
{
	[_inputs release];
	[_outputs release];
	[_context release];
	[super dealloc];
}

- (AudioUnit)audioUnit
{
	return _context->unit;
}

- (AUAudioUnitBusArray *)inputBusses
{
	return _inputs;
}

- (AUAudioUnitBusArray *)outputBusses
{
	return _outputs;
}

- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)outError
{
	if (![self renderResourcesAllocated]) {
		AURenderCallbackStruct callback = { AUV2PullInput, _context };
		OSStatus status = noErr;

		AUV2SetUInt32(_context->unit, kAudioUnitProperty_MaximumFramesPerSlice, [self maximumFramesToRender]);
		for (UInt32 i = 0; status == noErr && i < [_inputs count]; i++)
			status = AudioUnitSetProperty(_context->unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, i, &callback, sizeof(callback));
		if (status == noErr)
			status = AudioUnitInitialize(_context->unit);
		if (status != noErr)
			return AUV2Check(outError, status);
	}
	return [super allocateRenderResourcesAndReturnError: outError];
}

- (void)deallocateRenderResources
{
	BOOL allocated = [self renderResourcesAllocated];

	[super deallocateRenderResources];
	if (allocated)
		AudioUnitUninitialize(_context->unit);
}

// A subclass rejects a format after super's allocate, which initialized the unit.
- (void)setRenderResourcesAllocated:(BOOL)flag
{
	BOOL allocated = [self renderResourcesAllocated];

	[super setRenderResourcesAllocated: flag];
	if (allocated && !flag)
		AudioUnitUninitialize(_context->unit);
}

- (void)reset
{
	[super reset];
	AudioUnitReset(_context->unit, kAudioUnitScope_Global, 0);
}

- (AUInternalRenderBlock)internalRenderBlock
{
	DarlingAUV2Context *context = _context;
	AUInternalRenderBlock block = ^OSStatus(AudioUnitRenderActionFlags *flags, const AudioTimeStamp *timestamp, AUAudioFrameCount frames, NSInteger bus, AudioBufferList *data, const AURenderEvent *events, AURenderPullInputBlock pullInput) {
		AUV2ApplyEvents(context->unit, events, (AUEventSampleTime) timestamp->mSampleTime);
		context->pullInput = pullInput;
		OSStatus status = AudioUnitRender(context->unit, flags, timestamp, (UInt32) bus, frames, data);
		context->pullInput = nil;
		return status;
	};

	return [[block copy] autorelease];
}

- (NSTimeInterval)latency
{
	return AUV2GetSeconds(_context->unit, kAudioUnitProperty_Latency);
}

- (NSTimeInterval)tailTime
{
	return AUV2GetSeconds(_context->unit, kAudioUnitProperty_TailTime);
}

- (void)setMaximumFramesToRender:(AUAudioFrameCount)frames
{
	if ([self renderResourcesAllocated])
		return;
	AUV2SetUInt32(_context->unit, kAudioUnitProperty_MaximumFramesPerSlice, frames);
	[super setMaximumFramesToRender: frames];
}

- (BOOL)shouldBypassEffect
{
	return AUV2GetUInt32(_context->unit, kAudioUnitProperty_BypassEffect, kAudioUnitScope_Global, 0) != 0;
}

- (void)setShouldBypassEffect:(BOOL)bypass
{
	AUV2SetUInt32(_context->unit, kAudioUnitProperty_BypassEffect, bypass);
}

- (NSInteger)renderQuality
{
	return AUV2GetUInt32(_context->unit, kAudioUnitProperty_RenderQuality, kAudioUnitScope_Global, (UInt32) [super renderQuality]);
}

- (void)setRenderQuality:(NSInteger)quality
{
	[super setRenderQuality: quality];
	AUV2SetUInt32(_context->unit, kAudioUnitProperty_RenderQuality, (UInt32) quality);
}

- (void)setRenderingOffline:(BOOL)offline
{
	[super setRenderingOffline: offline];
	AUV2SetUInt32(_context->unit, kAudioUnitProperty_OfflineRender, offline);
}

- (NSArray *)channelCapabilities
{
	UInt32 size = 0;

	if (AudioUnitGetPropertyInfo(_context->unit, kAudioUnitProperty_SupportedNumChannels, kAudioUnitScope_Global, 0, &size, NULL) != noErr || !size)
		return nil;

	NSMutableData *data = [NSMutableData dataWithLength: size];
	const AUChannelInfo *info = [data bytes];

	if (AudioUnitGetProperty(_context->unit, kAudioUnitProperty_SupportedNumChannels, kAudioUnitScope_Global, 0, [data mutableBytes], &size) != noErr)
		return nil;

	NSMutableArray *capabilities = [NSMutableArray array];

	for (UInt32 i = 0; i < size / sizeof(*info); i++) {
		[capabilities addObject: [NSNumber numberWithShort: info[i].inChannels]];
		[capabilities addObject: [NSNumber numberWithShort: info[i].outChannels]];
	}
	return capabilities;
}

// Reads every parameter again after the unit changed them itself.
- (void)refreshParameterValues
{
	[self willChangeValueForKey: @"allParameterValues"];
	for (AUParameter *parameter in [[self parameterTree] allParameters]) {
		AudioUnitParameterValue value = 0;

		if (AudioUnitGetParameter(_context->unit, (AudioUnitParameterID) parameter.address, kAudioUnitScope_Global, 0, &value) == noErr)
			parameter.value = value;
	}
	[self didChangeValueForKey: @"allParameterValues"];
}

- (NSDictionary *)fullState
{
	CFPropertyListRef state = NULL;
	UInt32 size = sizeof(state);

	if (AudioUnitGetProperty(_context->unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &state, &size) != noErr)
		return nil;
	return [(NSDictionary *) state autorelease];
}

- (void)setFullState:(NSDictionary *)fullState
{
	CFPropertyListRef state = (CFPropertyListRef) fullState;

	if (state && AudioUnitSetProperty(_context->unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &state, sizeof(state)) == noErr)
		[self refreshParameterValues];
}

- (NSArray *)factoryPresets
{
	CFArrayRef list = NULL;
	UInt32 size = sizeof(list);

	if (AudioUnitGetProperty(_context->unit, kAudioUnitProperty_FactoryPresets, kAudioUnitScope_Global, 0, &list, &size) != noErr || !list)
		return nil;

	NSMutableArray *presets = [NSMutableArray array];

	for (CFIndex i = 0; i < CFArrayGetCount(list); i++) {
		const AUPreset *entry = CFArrayGetValueAtIndex(list, i);
		AUAudioUnitPreset *preset = [[AUAudioUnitPreset alloc] init];

		preset.number = entry->presetNumber;
		preset.name = (NSString *) entry->presetName;
		[presets addObject: preset];
		[preset release];
	}
	CFRelease(list);
	return presets;
}

- (AUAudioUnitPreset *)currentPreset
{
	AUPreset current = { 0, NULL };
	UInt32 size = sizeof(current);

	if (AudioUnitGetProperty(_context->unit, kAudioUnitProperty_PresentPreset, kAudioUnitScope_Global, 0, &current, &size) != noErr)
		return nil;

	AUAudioUnitPreset *preset = [[[AUAudioUnitPreset alloc] init] autorelease];

	preset.number = current.presetNumber;
	preset.name = (NSString *) current.presetName;
	if (current.presetName)
		CFRelease(current.presetName);
	return preset;
}

- (void)setCurrentPreset:(AUAudioUnitPreset *)preset
{
	AUPreset current = { (SInt32) preset.number, (CFStringRef) preset.name };

	if (preset && AudioUnitSetProperty(_context->unit, kAudioUnitProperty_PresentPreset, kAudioUnitScope_Global, 0, &current, sizeof(current)) == noErr)
		[self refreshParameterValues];
}

@end

#endif // __OBJC2__
