// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Which item of the table of contents a selection falls in.
// Test: tests/src/pdfkit_outline_item.m

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFDestination.h>
#import <PDFKit/PDFOutline.h>
#import "PDFPageInternal.h"
#import "PDFSelectionInternal.h"

@implementation PDFDocument (OutlineItem)

// Inferred from the documentation: the item whose destination comes last at or before the first
// selected character, by page and then down the page; of equal ones the last one read depth first.
- (PDFOutline *)outlineItemForSelection:(PDFSelection *)selection
{
    PDFPage *page = nil;
    NSUInteger location = 0;
    if (![selection _getPage:&page location:&location atEnd:NO] || [page document] != self)
        return nil;
    // a destination may be on the baseline, so anywhere in the character's box still counts
    CGFloat bottom = CGRectGetMinY([page characterBoundsAtIndex:location]);
    NSUInteger selected = [page _pageIndex], foundPage = 0;
    CGFloat foundY = 0;
    PDFOutline *found = nil, *root = [self outlineRoot];
    NSMutableArray *stack = [NSMutableArray array];
    if (root != nil)
        [stack addObject:root];
    while ([stack count] > 0) {
        PDFOutline *item = [[[stack lastObject] retain] autorelease];
        [stack removeLastObject];
        // the first child goes on last, to be read next
        for (NSUInteger i = [item numberOfChildren]; i > 0; i--)
            [stack addObject:[item childAtIndex:i - 1]];
        PDFDestination *destination = item != root ? [item destination] : nil;
        PDFPage *target = [destination page];
        // not indexForPage:, which searches the pages one by one
        if (target == nil || [target document] != self)
            continue;
        NSUInteger index = [target _pageIndex];
        CGFloat y = [destination point].y;
        // an earlier page than the found one cannot win, and needs no page box
        if (index < foundPage || index > selected || (index == selected && !(y >= bottom)))
            continue;
        // no vertical point (a huge value) is the top of the page
        y = fmin(y, CGRectGetMaxY([target boundsForBox:kPDFDisplayBoxCropBox]));
        if (found == nil || index > foundPage || (index == foundPage && y <= foundY)) {
            found = item;
            foundPage = index;
            foundY = y;
        }
    }
    return found;
}

@end
