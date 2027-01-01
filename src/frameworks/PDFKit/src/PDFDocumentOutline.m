/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

// The table of contents of a document, read from the file as the PDF specification (ISO 32000-1,
// 12.3) describes it: /Outlines. Targets are read in PDFTargetReader.m. The file may be broken: the
// walk is iterative and visits a dictionary once, and depth and number of items are bounded.
// Onyx2D parses an object when it is first used and may raise then: what was read is kept.
// Test: tests/src/pdfkit_outline.m

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFOutline.h>
#import <objc/runtime.h>
#import "PDFAnnotationInternal.h"
#import "PDFOutlineInternal.h"
#import "PDFPageInternal.h"
#import "PDFTargetReader.h"
#import "PDFLimits.h"

// GUESS: limits far above what a real table of contents has.
static const NSUInteger maximumDepth = 64;
static const NSUInteger maximumItems = 100000;

static char outlineRootKey;

@interface DarlingPDFOutlineReader : NSObject
{
    PDFDocument *_document;
    PDFDocumentReader *_lock;
    DarlingPDFTargetReader *_targets;
    // Many items may share one string object: its label is made once and shared.
    CFMutableDictionaryRef _labels; // string -> NSString, NSNull if it makes none
    BOOL _raised;
}
- (instancetype)initWithDocument:(PDFDocument *)document targets:(DarlingPDFTargetReader *)targets;
- (PDFOutline *)readRoot;
@end

@implementation DarlingPDFOutlineReader

- (instancetype)initWithDocument:(PDFDocument *)document targets:(DarlingPDFTargetReader *)targets
{
    if ((self = [super init])) {
        _document = document;
        _lock = [document _reader];
        _targets = targets;
        _labels = CFDictionaryCreateMutable(NULL, 0, NULL, &kCFTypeDictionaryValueCallBacks);
    }
    return self;
}

- (void)dealloc
{
    CFRelease(_labels);
    [super dealloc];
}

// Logged once: a file can lead to the same broken object again and again.
- (void)noteException:(NSException *)exception
{
    if (!_raised)
        NSLog(@"PDFKit: table of contents not fully read: %@", exception);
    _raised = YES;
}

- (NSString *)labelFromString:(CGPDFStringRef)string
{
    id label = (id)CFDictionaryGetValue(_labels, string);
    if (!label) {
        if (![_targets takeTextOfString: string])
            return nil;
        NSString *text = (NSString *)CGPDFStringCopyTextString(string);
        label = text ? (id)text : (id)[NSNull null];
        CFDictionaryAddValue(_labels, string, label);
        [text release];
    }
    return label == [NSNull null] ? nil : label;
}

- (void)readItem:(CGPDFDictionaryRef)dictionary into:(PDFOutline *)item
{
    @synchronized (_lock) {
        CGPDFStringRef title;
        CGPDFInteger count;
        if (CGPDFDictionaryGetString(dictionary, "Title", &title))
            [item setLabel: [self labelFromString: title]];
        // GUESS: an item with a negative or no /Count is closed.
        [item setIsOpen: CGPDFDictionaryGetInteger(dictionary, "Count", &count) && count > 0];
    }
    [item setAction: [_targets actionOfDictionary: dictionary]];
}

// Breadth first, following /First and /Next only: /Parent, /Last and /Prev are not trusted.
- (PDFOutline *)readRoot
{
    PDFOutline *root = nil;
    CFMutableSetRef seen = CFSetCreateMutable(NULL, 0, NULL);
    @try {
        CGPDFDictionaryRef outlines = NULL;
        CGPDFDocumentRef documentRef = [_document documentRef];
        @synchronized (_lock) {
            CGPDFDictionaryRef catalog = CGPDFDocumentGetCatalog(documentRef);
            if (catalog)
                CGPDFDictionaryGetDictionary(catalog, "Outlines", &outlines);
        }
        if (outlines) {
            root = [[[PDFOutline alloc] init] autorelease];
            [root setIsOpen: YES];
            NSMutableArray *dictionaries = [NSMutableArray arrayWithObject: [NSValue valueWithPointer: outlines]];
            NSMutableArray *items = [NSMutableArray arrayWithObject: root];
            NSMutableArray *depths = [NSMutableArray arrayWithObject: [NSNumber numberWithUnsignedInteger: 0]];
            DarlingPDFVisit(seen, outlines);
            for (NSUInteger n = 0; n < [items count]; n++) {
                NSUInteger depth = [[depths objectAtIndex: n] unsignedIntegerValue];
                CGPDFDictionaryRef dictionary = [[dictionaries objectAtIndex: n] pointerValue];
                const char *key = "First";
                while (depth < maximumDepth) {
                    BOOL more;
                    @synchronized (_lock) {
                        more = CGPDFDictionaryGetDictionary(dictionary, key, &dictionary)
                            && DarlingPDFVisit(seen, dictionary);
                    }
                    if (!more)
                        break;
                    if ([items count] >= maximumItems) {
                        DarlingPDFNoteLimit(&_lock->_limitsLogged, DarlingPDFLimitOutlineItems);
                        break;
                    }
                    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
                    PDFOutline *item = [[PDFOutline alloc] init];
                    @try {
                        [self readItem: dictionary into: item];
                    } @catch (NSException *exception) {
                        // the item stays, without what could not be read
                        [self noteException: exception];
                    }
                    PDFOutline *parent = [items objectAtIndex: n];
                    [parent insertChild: item atIndex: [parent numberOfChildren]];
                    [dictionaries addObject: [NSValue valueWithPointer: dictionary]];
                    [items addObject: item];
                    [depths addObject: [NSNumber numberWithUnsignedInteger: depth + 1]];
                    [item release];
                    [pool drain];
                    key = "Next";
                }
            }
        }
    } @catch (NSException *exception) {
        [self noteException: exception];
    } @finally {
        CFRelease(seen);
    }
    return root;
}

@end

@implementation PDFDocument (Outline)

- (PDFOutline *)outlineRoot
{
    id root = objc_getAssociatedObject(self, &outlineRootKey);
    if (!root) {
        // A locked document is read once it is unlocked.
        if ([self isLocked])
            return nil;
        DarlingPDFTargetReader *targets = [self _targets];
        DarlingPDFOutlineReader *reader = targets
            ? [[DarlingPDFOutlineReader alloc] initWithDocument: self targets: targets] : nil;
        root = [reader readRoot];
        [reader release];
        [root _setDocument: self];
        if (!root)
            root = [NSNull null];
        // atomic: the getter then returns an autoreleased root, which outlives setOutlineRoot:
        objc_setAssociatedObject(self, &outlineRootKey, root, OBJC_ASSOCIATION_RETAIN);
    }
    return root == [NSNull null] ? nil : root;
}

// Of the items read so far; no table of contents is read for this.
- (BOOL)_darlingOutlineActionChanged
{
    id root = objc_getAssociatedObject(self, &outlineRootKey);
    if (!root || root == [NSNull null])
        return NO;
    NSMutableArray *items = [NSMutableArray arrayWithObject: root];
    for (NSUInteger n = 0; n < [items count]; n++) {
        PDFOutline *item = [items objectAtIndex: n];
        if ([[item action] _darlingChanged])
            return YES;
        for (NSUInteger i = 0; i < [item numberOfChildren]; i++)
            [items addObject: [item childAtIndex: i]];
    }
    return NO;
}

- (void)setOutlineRoot:(PDFOutline *)outlineRoot
{
    id old = objc_getAssociatedObject(self, &outlineRootKey);
    PDFDocumentReader *reader = [self _reader];
    if (reader)
        reader->_outlineChanged = YES;
    if (old != [NSNull null])
        [old _setDocument: nil];
    // the old parent may hold the only reference
    [[outlineRoot retain] autorelease];
    [outlineRoot removeFromParent];
    // a root belongs to one document
    if ([outlineRoot document] != self)
        [[outlineRoot document] setOutlineRoot: nil];
    [outlineRoot _setDocument: self];
    objc_setAssociatedObject(self, &outlineRootKey, outlineRoot ? (id)outlineRoot : (id)[NSNull null],
        OBJC_ASSOCIATION_RETAIN);
}

@end
