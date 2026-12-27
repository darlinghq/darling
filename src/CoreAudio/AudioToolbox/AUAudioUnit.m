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

#import "AUAudioUnitInternal.h"
#import "AudioComponentPlaceholder.h"
#import <objc/objc-internal.h>
#import <stdatomic.h>
#import <stddef.h>
#import <string.h>

// Like the header, 64-bit (modern runtime) only. Manual reference counting, as the rest of the framework.
#ifdef __OBJC2__

// Busses and render resources follow the documented subclassing contract: a subclass supplies its busses, overrides
// internalRenderBlock, and calls super from allocateRenderResourcesAndReturnError: and deallocateRenderResources.
// The render block the host uses checks that resources are allocated and the frame count fits, then calls the
// internal render block. Registered subclasses are found by instantiateWithComponentDescription: in this process.

@interface AUAudioUnitRegistration : NSObject
@property (nonatomic) Class cls;
@property (nonatomic) AudioComponentDescription componentDescription;
@property (nonatomic, copy) NSString *name;
@property (nonatomic) UInt32 version;
@property (nonatomic) AudioComponent component;
@end

@implementation AUAudioUnitRegistration

- (void)dealloc
{
	[_name release];
	[super dealloc];
}

@end

static NSMutableArray<AUAudioUnitRegistration *> *registrations(void)
{
	static NSMutableArray *list;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		list = [NSMutableArray new];
	});
	return list;
}

// A zero field of the wanted description matches anything, as for AudioComponentFindNext.
static BOOL descriptionMatches(AudioComponentDescription wanted, AudioComponentDescription have)
{
	return (!wanted.componentType || wanted.componentType == have.componentType)
		&& (!wanted.componentSubType || wanted.componentSubType == have.componentSubType)
		&& (!wanted.componentManufacturer || wanted.componentManufacturer == have.componentManufacturer);
}

static AUAudioUnitRegistration *findRegistration(AudioComponentDescription description)
{
	@synchronized (registrations()) {
		for (AUAudioUnitRegistration *entry in registrations()) {
			if (descriptionMatches(description, entry.componentDescription))
				return entry;
		}
	}
	return nil;
}

// The one message sent to an AVAudioFormat here; AVFAudio links this framework.
@interface NSObject (AUAudioUnitFormat)
- (uint32_t)channelCount;
@end

NSError *statusError(OSStatus status)
{
	return [NSError errorWithDomain: NSOSStatusErrorDomain code: status userInfo: nil];
}

// Scheduled events wait in a fixed queue without locks or allocation, as the render thread uses it.
#define EVENT_SLOTS 256
#define OBSERVER_SLOTS 32

enum { EventFree, EventWriting, EventReady, EventTaken };

typedef struct {
	atomic_int state;
	uint64_t order;
	AURenderEvent event;
} AUEventSlot;

typedef struct {
	AUEventSlot slots[EVENT_SLOTS];
	atomic_uint_fast64_t order;
} AUEventQueue;

// A place for the caller to fill and then mark EventReady, or NULL.
static AUEventSlot *claimSlot(AUEventQueue *queue)
{
	for (int i = 0; i < EVENT_SLOTS; i++) {
		AUEventSlot *slot = &queue->slots[i];
		int expected = EventFree;

		if (!atomic_compare_exchange_strong(&slot->state, &expected, EventWriting))
			continue;
		slot->order = atomic_fetch_add(&queue->order, 1);
		return slot;
	}
	// GUESS: an event that does not fit the queue is dropped; the render thread may be the caller.
	return NULL;
}

static void scheduleParameter(AUEventQueue *queue, AUEventSampleTime time, AUAudioFrameCount ramp, AUParameterAddress address, AUValue value)
{
	AUEventSlot *slot = claimSlot(queue);
	if (!slot)
		return;
	slot->event.parameter = (AUParameterEvent) {
		.eventSampleTime = time,
		.eventType = ramp ? AURenderEventParameterRamp : AURenderEventParameter,
		.rampDurationSampleFrames = ramp,
		.parameterAddress = address,
		.value = value,
	};
	atomic_store(&slot->state, EventReady);
}

// 0 for a data byte and for system exclusive.
static NSInteger midiMessageLength(uint8_t status)
{
	if (status < 0x80 || status == 0xf0 || status == 0xf7)
		return 0;
	if (status < 0xf0)
		return (status & 0xe0) == 0xc0 ? 2 : 3;
	if (status == 0xf2)
		return 3;
	return status == 0xf1 || status == 0xf3 ? 2 : 1;
}

// One event for each message; stops at what is no complete message.
// GUESS: system exclusive does not fit the three data bytes of an event and is dropped.
static void scheduleMIDI(AUEventQueue *queue, AUEventSampleTime time, uint8_t cable, NSInteger length, const uint8_t *bytes)
{
	NSInteger count;

	for (NSInteger offset = 0; offset < length; offset += count) {
		count = midiMessageLength(bytes[offset]);
		if (!count || count > length - offset)
			return;
		for (NSInteger i = 1; i < count; i++) {
			if (bytes[offset + i] & 0x80)
				return;
		}

		AUEventSlot *slot = claimSlot(queue);
		if (!slot)
			return;
		slot->event.MIDI = (AUMIDIEvent) {
			.eventSampleTime = time,
			.eventType = AURenderEventMIDI,
			.length = count,
			.cable = cable,
		};
		memcpy(slot->event.MIDI.data, bytes + offset, count);
		atomic_store(&slot->state, EventReady);
	}
}

static AUEventSlot *slotOfEvent(AURenderEvent *event)
{
	return (AUEventSlot *) ((char *) event - offsetof(AUEventSlot, event));
}

// Links the events due before the end of this render cycle, ordered by time, then by scheduling order.
static const AURenderEvent *takeEvents(AUEventQueue *queue, AUEventSampleTime start, AUAudioFrameCount frames)
{
	AURenderEvent *head = NULL;

	for (int i = 0; i < EVENT_SLOTS; i++) {
		AUEventSlot *slot = &queue->slots[i];
		int expected = EventReady;

		if (!atomic_compare_exchange_strong(&slot->state, &expected, EventTaken))
			continue;

		AUEventSampleTime time = slot->event.head.eventSampleTime;

		// The 2^32 values from AUEventSampleTimeImmediate on are offsets into this cycle.
		if (time < 0 && time >= AUEventSampleTimeImmediate)
			slot->event.head.eventSampleTime = time = start + (time - AUEventSampleTimeImmediate);
		if (time >= start + (AUEventSampleTime) frames) {
			atomic_store(&slot->state, EventReady);
			continue;
		}

		AURenderEvent **link = &head;

		while (*link && ((*link)->head.eventSampleTime < time
				|| ((*link)->head.eventSampleTime == time && slotOfEvent(*link)->order < slot->order)))
			link = &(*link)->head.next;
		slot->event.head.next = *link;
		*link = &slot->event;
	}
	return head;
}

static void releaseEvents(AUEventQueue *queue, int from)
{
	for (int i = 0; i < EVENT_SLOTS; i++) {
		int expected = from;
		atomic_compare_exchange_strong(&queue->slots[i].state, &expected, EventFree);
	}
}

static void notifyObservers(_Atomic(void *) *observers, AudioUnitRenderActionFlags flags, const AudioTimeStamp *timestamp,
	AUAudioFrameCount frames, NSInteger bus)
{
	for (int i = 0; i < OBSERVER_SLOTS; i++) {
		AURenderObserver observer = (AURenderObserver) atomic_load(&observers[i]);
		if (observer)
			observer(flags, timestamp, frames, bus);
	}
}

@implementation AUAudioUnit {
	AudioComponentDescription _description;
	NSString *_name;
	UInt32 _version;
	BOOL _allocated;
	AUAudioUnitBusArray *_emptyInputs, *_emptyOutputs;
	AUEventQueue _events;
	_Atomic(void *) _observers[OBSERVER_SLOTS];
	NSInteger _observerTokens[OBSERVER_SLOTS];
	NSInteger _lastToken;
	// A render may still be calling a removed observer; such a one is kept until no render runs at a later removal,
	// or until the render resources go.
	NSMutableArray *_removedObservers;
	atomic_int _rendering; // renders that may be calling observers
}

@synthesize fullState = _fullState;

- (instancetype)initWithComponentDescription:(AudioComponentDescription)componentDescription options:(AudioComponentInstantiationOptions)options error:(NSError **)outError
{
	AUAudioUnitRegistration *entry = findRegistration(componentDescription);
	// AUAudioUnit itself stands for whatever implements the component.
	if ([self class] == [AUAudioUnit class]) {
		if (entry && entry.cls != [self class]) {
			[self release];
			return [[entry.cls alloc] initWithComponentDescription: entry.componentDescription options: options error: outError];
		}
		if (!entry && ATFindRealComponent(&componentDescription)) {
			[self release];
			return (id) [[AUAudioUnitV2Bridge alloc] initWithComponentDescription: componentDescription options: options error: outError];
		}
	}
	if (!(self = [super init]))
		return nil;
	_description = componentDescription;
	_maximumFramesToRender = 512;
	_renderQuality = 127; // GUESS: kRenderQuality_Max
	_removedObservers = [NSMutableArray new];
	// The bridge opens a real component; any other registered subclass has its placeholder.
	BOOL bridge = [self isKindOfClass: [AUAudioUnitV2Bridge class]];
	_component = entry && !bridge ? entry.component : ATFindRealComponent(&_description);
	// A zero field stands for what was found.
	AudioComponentDescription found;
	if (_component && AudioComponentGetDescription(_component, &found) == noErr) {
		if (!_description.componentType)
			_description.componentType = found.componentType;
		if (!_description.componentSubType)
			_description.componentSubType = found.componentSubType;
		if (!_description.componentManufacturer)
			_description.componentManufacturer = found.componentManufacturer;
	}
	if (entry && (!bridge || entry.cls == [self class])) {
		_name = [entry.name copy];
		_version = entry.version;
	} else if (_component) {
		CFStringRef componentName = NULL;
		if (AudioComponentCopyName(_component, &componentName) == noErr)
			_name = (NSString *) componentName;
		AudioComponentGetVersion(_component, &_version);
	}
	return self;
}

- (instancetype)initWithComponentDescription:(AudioComponentDescription)componentDescription error:(NSError **)outError
{
	return [self initWithComponentDescription: componentDescription options: 0 error: outError];
}

+ (void)registerSubclass:(Class)cls asComponentDescription:(AudioComponentDescription)componentDescription name:(NSString *)name version:(UInt32)version
{
	AUAudioUnitRegistration *entry = [AUAudioUnitRegistration new];
	entry.cls = cls;
	entry.componentDescription = componentDescription;
	entry.name = name;
	entry.version = version;
	// Makes AudioComponentFindNext find the unit. AudioComponentInstanceNew does not work on such a component.
	entry.component = ATRegisterPlaceholderComponent(&componentDescription, (CFStringRef) name, version);
	if (!entry.component)
		NSLog(@"AUAudioUnit: could not register a component for %@", cls);
	@synchronized (registrations()) {
		[registrations() addObject: entry];
	}
	[entry release];
}

+ (void)instantiateWithComponentDescription:(AudioComponentDescription)componentDescription options:(AudioComponentInstantiationOptions)options completionHandler:(void (^)(AUAudioUnit *, NSError *))completionHandler
{
	AUAudioUnitRegistration *entry = findRegistration(componentDescription);
	AUAudioUnit *unit = nil;
	NSError *error = nil;
	if (entry)
		unit = [[entry.cls alloc] initWithComponentDescription: entry.componentDescription options: options error: &error];
	else if (ATFindRealComponent(&componentDescription))
		unit = [[AUAudioUnitV2Bridge alloc] initWithComponentDescription: componentDescription options: options error: &error];
	else
		error = statusError(kAudioUnitErr_FailedInitialization);
	if (!unit && !error)
		error = statusError(kAudioUnitErr_FailedInitialization);
	// The block retains the unit and the error until the handler has run.
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
		completionHandler(unit, error);
	});
	[unit release];
}

- (void)dealloc
{
	[_name release];
	[_emptyInputs release];
	[_emptyOutputs release];
	[_parameterTree release];
	[_channelCapabilities release];
	[_fullState release];
	[_currentPreset release];
	[_contextName release];
	[_musicalContextBlock release];
	[_transportStateBlock release];
	for (int i = 0; i < OBSERVER_SLOTS; i++)
		[(id) atomic_load(&_observers[i]) release];
	[_removedObservers release];
	[super dealloc];
}

- (AudioComponentDescription)componentDescription
{
	return _description;
}

- (NSString *)componentName
{
	return _name;
}

// The registered name is "Manufacturer: Audio unit".
- (NSString *)audioUnitName
{
	NSRange colon = [_name rangeOfString: @":"];
	if (colon.location == NSNotFound)
		return _name;
	return [[_name substringFromIndex: NSMaxRange(colon)] stringByTrimmingCharactersInSet: [NSCharacterSet whitespaceCharacterSet]];
}

- (NSString *)manufacturerName
{
	NSRange colon = [_name rangeOfString: @":"];
	if (colon.location == NSNotFound)
		return nil;
	return [_name substringToIndex: colon.location];
}

- (UInt32)componentVersion
{
	return _version;
}

- (AUAudioUnitBusArray *)inputBusses
{
	if (!_emptyInputs)
		_emptyInputs = [[AUAudioUnitBusArray alloc] initWithAudioUnit: self busType: AUAudioUnitBusTypeInput];
	return _emptyInputs;
}

- (AUAudioUnitBusArray *)outputBusses
{
	if (!_emptyOutputs)
		_emptyOutputs = [[AUAudioUnitBusArray alloc] initWithAudioUnit: self busType: AUAudioUnitBusTypeOutput];
	return _emptyOutputs;
}

- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)outError
{
	_allocated = YES;
	return YES;
}

- (void)deallocateRenderResources
{
	_allocated = NO;
	releaseEvents(&_events, EventReady);
	@synchronized (self) {
		[_removedObservers removeAllObjects];
	}
}

- (void)reset
{
	releaseEvents(&_events, EventReady);
}

- (BOOL)renderResourcesAllocated
{
	return _allocated;
}

- (BOOL)shouldChangeToFormat:(AVAudioFormat *)format forBus:(AUAudioUnitBus *)bus
{
	return YES;
}

- (void)setRenderResourcesAllocated:(BOOL)flag
{
	_allocated = flag;
}

// The state is what was last set, with the unit's identity and parameter values on top.
- (NSDictionary *)fullState
{
	NSMutableData *data = [NSMutableData data];
	for (AUParameter *parameter in self.parameterTree.allParameters) {
		uint64_t address = parameter.address;
		AUValue value = parameter.value;
		[data appendBytes: &address length: sizeof(address)];
		[data appendBytes: &value length: sizeof(value)];
	}
	NSMutableDictionary *state = [NSMutableDictionary dictionaryWithDictionary: _fullState];
	// GUESS: "data" holds address and value pairs; its real layout is private.
	[state addEntriesFromDictionary: @{
		@"type": @(_description.componentType),
		@"subtype": @(_description.componentSubType),
		@"manufacturer": @(_description.componentManufacturer),
		@"version": @(self.componentVersion),
		@"name": self.currentPreset.name ?: @"",
		@"data": data,
	}];
	return state;
}

- (void)setFullState:(NSDictionary *)fullState
{
	NSDictionary *copy = [fullState copy];
	[_fullState release];
	_fullState = copy;

	// The parameter values of another unit are not applied.
	NSData *data = fullState[@"data"];
	if (![data isKindOfClass: [NSData class]]
			|| ![fullState[@"type"] isEqual: @(_description.componentType)]
			|| ![fullState[@"subtype"] isEqual: @(_description.componentSubType)]
			|| ![fullState[@"manufacturer"] isEqual: @(_description.componentManufacturer)])
		return;
	const size_t entry = sizeof(uint64_t) + sizeof(AUValue);
	[self willChangeValueForKey: @"allParameterValues"];
	for (size_t offset = 0; offset + entry <= data.length; offset += entry) {
		uint64_t address;
		AUValue value;
		[data getBytes: &address range: NSMakeRange(offset, sizeof(address))];
		[data getBytes: &value range: NSMakeRange(offset + sizeof(address), sizeof(value))];
		[self.parameterTree parameterWithAddress: address].value = value;
	}
	[self didChangeValueForKey: @"allParameterValues"];
}

- (NSDictionary *)fullStateForDocument
{
	return self.fullState;
}

- (void)setFullStateForDocument:(NSDictionary *)fullState
{
	self.fullState = fullState;
}

- (NSArray<AUAudioUnitPreset *> *)factoryPresets
{
	return nil;
}

// GUESS: a unit that does not say has no parameters for an overview.
- (NSArray<NSNumber *> *)parametersForOverviewWithCount:(NSInteger)count
{
	return @[];
}

// Only its change notifications carry meaning.
- (BOOL)allParameterValues
{
	return NO;
}

- (BOOL)isMusicDeviceOrEffect
{
	return _description.componentType == kAudioUnitType_MusicDevice || _description.componentType == kAudioUnitType_MusicEffect;
}

- (NSInteger)virtualMIDICableCount
{
	return 0;
}

- (BOOL)isRenderingOffline
{
	return _renderingOffline;
}

- (BOOL)canProcessInPlace
{
	return NO;
}

- (NSTimeInterval)latency
{
	return 0;
}

- (NSTimeInterval)tailTime
{
	return 0;
}

// The base class has nothing to render: a subclass that does not override this gets a block that fails.
- (AUInternalRenderBlock)internalRenderBlock
{
	return [[^AUAudioUnitStatus(AudioUnitRenderActionFlags *actionFlags, const AudioTimeStamp *timestamp,
		AUAudioFrameCount frameCount, NSInteger outputBusNumber, AudioBufferList *outputData,
		const AURenderEvent *realtimeEventListHead, AURenderPullInputBlock pullInputBlock) {
		return kAudioUnitErr_Uninitialized;
	} copy] autorelease];
}

- (AURenderBlock)renderBlock
{
	AUInternalRenderBlock internal = [self internalRenderBlock];
	// Not retained: the host keeps the audio unit while it renders with its block.
	__block AUAudioUnit *weakSelf = self;
	return [[^AUAudioUnitStatus(AudioUnitRenderActionFlags *actionFlags, const AudioTimeStamp *timestamp,
		AUAudioFrameCount frameCount, NSInteger outputBusNumber, AudioBufferList *outputData,
		AURenderPullInputBlock pullInputBlock) {
		if (!weakSelf->_allocated)
			return kAudioUnitErr_Uninitialized;
		if (frameCount > weakSelf->_maximumFramesToRender)
			return kAudioUnitErr_TooManyFramesToProcess;
		const AURenderEvent *events = takeEvents(&weakSelf->_events, (AUEventSampleTime) timestamp->mSampleTime, frameCount);
		AudioUnitRenderActionFlags flags = actionFlags ? *actionFlags : 0;
		atomic_fetch_add(&weakSelf->_rendering, 1);
		notifyObservers(weakSelf->_observers, flags | kAudioUnitRenderAction_PreRender, timestamp, frameCount, outputBusNumber);
		AUAudioUnitStatus status = internal(actionFlags, timestamp, frameCount, outputBusNumber, outputData, events, pullInputBlock);
		releaseEvents(&weakSelf->_events, EventTaken);
		flags = actionFlags ? *actionFlags : flags;
		if (status != noErr)
			flags |= kAudioUnitRenderAction_PostRenderError;
		notifyObservers(weakSelf->_observers, flags | kAudioUnitRenderAction_PostRender, timestamp, frameCount, outputBusNumber);
		atomic_fetch_sub(&weakSelf->_rendering, 1);
		if (actionFlags)
			*actionFlags = flags;
		return status;
	} copy] autorelease];
}

- (AUScheduleParameterBlock)scheduleParameterBlock
{
	__block AUAudioUnit *weakSelf = self;
	return [[^(AUEventSampleTime time, AUAudioFrameCount ramp, AUParameterAddress address, AUValue value) {
		scheduleParameter(&weakSelf->_events, time, ramp, address, value);
	} copy] autorelease];
}

- (AUScheduleMIDIEventBlock)scheduleMIDIEventBlock
{
	if (!self.musicDeviceOrEffect && _description.componentType != kAudioUnitType_MIDIProcessor)
		return nil;
	__block AUAudioUnit *weakSelf = self;
	return [[^(AUEventSampleTime time, uint8_t cable, NSInteger length, const uint8_t *bytes) {
		scheduleMIDI(&weakSelf->_events, time, cable, length, bytes);
	} copy] autorelease];
}

- (NSInteger)tokenByAddingRenderObserver:(AURenderObserver)observer
{
	@synchronized (self) {
		for (int i = 0; i < OBSERVER_SLOTS; i++) {
			if (!_observerTokens[i]) {
				_observerTokens[i] = ++_lastToken;
				atomic_store(&_observers[i], (void *) [observer copy]);
				return _observerTokens[i];
			}
		}
	}
	NSLog(@"AUAudioUnit: more than %d render observers", OBSERVER_SLOTS);
	return 0;
}

- (void)removeRenderObserver:(NSInteger)token
{
	@synchronized (self) {
		for (int i = 0; token && i < OBSERVER_SLOTS; i++) {
			if (_observerTokens[i] == token) {
				id observer = (id) atomic_exchange(&_observers[i], NULL);
				// Before any release, which can run code that removes the same token.
				_observerTokens[i] = 0;
				// A render that starts now finds the place empty.
				if (atomic_load(&_rendering))
					[_removedObservers addObject: observer];
				else
					[_removedObservers removeAllObjects];
				[observer release];
			}
		}
	}
}

@end

@interface AUAudioUnitBus ()
- (void)attachToArray:(AUAudioUnitBusArray *)array owner:(AUAudioUnit *)owner type:(AUAudioUnitBusType)type index:(NSUInteger)index;
// Clears the owner, unless another array has taken the bus since.
- (void)detachFromArray:(AUAudioUnitBusArray *)array;
@end

@implementation AUAudioUnitBus {
	AVAudioFormat *_format;
	BOOL _shouldAllocateBuffer;
	// Zeroing weak: a host may keep the bus longer than the unit.
	id _weakOwner;
	AUAudioUnitBusArray *_array; // only compared
}

- (instancetype)initWithFormat:(AVAudioFormat *)format error:(NSError **)outError
{
	if (!(self = [super init]))
		return nil;
	_format = [format retain];
	_enabled = YES;
	_shouldAllocateBuffer = YES;
	return self;
}

- (void)dealloc
{
	[_format release];
	[_name release];
	[_supportedChannelCounts release];
	[_supportedChannelLayoutTags release];
	objc_destroyWeak(&_weakOwner);
	[super dealloc];
}

- (AUAudioUnit *)ownerAudioUnit
{
	return objc_loadWeak(&_weakOwner);
}

- (BOOL)shouldAllocateBuffer
{
	return _shouldAllocateBuffer;
}

- (void)setShouldAllocateBuffer:(BOOL)flag
{
	_shouldAllocateBuffer = flag;
}

- (AVAudioFormat *)format
{
	return _format;
}

- (OSStatus)statusOfFormat:(AVAudioFormat *)format
{
	// The documentation says a format cannot change while render resources are allocated.
	AUAudioUnit *owner = self.ownerAudioUnit;
	if (owner.renderResourcesAllocated)
		return kAudioUnitErr_Initialized;
	// GUESS: a maximumChannelCount of 0 sets no limit, and layout tags are not checked.
	AUAudioChannelCount channels = [(id) format channelCount];
	BOOL unsupported = format && ((_maximumChannelCount && channels > _maximumChannelCount)
		|| (_supportedChannelCounts.count && ![_supportedChannelCounts containsObject: @(channels)]));
	if (unsupported || (owner && ![owner shouldChangeToFormat: format forBus: self]))
		return kAudioUnitErr_FormatNotSupported;
	return noErr;
}

- (BOOL)setFormat:(AVAudioFormat *)format error:(NSError **)outError
{
	OSStatus status = [self statusOfFormat: format];
	if (status != noErr) {
		if (outError)
			*outError = statusError(status);
		return NO;
	}
	[self storeFormat: format];
	return YES;
}

- (void)storeFormat:(AVAudioFormat *)format
{
	[self willChangeValueForKey: @"format"];
	[format retain];
	[_format release];
	_format = format;
	[self didChangeValueForKey: @"format"];
}

- (void)attachToArray:(AUAudioUnitBusArray *)array owner:(AUAudioUnit *)owner type:(AUAudioUnitBusType)type index:(NSUInteger)index
{
	objc_storeWeakOrNil(&_weakOwner, owner);
	_array = array;
	_busType = type;
	_index = index;
}

- (void)detachFromArray:(AUAudioUnitBusArray *)array
{
	if (_array != array)
		return;
	objc_storeWeakOrNil(&_weakOwner, nil);
	_array = nil;
}

@end

// A key-value observation that applies to every bus of an array. The observer is not retained.
@interface AUAudioUnitBusObservation : NSObject
@property (nonatomic, assign) NSObject *observer;
@property (nonatomic, copy) NSString *keyPath;
@property (nonatomic) NSKeyValueObservingOptions options;
@property (nonatomic) void *context;
@end

@implementation AUAudioUnitBusObservation

- (void)dealloc
{
	[_keyPath release];
	[super dealloc];
}

@end

@implementation AUAudioUnitBusArray {
	NSMutableArray<AUAudioUnitBus *> *_busses;
	NSMutableArray<AUAudioUnitBusObservation *> *_observations;
	id _weakOwner; // zeroing weak, as in the bus
}

- (instancetype)initWithAudioUnit:(AUAudioUnit *)owner busType:(AUAudioUnitBusType)busType busses:(NSArray<AUAudioUnitBus *> *)busArray
{
	if (!(self = [super init]))
		return nil;
	objc_storeWeakOrNil(&_weakOwner, owner);
	_busType = busType;
	_observations = [NSMutableArray new];
	[self replaceBusses: busArray];
	return self;
}

- (instancetype)initWithAudioUnit:(AUAudioUnit *)owner busType:(AUAudioUnitBusType)busType
{
	return [self initWithAudioUnit: owner busType: busType busses: @[]];
}

- (void)dealloc
{
	for (AUAudioUnitBusObservation *o in _observations) {
		for (AUAudioUnitBus *bus in _busses)
			[bus removeObserver: o.observer forKeyPath: o.keyPath context: o.context];
	}
	for (AUAudioUnitBus *bus in _busses)
		[bus detachFromArray: self];
	[_observations release];
	[_busses release];
	objc_destroyWeak(&_weakOwner);
	[super dealloc];
}

- (AUAudioUnit *)ownerAudioUnit
{
	return objc_loadWeak(&_weakOwner);
}

- (NSUInteger)count
{
	return _busses.count;
}

- (AUAudioUnitBus *)objectAtIndexedSubscript:(NSUInteger)index
{
	return _busses[index];
}

- (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len
{
	return [_busses countByEnumeratingWithState: state objects: buffer count: len];
}

- (BOOL)isCountChangeable
{
	return NO;
}

- (BOOL)setBusCount:(NSUInteger)count error:(NSError **)outError
{
	if (count == _busses.count)
		return YES;
	OSStatus status = noErr;
	if (!self.countChangeable)
		status = kAudioUnitErr_PropertyNotWritable;
	else if (self.ownerAudioUnit.renderResourcesAllocated)
		status = kAudioUnitErr_Initialized;
	if (status != noErr) {
		if (outError)
			*outError = statusError(status);
		return NO;
	}
	NSMutableArray<AUAudioUnitBus *> *busses = [NSMutableArray arrayWithArray: _busses];
	while (busses.count > count)
		[busses removeLastObject];
	while (busses.count < count) {
		// GUESS: new busses take the format of the first one.
		AUAudioUnitBus *bus = [[AUAudioUnitBus alloc] initWithFormat: _busses.firstObject.format error: outError];
		if (!bus)
			return NO;
		[busses addObject: bus];
		[bus release];
	}
	[self replaceBusses: busses];
	return YES;
}

- (void)replaceBusses:(NSArray<AUAudioUnitBus *> *)busArray
{
	NSMutableArray<AUAudioUnitBus *> *replacement = [busArray mutableCopy];
	[self willChangeValueForKey: @"count"];
	for (AUAudioUnitBusObservation *o in _observations) {
		for (AUAudioUnitBus *bus in _busses)
			[bus removeObserver: o.observer forKeyPath: o.keyPath context: o.context];
		for (AUAudioUnitBus *bus in replacement)
			[bus addObserver: o.observer forKeyPath: o.keyPath options: o.options context: o.context];
	}
	for (AUAudioUnitBus *bus in _busses)
		[bus detachFromArray: self];
	[_busses release];
	_busses = replacement;
	AUAudioUnit *owner = self.ownerAudioUnit;
	[_busses enumerateObjectsUsingBlock: ^(AUAudioUnitBus *bus, NSUInteger index, BOOL *stop) {
		[bus attachToArray: self owner: owner type: _busType index: index];
	}];
	[self didChangeValueForKey: @"count"];
}

- (void)addObserverToAllBusses:(NSObject *)observer forKeyPath:(NSString *)keyPath options:(NSKeyValueObservingOptions)options context:(void *)context
{
	AUAudioUnitBusObservation *o = [AUAudioUnitBusObservation new];
	o.observer = observer;
	o.keyPath = keyPath;
	o.options = options;
	o.context = context;
	[_observations addObject: o];
	[o release];
	for (AUAudioUnitBus *bus in _busses)
		[bus addObserver: observer forKeyPath: keyPath options: options context: context];
}

- (void)removeObserver:(NSObject *)observer fromAllBussesForKeyPath:(NSString *)keyPath context:(void *)context
{
	for (NSUInteger i = 0; i < _observations.count; i++) {
		AUAudioUnitBusObservation *o = _observations[i];
		if (o.observer == observer && o.context == context && [o.keyPath isEqualToString: keyPath]) {
			for (AUAudioUnitBus *bus in _busses)
				[bus removeObserver: observer forKeyPath: keyPath context: context];
			[_observations removeObjectAtIndex: i];
			return;
		}
	}
}

@end

@implementation AUAudioUnitPreset

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (!(self = [super init]))
		return nil;
	_number = [coder decodeIntegerForKey: @"number"];
	_name = [[coder decodeObjectOfClass: [NSString class] forKey: @"name"] copy];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger: _number forKey: @"number"];
	[coder encodeObject: _name forKey: @"name"];
}

- (void)dealloc
{
	[_name release];
	[super dealloc];
}

@end

#endif // __OBJC2__
