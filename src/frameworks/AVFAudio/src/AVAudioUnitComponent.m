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

// The values are those observed on macOS 26.7.3.
NSString *const AVAudioUnitManufacturerNameApple = @"Apple";
NSString *const AVAudioUnitTypeOutput = @"Output";
NSString *const AVAudioUnitTypeMusicDevice = @"Music Device";
NSString *const AVAudioUnitTypeMusicEffect = @"Music Effect";
NSString *const AVAudioUnitTypeFormatConverter = @"Format Converter";
NSString *const AVAudioUnitTypeEffect = @"Effect";
NSString *const AVAudioUnitTypeMixer = @"Mixer";
NSString *const AVAudioUnitTypePanner = @"Panner";
NSString *const AVAudioUnitTypeGenerator = @"Generator";
NSString *const AVAudioUnitTypeOfflineEffect = @"Offline Effect";
NSString *const AVAudioUnitTypeMIDIProcessor = @"MIDI Processor";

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
