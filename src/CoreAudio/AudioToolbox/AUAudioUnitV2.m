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
	if ([[self ownerAudioUnit] renderResourcesAllocated])
		return AUV2Check(outError, kAudioUnitErr_Initialized);

	OSStatus status = AudioUnitSetProperty(context->unit, kAudioUnitProperty_StreamFormat, scope, [self index], [(id) format streamDescription], sizeof(AudioStreamBasicDescription));

	if (status != noErr)
		return AUV2Check(outError, status);
	return [super setFormat: format error: outError];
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

@end

#endif // __OBJC2__
