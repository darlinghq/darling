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

// Destinations and actions as the PDF specification (ISO 32000-1, 12.3 and 12.6) describes them: /Dest,
// the GoTo, URI and Named actions, and named destinations in /Names /Dests or the older /Dests
// dictionary. The file may be broken: every walk is iterative and visits a dictionary or array once,
// and the number of entries is bounded. Onyx2D parses an object when it is first used and may raise
// then. CoreGraphics is read inside the lock of the document's reader, pages are asked for outside.

#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFDestination.h>
#import <PDFKit/PDFActionGoTo.h>
#import <PDFKit/PDFActionURL.h>
#import <PDFKit/PDFActionNamed.h>
#import <objc/runtime.h>
#import "PDFTargetReader.h"
#import "PDFPageInternal.h"
#import "PDFLimits.h"

// GUESS: far above what a real file has.
static const NSUInteger maximumEntries = 100000;
// Of the titles and addresses of one document: over 600 bytes for each of the most entries there can be.
static const size_t maximumTextBytes = 64 << 20;

static char targetsKey;

// Not copied: many entries may share one long string. The document outlives this reader.
static NSData *stringBytes(CGPDFStringRef string)
{
    return [NSData dataWithBytesNoCopy: (void *)CGPDFStringGetBytePtr(string)
        length: CGPDFStringGetLength(string) freeWhenDone: NO];
}

@implementation DarlingPDFTargetReader

- (instancetype)initWithDocument:(PDFDocument *)document documentRef:(CGPDFDocumentRef)documentRef
{
    if ((self = [super init])) {
        objc_storeWeak(&_document, document);
        _lock = [[document _reader] retain];
        _documentRef = documentRef;
        _textBytes = maximumTextBytes;
        _urls = CFDictionaryCreateMutable(NULL, 0, NULL, &kCFTypeDictionaryValueCallBacks);
        _unreadablePages = [[NSMutableIndexSet alloc] init];
    }
    return self;
}

- (void)dealloc
{
    objc_storeWeak(&_document, nil);
    if (_pageNumbers)
        CFRelease(_pageNumbers);
    free(_names.names);
    CFRelease(_urls);
    [_unreadablePages release];
    [_lock release];
    [super dealloc];
}

// Logged once: a file can lead to the same broken object again and again.
- (void)noteException:(NSException *)exception
{
    if (!_raised)
        NSLog(@"PDFKit: a destination or action was not read: %@", exception);
    _raised = YES;
}

- (CGPDFDictionaryRef)catalog
{
    if (!_catalog)
        _catalog = CGPDFDocumentGetCatalog(_documentRef);
    return _catalog;
}

// The page tree is walked once: CGPDFDocumentGetPage walks it from the start for every page.
- (void)readPageNumbers:(NSUInteger)count
{
    _pageNumbers = CFDictionaryCreateMutable(NULL, 0, NULL, NULL);
    CFMutableSetRef seen = CFSetCreateMutable(NULL, 0, NULL);
    @try {
        CGPDFDictionaryRef tree;
        NSMutableArray *nodes = [NSMutableArray array];
        if (CGPDFDictionaryGetDictionary([self catalog], "Pages", &tree))
            [nodes addObject: [NSValue valueWithPointer: tree]];
        NSUInteger number = 0;
        while ([nodes count] > 0 && number < count) {
            CGPDFDictionaryRef node = [[nodes lastObject] pointerValue];
            [nodes removeLastObject];
            CGPDFArrayRef kids;
            if (!CGPDFDictionaryGetArray(node, "Kids", &kids)) {
                CFDictionaryAddValue(_pageNumbers, node, (const void *)(uintptr_t)++number);
            } else if (DarlingPDFVisit(seen, node) && DarlingPDFVisit(seen, kids)) {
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

// Counted from 1. A page that failed is not tried again.
- (PDFPage *)pageAtNumber:(NSUInteger)number of:(PDFDocument *)document
{
    @synchronized (_lock) {
        if ([_unreadablePages containsIndex: number])
            return nil;
    }
    PDFPage *page = nil;
    // Onyx2D raises for some broken page entries.
    @try {
        page = [document pageAtIndex: number - 1];
    } @catch (NSException *exception) {
        NSLog(@"PDFKit: destination on unreadable page %lu: %@", (unsigned long)number, exception);
    }
    if (!page) {
        @synchronized (_lock) {
            [_unreadablePages addIndex: number];
        }
    }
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
        if (CGPDFDictionaryGetDictionary([self catalog], "Names", &names)
                && CGPDFDictionaryGetDictionary(names, "Dests", &tree) && DarlingPDFVisit(seen, tree))
            [nodes addObject: [NSValue valueWithPointer: tree]];
        // The list grows while it is walked: no recursion.
        for (NSUInteger n = 0; n < [nodes count] && n < maximumEntries; n++) {
            CGPDFDictionaryRef node = [[nodes objectAtIndex: n] pointerValue];
            CGPDFArrayRef array;
            if (CGPDFDictionaryGetArray(node, "Names", &array) && DarlingPDFVisit(seen, array)) {
                size_t count = CGPDFArrayGetCount(array);
                for (size_t i = 0; i + 1 < count && _names.count < maximumEntries; i += 2) {
                    CGPDFStringRef key;
                    CGPDFObjectRef value;
                    if (CGPDFArrayGetString(array, i, &key) && CGPDFArrayGetObject(array, i + 1, &value) && value)
                        DarlingPDFAddName(&_names, CGPDFStringGetBytePtr(key), CGPDFStringGetLength(key), value);
                }
            }
            if (CGPDFDictionaryGetArray(node, "Kids", &array) && DarlingPDFVisit(seen, array)) {
                size_t count = CGPDFArrayGetCount(array);
                for (size_t i = 0; i < count && [nodes count] < maximumEntries; i++) {
                    CGPDFDictionaryRef kid;
                    if (CGPDFArrayGetDictionary(array, i, &kid) && DarlingPDFVisit(seen, kid))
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

// The array of a destination, which is that array, a dictionary with /D, or the name of one of these.
- (CGPDFArrayRef)arrayOfDestination:(CGPDFObjectRef)object
{
    const char *name;
    CGPDFStringRef string;
    CGPDFDictionaryRef dictionary;
    CGPDFArrayRef array;
    BOOL isName = CGPDFObjectGetValue(object, kCGPDFObjectTypeName, &name);
    if (isName || CGPDFObjectGetValue(object, kCGPDFObjectTypeString, &string)) {
        object = NULL;
        if (isName) {
            if (DarlingPDFIsShortName(name) && CGPDFDictionaryGetDictionary([self catalog], "Dests", &dictionary))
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
        return NULL;
    if (CGPDFObjectGetValue(object, kCGPDFObjectTypeArray, &array))
        return array;
    if (CGPDFObjectGetValue(object, kCGPDFObjectTypeDictionary, &dictionary)
            && CGPDFDictionaryGetArray(dictionary, "D", &array))
        return array;
    return NULL;
}

// The point of a destination array.
static CGPoint pointOfDestination(CGPDFArrayRef array)
{
    // GUESS: without a fit name the page is shown with no particular position.
    const char *fit = "";
    CGPDFArrayGetName(array, 1, &fit);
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
    return point;
}

- (PDFDestination *)destinationFromObject:(CGPDFObjectRef)object of:(PDFDocument *)document
{
    NSUInteger count = [document pageCount], number = 0;
    CGPDFDictionaryRef dictionary = NULL;
    CGPoint point = CGPointZero;
    @synchronized (_lock) {
        CGPDFArrayRef array = [self arrayOfDestination: object];
        CGPDFInteger index;
        if (array && CGPDFArrayGetDictionary(array, 0, &dictionary)) {
            if (!_pageNumbers)
                [self readPageNumbers: count];
            number = (uintptr_t)CFDictionaryGetValue(_pageNumbers, dictionary);
        } else if (array && CGPDFArrayGetInteger(array, 0, &index) && index >= 0 && (NSUInteger)index < count) {
            // GUESS: a page number, counted from 0 as in a remote destination, is taken in a local one too.
            number = index + 1;
        }
        if (number)
            point = pointOfDestination(array);
    }
    if (!number)
        return nil;
    PDFPage *page = [self pageAtNumber: number of: document];
    // In a broken tree CGPDFDocumentGetPage may count differently: no page is better than another one.
    if (dictionary) {
        CGPDFPageRef ref = [page pageRef];
        @synchronized (_lock) {
            if (!ref || CGPDFPageGetDictionary(ref) != dictionary)
                return nil;
        }
    }
    return page ? [[[PDFDestination alloc] initWithPage: page atPoint: point] autorelease] : nil;
}

// Counted against the document's limit.
- (BOOL)takeTextOfString:(CGPDFStringRef)string
{
    size_t length = CGPDFStringGetLength(string);
    if (length > _textBytes) {
        DarlingPDFNoteLimit(&_lock->_limitsLogged, DarlingPDFLimitText);
        return NO;
    }
    _textBytes -= length;
    return YES;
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

- (PDFAction *)readActionOfDictionary:(CGPDFDictionaryRef)dictionary of:(PDFDocument *)document
{
    CGPDFObjectRef target = NULL;
    NSURL *url = nil;
    PDFActionNamed *named = nil;
    @synchronized (_lock) {
        CGPDFDictionaryRef action;
        CGPDFStringRef string;
        const char *type, *name;
        CGPDFObjectRef object;
        // /Dest and /A exclude each other; /Dest wins in a file that has both (GUESS).
        // A null or missing object is the same as no entry.
        if (CGPDFDictionaryGetObject(dictionary, "Dest", &object) && object
                && !CGPDFObjectGetValue(object, kCGPDFObjectTypeNull, NULL)) {
            target = object;
        } else if (CGPDFDictionaryGetDictionary(dictionary, "A", &action)
                && CGPDFDictionaryGetName(action, "S", &type)) {
            if (!strcmp(type, "GoTo")) {
                if (CGPDFDictionaryGetObject(action, "D", &object))
                    target = object;
            } else if (!strcmp(type, "URI")) {
                if (CGPDFDictionaryGetString(action, "URI", &string))
                    url = [self URLFromString: string];
            } else if (!strcmp(type, "Named") && CGPDFDictionaryGetName(action, "N", &name)) {
                // The names of ISO 32000-1 table 211; others have no name here.
                named = [[[PDFActionNamed alloc] initWithName:
                    !strcmp(name, "NextPage") ? kPDFActionNamedNextPage
                    : !strcmp(name, "PrevPage") ? kPDFActionNamedPreviousPage
                    : !strcmp(name, "FirstPage") ? kPDFActionNamedFirstPage
                    : !strcmp(name, "LastPage") ? kPDFActionNamedLastPage : kPDFActionNamedNone] autorelease];
            }
        }
    }
    if (url)
        return [[[PDFActionURL alloc] initWithURL: url] autorelease];
    if (named)
        return named;
    PDFDestination *destination = target ? [self destinationFromObject: target of: document] : nil;
    return destination ? [[[PDFActionGoTo alloc] initWithDestination: destination] autorelease] : nil;
}

- (PDFAction *)actionOfDictionary:(CGPDFDictionaryRef)dictionary
{
    PDFDocument *document = objc_loadWeak(&_document);
    if (!document)
        return nil;
    @try {
        return [self readActionOfDictionary: dictionary of: document];
    } @catch (NSException *exception) {
        [self noteException: exception];
        return nil;
    }
}

@end

@implementation PDFDocument (PDFKitTargets)

- (DarlingPDFTargetReader *)_targets
{
    CGPDFDocumentRef documentRef = [self isLocked] ? NULL : [self documentRef];
    if (!documentRef)
        return nil;
    @synchronized ([self _reader]) {
        DarlingPDFTargetReader *targets = objc_getAssociatedObject(self, &targetsKey);
        if (!targets) {
            targets = [[[DarlingPDFTargetReader alloc] initWithDocument: self documentRef: documentRef] autorelease];
            objc_setAssociatedObject(self, &targetsKey, targets, OBJC_ASSOCIATION_RETAIN);
        }
        return [[targets retain] autorelease];
    }
}

@end
