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

#import <PDFKit/PDFSelection.h>
#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <AppKit/NSGraphicsContext.h>
#import "PDFPageInternal.h"
#import <CorePDF/PDFPageText.h>
#import "PDFSelectionInternal.h"
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>

// The ranges of one page: an array of NSRange, sorted, neither overlapping nor touching.
@interface PDFSelectionPage : NSObject
{
@public
    PDFPage *_page;
    NSMutableData *_ranges;
}
@end

@implementation PDFSelectionPage

- (void)dealloc
{
    [_page release];
    [_ranges release];
    [super dealloc];
}

- (NSUInteger)count
{
    return [_ranges length] / sizeof(NSRange);
}

- (NSRange)rangeAtIndex:(NSUInteger)index
{
    return ((const NSRange *)[_ranges bytes])[index];
}

- (void)addRange:(NSRange)range
{
    const NSRange *ranges = [_ranges bytes];
    NSUInteger low = 0, high = [self count];
    while (low < high) {
        NSUInteger middle = low + (high - low) / 2;
        if (NSMaxRange(ranges[middle]) < range.location)
            low = middle + 1;
        else
            high = middle;
    }
    NSUInteger end = low;
    while (end < [self count] && ranges[end].location <= NSMaxRange(range))
        range = NSUnionRange(range, ranges[end++]);
    [_ranges replaceBytesInRange:NSMakeRange(low * sizeof(range), (end - low) * sizeof(range))
                       withBytes:&range length:sizeof(range)];
}

@end

// A line feed comes between two parts that have text, unless one is there already.
void PDFAppendText(NSMutableString *string, NSString *part)
{
    if ([string length] > 0 && [part length] > 0 && ![string hasSuffix:@"\n"] && ![part hasPrefix:@"\n"])
        [string appendString:@"\n"];
    if (part != nil)
        [string appendString:part];
}

struct DarlingPDFSelectionState {
    PDFDocument *document; // weak
    NSMutableArray *selectionPages;
    NSColor *color;
};

@implementation PDFSelection

// The selection keeps its pages; the document keeps neither.
- (instancetype)initWithDocument:(PDFDocument *)document
{
    if ((self = [super init])) {
        _darlingState = calloc(1, sizeof *_darlingState);
        objc_storeWeak(&_darlingState->document, document);
        _darlingState->selectionPages = [[NSMutableArray alloc] init];
    }
    return self;
}

- (instancetype)init
{
    return [self initWithDocument:nil];
}

- (void)dealloc
{
    if (_darlingState) {
        objc_storeWeak(&_darlingState->document, nil);
        [_darlingState->selectionPages release];
        [_darlingState->color release];
        free(_darlingState);
    }
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    PDFSelection *copy = [[[self class] allocWithZone:zone] initWithDocument:objc_loadWeak(&_darlingState->document)];
    copy->_darlingState->color = [_darlingState->color copy];
    for (PDFSelectionPage *entry in _darlingState->selectionPages) {
        PDFSelectionPage *other = [[PDFSelectionPage alloc] init];
        other->_page = [entry->_page retain];
        other->_ranges = [entry->_ranges mutableCopy];
        [copy->_darlingState->selectionPages addObject:other];
        [other release];
    }
    return copy;
}

// The entry of a page; with add, a new one in page order when there is none.
- (PDFSelectionPage *)_entryForPage:(PDFPage *)page add:(BOOL)add
{
    NSUInteger pageIndex = [page _pageIndex];
    NSUInteger low = 0, high = [_darlingState->selectionPages count];
    while (low < high) {
        NSUInteger middle = low + (high - low) / 2;
        PDFSelectionPage *entry = [_darlingState->selectionPages objectAtIndex:middle];
        if ([entry->_page _pageIndex] < pageIndex)
            low = middle + 1;
        else
            high = middle;
    }
    for (; low < [_darlingState->selectionPages count]; low++) {
        PDFSelectionPage *entry = [_darlingState->selectionPages objectAtIndex:low];
        if (entry->_page == page)
            return entry;
        if ([entry->_page _pageIndex] != pageIndex)
            break;
    }
    if (!add)
        return nil;
    PDFSelectionPage *entry = [[[PDFSelectionPage alloc] init] autorelease];
    entry->_page = [page retain];
    entry->_ranges = [[NSMutableData alloc] init];
    [_darlingState->selectionPages insertObject:entry atIndex:low];
    return entry;
}

- (void)_addRange:(NSRange)range onPage:(PDFPage *)page
{
    NSString *string = [[page _pageText] string];
    if (range.location >= [string length] || range.length == 0)
        return;
    range.length = MIN(range.length, [string length] - range.location);
    range = [string rangeOfComposedCharacterSequencesForRange:range];
    [[self _entryForPage:page add:YES] addRange:range];
}

- (BOOL)_getPage:(PDFPage **)page location:(NSUInteger *)location atEnd:(BOOL)atEnd
{
    NSArray *entries = _darlingState->selectionPages;
    PDFSelectionPage *entry = atEnd ? [entries lastObject] : [entries firstObject];
    if (entry == nil)
        return NO;
    *page = entry->_page;
    *location = atEnd ? NSMaxRange([entry rangeAtIndex:[entry count] - 1]) : [entry rangeAtIndex:0].location;
    return YES;
}

- (NSArray *)pages
{
    NSMutableArray *pages = [NSMutableArray arrayWithCapacity:[_darlingState->selectionPages count]];
    for (PDFSelectionPage *entry in _darlingState->selectionPages)
        [pages addObject:entry->_page];
    return pages;
}

// Ranges and pages that are apart are on lines of their own.
- (NSString *)string
{
    NSMutableString *result = [NSMutableString string];
    for (PDFSelectionPage *entry in _darlingState->selectionPages) {
        @autoreleasepool {
            NSString *string = [[entry->_page _pageText] string];
            for (NSUInteger i = 0; i < [entry count]; i++)
                PDFAppendText(result, [string substringWithRange:[entry rangeAtIndex:i]]);
        }
    }
    return result;
}

- (CGRect)boundsForPage:(PDFPage *)page
{
    PDFSelectionPage *entry = [self _entryForPage:page add:NO];
    if (entry == nil)
        return CGRectZero;
    PDFPageText *text = [entry->_page _pageText];
    NSString *string = [text string];
    CGRect result = CGRectZero;
    BOOL found = NO;
    for (NSUInteger i = 0; i < [entry count]; i++) {
        NSRange range = [entry rangeAtIndex:i];
        for (NSUInteger u = range.location; u < NSMaxRange(range); u++) {
            if ([string characterAtIndex:u] == '\n')
                continue;
            CGRect bounds = [text boundsAtIndex:u];
            result = found ? CGRectUnion(result, bounds) : bounds;
            found = YES;
        }
    }
    return result;
}

- (NSColor *)color
{
    return _darlingState->color;
}

- (void)setColor:(NSColor *)color
{
    NSColor *next = [color copy];
    [_darlingState->color release];
    _darlingState->color = next;
}

- (void)drawForPage:(PDFPage *)page active:(BOOL)active
{
    [self drawForPage:page withBox:kPDFDisplayBoxCropBox active:active];
}

// One rectangle for the selected part of each line, multiplied onto what is there, so that black
// text stays black and white paper takes the colour.
- (void)drawForPage:(PDFPage *)page withBox:(PDFDisplayBox)box active:(BOOL)active
{
    PDFSelectionPage *entry = [self _entryForPage:page add:NO];
    CGContextRef context = [[NSGraphicsContext currentContext] CGContext];
    if (entry == nil || context == NULL)
        return;
    PDFPageText *text = [entry->_page _pageText];
    NSString *string = [text string];
    CGPoint origin = [page boundsForBox:box].origin;
    CGContextSaveGState(context);
    CGContextSetBlendMode(context, kCGBlendModeMultiply);
    CGContextTranslateCTM(context, -origin.x, -origin.y);
    [(_darlingState->color ?: (active ? [NSColor selectedTextBackgroundColor] : [NSColor secondarySelectedControlColor])) setFill];
    for (NSUInteger i = 0; i < [entry count]; i++) {
        NSRange range = [entry rangeAtIndex:i];
        CGRect line = CGRectZero;
        for (NSUInteger u = range.location; u <= NSMaxRange(range); u++) {
            if (u < NSMaxRange(range) && [string characterAtIndex:u] != '\n') {
                CGRect bounds = [text boundsAtIndex:u];
                line = CGRectIsEmpty(line) ? bounds : CGRectUnion(line, bounds);
            } else if (!CGRectIsEmpty(line)) {
                CGContextFillRect(context, line);
                line = CGRectZero;
            }
        }
    }
    CGContextRestoreGState(context);
}

// A selection of another document is not added.
- (void)addSelection:(PDFSelection *)selection
{
    if (selection == nil || selection == self)
        return;
    PDFDocument *document = objc_loadWeak(&_darlingState->document);
    for (PDFSelectionPage *entry in selection->_darlingState->selectionPages) {
        PDFDocument *other = [entry->_page document];
        if (document != nil && other != nil && other != document)
            continue;
        PDFSelectionPage *mine = [self _entryForPage:entry->_page add:YES];
        for (NSUInteger i = 0; i < [entry count]; i++)
            [mine addRange:[entry rangeAtIndex:i]];
    }
}

- (void)addSelections:(NSArray *)selections
{
    for (PDFSelection *selection in selections)
        [self addSelection:selection];
}

// One selection for the selected part of each line, in content order.
- (NSArray *)selectionsByLine
{
    NSMutableArray *lines = [NSMutableArray array];
    for (PDFSelectionPage *entry in _darlingState->selectionPages) {
        @autoreleasepool {
            NSString *string = [[entry->_page _pageText] string];
            PDFSelection *line = nil;
            NSUInteger lineEnd = 0;
            for (NSUInteger i = 0; i < [entry count]; i++) {
                NSRange range = [entry rangeAtIndex:i];
                for (NSUInteger start = range.location; start < NSMaxRange(range); ) {
                    NSRange newline = [string rangeOfString:@"\n" options:NSLiteralSearch
                                                      range:NSMakeRange(start, NSMaxRange(range) - start)];
                    NSUInteger end = newline.location == NSNotFound ? NSMaxRange(range) : newline.location;
                    if (end > start) {
                        if (line == nil || [string rangeOfString:@"\n" options:NSLiteralSearch
                                range:NSMakeRange(lineEnd, start - lineEnd)].location != NSNotFound) {
                            line = [[[PDFSelection alloc] initWithDocument:objc_loadWeak(&_darlingState->document)] autorelease];
                            [lines addObject:line];
                        }
                        [line _addRange:NSMakeRange(start, end - start) onPage:entry->_page];
                        lineEnd = end;
                    }
                    start = end + 1;
                }
            }
        }
    }
    return lines;
}

- (NSUInteger)numberOfTextRangesOnPage:(PDFPage *)page
{
    return [[self _entryForPage:page add:NO] count];
}

- (NSRange)rangeAtIndex:(NSUInteger)index onPage:(PDFPage *)page
{
    PDFSelectionPage *entry = [self _entryForPage:page add:NO];
    if (index >= [entry count])
        return NSMakeRange(NSNotFound, 0);
    return [entry rangeAtIndex:index];
}

// Grows by a number of characters, on into the following or preceding pages.
- (void)_extendBy:(NSInteger)count atEnd:(BOOL)atEnd
{
    PDFPage *page;
    NSUInteger location;
    if (count <= 0 || ![self _getPage:&page location:&location atEnd:atEnd])
        return;
    PDFDocument *document = objc_loadWeak(&_darlingState->document);
    NSUInteger remaining = count;
    while (page != nil) {
        @autoreleasepool {
            NSUInteger length = [[[page _pageText] string] length];
            NSUInteger available = atEnd ? (location < length ? length - location : 0) : location;
            NSUInteger taken = MIN(remaining, available);
            [self _addRange:NSMakeRange(atEnd ? location : location - taken, taken) onPage:page];
            remaining -= taken;
        }
        NSUInteger pageIndex = [page _pageIndex];
        if (remaining == 0 || pageIndex == NSNotFound || (!atEnd && pageIndex == 0))
            break;
        page = [document pageAtIndex:atEnd ? pageIndex + 1 : pageIndex - 1];
        location = atEnd ? 0 : [[[page _pageText] string] length];
    }
}

- (void)extendSelectionAtEnd:(NSInteger)succeed
{
    [self _extendBy:succeed atEnd:YES];
}

- (void)extendSelectionAtStart:(NSInteger)precede
{
    [self _extendBy:precede atEnd:NO];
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
