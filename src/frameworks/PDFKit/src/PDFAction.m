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

#import <PDFKit/PDFAction.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import "PDFAnnotationInternal.h"

static char changedKey;

@implementation PDFAction

- (NSString *)type
{
    return @"";
}

- (void)_darlingSetChanged
{
    objc_setAssociatedObject(self, &changedKey, [NSNumber numberWithBool: YES], OBJC_ASSOCIATION_RETAIN);
}

- (BOOL)_darlingChanged
{
    return objc_getAssociatedObject(self, &changedKey) != nil;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone: zone] init];
}

// The subclasses inherit the forwarding of unknown messages.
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
