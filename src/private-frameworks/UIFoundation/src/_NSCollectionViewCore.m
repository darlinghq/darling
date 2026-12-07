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

#import <UIFoundation/_NSCollectionViewCore.h>
#import <darling-stub-forwarding.h>
#import <AppKit/NSCollectionViewLayout.h>

@implementation _NSCollectionViewCore

// The core of a collection view is archived with the layout (key UICollectionLayout), observed by archiving a
// collection view with the public API on macOS 26.7.3 and 10.14.4; nothing else of it is restored here.
- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init]) != nil && [coder allowsKeyedCoding] && [coder containsValueForKey: @"UICollectionLayout"]) {
        id decoded = [coder decodeObjectForKey: @"UICollectionLayout"];
        if ([decoded isKindOfClass: [NSCollectionViewLayout class]])
            _layout = [decoded retain];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if ([coder allowsKeyedCoding] && _layout != nil)
        [coder encodeObject: _layout forKey: @"UICollectionLayout"];
}

- (NSCollectionViewLayout *)collectionViewLayout
{
    return _layout;
}

- (void)dealloc
{
    [_layout release];
    [super dealloc];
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
