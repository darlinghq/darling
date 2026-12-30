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

#import <AVFAudio/AVAudioUnit.h>
#import "AVFAudioStub.h"
#import <darling-stub-completion.h>

@implementation AVAudioUnit

// GUESS: macOS instantiates the unit; here there is none to give, so the handler gets NSFeatureUnsupportedError,
// later and on a global queue.
+ (void)instantiateWithComponentDescription:(AudioComponentDescription)audioComponentDescription
                                    options:(AudioComponentInstantiationOptions)options
                          completionHandler:(void (^)(__kindof AVAudioUnit *, NSError *))completionHandler
{
    DarlingStubFailCompletion(completionHandler);
}

- (instancetype)init
{
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSLog(@"AVFAudio: audio units do no processing yet: effects pass audio through unchanged, "
              @"instruments and generators are silent");
    });
    return [super init];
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
