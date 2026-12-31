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

#import <Automator/AMImageTextCell.h>
#import <darling-stub-forwarding.h>
#include <objc/runtime.h>

static char kVerticallyCenteredKey;

@implementation AMImageTextCell

// SPI. GUESS: stores vertical-centering toggle via associated object to preserve ivar layout.
- (BOOL)isVerticallyCentered
{
    return [objc_getAssociatedObject(self, &kVerticallyCenteredKey) boolValue];
}

- (void)setVerticallyCentered:(BOOL)verticallyCentered
{
    objc_setAssociatedObject(self, &kVerticallyCenteredKey,
        [NSNumber numberWithBool: verticallyCentered],
        OBJC_ASSOCIATION_RETAIN);
}

- (id)copyWithZone:(NSZone *)zone
{
    AMImageTextCell *copy = [super copyWithZone: zone];
    if (copy != nil)
        [copy setVerticallyCentered: [self isVerticallyCentered]];
    return copy;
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
