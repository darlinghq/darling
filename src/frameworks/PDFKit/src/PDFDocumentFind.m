// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The search that returns at once. It takes one page in each turn of the main queue, so that events
// are handled in between, and everything it tells of arrives on the main thread.
// Test: tests/src/pdfkit_find.m

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFSelection.h>
#import "PDFPageInternal.h"
#include <dispatch/dispatch.h>

@interface PDFDocumentFind : NSObject
{
@public
    NSArray *_strings;
    NSStringCompareOptions _options;
    NSUInteger _nextPage;
    BOOL _begun;
}
@end

@implementation PDFDocumentFind

- (void)dealloc
{
    [_strings release];
    [super dealloc];
}

@end

@implementation PDFDocument (Find)

- (BOOL)isFinding
{
    return [self _reader]->_find != nil;
}

- (void)_darlingPost:(NSNotificationName)name to:(SEL)method info:(NSDictionary *)info
{
    NSNotification *notification = [NSNotification notificationWithName:name object:self userInfo:info];
    id delegate = [self delegate];
    if ([delegate respondsToSelector:method])
        [delegate performSelector:method withObject:notification];
    [[NSNotificationCenter defaultCenter] postNotification:notification];
}

// The end of every search, also a cancelled one: told of once for each beginning told of.
- (void)cancelFindString
{
    PDFDocumentReader *reader = [self _reader];
    PDFDocumentFind *find = [reader->_find autorelease];
    reader->_find = nil;
    if (find != nil && find->_begun)
        [self _darlingPost:PDFDocumentDidEndFindNotification to:@selector(documentDidEndDocumentFind:) info:nil];
}

// The block keeps the document and the search; what a page allocates goes with its step.
- (void)_darlingContinueFind:(PDFDocumentFind *)find
{
    dispatch_async(dispatch_get_main_queue(), ^{
        @autoreleasepool {
            [self _darlingFindStep:find];
        }
    });
}

// Any call out may cancel the search or start another one, after which this one says nothing more.
- (void)_darlingFindStep:(PDFDocumentFind *)find
{
    PDFDocumentReader *reader = [self _reader];
    if (reader->_find != find)
        return;
    if (!find->_begun) {
        find->_begun = YES;
        [self _darlingPost:PDFDocumentDidBeginFindNotification to:@selector(documentDidBeginDocumentFind:) info:nil];
        if (reader->_find != find)
            return;
    }
    NSUInteger index = find->_nextPage++;
    if (index >= [self pageCount]) {
        [self cancelFindString];
        return;
    }
    NSDictionary *info = [NSDictionary dictionaryWithObject:[NSNumber numberWithUnsignedInteger:index]
                                                     forKey:PDFDocumentPageIndexKey];
    [self _darlingPost:PDFDocumentDidBeginPageFindNotification to:@selector(documentDidBeginPageFind:) info:info];
    if (reader->_find != find)
        return;
    PDFPage *page = [self pageAtIndex:index];
    NSMutableArray *found = [NSMutableArray array];
    for (NSString *string in find->_strings)
        [self _addMatchesOfString:string options:find->_options onPage:page to:found];
    [found sortWithOptions:NSSortStable usingComparator:^NSComparisonResult(id first, id second) {
        NSUInteger a = [first rangeAtIndex:0 onPage:page].location, b = [second rangeAtIndex:0 onPage:page].location;
        return a < b ? NSOrderedAscending : a > b ? NSOrderedDescending : NSOrderedSame;
    }];
    for (PDFSelection *selection in found) {
        id delegate = [self delegate];
        if ([delegate respondsToSelector:@selector(didMatchString:)])
            [delegate didMatchString:selection];
        if (reader->_find != find)
            return;
        [self _darlingPost:PDFDocumentDidFindMatchNotification to:@selector(documentDidFindMatch:)
                      info:[NSDictionary dictionaryWithObject:selection forKey:PDFDocumentFoundSelectionKey]];
        if (reader->_find != find)
            return;
    }
    [self _darlingPost:PDFDocumentDidEndPageFindNotification to:@selector(documentDidEndPageFind:) info:info];
    if (reader->_find == find)
        [self _darlingContinueFind:find];
}

- (void)beginFindStrings:(NSArray *)strings withOptions:(NSStringCompareOptions)options
{
    PDFDocumentReader *reader = [self _reader];
    [self cancelFindString];
    // an observer of that end has started a later search, which stands
    if (reader->_find != nil)
        return;
    PDFDocumentFind *find = [[PDFDocumentFind alloc] init];
    find->_strings = [[NSArray alloc] initWithArray:strings copyItems:YES];
    find->_options = options;
    reader->_find = find;
    [self _darlingContinueFind:find];
}

- (void)beginFindString:(NSString *)string withOptions:(NSStringCompareOptions)options
{
    [self beginFindStrings:string != nil ? [NSArray arrayWithObject:string] : [NSArray array] withOptions:options];
}

@end
