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

#import <AddressBook/ABView.h>
#import <darling-stub-forwarding.h>
#import <AppKit/AppKit.h>

// GUESS: the root is included, and of equal identifiers the last view in a depth-first walk is kept.
static void ABViewAddViewsByIdentifier(NSView *view, NSMutableDictionary *views)
{
    NSString *identifier = [view identifier];
    if ([identifier length] != 0)
        [views setObject: view forKey: identifier];
    for (NSView *subview in [view subviews])
        ABViewAddViewsByIdentifier(subview, views);
}

@implementation ABView

+ (NSDictionary *)viewsByIdentifierInViewHierarchy:(NSView *)view
{
    NSMutableDictionary *views = [NSMutableDictionary dictionary];
    ABViewAddViewsByIdentifier(view, views);
    return views;
}

// The log of a forwarded message does not tell a class receiver from an instance, so both are answered.
- (NSDictionary *)viewsByIdentifierInViewHierarchy:(NSView *)view
{
    return [ABView viewsByIdentifierInViewHierarchy: view];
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
