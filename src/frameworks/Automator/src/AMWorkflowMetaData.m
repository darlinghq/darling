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

#import <Automator/AMWorkflowMetaData.h>
#import <Automator/AMWorkflowPersonality.h>
#import <darling-stub-forwarding.h>
#include <objc/runtime.h>

@interface AMWorkflowPersonality (DarlingPrivate)
+ (AMWorkflowPersonality *)generalWorkflowPersonality;
@end

static char kMetaDataPersonalityKey;

@implementation AMWorkflowMetaData

// SPI. GUESS: default workflow metadata starts with the general personality.
- (instancetype)init
{
    return [self initWithPersonality: [AMWorkflowPersonality generalWorkflowPersonality]];
}

// SPI. GUESS: stores personality via associated object to preserve ivar layout.
- (instancetype)initWithPersonality:(AMWorkflowPersonality *)personality
{
    self = [super init];
    if (self) {
        objc_setAssociatedObject(self, &kMetaDataPersonalityKey, personality,
            OBJC_ASSOCIATION_RETAIN);
    }
    return self;
}

- (AMWorkflowPersonality *)personality
{
    return objc_getAssociatedObject(self, &kMetaDataPersonalityKey);
}

- (void)setPersonality:(AMWorkflowPersonality *)personality
{
    objc_setAssociatedObject(self, &kMetaDataPersonalityKey, personality,
        OBJC_ASSOCIATION_RETAIN);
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
