// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Where the pages of a PDFView lie, at scale 1. The sizes are those observed on macOS 26.7.3 for three pages of
// different sizes. Test: tests/src/pdfkit_view_layout.m

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import "PDFViewInternal.h"
#include <math.h>

@implementation PDFView (DarlingGeometry)

- (BOOL)_darlingIsContinuous
{
    return [self displayMode] == kPDFDisplaySinglePageContinuous || [self displayMode] == kPDFDisplayTwoUpContinuous;
}

- (BOOL)_darlingIsTwoUp
{
    return [self displayMode] == kPDFDisplayTwoUp || [self displayMode] == kPDFDisplayTwoUpContinuous;
}

- (NSEdgeInsets)_darlingBreakMargins
{
    return [self displaysPageBreaks] ? [self pageBreakMargins] : NSEdgeInsetsMake(0, 0, 0, 0);
}

// The pages in the row of a page. As a book, the cover has a row to itself.
- (NSRange)_darlingRowOfPageAtIndex:(NSUInteger)index
{
    NSUInteger count = [[self document] pageCount];
    if (![self _darlingIsTwoUp])
        return NSMakeRange(index, 1);
    if ([self displaysAsBook] && index == 0)
        return NSMakeRange(0, 1);
    NSUInteger shift = [self displaysAsBook] ? 1 : 0;
    NSUInteger first = (index - shift) / 2 * 2 + shift;
    return NSMakeRange(first, MIN((NSUInteger)2, count - first));
}

- (CGFloat)_darlingWidestPage
{
    CGFloat widest = 0;
    for (NSUInteger i = 0; i < [[self document] pageCount]; i++)
        widest = fmax(widest, [self _darlingSizeOfPage:[[self document] pageAtIndex:i]].width);
    return widest;
}

// A continuous row has the margins once, around the widest page of the document. A row shown alone has them around each
// page and once more around all of it.
- (NSSize)_darlingRowSizeForPageAtIndex:(NSUInteger)index
{
    return [self _darlingRowSizeForPageAtIndex:index widest:[self _darlingIsContinuous] ? [self _darlingWidestPage] : 0];
}

- (NSSize)_darlingRowSizeForPageAtIndex:(NSUInteger)index widest:(CGFloat)widest
{
    NSEdgeInsets margins = [self _darlingBreakMargins];
    CGFloat across = margins.left + margins.right, down = margins.top + margins.bottom;
    NSRange row = [self _darlingRowOfPageAtIndex:index];
    CGFloat width = 0, height = 0;
    for (NSUInteger i = row.location; i < NSMaxRange(row); i++) {
        NSSize page = [self _darlingSizeOfPage:[[self document] pageAtIndex:i]];
        width += page.width + across;
        height = fmax(height, page.height);
    }
    if (![self _darlingIsContinuous])
        return NSMakeSize(width + across, height + 2 * down);
    // GUESS for a book: both columns as wide as the widest page; macOS gave another width there
    width = (widest + across) * ([self _darlingIsTwoUp] ? 2 : 1);
    return NSMakeSize(width, height + down);
}

// What the document view holds: all rows in the continuous modes, else the row of the current page.
- (NSSize)_darlingDocumentSize
{
    PDFDocument *document = [self document];
    NSUInteger current = [self currentPage] != nil ? [document indexForPage:[self currentPage]] : NSNotFound;
    if (current == NSNotFound)
        return NSZeroSize;
    if (![self _darlingIsContinuous])
        return [self _darlingRowSizeForPageAtIndex:current];
    NSEdgeInsets margins = [self _darlingBreakMargins];
    // two up, the margins above and below all rows come once more
    CGFloat height = [self _darlingIsTwoUp] ? margins.top + margins.bottom : 0, width = 0;
    CGFloat widest = [self _darlingWidestPage];
    for (NSUInteger i = 0; i < [document pageCount]; i = NSMaxRange([self _darlingRowOfPageAtIndex:i])) {
        NSSize row = [self _darlingRowSizeForPageAtIndex:i widest:widest];
        width = row.width;
        height += row.height;
    }
    // GUESS for the width: macOS was only seen to round a height up
    return NSMakeSize(ceil(width), ceil(height));
}

// The document view is not flipped: the first row is at the top, the highest y.
- (NSRect)_darlingRowRectInDocument:(NSUInteger)index
{
    NSSize document = [self _darlingDocumentSize];
    if (![self _darlingIsContinuous])
        return NSMakeRect(0, 0, document.width, document.height);
    // GUESS: two up, the extra margins are one above the first row and one below the last
    CGFloat top = [self _darlingIsTwoUp] ? [self _darlingBreakMargins].top : 0;
    NSSize row = NSZeroSize;
    CGFloat widest = [self _darlingWidestPage];
    for (NSUInteger i = 0; i <= index; i = NSMaxRange([self _darlingRowOfPageAtIndex:i])) {
        row = [self _darlingRowSizeForPageAtIndex:i widest:widest];
        top += row.height;
    }
    return NSMakeRect(0, document.height - top, document.width, row.height);
}

// GUESS throughout: macOS was only seen to give the sizes. A page is centred in its column, and in its row when the
// row's other page is higher; a row shown alone has the outer margins at its edges.
- (NSRect)_darlingPageRectInDocument:(NSUInteger)index
{
    NSEdgeInsets margins = [self _darlingBreakMargins];
    NSSize page = [self _darlingSizeOfPage:[[self document] pageAtIndex:index]];
    NSRect row = [self _darlingRowRectInDocument:index];
    NSRange pages = [self _darlingRowOfPageAtIndex:index];
    // a row shown alone has the margins twice
    CGFloat times = [self _darlingIsContinuous] ? 1 : 2;
    CGFloat x = margins.left, inner = row.size.height - times * (margins.top + margins.bottom);
    if ([self _darlingIsContinuous]) {
        CGFloat widest = [self _darlingWidestPage], column = widest + margins.left + margins.right;
        // as a book, the cover is in the right column
        BOOL right = [self _darlingIsTwoUp] &&
            (pages.location == index ? [self displaysAsBook] && index == 0 : YES);
        x += (right ? column : 0) + (widest - page.width) * 0.5;
    } else {
        x += margins.left;
        for (NSUInteger i = pages.location; i < index; i++)
            x += [self _darlingSizeOfPage:[[self document] pageAtIndex:i]].width + margins.left + margins.right;
    }
    CGFloat y = row.origin.y + times * margins.bottom + (inner - page.height) * 0.5;
    return NSMakeRect(x, y, page.width, page.height);
}

@end
