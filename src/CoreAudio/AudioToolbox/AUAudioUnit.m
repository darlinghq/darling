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

#import <AudioToolbox/AUAudioUnit.h>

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

static NSError *statusError(OSStatus status)
{
	return [NSError errorWithDomain: NSOSStatusErrorDomain code: status userInfo: nil];
}

@implementation AUAudioUnit {
	AudioComponentDescription _description;
	NSString *_name;
	UInt32 _version;
	BOOL _allocated;
	AUAudioUnitBusArray *_emptyInputs, *_emptyOutputs;
}

- (instancetype)initWithComponentDescription:(AudioComponentDescription)componentDescription options:(AudioComponentInstantiationOptions)options error:(NSError **)outError
{
	if (!(self = [super init]))
		return nil;
	_description = componentDescription;
	AUAudioUnitRegistration *entry = findRegistration(componentDescription);
	_name = [entry.name copy];
	_version = entry.version;
	_maximumFramesToRender = 512;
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
}

- (void)reset
{
}

- (BOOL)renderResourcesAllocated
{
	return _allocated;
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
		return internal(actionFlags, timestamp, frameCount, outputBusNumber, outputData, NULL, pullInputBlock);
	} copy] autorelease];
}

@end

@interface AUAudioUnitBus ()
- (void)attachToOwner:(AUAudioUnit *)owner type:(AUAudioUnitBusType)type index:(NSUInteger)index;
@end

@implementation AUAudioUnitBus {
	AVAudioFormat *_format;
}

- (instancetype)initWithFormat:(AVAudioFormat *)format error:(NSError **)outError
{
	if (!(self = [super init]))
		return nil;
	_format = [format retain];
	_enabled = YES;
	return self;
}

- (void)dealloc
{
	[_format release];
	[_name release];
	[super dealloc];
}

- (AVAudioFormat *)format
{
	return _format;
}

- (BOOL)setFormat:(AVAudioFormat *)format error:(NSError **)outError
{
	// The documentation says a format cannot change while render resources are allocated.
	if (_ownerAudioUnit.renderResourcesAllocated) {
		if (outError)
			*outError = statusError(kAudioUnitErr_Initialized);
		return NO;
	}
	[self willChangeValueForKey: @"format"];
	[format retain];
	[_format release];
	_format = format;
	[self didChangeValueForKey: @"format"];
	return YES;
}

- (void)attachToOwner:(AUAudioUnit *)owner type:(AUAudioUnitBusType)type index:(NSUInteger)index
{
	_ownerAudioUnit = owner;
	_busType = type;
	_index = index;
}

@end

@implementation AUAudioUnitBusArray {
	NSMutableArray<AUAudioUnitBus *> *_busses;
}

- (instancetype)initWithAudioUnit:(AUAudioUnit *)owner busType:(AUAudioUnitBusType)busType busses:(NSArray<AUAudioUnitBus *> *)busArray
{
	if (!(self = [super init]))
		return nil;
	_ownerAudioUnit = owner;
	_busType = busType;
	[self replaceBusses: busArray];
	return self;
}

- (instancetype)initWithAudioUnit:(AUAudioUnit *)owner busType:(AUAudioUnitBusType)busType
{
	return [self initWithAudioUnit: owner busType: busType busses: @[]];
}

- (void)dealloc
{
	[_busses release];
	[super dealloc];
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
	if (outError)
		*outError = statusError(kAudioUnitErr_PropertyNotWritable);
	return NO;
}

- (void)replaceBusses:(NSArray<AUAudioUnitBus *> *)busArray
{
	[_busses release];
	_busses = [busArray mutableCopy];
	[_busses enumerateObjectsUsingBlock: ^(AUAudioUnitBus *bus, NSUInteger index, BOOL *stop) {
		[bus attachToOwner: _ownerAudioUnit type: _busType index: index];
	}];
}

@end

#endif // __OBJC2__
