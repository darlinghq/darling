// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The selection of a PDFView: setting it, showing it and copying it.
// Test: tests/src/pdfkit_view_selection.m

#import <PDFKit/PDFDocument.h>
#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFSelection.h>
#import "PDFViewInternal.h"
#import <AppKit/NSClipView.h>
#import <AppKit/NSMenuItem.h>
#import <AppKit/NSPasteboard.h>

@implementation PDFView (Selection)

- (void)setCurrentSelection:(PDFSelection *)selection animate:(BOOL)animate
{
    (void)animate;
    [self setCurrentSelection:selection];
}

- (void)clearSelection
{
    [self setCurrentSelection:nil];
}

- (void)selectAll:(id)sender
{
    (void)sender;
    [self setCurrentSelection:[[self document] selectionForEntireDocument]];
}

// A document that does not allow copying is found out by trying, which observers are told of.
- (void)copy:(id)sender
{
    (void)sender;
    if ([[[self currentSelection] pages] count] == 0)
        return;
    if (![[self document] allowsCopying]) {
        [self _postNotification:PDFViewCopyPermissionNotification];
        return;
    }
    NSPasteboard *board = [NSPasteboard generalPasteboard];
    [board declareTypes:[NSArray arrayWithObject:NSStringPboardType] owner:nil];
    [board setString:[[self currentSelection] string] forType:NSStringPboardType];
}

- (BOOL)validateMenuItem:(NSMenuItem *)item
{
    if ([item action] == @selector(copy:))
        return [[[self currentSelection] pages] count] > 0;
    return YES;
}

- (NSArray *)highlightedSelections
{
    return _darlingState != NULL ? _darlingState->highlighted : nil;
}

- (void)setHighlightedSelections:(NSArray *)selections
{
    if (_darlingState == NULL)
        return;
    NSArray *next = [selections copy];
    [_darlingState->highlighted release];
    _darlingState->highlighted = next;
    [_documentView setNeedsDisplay:YES];
}

- (BOOL)_darlingIsLaidOut:(PDFPage *)page
{
    if ([self _darlingIsContinuous])
        return YES;
    PDFDocument *document = [self document];
    NSUInteger current = [self currentPage] != nil ? [document indexForPage:[self currentPage]] : NSNotFound;
    return current != NSNotFound &&
        NSLocationInRange([document indexForPage:page], [self _darlingRowOfPageAtIndex:current]);
}

// Scrolls as little as brings the rectangle of a laid out page into sight; of a larger one its
// upper left corner is what is shown.
- (void)_darlingScrollToRect:(NSRect)rect onPage:(PDFPage *)page
{
    NSScrollView *scroll = _darlingState != NULL ? _darlingState->scrollView : nil;
    // an observer of the page turn may have replaced the document
    if ([scroll superview] != self || [[self document] indexForPage:page] == NSNotFound)
        return;
    NSRect target = [_documentView convertRect:[self convertRect:rect fromPage:page] fromView:self];
    NSClipView *clip = [scroll contentView];
    NSRect visible = [clip bounds];
    NSPoint origin = visible.origin;
    if (NSMaxX(target) > NSMaxX(visible))
        origin.x = NSMaxX(target) - visible.size.width;
    if (NSMinX(target) < origin.x)
        origin.x = NSMinX(target);
    if (NSMinY(target) < origin.y)
        origin.y = NSMinY(target);
    if (NSMaxY(target) > origin.y + visible.size.height)
        origin.y = NSMaxY(target) - visible.size.height;
    if (NSEqualPoints(origin, visible.origin))
        return;
    [clip setBoundsOrigin:[clip constrainScrollPoint:origin]];
    [scroll reflectScrolledClipView:clip];
}

// Shows the first page of a selection.
- (void)_darlingShowSelection:(PDFSelection *)selection turningPage:(BOOL)turn
{
    PDFDocument *document = [self document];
    PDFPage *page = [[selection pages] count] > 0 ? [[selection pages] objectAtIndex:0] : nil;
    if (page == nil || document == nil || [document indexForPage:page] == NSNotFound)
        return;
    [[selection retain] autorelease];
    [self _darlingPlaceIfStale];
    // a page that is not laid out is turned to first
    if (turn || ![self _darlingIsLaidOut:page])
        [self goToPage:page];
    [self _darlingScrollToRect:NSRectFromCGRect([selection boundsForPage:page]) onPage:page];
}

- (void)goToSelection:(PDFSelection *)selection
{
    [self _darlingShowSelection:selection turningPage:YES];
}

- (void)goToRect:(NSRect)rect onPage:(PDFPage *)page
{
    [[page retain] autorelease];
    PDFDocument *document = [self document];
    if (page == nil || document == nil || [document indexForPage:page] == NSNotFound ||
            !isfinite(rect.origin.x) || !isfinite(rect.origin.y) || !isfinite(rect.size.width) ||
            !isfinite(rect.size.height) || CGRectIsInfinite(NSRectToCGRect(rect)))
        return;
    [self _darlingPlaceIfStale];
    NSScrollView *scroll = _darlingState != NULL ? _darlingState->scrollView : nil;
    if ([scroll superview] == self && [self _darlingIsLaidOut:page]) {
        NSRect target = [_documentView convertRect:[self convertRect:rect fromPage:page] fromView:self];
        // half a view point of slack for rounding; the clip view's bounds are at scale 1
        CGFloat slack = 0.5 / _scaleFactor;
        NSRect visible = NSInsetRect([[scroll contentView] bounds], -slack, -slack);
        if (NSMinX(target) >= NSMinX(visible) && NSMaxX(target) <= NSMaxX(visible) &&
                NSMinY(target) >= NSMinY(visible) && NSMaxY(target) <= NSMaxY(visible))
            return;
    }
    [self goToPage:page];
    [self _darlingScrollToRect:rect onPage:page];
}

- (void)scrollSelectionToVisible:(id)sender
{
    (void)sender;
    [self _darlingShowSelection:[self currentSelection] turningPage:NO];
}

@end
