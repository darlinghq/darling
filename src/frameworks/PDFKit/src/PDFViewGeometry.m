// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Where the pages of a PDFView lie, at scale 1. Sizes and places as observed on macOS 26.7.3 (x86_64), values only, for
// pages of different sizes. Tests: tests/src/pdfkit_view_layout.m, tests/src/pdfkit_view_mac.m

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import "PDFViewInternal.h"
#include <math.h>
#include <stdlib.h>

unsigned DarlingPDFGeometryGeneration;

@implementation PDFView (DarlingGeometry)

- (BOOL)_darlingIsContinuous
{
    return [self displayMode] == kPDFDisplaySinglePageContinuous || [self displayMode] == kPDFDisplayTwoUpContinuous;
}

// GUESS: two up, the direction is not looked at; only single pages side by side were measured.
- (BOOL)_darlingIsHorizontal
{
    return [self displayMode] == kPDFDisplaySinglePageContinuous && [self displayDirection] == kPDFDisplayDirectionHorizontal;
}

// Observed on macOS 26.7.3: one below the other, a single page has one column only. GUESS: also as a book.
- (BOOL)_darlingIsTwoUp
{
    if ([self displayMode] == kPDFDisplayTwoUpContinuous)
        return [[self document] pageCount] > 1;
    return [self displayMode] == kPDFDisplayTwoUp;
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

- (void)_darlingDropLayout
{
    if (_darlingState != NULL)
        _darlingState->cached = NO;
}

// A continuous row has the margins once, around the widest page of the document. A row shown alone has them around each
// page and once more around all of it.
- (const struct DarlingPDFViewState *)_darlingLayout
{
    struct DarlingPDFViewState *state = _darlingState;
    if (state == NULL || (state->cached && state->generation == DarlingPDFGeometryGeneration))
        return state;
    PDFDocument *document = [self document];
    NSUInteger count = [document pageCount];
    NSEdgeInsets margins = [self _darlingBreakMargins];
    CGFloat across = margins.left + margins.right, down = margins.top + margins.bottom;
    BOOL continuous = [self _darlingIsContinuous], twoUp = [self _darlingIsTwoUp];
    state->places = reallocf(state->places, MAX(count, (NSUInteger)1) * sizeof *state->places);
    state->count = state->places != NULL ? count : 0;
    state->widest = 0;
    state->content = NSZeroSize;
    // the pages' own sizes first; the rows take their place below
    for (NSUInteger i = 0; i < state->count; i++) {
        state->places[i].size = [self _darlingSizeOfPage:[document pageAtIndex:i]];
        state->widest = fmax(state->widest, state->places[i].size.width);
    }
    // GUESS for a book: both columns as wide as the widest page; macOS gave another width there
    CGFloat columns = (state->widest + across) * (twoUp ? 2 : 1);
    // two up, the margins above and below all rows come once more
    CGFloat total = twoUp ? down : 0;
    NSRange row;
    for (NSUInteger first = 0; first < state->count; first = NSMaxRange(row)) {
        row = [self _darlingRowOfPageAtIndex:first];
        CGFloat width = 0, height = 0;
        for (NSUInteger i = row.location; i < NSMaxRange(row); i++) {
            width += state->places[i].size.width + across;
            height = fmax(height, state->places[i].size.height);
        }
        NSSize size = continuous ? NSMakeSize(columns, height + down) : NSMakeSize(width + across, height + 2 * down);
        for (NSUInteger i = row.location; i < NSMaxRange(row); i++)
            state->places[i] = (DarlingPDFPagePlace){NSMakeRect(0, 0, size.width, size.height), size};
        total += size.height;
    }
    if ([self _darlingIsHorizontal] && state->count > 0) {
        // the document is all pages side by side and as high as the tallest; a page's size is as wide as all of them
        CGFloat left = 0, width = 0, tallest = 0;
        for (NSUInteger i = 0; i < state->count; i++) {
            NSSize page = [self _darlingSizeOfPage:[document pageAtIndex:i]];
            width += page.width + across;
            tallest = fmax(tallest, page.height);
        }
        // GUESS for both: macOS was only seen to round a height up
        state->content = NSMakeSize(ceil(width), ceil(tallest + down));
        for (NSUInteger i = 0; i < state->count; i++) {
            NSSize page = [self _darlingSizeOfPage:[document pageAtIndex:i]];
            state->places[i].row = NSMakeRect(left, 0, page.width + across, state->content.height);
            state->places[i].size = NSMakeSize(width, page.height + down);
            left += page.width + across;
        }
    } else if (continuous && state->count > 0) {
        // GUESS for the width: macOS was only seen to round a height up
        state->content = NSMakeSize(ceil(columns), ceil(total));
        // The document view is not flipped: the first row is at the top, the highest y. The rows stand on each other from
        // the bottom at their own heights; what the content's height was rounded up by stays above them.
        // two up, the extra margins are one above the first row and one below the last
        CGFloat top = twoUp ? margins.top : 0;
        for (NSUInteger first = 0; first < state->count; first = NSMaxRange(row)) {
            row = [self _darlingRowOfPageAtIndex:first];
            top += state->places[first].size.height;
            for (NSUInteger i = row.location; i < NSMaxRange(row); i++)
                state->places[i].row = NSMakeRect(0, total - top, state->content.width,
                                                  state->places[i].size.height);
        }
    }
    state->cached = YES;
    state->generation = DarlingPDFGeometryGeneration;
    return state;
}

- (NSSize)_darlingRowSizeForPageAtIndex:(NSUInteger)index
{
    const struct DarlingPDFViewState *state = [self _darlingLayout];
    return state != NULL && index < state->count ? state->places[index].size : NSZeroSize;
}

// What the document view holds: all rows in the continuous modes, else the row of the current page.
- (NSSize)_darlingDocumentSize
{
    const struct DarlingPDFViewState *state = [self _darlingLayout];
    NSUInteger current = [self currentPage] != nil ? [[self document] indexForPage:[self currentPage]] : NSNotFound;
    if (state == NULL || current >= state->count)
        return NSZeroSize;
    return [self _darlingIsContinuous] ? state->content : state->places[current].size;
}

- (NSRect)_darlingRowRectInDocument:(NSUInteger)index
{
    const struct DarlingPDFViewState *state = [self _darlingLayout];
    return state != NULL && index < state->count ? state->places[index].row : NSZeroRect;
}

// A page is centred in its column. One page below the other, the pages of a row stand on the same bottom line; in a row
// shown alone each is centred in the row's height. Two up in a row shown alone, macOS put the second page half a point
// left of the sum of the sizes; that is not copied. GUESS: as a book, and side by side.
- (NSRect)_darlingPageRectInDocument:(NSUInteger)index
{
    const struct DarlingPDFViewState *state = [self _darlingLayout];
    if (state == NULL || index >= state->count)
        return NSZeroRect;
    NSEdgeInsets margins = [self _darlingBreakMargins];
    // out of the state before a page is asked for its size: one that calls back may have the layout made anew
    NSRect row = state->places[index].row;
    CGFloat widest = state->widest;
    NSSize page = [self _darlingSizeOfPage:[[self document] pageAtIndex:index]];
    NSRange pages = [self _darlingRowOfPageAtIndex:index];
    // a row shown alone has the margins twice
    CGFloat times = [self _darlingIsContinuous] ? 1 : 2;
    CGFloat x = margins.left, inner = row.size.height - times * (margins.top + margins.bottom);
    if ([self _darlingIsHorizontal]) {
        // GUESS: centred in the height of the tallest page
        x += row.origin.x;
    } else if ([self _darlingIsContinuous]) {
        CGFloat column = widest + margins.left + margins.right;
        // as a book, the cover is in the right column
        BOOL right = [self _darlingIsTwoUp] &&
            (pages.location == index ? [self displaysAsBook] && index == 0 : YES);
        x += (right ? column : 0) + (widest - page.width) * 0.5;
    } else {
        x += margins.left;
        for (NSUInteger i = pages.location; i < index; i++)
            x += [self _darlingSizeOfPage:[[self document] pageAtIndex:i]].width + margins.left + margins.right;
    }
    CGFloat y = row.origin.y + times * margins.bottom;
    if (![self _darlingIsContinuous] || [self _darlingIsHorizontal])
        y += (inner - page.height) * 0.5;
    return NSMakeRect(x, y, page.width, page.height);
}

// One row search, then the rows in sight: the continuous layouts stand in the order of their pages.
- (NSIndexSet *)_darlingPageIndexesInRect:(NSRect)rect
{
    const struct DarlingPDFViewState *state = [self _darlingLayout];
    NSMutableIndexSet *indexes = [NSMutableIndexSet indexSet];
    if (state == NULL || state->currentIndex >= state->count)
        return indexes;
    BOOL continuous = [self _darlingIsContinuous], horizontal = [self _darlingIsHorizontal];
    NSRange shown = continuous ? NSMakeRange(0, state->count) : [self _darlingRowOfPageAtIndex:state->currentIndex];
    NSUInteger first = shown.location, end = NSMaxRange(shown);
    while (continuous && first < end) {
        NSUInteger middle = first + (end - first) / 2;
        NSRect row = state->places[middle].row;
        if (horizontal ? NSMaxX(row) > NSMinX(rect) : NSMinY(row) < NSMaxY(rect))
            end = middle;
        else
            first = middle + 1;
    }
    for (NSUInteger i = first; i < NSMaxRange(shown) && i < state->count; i++) {
        NSRect row = state->places[i].row;
        if (continuous && (horizontal ? NSMinX(row) >= NSMaxX(rect) : NSMaxY(row) <= NSMinY(rect)))
            break;
        if (NSIntersectsRect([self _darlingPageRectInDocument:i], rect))
            [indexes addIndex:i];
    }
    return indexes;
}

// Observed on macOS (run 52037926606): the row comes first, by the distance along the scrolling direction alone; in it
// the page nearest across that direction (7 below page 1 two up, page 3, although page 2 is closer in a straight line).
// Rows touch here; macOS changed row between 1 and 7 points below a page. GUESS: at the boundary itself the later row
// wins, the one in sight below a corner that stands there; and pages as near across are told apart by straight
// distance. A page without a size never wins. One measured case differs: two up continuous after goToPage: to page 2,
// the corner is on this boundary here, giving page 2, while macOS, whose clip origin was a whole point there, answers
// page 0 at y -4.5.
- (NSUInteger)_darlingPageIndexNearest:(NSPoint)point among:(NSIndexSet *)indexes
{
    const struct DarlingPDFViewState *state = [self _darlingLayout];
    NSUInteger found = NSNotFound;
    NSRect foundRow = NSZeroRect;
    CGFloat closestRow = INFINITY, closestAcross = INFINITY, closest = INFINITY;
    BOOL horizontal = [self _darlingIsHorizontal];
    for (NSUInteger i = [indexes firstIndex]; i != NSNotFound && i < state->count; i = [indexes indexGreaterThanIndex:i]) {
        NSRect row = state->places[i].row;
        CGFloat rowAway = horizontal ? fmax(0, fmax(NSMinX(row) - point.x, point.x - NSMaxX(row)))
                                     : fmax(0, fmax(NSMinY(row) - point.y, point.y - NSMaxY(row)));
        // a conversion may leave a point beside the boundary it stands on
        if (rowAway < 0.001)
            rowAway = 0;
        NSRect page = [self _darlingPageRectInDocument:i];
        if (NSIsEmptyRect(page))
            continue;
        CGFloat dx = fmax(0, fmax(NSMinX(page) - point.x, point.x - NSMaxX(page)));
        CGFloat dy = fmax(0, fmax(NSMinY(page) - point.y, point.y - NSMaxY(page)));
        CGFloat across = horizontal ? dy : dx, away = dx * dx + dy * dy;
        if (rowAway < closestRow ||
            (rowAway == closestRow && (!NSEqualRects(row, foundRow) || across < closestAcross ||
                                       (across == closestAcross && away < closest)))) {
            foundRow = row;
            closestRow = rowAway;
            closestAcross = across;
            closest = away;
            found = i;
        }
    }
    return found;
}

// The page under the centre of what is visible, else the nearest one. The documentation does not say which of two
// visible pages is current: this is consistent with every wheel step of macOS run 52038278335, not proven to be the only
// such rule (the page with the most height in sight fits the single continuous steps too).
- (NSUInteger)_darlingCurrentPageIndexForVisibleRect:(NSRect)visible
{
    return [self _darlingPageIndexNearest:NSMakePoint(NSMidX(visible), NSMidY(visible))
                                    among:[self _darlingPageIndexesInRect:visible]];
}

@end
