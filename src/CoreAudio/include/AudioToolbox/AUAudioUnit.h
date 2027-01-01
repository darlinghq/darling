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

// The AUAudioUnit base class of version 3 audio units, its busses and its in-process subclass registry. An audio unit
// is a subclass: the base class keeps the state shared by all of them (description, busses, render resources) and
// renders through the subclass's internal render block.

#ifndef AudioToolbox_AUAudioUnit_h
#define AudioToolbox_AUAudioUnit_h

#ifdef __OBJC2__

#import <Foundation/Foundation.h>
#import <AudioToolbox/AudioComponent.h>
#import <AudioToolbox/AUComponent.h>
#import <AudioToolbox/AUParameters.h>

NS_ASSUME_NONNULL_BEGIN

typedef OSStatus AUAudioUnitStatus;
typedef uint32_t AUAudioFrameCount;
typedef uint32_t AUAudioChannelCount;
typedef int64_t AUEventSampleTime;
// "Now"; add up to 2^32-1 for a frame offset into the next render cycle.
static const AUEventSampleTime AUEventSampleTimeImmediate = (AUEventSampleTime) 0xffffffff00000000LL;

typedef NS_ENUM(NSInteger, AUAudioUnitBusType) {
	AUAudioUnitBusTypeInput = 1,
	AUAudioUnitBusTypeOutput = 2,
};

union AURenderEvent;
typedef union AURenderEvent AURenderEvent;

typedef AUAudioUnitStatus (^AURenderPullInputBlock)(AudioUnitRenderActionFlags *actionFlags, const AudioTimeStamp *timestamp,
	AUAudioFrameCount frameCount, NSInteger inputBusNumber, AudioBufferList *inputData);
typedef AUAudioUnitStatus (^AURenderBlock)(AudioUnitRenderActionFlags *actionFlags, const AudioTimeStamp *timestamp,
	AUAudioFrameCount frameCount, NSInteger outputBusNumber, AudioBufferList *outputData,
	AURenderPullInputBlock _Nullable pullInputBlock);
typedef AUAudioUnitStatus (^AUInternalRenderBlock)(AudioUnitRenderActionFlags *actionFlags, const AudioTimeStamp *timestamp,
	AUAudioFrameCount frameCount, NSInteger outputBusNumber, AudioBufferList *outputData,
	const AURenderEvent * _Nullable realtimeEventListHead, AURenderPullInputBlock _Nullable pullInputBlock);

@class AVAudioFormat, AUAudioUnitBusArray, AUAudioUnitPreset;

typedef void (^AURenderObserver)(AudioUnitRenderActionFlags actionFlags, const AudioTimeStamp *timestamp,
	AUAudioFrameCount frameCount, NSInteger outputBusNumber);
typedef void (^AUScheduleParameterBlock)(AUEventSampleTime eventSampleTime, AUAudioFrameCount rampDurationSampleFrames,
	AUParameterAddress parameterAddress, AUValue value);
// One or more complete MIDI messages, each with its status byte; system exclusive comes alone.
typedef void (^AUScheduleMIDIEventBlock)(AUEventSampleTime eventSampleTime, uint8_t cable, NSInteger length, const uint8_t *midiBytes);

typedef BOOL (^AUHostMusicalContextBlock)(double * _Nullable currentTempo, double * _Nullable timeSignatureNumerator,
	NSInteger * _Nullable timeSignatureDenominator, double * _Nullable currentBeatPosition, NSInteger * _Nullable sampleOffsetToNextBeat,
	double * _Nullable currentMeasureDownbeatPosition);

typedef NS_OPTIONS(NSUInteger, AUHostTransportStateFlags) {
	AUHostTransportStateChanged = 1,
	AUHostTransportStateMoving = 2,
	AUHostTransportStateRecording = 4,
	AUHostTransportStateCycling = 8,
};

typedef BOOL (^AUHostTransportStateBlock)(AUHostTransportStateFlags * _Nullable transportStateFlags, double * _Nullable currentSamplePosition,
	double * _Nullable cycleStartBeatPosition, double * _Nullable cycleEndBeatPosition);

@interface AUAudioUnit : NSObject

- (instancetype)init NS_UNAVAILABLE;
- (nullable instancetype)initWithComponentDescription:(AudioComponentDescription)componentDescription options:(AudioComponentInstantiationOptions)options error:(NSError **)outError NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithComponentDescription:(AudioComponentDescription)componentDescription error:(NSError **)outError;

+ (void)instantiateWithComponentDescription:(AudioComponentDescription)componentDescription options:(AudioComponentInstantiationOptions)options completionHandler:(void (^)(AUAudioUnit * _Nullable audioUnit, NSError * _Nullable error))completionHandler;
+ (void)registerSubclass:(Class)cls asComponentDescription:(AudioComponentDescription)componentDescription name:(NSString *)name version:(UInt32)version;

@property (nonatomic, readonly) AudioComponentDescription componentDescription;
@property (nonatomic, readonly, copy, nullable) NSString *componentName;
@property (nonatomic, readonly, nullable) NSString *audioUnitName;
@property (nonatomic, readonly, nullable) NSString *manufacturerName;
@property (nonatomic, readonly) UInt32 componentVersion;
@property (nonatomic, readonly) AudioComponent component;

- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)outError;
- (void)deallocateRenderResources;
- (void)reset;
@property (nonatomic, readonly) BOOL renderResourcesAllocated;

@property (nonatomic, readonly) AUAudioUnitBusArray *inputBusses;
@property (nonatomic, readonly) AUAudioUnitBusArray *outputBusses;

@property (nonatomic, readonly) AURenderBlock renderBlock;
@property (nonatomic, readonly) AUInternalRenderBlock internalRenderBlock;

// Queues parameter changes for the next render; safe on the render thread.
@property (nonatomic, readonly) AUScheduleParameterBlock scheduleParameterBlock;
// Queues MIDI messages like the above; nil unless the unit is a music device, music effect or MIDI processor.
@property (nonatomic, readonly, nullable) AUScheduleMIDIEventBlock scheduleMIDIEventBlock;
@property (nonatomic) AUAudioFrameCount maximumFramesToRender;
// Returns 0, which names no observer, when no more can be added.
- (NSInteger)tokenByAddingRenderObserver:(AURenderObserver)observer;
- (void)removeRenderObserver:(NSInteger)token;
@property (nonatomic, retain, nullable) AUParameterTree *parameterTree;
@property (nonatomic, readonly) BOOL canProcessInPlace;
@property (nonatomic) BOOL shouldBypassEffect;
@property (nonatomic) BOOL renderingOffline;
@property (nonatomic, readonly) NSTimeInterval latency;
@property (nonatomic, readonly) NSTimeInterval tailTime;
@property (nonatomic, copy, nullable) NSArray<NSNumber *> *channelCapabilities;
@property (nonatomic, copy, nullable) NSDictionary<NSString *, id> *fullState;
@property (nonatomic, copy, nullable) NSDictionary<NSString *, id> *fullStateForDocument;
@property (nonatomic, readonly, copy, nullable) NSArray<AUAudioUnitPreset *> *factoryPresets;
@property (nonatomic, retain, nullable) AUAudioUnitPreset *currentPreset;
- (NSArray<NSNumber *> *)parametersForOverviewWithCount:(NSInteger)count;
// Observed to learn that any parameter value may have changed.
@property (nonatomic, readonly) BOOL allParameterValues;
@property (nonatomic, readonly, getter=isMusicDeviceOrEffect) BOOL musicDeviceOrEffect;
@property (nonatomic, readonly) NSInteger virtualMIDICableCount;
@property (nonatomic) NSInteger renderQuality;
@property (nonatomic, copy, nullable) NSString *contextName;
// Set by the host, called by the unit while rendering.
@property (nonatomic, copy, nullable) AUHostMusicalContextBlock musicalContextBlock;
@property (nonatomic, copy, nullable) AUHostTransportStateBlock transportStateBlock;

@end

// A version 2 audio unit as an AUAudioUnit. A subclass initializes with the description of a version 2 component.
@interface AUAudioUnitV2Bridge : AUAudioUnit
@property (nonatomic, readonly) AudioUnit audioUnit;
@end

@interface AUAudioUnitBus : NSObject
- (nullable instancetype)initWithFormat:(AVAudioFormat *)format error:(NSError **)outError;
@property (nonatomic, readonly) AVAudioFormat *format;
- (BOOL)setFormat:(AVAudioFormat *)format error:(NSError **)outError;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nonatomic, copy, nullable) NSString *name;
@property (nonatomic, readonly) NSUInteger index;
@property (nonatomic, readonly) AUAudioUnitBusType busType;
@property (nonatomic, readonly, assign) AUAudioUnit *ownerAudioUnit;
@property (nonatomic) AUAudioChannelCount maximumChannelCount;
@property (nonatomic, copy, nullable) NSArray<NSNumber *> *supportedChannelCounts;
@property (nonatomic, copy, nullable) NSArray<NSNumber *> *supportedChannelLayoutTags;
@property (nonatomic) NSTimeInterval contextPresentationLatency;
@end

@interface AUAudioUnitPreset : NSObject <NSSecureCoding>
@property (nonatomic) NSInteger number;
@property (nonatomic, copy) NSString *name;
@end

@interface AUAudioUnitBusArray : NSObject <NSFastEnumeration>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithAudioUnit:(AUAudioUnit *)owner busType:(AUAudioUnitBusType)busType busses:(NSArray<AUAudioUnitBus *> *)busArray NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithAudioUnit:(AUAudioUnit *)owner busType:(AUAudioUnitBusType)busType;
@property (nonatomic, readonly) NSUInteger count;
- (AUAudioUnitBus *)objectAtIndexedSubscript:(NSUInteger)index;
@property (nonatomic, readonly, getter=isCountChangeable) BOOL countChangeable;
- (BOOL)setBusCount:(NSUInteger)count error:(NSError **)outError;
// Observes a property of every bus, including busses added later.
- (void)addObserverToAllBusses:(NSObject *)observer forKeyPath:(NSString *)keyPath options:(NSKeyValueObservingOptions)options context:(void * _Nullable)context;
- (void)removeObserver:(NSObject *)observer fromAllBussesForKeyPath:(NSString *)keyPath context:(void * _Nullable)context;
@property (nonatomic, readonly, assign) AUAudioUnit *ownerAudioUnit;
@property (nonatomic, readonly) AUAudioUnitBusType busType;
- (void)replaceBusses:(NSArray<AUAudioUnitBus *> *)busArray;
@end

NS_ASSUME_NONNULL_END

#endif // __OBJC2__

#endif
