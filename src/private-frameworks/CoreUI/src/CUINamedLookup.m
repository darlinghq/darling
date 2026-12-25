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

#import "CUINamedPrivate.h"
#import <darling-stub-forwarding.h>

@implementation CUINamedLookup

- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store
{
    if ((self = [super init]) == nil)
        return nil;
    _name = [name copy];
    _appearance = [(rendition ? [store appearanceNameOfRendition: rendition] : @"NSAppearanceNameSystem") copy];
    _renditionName = [(rendition ? [store renditionNameOfRendition: rendition] : @"") copy];
    // The rendition's bytes are in the store's file.
    _storageRef = [store retain];
    return self;
}

- (void)dealloc
{
    [_name release];
    [_appearance release];
    [_renditionName release];
    [_storageRef release];
    [super dealloc];
}

- (NSString *)name
{
    return _name;
}

- (NSString *)appearance
{
    return _appearance;
}

- (NSString *)renditionName
{
    return _renditionName;
}

- (NSString *)description
{
    return [NSString stringWithFormat: @"<%@ %p: %@ (%@, %@)>", [self class], self, _name, _renditionName, _appearance];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
