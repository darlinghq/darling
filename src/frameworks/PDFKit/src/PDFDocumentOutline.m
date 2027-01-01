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
// 12.3 and 12.6) describes it: /Outlines, /Dest, the GoTo, URI and Named actions, and named
// destinations in /Names /Dests or the older /Dests dictionary. The file may be broken: every
// walk is iterative and visits a dictionary or array once, and depth and number of items are bounded.
// Onyx2D parses an object when it is first used and may raise then: what was read is kept.
// Test: tests/src/pdfkit_outline.m

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFDestination.h>
#import <PDFKit/PDFOutline.h>
#import <PDFKit/PDFActionGoTo.h>
#import <PDFKit/PDFActionURL.h>
#import <PDFKit/PDFActionNamed.h>
#import <objc/runtime.h>
#import "PDFOutlineInternal.h"
#import "PDFNameList.h"
#import "PDFLimits.h"

// GUESS: limits far above what a real table of contents has.
static const NSUInteger maximumDepth = 64;
static const NSUInteger maximumItems = 100000;
// Of the titles and addresses of one document: over 600 bytes for each of the most items there can be.
static const size_t maximumTextBytes = 64 << 20;

static char outlineRootKey;

// Not copied: many entries may share one long string. The document outlives its reader.
static NSData *stringBytes(CGPDFStringRef string)
{
    return [NSData dataWithBytesNoCopy: (void *)CGPDFStringGetBytePtr(string)
        length: CGPDFStringGetLength(string) freeWhenDone: NO];
}

// Marks a dictionary or array as seen; NO if it already was.
static BOOL visit(CFMutableSetRef seen, const void *object)
{
    if (CFSetContainsValue(seen, object))
        return NO;
    CFSetAddValue(seen, object);
    return YES;
}

@interface DarlingPDFOutlineReader : NSObject
{
    PDFDocument *_document;
    CGPDFDictionaryRef _catalog;
    CFMutableDictionaryRef _pageNumbers; // page dictionary -> index + 1
    DarlingPDFNameList _names; // name -> destination object
    BOOL _namesRead;
    // Many items may share one string object: what it makes is made once and shared.
    CFMutableDictionaryRef _labels, _urls; // string -> NSString or NSURL, NSNull if it makes none
    NSMutableIndexSet *_unreadablePages;
    size_t _textBytes; // of the file's text, how much may still be converted
    unsigned _limitsLogged;
    BOOL _raised;
}
- (instancetype)initWithDocument:(PDFDocument *)document;
- (PDFOutline *)readRoot;
@end

@implementation DarlingPDFOutlineReader

- (instancetype)initWithDocument:(PDFDocument *)document
{
    if ((self = [super init])) {
        _document = document;
        _textBytes = maximumTextBytes;
        _labels = CFDictionaryCreateMutable(NULL, 0, NULL, &kCFTypeDictionaryValueCallBacks);
        _urls = CFDictionaryCreateMutable(NULL, 0, NULL, &kCFTypeDictionaryValueCallBacks);
        _unreadablePages = [[NSMutableIndexSet alloc] init];
    }
    return self;
}

- (void)dealloc
{
    if (_pageNumbers)
        CFRelease(_pageNumbers);
    free(_names.names);
    CFRelease(_labels);
    CFRelease(_urls);
    [_unreadablePages release];
    [super dealloc];
}

// Logged once: a file can lead to the same broken object again and again.
- (void)noteException:(NSException *)exception
{
    if (!_raised)
        NSLog(@"PDFKit: table of contents not fully read: %@", exception);
    _raised = YES;
}

// The page tree is walked once: CGPDFDocumentGetPage walks it from the start for every page.
- (void)readPageNumbers
{
    _pageNumbers = CFDictionaryCreateMutable(NULL, 0, NULL, NULL);
    CFMutableSetRef seen = CFSetCreateMutable(NULL, 0, NULL);
    @try {
        CGPDFDictionaryRef tree;
        NSMutableArray *nodes = [NSMutableArray array];
        if (CGPDFDictionaryGetDictionary(_catalog, "Pages", &tree))
            [nodes addObject: [NSValue valueWithPointer: tree]];
        NSUInteger number = 0, count = [_document pageCount];
        while ([nodes count] > 0 && number < count) {
            CGPDFDictionaryRef node = [[nodes lastObject] pointerValue];
            [nodes removeLastObject];
            CGPDFArrayRef kids;
            if (!CGPDFDictionaryGetArray(node, "Kids", &kids)) {
                CFDictionaryAddValue(_pageNumbers, node, (const void *)(uintptr_t)++number);
            } else if (visit(seen, node) && visit(seen, kids)) {
                // the first kid goes on last, to be taken next
                for (size_t i = CGPDFArrayGetCount(kids); i > 0; i--) {
                    CGPDFDictionaryRef kid;
                    if (CGPDFArrayGetDictionary(kids, i - 1, &kid))
                        [nodes addObject: [NSValue valueWithPointer: kid]];
                }
            }
        }
    } @catch (NSException *exception) {
        [self noteException: exception];
    } @finally {
        CFRelease(seen);
    }
}

- (PDFPage *)pageWithDictionary:(CGPDFDictionaryRef)dictionary
{
    if (!_pageNumbers)
        [self readPageNumbers];
    uintptr_t number = (uintptr_t)CFDictionaryGetValue(_pageNumbers, dictionary);
    if (!number)
        return nil;
    // In a broken tree CGPDFDocumentGetPage may count differently: no page is better than another one.
    PDFPage *page = [self pageAtNumber: number];
    CGPDFPageRef ref = [page pageRef];
    return ref && CGPDFPageGetDictionary(ref) == dictionary ? page : nil;
}

// Counted from 1. A page that failed is not tried again.
- (PDFPage *)pageAtNumber:(NSUInteger)number
{
    if ([_unreadablePages containsIndex: number])
        return nil;
    PDFPage *page = nil;
    // Onyx2D raises for some broken page entries.
    @try {
        page = [_document pageAtIndex: number - 1];
    } @catch (NSException *exception) {
        NSLog(@"PDFKit: outline destination on unreadable page %lu: %@", (unsigned long)number, exception);
    }
    if (!page)
        [_unreadablePages addIndex: number];
    return page;
}

// The name tree of /Names /Dests.
- (void)readNames
{
    _namesRead = YES;
    CFMutableSetRef seen = CFSetCreateMutable(NULL, 0, NULL);
    @try {
        CGPDFDictionaryRef names, tree;
        NSMutableArray *nodes = [NSMutableArray array];
        if (CGPDFDictionaryGetDictionary(_catalog, "Names", &names)
                && CGPDFDictionaryGetDictionary(names, "Dests", &tree) && visit(seen, tree))
            [nodes addObject: [NSValue valueWithPointer: tree]];
        // The list grows while it is walked: no recursion.
        for (NSUInteger n = 0; n < [nodes count] && n < maximumItems; n++) {
            CGPDFDictionaryRef node = [[nodes objectAtIndex: n] pointerValue];
            CGPDFArrayRef array;
            if (CGPDFDictionaryGetArray(node, "Names", &array) && visit(seen, array)) {
                size_t count = CGPDFArrayGetCount(array);
                for (size_t i = 0; i + 1 < count && _names.count < maximumItems; i += 2) {
                    CGPDFStringRef key;
                    CGPDFObjectRef value;
                    if (CGPDFArrayGetString(array, i, &key) && CGPDFArrayGetObject(array, i + 1, &value) && value)
                        DarlingPDFAddName(&_names, CGPDFStringGetBytePtr(key), CGPDFStringGetLength(key), value);
                }
            }
            if (CGPDFDictionaryGetArray(node, "Kids", &array) && visit(seen, array)) {
                size_t count = CGPDFArrayGetCount(array);
                for (size_t i = 0; i < count && [nodes count] < maximumItems; i++) {
                    CGPDFDictionaryRef kid;
                    if (CGPDFArrayGetDictionary(array, i, &kid) && visit(seen, kid))
                        [nodes addObject: [NSValue valueWithPointer: kid]];
                }
            }
        }
    } @catch (NSException *exception) {
        [self noteException: exception];
    } @finally {
        CFRelease(seen);
    }
    // what was read before an exception is kept
    DarlingPDFSortNames(&_names);
}

- (PDFDestination *)destinationFromArray:(CGPDFArrayRef)array
{
    CGPDFDictionaryRef pageDictionary;
    CGPDFInteger index;
    PDFPage *page = nil;
    if (CGPDFArrayGetDictionary(array, 0, &pageDictionary))
        page = [self pageWithDictionary: pageDictionary];
    // GUESS: a page number, counted from 0 as in a remote destination, is taken in a local one too.
    else if (CGPDFArrayGetInteger(array, 0, &index) && index >= 0 && (NSUInteger)index < [_document pageCount])
        page = [self pageAtNumber: index + 1];
    // GUESS: without a fit name the page is shown with no particular position.
    const char *fit = "";
    CGPDFArrayGetName(array, 1, &fit);
    if (!page)
        return nil;
    // Which entries hold x and y. GUESS for all but XYZ; a fit of the whole page has neither.
    size_t x = 0, y = 0;
    if (!strcmp(fit, "XYZ") || !strcmp(fit, "FitR"))
        x = 2, y = !strcmp(fit, "XYZ") ? 3 : 5;
    else if (!strcmp(fit, "FitH") || !strcmp(fit, "FitBH"))
        y = 2;
    else if (!strcmp(fit, "FitV") || !strcmp(fit, "FitBV"))
        x = 2;
    CGPoint point = CGPointMake(kPDFDestinationUnspecifiedValue, kPDFDestinationUnspecifiedValue);
    CGPDFReal number;
    if (x && CGPDFArrayGetNumber(array, x, &number))
        point.x = number;
    if (y && CGPDFArrayGetNumber(array, y, &number))
        point.y = number;
    return [[[PDFDestination alloc] initWithPage: page atPoint: point] autorelease];
}

// A destination is an array, a dictionary with /D, or the name of one of these.
- (PDFDestination *)destinationFromObject:(CGPDFObjectRef)object
{
    const char *name;
    CGPDFStringRef string;
    CGPDFDictionaryRef dictionary;
    CGPDFArrayRef array;
    BOOL isName = CGPDFObjectGetValue(object, kCGPDFObjectTypeName, &name);
    if (isName || CGPDFObjectGetValue(object, kCGPDFObjectTypeString, &string)) {
        object = NULL;
        if (isName) {
            if (DarlingPDFIsShortName(name) && CGPDFDictionaryGetDictionary(_catalog, "Dests", &dictionary))
                CGPDFDictionaryGetObject(dictionary, name, &object);
        } else {
            if (!_namesRead)
                [self readNames];
            object = (CGPDFObjectRef)DarlingPDFFindName(&_names, CGPDFStringGetBytePtr(string),
                    CGPDFStringGetLength(string));
        }
    }
    // A name does not lead to another name, so there is no loop to follow.
    if (!object)
        return nil;
    if (CGPDFObjectGetValue(object, kCGPDFObjectTypeArray, &array))
        return [self destinationFromArray: array];
    if (CGPDFObjectGetValue(object, kCGPDFObjectTypeDictionary, &dictionary)
            && CGPDFDictionaryGetArray(dictionary, "D", &array))
        return [self destinationFromArray: array];
    return nil;
}

// Counted against the document's limit.
- (BOOL)takeTextOfString:(CGPDFStringRef)string
{
    size_t length = CGPDFStringGetLength(string);
    if (length > _textBytes) {
        DarlingPDFNoteLimit(&_limitsLogged, DarlingPDFLimitText);
        return NO;
    }
    _textBytes -= length;
    return YES;
}

- (NSString *)labelFromString:(CGPDFStringRef)string
{
    id label = (id)CFDictionaryGetValue(_labels, string);
    if (!label) {
        if (![self takeTextOfString: string])
            return nil;
        NSString *text = (NSString *)CGPDFStringCopyTextString(string);
        label = text ? (id)text : (id)[NSNull null];
        CFDictionaryAddValue(_labels, string, label);
        [text release];
    }
    return label == [NSNull null] ? nil : label;
}

- (NSURL *)URLFromString:(CGPDFStringRef)string
{
    id url = (id)CFDictionaryGetValue(_urls, string);
    if (!url) {
        if (![self takeTextOfString: string])
            return nil;
        NSString *text = [[NSString alloc] initWithData: stringBytes(string) encoding: NSUTF8StringEncoding];
        url = [text length] ? (id)[NSURL URLWithString: text] : nil;
        if (!url)
            url = [NSNull null];
        CFDictionaryAddValue(_urls, string, url);
        [text release];
    }
    return url == [NSNull null] ? nil : url;
}

// Returns a retained action, or nil.
- (PDFAction *)newActionFromDictionary:(CGPDFDictionaryRef)action
{
    const char *type, *name;
    CGPDFObjectRef object;
    CGPDFStringRef string;
    if (!CGPDFDictionaryGetName(action, "S", &type))
        return nil;
    if (!strcmp(type, "GoTo")) {
        PDFDestination *destination = CGPDFDictionaryGetObject(action, "D", &object)
            ? [self destinationFromObject: object] : nil;
        return destination ? [[PDFActionGoTo alloc] initWithDestination: destination] : nil;
    }
    if (!strcmp(type, "URI")) {
        if (!CGPDFDictionaryGetString(action, "URI", &string))
            return nil;
        NSURL *url = [self URLFromString: string];
        return url ? [[PDFActionURL alloc] initWithURL: url] : nil;
    }
    if (!strcmp(type, "Named") && CGPDFDictionaryGetName(action, "N", &name)) {
        // The names of ISO 32000-1 table 211; others have no name here.
        PDFActionNamedName named = !strcmp(name, "NextPage") ? kPDFActionNamedNextPage
            : !strcmp(name, "PrevPage") ? kPDFActionNamedPreviousPage
            : !strcmp(name, "FirstPage") ? kPDFActionNamedFirstPage
            : !strcmp(name, "LastPage") ? kPDFActionNamedLastPage : kPDFActionNamedNone;
        return [[PDFActionNamed alloc] initWithName: named];
    }
    return nil;
}

- (void)readItem:(CGPDFDictionaryRef)dictionary into:(PDFOutline *)item
{
    CGPDFStringRef title;
    CGPDFInteger count;
    CGPDFObjectRef object;
    CGPDFDictionaryRef action;
    if (CGPDFDictionaryGetString(dictionary, "Title", &title))
        [item setLabel: [self labelFromString: title]];
    // GUESS: an item with a negative or no /Count is closed.
    [item setIsOpen: CGPDFDictionaryGetInteger(dictionary, "Count", &count) && count > 0];
    // /Dest and /A exclude each other; /Dest wins in a file that has both (GUESS).
    // A null or missing object is the same as no entry.
    if (CGPDFDictionaryGetObject(dictionary, "Dest", &object) && object
            && !CGPDFObjectGetValue(object, kCGPDFObjectTypeNull, NULL))
        [item setDestination: [self destinationFromObject: object]];
    else if (CGPDFDictionaryGetDictionary(dictionary, "A", &action)) {
        PDFAction *read = [self newActionFromDictionary: action];
        [item setAction: read];
        [read release];
    }
}

// Breadth first, following /First and /Next only: /Parent, /Last and /Prev are not trusted.
- (PDFOutline *)readRoot
{
    PDFOutline *root = nil;
    CFMutableSetRef seen = CFSetCreateMutable(NULL, 0, NULL);
    @try {
        CGPDFDictionaryRef outlines;
        _catalog = CGPDFDocumentGetCatalog([_document documentRef]);
        if (_catalog && CGPDFDictionaryGetDictionary(_catalog, "Outlines", &outlines)) {
            root = [[[PDFOutline alloc] init] autorelease];
            [root setIsOpen: YES];
            NSMutableArray *dictionaries = [NSMutableArray arrayWithObject: [NSValue valueWithPointer: outlines]];
            NSMutableArray *items = [NSMutableArray arrayWithObject: root];
            NSMutableArray *depths = [NSMutableArray arrayWithObject: [NSNumber numberWithUnsignedInteger: 0]];
            visit(seen, outlines);
            for (NSUInteger n = 0; n < [items count]; n++) {
                NSUInteger depth = [[depths objectAtIndex: n] unsignedIntegerValue];
                CGPDFDictionaryRef dictionary = [[dictionaries objectAtIndex: n] pointerValue];
                const char *key = "First";
                while (depth < maximumDepth
                        && CGPDFDictionaryGetDictionary(dictionary, key, &dictionary) && visit(seen, dictionary)) {
                    if ([items count] >= maximumItems) {
                        DarlingPDFNoteLimit(&_limitsLogged, DarlingPDFLimitOutlineItems);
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
        DarlingPDFOutlineReader *reader = [[DarlingPDFOutlineReader alloc] initWithDocument: self];
        root = [self documentRef] ? [reader readRoot] : nil;
        [reader release];
        [root _setDocument: self];
        if (!root)
            root = [NSNull null];
        // atomic: the getter then returns an autoreleased root, which outlives setOutlineRoot:
        objc_setAssociatedObject(self, &outlineRootKey, root, OBJC_ASSOCIATION_RETAIN);
    }
    return root == [NSNull null] ? nil : root;
}

- (void)setOutlineRoot:(PDFOutline *)outlineRoot
{
    id old = objc_getAssociatedObject(self, &outlineRootKey);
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
