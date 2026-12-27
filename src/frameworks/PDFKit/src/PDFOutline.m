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

#import <PDFKit/PDFOutline.h>
#import <PDFKit/PDFActionGoTo.h>
#import <PDFKit/PDFDocument.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import "PDFOutlineInternal.h"

@implementation PDFOutline

- (void)dealloc
{
    objc_storeWeak(&_parent, nil);
    objc_storeWeak(&_document, nil);
    [_children release];
    [_label release];
    [_action release];
    [super dealloc];
}

- (PDFOutline *)parent
{
    return objc_loadWeak(&_parent);
}

// The root knows the document. insertChild:atIndex: refuses cycles, so the walk ends.
- (PDFDocument *)document
{
    PDFOutline *item = self;
    while ([item parent] != nil)
        item = [item parent];
    return objc_loadWeak(&item->_document);
}

- (void)_setDocument:(PDFDocument *)document
{
    objc_storeWeak(&_document, document);
}

- (NSUInteger)numberOfChildren
{
    return [_children count];
}

// GUESS: nil past the last child. Autoreleased, so that a child can be removed and used on.
- (PDFOutline *)childAtIndex:(NSUInteger)index
{
    return index < [_children count] ? [[[_children objectAtIndex: index] retain] autorelease] : nil;
}

// GUESS: 0 for the root.
- (NSUInteger)index
{
    PDFOutline *parent = [self parent];
    return parent ? [parent->_children indexOfObjectIdenticalTo: self] : 0;
}

// GUESS: a child leaves its old parent first; nil, the item itself and its ancestors are not
// inserted. An index past the end raises, as for an array.
- (void)insertChild:(PDFOutline *)child atIndex:(NSUInteger)index
{
    for (PDFOutline *item = self; item != nil; item = [item parent])
        if (item == child)
            return;
    if (child == nil)
        return;
    NSUInteger count = [_children count] - ([child parent] == self ? 1 : 0);
    if (index > count)
        [NSException raise: NSRangeException format: @"child index %lu out of range %lu",
            (unsigned long)index, (unsigned long)count];
    [child retain];
    [child removeFromParent];
    // GUESS: a document's root that goes into a tree is no longer that document's root
    [[child document] setOutlineRoot: nil];
    if (!_children)
        _children = [[NSMutableArray alloc] init];
    [_children insertObject: child atIndex: index];
    objc_storeWeak(&child->_parent, self);
    [child release];
}

- (void)removeFromParent
{
    PDFOutline *parent = [self parent];
    if (!parent)
        return;
    objc_storeWeak(&_parent, nil);
    [parent->_children removeObjectIdenticalTo: self];
}

- (NSString *)label
{
    return _label;
}

- (void)setLabel:(NSString *)label
{
    NSString *copy = [label copy];
    [_label release];
    _label = copy;
}

- (BOOL)isOpen
{
    return _isOpen;
}

- (void)setIsOpen:(BOOL)isOpen
{
    _isOpen = isOpen;
}

- (PDFAction *)action
{
    return _action;
}

- (void)setAction:(PDFAction *)action
{
    [action retain];
    [_action release];
    _action = action;
}

- (PDFDestination *)destination
{
    return [_action isKindOfClass: [PDFActionGoTo class]] ? [(PDFActionGoTo *)_action destination] : nil;
}

- (void)setDestination:(PDFDestination *)destination
{
    PDFActionGoTo *action = destination ? [[PDFActionGoTo alloc] initWithDestination: destination] : nil;
    [self setAction: action];
    [action release];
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
