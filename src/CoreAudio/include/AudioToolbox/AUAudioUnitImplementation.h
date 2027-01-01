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

// The audio unit implementer interface: what a subclass of AUAudioUnit uses
// besides AUAudioUnit.h, and the factory methods and implementor hooks of
// parameter trees.

#ifndef AudioToolbox_AUAudioUnitImplementation_h
#define AudioToolbox_AUAudioUnitImplementation_h

#ifdef __OBJC2__

#import <AudioToolbox/AUAudioUnit.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(uint8_t, AURenderEventType) {
	AURenderEventParameter = 1,
	AURenderEventParameterRamp = 2,
	AURenderEventMIDI = 8,
	AURenderEventMIDISysEx = 9,
};

// GUESS: natural alignment (the field offsets are the same with 4-byte packing).
typedef struct AURenderEventHeader {
	union AURenderEvent * _Nullable next;
	AUEventSampleTime eventSampleTime;
	AURenderEventType eventType;
	uint8_t reserved;
} AURenderEventHeader;

typedef struct AUParameterEvent {
	union AURenderEvent * _Nullable next;
	AUEventSampleTime eventSampleTime;
	AURenderEventType eventType;
	uint8_t reserved[3];
	AUAudioFrameCount rampDurationSampleFrames;
	AUParameterAddress parameterAddress;
	AUValue value;
} AUParameterEvent;

typedef struct AUMIDIEvent {
	union AURenderEvent * _Nullable next;
	AUEventSampleTime eventSampleTime;
	AURenderEventType eventType;
	uint8_t reserved;
	uint16_t length;
	uint8_t cable;
	uint8_t data[3];
} AUMIDIEvent;

union AURenderEvent {
	AURenderEventHeader head;
	AUParameterEvent parameter;
	AUMIDIEvent MIDI;
};

@interface AUAudioUnit (AUAudioUnitImplementation)
// A subclass that rejects a format after calling super's -allocateRenderResourcesAndReturnError: resets this to NO.
- (void)setRenderResourcesAllocated:(BOOL)flag;
// Asked before a bus of the unit changes its format.
- (BOOL)shouldChangeToFormat:(AVAudioFormat *)format forBus:(AUAudioUnitBus *)bus;
@end

@interface AUAudioUnitBus (AUAudioUnitImplementation)
// NO when the audio unit renders into the host's buffers only.
@property (nonatomic) BOOL shouldAllocateBuffer;
@end

// Factory methods for parameters, groups and trees. In non-ARC code they
// return autoreleased objects.
@interface AUParameterTree (Factory)

+ (AUParameter *)createParameterWithIdentifier:(NSString *)identifier name:(NSString *)name address:(AUParameterAddress)address min:(AUValue)min max:(AUValue)max unit:(AudioUnitParameterUnit)unit unitName:(NSString *_Nullable)unitName flags:(AudioUnitParameterOptions)flags valueStrings:(NSArray<NSString *> *_Nullable)valueStrings dependentParameters:(NSArray<NSNumber *> *_Nullable)dependentParameters;

+ (AUParameterGroup *)createGroupWithIdentifier:(NSString *)identifier name:(NSString *)name children:(NSArray<AUParameterNode *> *)children;

// A group without identifier and name, to be instantiated several times with
// -createGroupFromTemplate:identifier:name:addressOffset:.
+ (AUParameterGroup *)createGroupTemplate:(NSArray<AUParameterNode *> *)children;

// A copy of the template whose parameters have their addresses moved by addressOffset.
+ (AUParameterGroup *)createGroupFromTemplate:(AUParameterGroup *)templateGroup identifier:(NSString *)identifier name:(NSString *)name addressOffset:(AUParameterAddress)addressOffset;

+ (AUParameterTree *)createTreeWithChildren:(NSArray<AUParameterNode *> *)children;

@end

// Called when a parameter changes value, so the audio unit can apply it.
typedef void (^AUImplementorValueObserver)(AUParameter *param, AUValue value);

// Called to fetch the current value of a parameter from the audio unit.
typedef AUValue (^AUImplementorValueProvider)(AUParameter *param);

// Called to convert a value (the current one when NULL) to a string.
typedef NSString *__nonnull (^AUImplementorStringFromValueCallback)(AUParameter *param, const AUValue *__nullable value);

// Called to convert a string to a value.
typedef AUValue (^AUImplementorValueFromStringCallback)(AUParameter *param, NSString *string);

// Called to get the display name of a node abbreviated to the desired length.
typedef NSString *__nonnull (^AUImplementorDisplayNameWithLengthCallback)(AUParameterNode *node, NSInteger desiredLength);

// Hooks for the audio unit implementation. A hook set on a group or a tree
// applies to the nodes below it that have no hook of their own.
@interface AUParameterNode (AUParameterNodeImplementation)

@property (NS_NONATOMIC_IOSONLY, copy) AUImplementorValueObserver implementorValueObserver;
@property (NS_NONATOMIC_IOSONLY, copy) AUImplementorValueProvider implementorValueProvider;
@property (NS_NONATOMIC_IOSONLY, copy) AUImplementorStringFromValueCallback implementorStringFromValueCallback;
@property (NS_NONATOMIC_IOSONLY, copy) AUImplementorValueFromStringCallback implementorValueFromStringCallback;
@property (NS_NONATOMIC_IOSONLY, copy) AUImplementorDisplayNameWithLengthCallback implementorDisplayNameWithLengthCallback;

@end

NS_ASSUME_NONNULL_END

#endif // __OBJC2__

#endif // AudioToolbox_AUAudioUnitImplementation_h
