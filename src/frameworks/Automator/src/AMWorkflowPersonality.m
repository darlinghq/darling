/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Automator/AMWorkflowPersonality.h>
#import <Automator/AMGeneralWorkflowPersonality.h>
#import <darling-stub-forwarding.h>
#include <pthread.h>

static AMGeneralWorkflowPersonality *shared;

static void createShared(void)
{
    shared = [[AMGeneralWorkflowPersonality alloc] init];
}

@implementation AMWorkflowPersonality

// SPI. GUESS: returns a shared general workflow personality instance; not
// measured on a real Mac whether a fresh instance or singleton is returned.
+ (AMWorkflowPersonality *)generalWorkflowPersonality
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, createShared);
    return shared;
}

// SPI. GUESS: base workflow personality is not a plugin type.
- (BOOL)isPluginType
{
    return NO;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
