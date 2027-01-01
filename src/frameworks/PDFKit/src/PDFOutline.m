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
#import "PDFPageInternal.h"

struct DarlingPDFOutlineState {
    NSMutableArray *children;
    PDFOutline *parent; // weak
    PDFDocument *document; // weak, set on a root only
    NSString *label;
    PDFAction *action;
    BOOL isOpen;
};

@implementation PDFOutline

- (instancetype)init
{
    if ((self = [super init]))
        _darlingState = calloc(1, sizeof *_darlingState);
    return self;
}

- (void)dealloc
{
    if (_darlingState) {
        objc_storeWeak(&_darlingState->parent, nil);
        objc_storeWeak(&_darlingState->document, nil);
        [_darlingState->children release];
        [_darlingState->label release];
        [_darlingState->action release];
        free(_darlingState);
    }
    [super dealloc];
}

- (PDFOutline *)parent
{
    return objc_loadWeak(&_darlingState->parent);
}

// The root knows the document. insertChild:atIndex: refuses cycles, so the walk ends.
- (PDFDocument *)document
{
    PDFOutline *item = self;
    while ([item parent] != nil)
        item = [item parent];
    return objc_loadWeak(&item->_darlingState->document);
}

- (void)_setDocument:(PDFDocument *)document
{
    objc_storeWeak(&_darlingState->document, document);
}

- (NSUInteger)numberOfChildren
{
    return [_darlingState->children count];
}

// Raises past the last child, as documented. Autoreleased, so that a child can be removed and used on.
- (PDFOutline *)childAtIndex:(NSUInteger)index
{
    if (index >= [_darlingState->children count])
        [NSException raise: NSRangeException format: @"child index %lu out of range %lu",
            (unsigned long)index, (unsigned long)[_darlingState->children count]];
    return [[[_darlingState->children objectAtIndex: index] retain] autorelease];
}

// GUESS: 0 for the root.
- (NSUInteger)index
{
    PDFOutline *parent = [self parent];
    return parent ? [parent->_darlingState->children indexOfObjectIdenticalTo: self] : 0;
}

// A change of the outline of a document, which saving cannot write.
static void changed(PDFOutline *item)
{
    PDFDocumentReader *reader = [[item document] _reader];
    if (reader)
        reader->_outlineChanged = YES;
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
    NSUInteger count = [_darlingState->children count] - ([child parent] == self ? 1 : 0);
    if (index > count)
        [NSException raise: NSRangeException format: @"child index %lu out of range %lu",
            (unsigned long)index, (unsigned long)count];
    [child retain];
    [child removeFromParent];
    // GUESS: a document's root that goes into a tree is no longer that document's root
    [[child document] setOutlineRoot: nil];
    if (!_darlingState->children)
        _darlingState->children = [[NSMutableArray alloc] init];
    [_darlingState->children insertObject: child atIndex: index];
    objc_storeWeak(&child->_darlingState->parent, self);
    [child release];
    changed(self);
}

- (void)removeFromParent
{
    PDFOutline *parent = [self parent];
    if (!parent)
        return;
    changed(parent);
    objc_storeWeak(&_darlingState->parent, nil);
    [parent->_darlingState->children removeObjectIdenticalTo: self];
}

- (NSString *)label
{
    return _darlingState->label;
}

- (void)setLabel:(NSString *)label
{
    if (label != _darlingState->label && ![label isEqualToString: _darlingState->label])
        changed(self);
    NSString *copy = [label copy];
    [_darlingState->label release];
    _darlingState->label = copy;
}

// Documented: YES for the root of a document, NO without children. The set value is kept.
- (BOOL)isOpen
{
    if (objc_loadWeak(&_darlingState->document) != nil)
        return YES;
    return _darlingState->isOpen && [_darlingState->children count] > 0;
}

- (void)setIsOpen:(BOOL)isOpen
{
    _darlingState->isOpen = isOpen;
}

- (PDFAction *)action
{
    return _darlingState->action;
}

- (void)setAction:(PDFAction *)action
{
    if (action != _darlingState->action)
        changed(self);
    [action retain];
    [_darlingState->action release];
    _darlingState->action = action;
}

- (PDFDestination *)destination
{
    PDFAction *action = _darlingState->action;
    return [action isKindOfClass: [PDFActionGoTo class]] ? [(PDFActionGoTo *)action destination] : nil;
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
