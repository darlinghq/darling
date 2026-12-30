/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <AVFAudio/AVAudioUnitComponent.h>
#import "AVFAudioStub.h"

// GUESS: the documentation names these string constants but does not give their values.
NSString *const AVAudioUnitManufacturerNameApple = @"Apple";
NSString *const AVAudioUnitTypeOutput = @"auou";
NSString *const AVAudioUnitTypeMusicDevice = @"aumu";
NSString *const AVAudioUnitTypeMusicEffect = @"aumf";
NSString *const AVAudioUnitTypeFormatConverter = @"aufc";
NSString *const AVAudioUnitTypeEffect = @"aufx";
NSString *const AVAudioUnitTypeMixer = @"aumx";
NSString *const AVAudioUnitTypePanner = @"aupn";
NSString *const AVAudioUnitTypeGenerator = @"augn";
NSString *const AVAudioUnitTypeOfflineEffect = @"auol";
NSString *const AVAudioUnitTypeMIDIProcessor = @"aumi";

@implementation AVAudioUnitComponent

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return AVAudioStubSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    NSLog(@"Stub called: %@ in %@", NSStringFromSelector([anInvocation selector]), [self class]);
}

@end
