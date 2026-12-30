/*
 This file is part of Darling.

 Copyright (C) 2025-2026 Darling Developers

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

#import <AVFAudio/AVAudioUnit.h>
#import <AVFAudio/AVAudioUnitEffect.h>
#import <AVFAudio/AVAudioUnitGenerator.h>
#import <AVFAudio/AVAudioUnitMIDIInstrument.h>
#import <AudioToolbox/AUAudioUnit.h>
#import "AVFAudioStub.h"
#include <Block.h>
#ifndef __OBJC2__
#import <darling-stub-completion.h>
#endif

@implementation AVAudioUnit

- (instancetype)init
{
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSLog(@"AVFAudio: audio units do no processing yet: effects pass audio through unchanged, "
              @"instruments and generators are silent");
    });
    return [super init];
}

#ifdef __OBJC2__
- (instancetype)_initWithAUAudioUnit:(AUAudioUnit *)auAudioUnit description:(AudioComponentDescription)desc
{
    if (!(self = [self init]))
        return nil;
    _auAudioUnit = [auAudioUnit retain];
    _desc = desc;
    _name = [[auAudioUnit audioUnitName] copy] ?: [@"" retain];
    _manufacturerName = [[auAudioUnit manufacturerName] copy] ?: [@"" retain];
    _version = [auAudioUnit componentVersion];
    return self;
}

#endif

- (instancetype)_initWithDescription:(AudioComponentDescription)desc
{
#ifdef __OBJC2__
    AUAudioUnit *unit = [[AUAudioUnit alloc] initWithComponentDescription:desc options:0 error:NULL];
    // GUESS: where there is no such component the node is still made, with no unit behind it.
    self = [self _initWithAUAudioUnit:unit description:desc];
    [unit release];
    return self;
#else
    // AUAudioUnit is not in the 32-bit runtime: only the description is kept.
    if ((self = [self init]))
        _desc = desc;
    return self;
#endif
}

- (void)dealloc
{
    [_auAudioUnit release];
    [_name release];
    [_manufacturerName release];
    [super dealloc];
}

#ifdef __OBJC2__
+ (void)instantiateWithComponentDescription:(AudioComponentDescription)audioComponentDescription
                                    options:(AudioComponentInstantiationOptions)options
                          completionHandler:(void (^)(__kindof AVAudioUnit * _Nullable audioUnit, NSError * _Nullable error))completionHandler
{
    void (^handler)(__kindof AVAudioUnit *, NSError *) = Block_copy(completionHandler);
    Class targetClass = self;
    if (targetClass == [AVAudioUnit class]) {
        switch (audioComponentDescription.componentType) {
        case kAudioUnitType_Effect:
        case kAudioUnitType_MusicEffect:
        case kAudioUnitType_FormatConverter:
        case kAudioUnitType_Panner:
            targetClass = [AVAudioUnitEffect class];
            break;
        case kAudioUnitType_Generator:
            targetClass = [AVAudioUnitGenerator class];
            break;
        case kAudioUnitType_MusicDevice:
            targetClass = [AVAudioUnitMIDIInstrument class];
            break;
        default:
            targetClass = [AVAudioUnit class];
            break;
        }
    }
    [AUAudioUnit instantiateWithComponentDescription:audioComponentDescription
                                             options:options
                                   completionHandler:^(AUAudioUnit *au, NSError *error) {
        AVAudioUnit *wrapper = nil;
        if (au != nil) {
            wrapper = [[targetClass alloc] _initWithAUAudioUnit:au description:audioComponentDescription];
        }
        if (handler) {
            handler(wrapper, error);
            Block_release(handler);
        }
        [wrapper release];
    }];
}
#else
// GUESS: with no AUAudioUnit in the 32-bit runtime there is no unit to give, so the handler gets NSFeatureUnsupportedError.
+ (void)instantiateWithComponentDescription:(AudioComponentDescription)audioComponentDescription
                                    options:(AudioComponentInstantiationOptions)options
                          completionHandler:(void (^)(__kindof AVAudioUnit *, NSError *))completionHandler
{
    DarlingStubFailCompletion(completionHandler);
}
#endif

- (AudioComponentDescription)audioComponentDescription { return _desc; }
- (AudioUnit)audioUnit { return _audioUnit; }
- (AUAudioUnit *)AUAudioUnit { return _auAudioUnit; }
- (NSString *)name { return _name ?: @""; }
- (NSString *)manufacturerName { return _manufacturerName ?: @""; }
- (NSUInteger)version { return _version; }

- (BOOL)loadAudioUnitPresetAtURL:(NSURL *)url error:(NSError **)outError
{
    // Not implemented: says so, so that a caller does not take the preset for loaded.
    if (outError)
        *outError = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError userInfo:nil];
    return NO;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return AVAudioStubSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    NSLog(@"Stub called: %@ in %@", NSStringFromSelector([anInvocation selector]), [self class]);
}

@end
