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

#import <PDFKit/PDFView.h>
#import <PDFKit/PDFActionGoTo.h>
#import <PDFKit/PDFActionNamed.h>
#import <PDFKit/PDFActionURL.h>
#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFSelection.h>
#import <PDFKit/PDFViewLayout.h>
#import "PDFViewInternal.h"
#import "PDFPageInternal.h"
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#include <math.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/pdfkit_documented_constants.m
NSNotificationName const PDFViewAnnotationHitNotification = @"PDFViewAnnotationHit";
NSNotificationName const PDFViewAnnotationWillHitNotification = @"PDFViewAnnotationWillHit";
NSNotificationName const PDFViewChangedHistoryNotification = @"PDFViewChangedHistory";
NSNotificationName const PDFViewCopyPermissionNotification = @"PDFViewCopyPermission";
NSNotificationName const PDFViewDisplayBoxChangedNotification = @"PDFViewDisplayBoxChanged";
NSNotificationName const PDFViewDisplayModeChangedNotification = @"PDFViewDisplayModeChanged";
// Private, posted by nothing here yet. Test: tests/src/app_string_constants_6.m
NSNotificationName const PDFTextSelectionMenuDidChangeScrollPosition = @"PDFTextSelectionMenuDidChangeScrollPosition";
NSNotificationName const PDFTextSelectionMenuWillChangeScrollPosition = @"PDFTextSelectionMenuWillChangeScrollPosition";
// Test: tests/src/pdfkit_documented_constants.m
NSNotificationName const PDFViewPrintPermissionNotification = @"PDFViewPrintPermission";
NSNotificationName const PDFViewScaleChangedNotification = @"PDFViewScaleChanged";

// The documentation gives no string values for these notification names. They are the strings macOS
// 26.7.3 and 10.14.4 report for these constants (black-box observation); they do not follow the
// symbol names. Test: tests/src/pdfkit_constants.m
NSNotificationName const PDFViewDocumentChangedNotification = @"PDFViewChangedDocument";
NSNotificationName const PDFViewPageChangedNotification = @"PDFViewChangedPage";
NSNotificationName const PDFViewSelectionChangedNotification = @"PDFViewSelectionChanged";
NSNotificationName const PDFViewVisiblePagesChangedNotification = @"PDFViewVisiblePagesChanged";
// Exported string observed via dlsym on Apple PDFKit. Test: tests/src/pdfkit_preview_constants.m
NSNotificationName const PDFViewAnnotationsDidChangeNotification = @"PDFViewAnnotationsDidChange";

static NSInteger pageRotation90(PDFPage *page)
{
    NSInteger r = [page rotation] % 360;
    if (r < 0)
        r += 360;
    return ((r + 45) / 90 * 90) % 360;
}

static NSSize rotatedBoxSize(CGRect boxRect, NSInteger rot)
{
    return (rot == 90 || rot == 270)
        ? NSMakeSize(boxRect.size.height, boxRect.size.width)
        : NSMakeSize(boxRect.size.width, boxRect.size.height);
}

static NSRect standardizeCorners(NSPoint a, NSPoint b)
{
    CGFloat minX = fmin(a.x, b.x), minY = fmin(a.y, b.y);
    return NSMakeRect(minX, minY, fabs(b.x - a.x), fabs(b.y - a.y));
}

// PDFAnnotationController.m
@interface PDFView (DarlingAnnotationKit)
- (void)_darlingSyncAnnotationController;
@end

// Declared here for what comes before them.
@interface PDFView (DarlingLayingOut)
- (void)_layoutPageView;
- (void)_postNotification:(NSNotificationName)name;
- (PDFPage *)_darlingPageAtPoint:(NSPoint)point nearest:(BOOL)nearest;
- (void)_darlingPlaceIfStale;
- (NSArray<PDFPage *> *)_darlingVisiblePages;
- (NSRect)_pageRectInView:(PDFPage *)page;
@end

@implementation PDFView

- (void)_initDefaults
{
    _displayMode = kPDFDisplaySinglePageContinuous;
    _displayBox = kPDFDisplayBoxCropBox;
    _displaysPageBreaks = YES;
    // Observed on macOS 26.7.3: 4 on the left and right, 4.75 above and below.
    _pageBreakMargins = NSEdgeInsetsMake(4.75, 4.0, 4.75, 4.0);
    _autoScales = NO;
    _scaleFactor = 1.0;
    _minScaleFactor = 0.1;
    _maxScaleFactor = 20.0;
    _backgroundColor = [[NSColor grayColor] retain];
    _darlingState = calloc(1, sizeof *_darlingState);
    // of every document: the one shown may change. dealloc takes the view off again.
    for (NSString *name in [NSArray arrayWithObjects:PDFPageAnnotationAddedNotification,
            PDFPageAnnotationRemovedNotification, PDFAnnotationPropertiesChangedNotification, nil]) {
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(_darlingAnnotationsChanged:)
                                                     name:name object:nil];
    }
}

// The object is the page, or the annotation that changed.
- (void)_darlingAnnotationsChanged:(NSNotification *)notification
{
    id object = [notification object];
    PDFPage *page = [object isKindOfClass:[PDFPage class]] ? object : [(PDFAnnotation *)object page];
    if (_document != nil && [page document] == _document)
        [self annotationsChangedOnPage:page];
}

// Draws the page again if it is in sight. GUESS: the notification of the view goes with every change.
- (void)annotationsChangedOnPage:(PDFPage *)page
{
    if (_document == nil || [page document] != _document)
        return;
    if ([[self _darlingVisiblePages] indexOfObjectIdenticalTo:page] != NSNotFound)
        [self setNeedsDisplayInRect:[self _pageRectInView:page]];
    [self _postNotification:PDFViewAnnotationsDidChangeNotification];
}

- (NSScrollView *)_darlingScrollView
{
    return _darlingState != NULL ? _darlingState->scrollView : nil;
}

// What of the document view is in sight; empty while nothing is placed.
- (NSRect)_darlingVisibleRect
{
    struct DarlingPDFViewState *state = _darlingState;
    if (state == NULL || _document == nil || [state->scrollView superview] != self ||
        state->currentIndex >= [_document pageCount])
        return NSZeroRect;
    return [[state->scrollView contentView] bounds];
}

// Places the views first where a page was turned without a redisplay, so that new places are not compared with the old
// frame. Cheap while nothing changed.
- (void)_darlingPlaceIfStale
{
    struct DarlingPDFViewState *state = _darlingState;
    if (state == NULL || state->layingOut || _document == nil || _currentPage == nil ||
        [state->scrollView superview] != self)
        return;
    const struct DarlingPDFViewState *layout = [self _darlingLayout];
    NSUInteger index = state->shownPage == _currentPage && state->currentIndex < layout->count
                           ? state->currentIndex
                           : [_document indexForPage:_currentPage];
    if (index >= layout->count)
        return;
    NSSize size = [self _darlingIsContinuous] ? layout->content : layout->places[index].size;
    if (!NSEqualSizes([_documentView frame].size, size))
        [self _layoutPageView];
}

// The visible pages; what an override of visiblePages answers is its own affair.
- (NSArray<PDFPage *> *)_darlingVisiblePages
{
    [self _darlingPlaceIfStale];
    NSRect visible = [self _darlingVisibleRect];
    // GUESS: with nothing placed, or a view without a size, the current page
    if (NSIsEmptyRect(visible))
        return (_currentPage != nil) ? [NSArray arrayWithObject:_currentPage] : [NSArray array];
    NSIndexSet *indexes = [self _darlingPageIndexesInRect:visible];
    NSMutableArray *pages = [NSMutableArray arrayWithCapacity:[indexes count]];
    for (NSUInteger i = [indexes firstIndex]; i != NSNotFound; i = [indexes indexGreaterThanIndex:i])
        [pages addObject:[_document pageAtIndex:i]];
    return pages;
}

// Runs work that changes several things, so that the visible pages are told of once, after it.
- (void)_darlingHoldingNotes:(void (^)(void))work
{
    struct DarlingPDFViewState *state = _darlingState;
    if (state != NULL)
        state->holdingNotes++;
    @try {
        work();
    } @finally {
        if (state != NULL)
            state->holdingNotes--;
    }
}

// The page at a point of the view: with nearest, else only one the point is on.
- (PDFPage *)_darlingPageAtPoint:(NSPoint)point nearest:(BOOL)nearest
{
    if (_currentPage == nil)
        return nil;
    [self _darlingPlaceIfStale];
    if (NSIsEmptyRect([self _darlingVisibleRect]))
        return (nearest || NSPointInRect(point, [self _pageRectInView:_currentPage])) ? _currentPage : nil;
    // the pages laid out: all of them in the continuous modes, else those of the current page's row
    const struct DarlingPDFViewState *state = [self _darlingLayout];
    NSRange pages = [self _darlingIsContinuous] ? NSMakeRange(0, state->count)
                                                : [self _darlingRowOfPageAtIndex:state->currentIndex];
    NSPoint inDocument = [_documentView convertPoint:point fromView:self];
    NSUInteger index = NSNotFound;
    if (nearest) {
        index = [self _darlingPageIndexNearest:inDocument among:[NSIndexSet indexSetWithIndexesInRange:pages]];
    } else {
        for (NSUInteger i = pages.location; i < NSMaxRange(pages) && index == NSNotFound; i++) {
            if (NSPointInRect(inDocument, [self _darlingPageRectInDocument:i]))
                index = i;
        }
    }
    return index != NSNotFound ? [_document pageAtIndex:index] : nil;
}

// Posts when the visible pages are others than last told of. Observed on macOS (run 52037926606): its notification came
// late and merged while scrolling, sometimes without a change. Here it stays immediate.
- (void)_darlingNoteVisiblePages
{
    struct DarlingPDFViewState *state = _darlingState;
    if (state == NULL || state->layingOut || state->holdingNotes > 0)
        return;
    // held while finding them: placing the views on the way must not come back here
    __block NSArray *pages = nil;
    [self _darlingHoldingNotes:^{ pages = [self _darlingVisiblePages]; }];
    if ([pages count] == [state->notedPages count] && (state->notedPages == nil || [pages isEqualToArray:state->notedPages]))
        return;
    [state->notedPages release];
    state->notedPages = [pages retain];
    [self _postNotification:PDFViewVisiblePagesChangedNotification];
}

// The clip view moved, by the user or by code: what is in sight may be other pages.
- (void)_darlingClipBoundsChanged:(NSNotification *)notification
{
    (void)notification;
    struct DarlingPDFViewState *state = _darlingState;
    if (state == NULL || state->layingOut || _document == nil)
        return;
    [self _darlingPlaceIfStale];
    [self _darlingNoteVisiblePages];
}

// Observed on macOS (run 52038278335): in the continuous modes the current page changes at once on a mouse wheel step,
// with one notification per change, and never on a scroll by code, not even 1.5 s later. Only a scroll that moved
// something comes here.
- (void)_darlingUserScrolled
{
    struct DarlingPDFViewState *state = _darlingState;
    // placing the views calls the scroll view's own scrolling, which is no user's
    if (state == NULL || state->layingOut || _document == nil || ![self _darlingIsContinuous])
        return;
    [self _darlingPlaceIfStale];
    NSRect visible = [self _darlingVisibleRect];
    if (NSIsEmptyRect(visible))
        return;
    NSUInteger index = [self _darlingCurrentPageIndexForVisibleRect:visible];
    PDFPage *page = index != NSNotFound ? [_document pageAtIndex:index] : _currentPage;
    if (page == _currentPage)
        return;
    [_currentPage release];
    _currentPage = [page retain];
    // the view is where the user put it: no layout is to bring this page to the top
    state->shownPage = _currentPage;
    state->currentIndex = index;
    [self _postNotification:PDFViewPageChangedNotification];
    [self _darlingNoteVisiblePages];
}

- (instancetype)initWithFrame:(NSRect)frameRect
{
    if ((self = [super initWithFrame:frameRect]))
        [self _initDefaults];
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder])) {
        [self _initDefaults];
        // An archived view brings its document view along; a new one is made with the next document.
        for (NSView *view in [NSArray arrayWithArray:[self subviews]]) {
            if ([view isKindOfClass:[PDFDocumentView class]] || [view isKindOfClass:[DarlingPDFScrollView class]])
                [view removeFromSuperview];
        }
        if ([coder allowsKeyedCoding]) {
            if ([coder containsValueForKey:@"PDFView.displayMode"]) {
                PDFDisplayMode mode = (PDFDisplayMode)[coder decodeIntegerForKey:@"PDFView.displayMode"];
                if (mode >= kPDFDisplaySinglePage && mode <= kPDFDisplayTwoUpContinuous)
                    _displayMode = mode;
            }
            if ([coder containsValueForKey:@"PDFView.displayBox"]) {
                PDFDisplayBox box = (PDFDisplayBox)[coder decodeIntegerForKey:@"PDFView.displayBox"];
                if (box >= kPDFDisplayBoxMediaBox && box <= kPDFDisplayBoxArtBox)
                    _displayBox = box;
            }
            if ([coder containsValueForKey:@"PDFView.displaysPageBreaks"])
                _displaysPageBreaks = [coder decodeBoolForKey:@"PDFView.displaysPageBreaks"];
            if ([coder containsValueForKey:@"PDFView.displaysAsBook"])
                _displaysAsBook = [coder decodeBoolForKey:@"PDFView.displaysAsBook"];
            if ([coder decodeIntegerForKey:@"PDFView.displayDirection"] == kPDFDisplayDirectionHorizontal && _darlingState != NULL)
                _darlingState->direction = kPDFDisplayDirectionHorizontal;
            if ([coder containsValueForKey:@"PDFView.autoScales"])
                _autoScales = [coder decodeBoolForKey:@"PDFView.autoScales"];
            if ([coder containsValueForKey:@"PDFView.minScaleFactor"]) {
                CGFloat minS = (CGFloat)[coder decodeDoubleForKey:@"PDFView.minScaleFactor"];
                if (isfinite(minS) && minS > 0.0) _minScaleFactor = minS;
            }
            if ([coder containsValueForKey:@"PDFView.maxScaleFactor"]) {
                CGFloat maxS = (CGFloat)[coder decodeDoubleForKey:@"PDFView.maxScaleFactor"];
                if (isfinite(maxS) && maxS > 0.0) _maxScaleFactor = maxS;
            }
            if (_maxScaleFactor < _minScaleFactor)
                _maxScaleFactor = _minScaleFactor;
            if ([coder containsValueForKey:@"PDFView.scaleFactor"])
                _scaleFactor = [self _clampedScale:(CGFloat)[coder decodeDoubleForKey:@"PDFView.scaleFactor"]];
            _scaleFactor = [self _clampedScale:_scaleFactor];
            NSColor *bg = [coder decodeObjectForKey:@"PDFView.backgroundColor"];
            if ([bg isKindOfClass:[NSColor class]]) {
                [bg retain];
                [_backgroundColor release];
                _backgroundColor = bg;
            }
        }
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    if ([coder allowsKeyedCoding]) {
        [coder encodeInteger:_displayMode forKey:@"PDFView.displayMode"];
        [coder encodeInteger:_displayBox forKey:@"PDFView.displayBox"];
        [coder encodeBool:_displaysPageBreaks forKey:@"PDFView.displaysPageBreaks"];
        [coder encodeBool:_displaysAsBook forKey:@"PDFView.displaysAsBook"];
        [coder encodeInteger:[self displayDirection] forKey:@"PDFView.displayDirection"];
        [coder encodeBool:_autoScales forKey:@"PDFView.autoScales"];
        [coder encodeDouble:(double)_minScaleFactor forKey:@"PDFView.minScaleFactor"];
        [coder encodeDouble:(double)_maxScaleFactor forKey:@"PDFView.maxScaleFactor"];
        [coder encodeDouble:(double)_scaleFactor forKey:@"PDFView.scaleFactor"];
        if (_backgroundColor != nil)
            [coder encodeObject:_backgroundColor forKey:@"PDFView.backgroundColor"];
    }
}

- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    objc_storeWeak(&_delegate, nil);
    // the document view may be retained by others and outlive this view
    PDFDocumentView *documentView = _documentView;
    _documentView = nil;
    [documentView _darlingSetPDFView:nil];
    [documentView release];
    struct DarlingPDFViewState *state = _darlingState;
    _darlingState = NULL;
    if (state != NULL) {
        [state->scrollView release];
        [state->notedPages release];
        [state->highlighted release];
        [state->pressed release];
        free(state->places);
        free(state);
    }
    [_document release];
    [_currentPage release];
    // NSView's dealloc may still ask for a redraw
    _document = nil;
    _currentPage = nil;
    [_backgroundColor release];
    [_currentSelection release];
    [_viewLayout release];
    [super dealloc];
}

- (void)_postNotification:(NSNotificationName)name
{
    // an observer may drop the last reference; the caller goes on using the view
    [[self retain] autorelease];
    // before the observers, which may ask the controller for the page
    if ([name isEqualToString:PDFViewPageChangedNotification])
        [self _darlingSyncAnnotationController];
    [[NSNotificationCenter defaultCenter] postNotificationName:name object:self];
}

- (CGFloat)_clampedScale:(CGFloat)scale
{
    if (!isfinite(scale) || scale <= 0.0)
        return _scaleFactor;
    if (scale < _minScaleFactor)
        return _minScaleFactor;
    if (scale > _maxScaleFactor)
        return _maxScaleFactor;
    return scale;
}

- (void)_applyScale:(CGFloat)newScale
{
    CGFloat clamped = [self _clampedScale:newScale];
    if (fabs(clamped - _scaleFactor) > 1e-6) {
        _scaleFactor = clamped;
        [self setNeedsDisplay:YES];
        [self _postNotification:PDFViewScaleChangedNotification];
    }
}

- (void)_updateAutoScale
{
    // every caller has changed what the layout is made of, or how large the view is
    [self _darlingDropLayout];
    if (!_autoScales || _currentPage == nil)
        return;
    CGFloat fit = [self scaleFactorForSizeToFit];
    if (isfinite(fit) && fit > 0.0)
        [self _applyScale:fit];
}

- (NSRect)_pageRectInView:(PDFPage *)page
{
    if (page == nil)
        return NSZeroRect;
    // placing the views runs code of others, which may let go of the page
    [[page retain] autorelease];
    [self _darlingPlaceIfStale];
    CGRect boxRect = [page boundsForBox:_displayBox];
    NSSize size = rotatedBoxSize(boxRect, pageRotation90(page));
    // A page that the document view holds is where the scroll view has it.
    NSUInteger index = _document != nil ? [_document indexForPage:page] : NSNotFound;
    NSUInteger current = _currentPage != nil ? [_document indexForPage:_currentPage] : NSNotFound;
    NSScrollView *scroll = [self _darlingScrollView];
    // Observed on macOS 26.7.3: without a document a page stands at the view's origin.
    if (_document == nil)
        return NSMakeRect(0, 0, size.width * _scaleFactor, size.height * _scaleFactor);
    if (index != NSNotFound && current != NSNotFound && [scroll superview] == self &&
        [[scroll contentView] bounds].size.width > 0) {
        if ([self _darlingIsContinuous] ||
            NSEqualRanges([self _darlingRowOfPageAtIndex:index], [self _darlingRowOfPageAtIndex:current]))
            return [self convertRect:[self _darlingPageRectInDocument:index] fromView:_documentView];
        // Observed on macOS 26.7.3: a page that is not shown stands with its lower left where the shown page's is.
        NSRect shown = [self _darlingPageRectInDocument:current];
        return [self convertRect:NSMakeRect(shown.origin.x, shown.origin.y, size.width, size.height)
                        fromView:_documentView];
    }
    // Not measured, a page of another document among others: centred.
    CGFloat w = size.width * _scaleFactor;
    CGFloat h = size.height * _scaleFactor;
    NSRect bounds = [self bounds];
    return NSMakeRect(bounds.origin.x + (bounds.size.width - w) * 0.5,
                      bounds.origin.y + (bounds.size.height - h) * 0.5,
                      w, h);
}

// Public documentation: the innermost view, which displays the visible pages. Observed on macOS 26.7.3: nil without a
// document, then the same PDFDocumentView, inside this view. Test: tests/src/pdfkit_view_preview.m
- (NSView *)documentView
{
    return _document != nil ? _documentView : nil;
}

// Makes, fills or removes the scroll view with the document view. The document view has the size of the layout at scale
// 1; the scroll view scales it.
- (void)_layoutPageView
{
    struct DarlingPDFViewState *state = _darlingState;
    // placing the views asks for a redraw, which comes back here
    if (state == NULL || state->layingOut)
        return;
    if (_document == nil) {
        if ([state->scrollView superview] == self)
            [state->scrollView removeFromSuperview];
        [self _darlingNoteVisiblePages];
        return;
    }
    state->layingOut = YES;
    if (_documentView == nil) {
        _documentView = [[PDFDocumentView alloc] initWithFrame:NSZeroRect];
        [_documentView _darlingSetPDFView:self];
        state->scrollView = [[DarlingPDFScrollView alloc] initWithFrame:[self bounds]];
        [state->scrollView setDocumentView:_documentView];
        NSClipView *clip = [state->scrollView contentView];
        [clip setPostsBoundsChangedNotifications:YES];
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(_darlingClipBoundsChanged:)
                                                     name:NSViewBoundsDidChangeNotification object:clip];
    }
    NSScrollView *scroll = state->scrollView;
    // What stays: the top left of what is visible; its centre when the scale changes; its origin when the view's size
    // does, also if the scale changes with it (observed on macOS 26.7.3 while auto scaling; GUESS without a change of
    // scale). Heights from the top of the document, whose height may change.
    NSRect visible = [[scroll contentView] bounds];
    // An empty view counts as resized: only the origin does not depend on a size of what is visible.
    BOOL resized = state->shownScale > 0 &&
                   (!NSEqualSizes(state->shownSize, [self bounds].size) || NSIsEmptyRect([self bounds]));
    BOOL rescaled = !resized && state->shownScale > 0 && fabs(state->shownScale - _scaleFactor) > 1e-9;
    NSPoint at = rescaled ? NSMakePoint(0.5, 0.5) : NSMakePoint(0, resized ? 0 : 1);
    CGFloat x = rescaled ? NSMidX(visible) : visible.origin.x;
    CGFloat y = rescaled ? NSMidY(visible) : resized ? NSMinY(visible) : NSMaxY(visible);
    CGFloat fromTop = [_documentView frame].size.height - y;
    NSSize size = [self _darlingDocumentSize];
    NSRect frame = NSMakeRect(0, 0, size.width, size.height);
    if (!NSEqualRects([_documentView frame], frame))
        [_documentView setFrame:frame];
    // below any view an application put into this one
    if ([scroll superview] != self)
        [self addSubview:scroll positioned:NSWindowBelow relativeTo:nil];
    NSUInteger index = _currentPage != nil ? [_document indexForPage:_currentPage] : NSNotFound;
    // while a document is being unlocked the current page is not one of it
    if (state->shownPage != _currentPage && index != NSNotFound) {
        // Observed on macOS 26.7.3: the top of the page's row comes to the top; across, it stays where it was.
        NSRect row = [self _darlingRowRectInDocument:index];
        CGFloat top = NSMaxY(row);
        // A row shown alone has room above the page, which a page taller than the view starts below.
        if (![self _darlingIsContinuous]) {
            NSRect page = [self _darlingPageRectInDocument:index];
            if (page.size.height * _scaleFactor > [self bounds].size.height)
                top = NSMaxY(page);
        }
        fromTop = size.height - top;
        at.y = 1;
        if (state->shownScale == 0 || [self _darlingIsHorizontal]) {
            x = row.origin.x;
            at.x = 0;
        }
        state->shownPage = _currentPage;
    }
    [(DarlingPDFScrollView *)scroll darlingShowInBounds:[self bounds]
                                                  scale:_scaleFactor
                                                 anchor:NSMakePoint(x, size.height - fromTop)
                                                     at:at];
    if ([self bounds].size.width > 0 && [self bounds].size.height > 0) {
        state->shownScale = _scaleFactor;
    }
    state->shownSize = [self bounds].size;
    state->currentIndex = index;
    [_documentView setNeedsDisplay:YES];
    state->layingOut = NO;
    [self _darlingNoteVisiblePages];
}

// A click on the page or beside it is the PDFView's, so that a subclass of it still decides about first mouse, panels,
// first responder and menus; the scrollers and the views of an application get their own.
- (NSView *)hitTest:(NSPoint)point
{
    NSView *hit = [super hitTest:point];
    NSScrollView *scroll = [self _darlingScrollView];
    return hit != nil && (hit == scroll || hit == [scroll contentView]) ? self : hit;
}

// The scroll wheel is for the scroll view. Its scrollWheel: does not pass the event on, so it does not come back.
- (void)scrollWheel:(NSEvent *)event
{
    NSScrollView *scroll = [self _darlingScrollView];
    if ([scroll superview] == self)
        [scroll scrollWheel:event];
    else
        [super scrollWheel:event];
}

// Every change of what is shown ends here, also one an application makes to a page before it asks for a redraw.
- (void)setNeedsDisplay:(BOOL)flag
{
    [super setNeedsDisplay:flag];
    if (flag) {
        [self _darlingDropLayout];
        [self _layoutPageView];
    }
}

// In a layer-backed tree the document view draws into its own layer, so it has to hear of the area too. It asks its
// opaque ancestor to repaint what is behind it, which can be this view: the flag ends that.
- (void)setNeedsDisplayInRect:(NSRect)rect
{
    [super setNeedsDisplayInRect:rect];
    if (_invalidatingDocumentView || [[self _darlingScrollView] superview] != self)
        return;
    _invalidatingDocumentView = YES;
    [_documentView setNeedsDisplayInRect:[_documentView convertRect:rect fromView:self]];
    _invalidatingDocumentView = NO;
}

- (void)_darlingForgetShownPage
{
    if (_darlingState != NULL)
        _darlingState->shownPage = nil;
}

// After a change that moves pages about.
- (void)_darlingShowAgain
{
    [self _darlingForgetShownPage];
    [self _updateAutoScale];
    [self setNeedsDisplay:YES];
}

- (PDFDocument *)document { return _document; }

- (void)setDocument:(PDFDocument *)document
{
    [self _changeDocument:document];
}

// The work of setDocument:, shared with setDocument:waitDuration:, which does not call an override of it.
- (void)_changeDocument:(PDFDocument *)document
{
    if (document == _document)
        return;
    PDFDocument *oldDoc = _document;
    PDFPage *oldPage = _currentPage;
    PDFSelection *oldSel = _currentSelection;
    PDFPage *newPage = ([document pageCount] > 0) ? [[document pageAtIndex:0] retain] : nil;
    _document = [document retain];
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    if (oldDoc != nil)
        [center removeObserver:self name:PDFDocumentDidUnlockNotification object:oldDoc];
    if (_document != nil)
        [center addObserver:self selector:@selector(_documentDidUnlock:)
                       name:PDFDocumentDidUnlockNotification object:_document];
    _currentPage = newPage;
    BOOL pageChanged = (oldPage != newPage);
    BOOL selChanged = (oldSel != nil);
    [self _darlingHoldingNotes:^{
        [self _darlingForgetShownPage];
        if (_darlingState != NULL) {
            _darlingState->shownScale = 0;
            _darlingState->anchored = NO;
            // the release of the mouse is not over an annotation of the new document
            [_darlingState->pressed release];
            _darlingState->pressed = nil;
        }
        _currentSelection = nil;
        [oldDoc release];
        [oldPage release];
        [oldSel release];
        if (_darlingState != NULL) {
            [_darlingState->highlighted release];
            _darlingState->highlighted = nil;
        }
        [self _updateAutoScale];
        // Observed on macOS 26.7.3: an auto scaling view whose document is taken away goes back to 1.
        if (_document == nil && _autoScales)
            [self _applyScale:1.0];
        [self setNeedsDisplay:YES];
    }];
    [self _darlingSyncAnnotationController];
    [self _postNotification:PDFViewDocumentChangedNotification];
    if (selChanged && _currentSelection == nil)
        [self _postNotification:PDFViewSelectionChangedNotification];
    if (pageChanged && _currentPage == newPage)
        [self _postNotification:PDFViewPageChangedNotification];
    [self _darlingNoteVisiblePages];
}

// Observed on macOS 26.7.3 with 0, 0.5 and 2 seconds and a small document: it does not wait. Whether observers of the
// document key hear of it was not measured; here they do not.
- (void)setDocument:(PDFDocument *)document waitDuration:(NSTimeInterval)duration
{
    (void)duration;
    [self _changeDocument:document];
}

// Only stored: what the margins do to the drawing was not measured.
- (NSEdgeInsets)documentMargins { return _documentMargins; }
- (void)setDocumentMargins:(NSEdgeInsets)margins { _documentMargins = margins; }

// Width of the view over width of the page; the height plays no part (observed on macOS 26.7.3).
// Whether it is the width of the bounds or of the frame was not measured.
- (CGFloat)autoScaleFactorForPageWithSize:(NSSize)size
{
    // A page without width was not measured: 1, as scaleFactorForSizeToFit answers.
    if (!(size.width > 0.0))
        return 1.0;
    return [self bounds].size.width / size.width;
}

// Observed on macOS 26.7.3: the same PDFViewLayout on each call, also without a document.
- (PDFViewLayout *)PDFLayout
{
    if (_viewLayout == nil) {
        _viewLayout = [[PDFViewLayout alloc] init];
        [_viewLayout _darlingSetPDFView:self];
    }
    return _viewLayout;
}

// Private switches. Only their names and types are known. Each value is kept; none has an effect yet:
// Darling draws without tiles,
- (void)setEnableTileUpdates:(BOOL)flag { _enableTileUpdates = flag; }
// no swipe turns a page,
- (void)enableSwipeGestures:(BOOL)flag { _enableSwipeGestures = flag; }
// pages are drawn the same in a dark appearance,
- (void)setAllowsDarkAppearanceContent:(BOOL)flag { _allowsDarkAppearanceContent = flag; }
// and no form fields are detected.
- (void)setFormDetectionEnabled:(BOOL)flag { _formDetectionEnabled = flag; }

// Unlocking gives the document its real pages; those of the locked one are stand-ins.
- (void)_documentDidUnlock:(NSNotification *)notification
{
    [_currentPage release];
    _currentPage = ([_document pageCount] > 0) ? [[_document pageAtIndex:0] retain] : nil;
    if (_darlingState != NULL) {
        _darlingState->anchored = NO;
        [_darlingState->highlighted release];
        _darlingState->highlighted = nil;
    }
    [_currentSelection release];
    _currentSelection = nil;
    [self _darlingHoldingNotes:^{
        [self _darlingShowAgain];
    }];
    [self _postNotification:PDFViewPageChangedNotification];
    [self _darlingNoteVisiblePages];
}

- (PDFPage *)currentPage { return _currentPage; }

- (PDFDestination *)currentDestination
{
    // first: observers of what placing the views tells of may turn the page or take it away
    [self _darlingPlaceIfStale];
    if (_currentPage == nil)
        return nil;
    CGRect boxRect = [_currentPage boundsForBox:_displayBox];
    PDFPage *page = _currentPage;
    NSPoint point = NSMakePoint(boxRect.origin.x, CGRectGetMaxY(boxRect));
    // Observed on macOS (run 52037926606): the top left of what is visible, on the page nearest to that corner, which
    // need not be the current one. With nothing placed, the top left of the current page.
    if (!NSIsEmptyRect([self _darlingVisibleRect])) {
        NSPoint corner = NSMakePoint(NSMinX([self bounds]), NSMaxY([self bounds]));
        page = [self _darlingPageAtPoint:corner nearest:YES] ?: page;
        point = [self convertPoint:corner toPage:page];
    }
    return [[[PDFDestination alloc] initWithPage:page atPoint:point] autorelease];
}

// The documented meaning: the pages in sight. macOS (run 52038278335) also lists pages up to about half the view's height
// below it, which may be reading ahead in the direction of the scroll (all scrolls measured went down); not copied.
- (NSArray<PDFPage *> *)visiblePages
{
    return [self _darlingVisiblePages];
}

- (id<PDFViewDelegate>)delegate { return objc_loadWeak(&_delegate); }
- (void)setDelegate:(id<PDFViewDelegate>)delegate { objc_storeWeak(&_delegate, delegate); }

- (PDFDisplayMode)displayMode { return _displayMode; }

- (void)setDisplayMode:(PDFDisplayMode)displayMode
{
    if (displayMode < kPDFDisplaySinglePage || displayMode > kPDFDisplayTwoUpContinuous ||
        displayMode == _displayMode)
        return;
    _displayMode = displayMode;
    [self _darlingShowAgain];
    [self _postNotification:PDFViewDisplayModeChangedNotification];
}

- (PDFDisplayBox)displayBox { return _displayBox; }

- (void)setDisplayBox:(PDFDisplayBox)displayBox
{
    if (displayBox < kPDFDisplayBoxMediaBox || displayBox > kPDFDisplayBoxArtBox) {
        [NSException raise:NSRangeException format:@"setDisplayBox: box is out of range"];
        return;
    }
    if (displayBox == _displayBox)
        return;
    _displayBox = displayBox;
    [self _darlingShowAgain];
    [self _postNotification:PDFViewDisplayBoxChangedNotification];
}

- (PDFDisplayDirection)displayDirection
{
    return _darlingState != NULL ? _darlingState->direction : kPDFDisplayDirectionVertical;
}

- (void)setDisplayDirection:(PDFDisplayDirection)direction
{
    if (_darlingState == NULL || direction == _darlingState->direction ||
        (direction != kPDFDisplayDirectionVertical && direction != kPDFDisplayDirectionHorizontal))
        return;
    _darlingState->direction = direction;
    [self _darlingShowAgain];
}

- (BOOL)displaysPageBreaks { return _displaysPageBreaks; }
- (void)setDisplaysPageBreaks:(BOOL)displaysPageBreaks { _displaysPageBreaks = displaysPageBreaks; [self _darlingShowAgain]; }
- (NSEdgeInsets)pageBreakMargins { return _pageBreakMargins; }
- (void)setPageBreakMargins:(NSEdgeInsets)margins { _pageBreakMargins = margins; [self _darlingShowAgain]; }
- (BOOL)displaysAsBook { return _displaysAsBook; }
- (void)setDisplaysAsBook:(BOOL)displaysAsBook { _displaysAsBook = displaysAsBook; [self _darlingShowAgain]; }

- (BOOL)autoScales { return _autoScales; }

- (void)setAutoScales:(BOOL)autoScales
{
    if (_autoScales == autoScales)
        return;
    _autoScales = autoScales;
    if (_autoScales)
        [self _updateAutoScale];
}

- (CGFloat)scaleFactor { return _scaleFactor; }

- (void)setScaleFactor:(CGFloat)scaleFactor
{
    if (!isfinite(scaleFactor) || scaleFactor <= 0.0)
        return;
    _autoScales = NO;
    [self _applyScale:scaleFactor];
}

- (CGFloat)minScaleFactor { return _minScaleFactor; }

- (void)setMinScaleFactor:(CGFloat)minScaleFactor
{
    if (!isfinite(minScaleFactor) || minScaleFactor <= 0.0)
        return;
    _minScaleFactor = minScaleFactor;
    if (_maxScaleFactor < _minScaleFactor)
        _maxScaleFactor = _minScaleFactor;
    if (_autoScales)
        [self _updateAutoScale];
    else
        [self _applyScale:_scaleFactor];
}

- (CGFloat)maxScaleFactor { return _maxScaleFactor; }

- (void)setMaxScaleFactor:(CGFloat)maxScaleFactor
{
    if (!isfinite(maxScaleFactor) || maxScaleFactor <= 0.0)
        return;
    _maxScaleFactor = maxScaleFactor;
    if (_minScaleFactor > _maxScaleFactor)
        _minScaleFactor = _maxScaleFactor;
    if (_autoScales)
        [self _updateAutoScale];
    else
        [self _applyScale:_scaleFactor];
}

// Observed on macOS 26.7.3: one page below the other, the width of the view over that of the current page's row; in the
// other modes the smaller of that and the ratio of the heights. Auto scaling gave the same one page below the other, the
// only mode it was measured in.
// GUESS: side by side, a page fits as a whole.
- (CGFloat)scaleFactorForSizeToFit
{
    if (_currentPage == nil)
        return 1.0;
    NSSize size;
    if ([self _darlingIsHorizontal]) {
        size = rotatedBoxSize([_currentPage boundsForBox:_displayBox], pageRotation90(_currentPage));
    } else {
        NSUInteger index = [_document indexForPage:_currentPage];
        size = index != NSNotFound ? [self _darlingRowSizeForPageAtIndex:index] : NSZeroSize;
    }
    NSRect bounds = [self bounds];
    if (!isfinite(size.width) || !isfinite(size.height) || !isfinite(bounds.size.width) || !isfinite(bounds.size.height) ||
        size.width <= 0.0 || size.height <= 0.0 || bounds.size.width <= 0.0 || bounds.size.height <= 0.0)
        return 1.0;
    CGFloat across = bounds.size.width / size.width;
    if ([self _darlingIsContinuous] && ![self _darlingIsHorizontal])
        return across;
    return fmin(across, bounds.size.height / size.height);
}

- (NSColor *)backgroundColor { return _backgroundColor; }

- (void)setBackgroundColor:(NSColor *)backgroundColor
{
    if (backgroundColor == _backgroundColor)
        return;
    NSColor *next = [backgroundColor retain];
    [_backgroundColor release];
    _backgroundColor = next;
    [self setNeedsDisplay:YES];
}

- (PDFSelection *)currentSelection { return _currentSelection; }

- (void)setCurrentSelection:(PDFSelection *)currentSelection
{
    if (currentSelection == _currentSelection)
        return;
    PDFSelection *next = [currentSelection retain];
    [_currentSelection release];
    _currentSelection = next;
    [_documentView setNeedsDisplay:YES];
    [self _postNotification:PDFViewSelectionChangedNotification];
}

- (void)goToPage:(PDFPage *)page
{
    if (page == nil || _document == nil || [_document indexForPage:page] == NSNotFound)
        return;
    // the current page again, after scrolling away from it: back into sight, and nothing is posted
    if (page == _currentPage) {
        [self _darlingForgetShownPage];
        [self setNeedsDisplay:YES];
        return;
    }
    PDFPage *next = [page retain];
    [_currentPage release];
    _currentPage = next;
    [self _darlingHoldingNotes:^{
        [self _updateAutoScale];
        [self setNeedsDisplay:YES];
    }];
    [self _postNotification:PDFViewPageChangedNotification];
    [self _darlingNoteVisiblePages];
}

// The point comes to the top left of the view.
- (void)goToDestination:(PDFDestination *)destination
{
    PDFPage *page = [destination page];
    if (page == nil)
        return;
    [self goToPage:page];
    CGPoint point = [destination point];
    BOOL hasX = point.x != kPDFDestinationUnspecifiedValue, hasY = point.y != kPDFDestinationUnspecifiedValue;
    NSScrollView *scroll = [self _darlingScrollView];
    if ((!hasX && !hasY) || page != _currentPage || [scroll superview] != self)
        return;
    // what is not specified stays as it is at the top left now
    NSPoint corner = [self convertPoint:NSMakePoint(NSMinX([self bounds]), NSMaxY([self bounds])) toPage:page];
    if (hasX)
        corner.x = point.x;
    if (hasY)
        corner.y = point.y;
    NSPoint target = [_documentView convertPoint:[self convertPoint:corner fromPage:page] fromView:self];
    NSClipView *clip = [scroll contentView];
    [clip setBoundsOrigin:[clip constrainScrollPoint:NSMakePoint(target.x, target.y - [clip bounds].size.height)]];
    [scroll reflectScrolledClipView:clip];
}

- (void)performAction:(PDFAction *)action
{
    if ([action isKindOfClass:[PDFActionGoTo class]])
        [self goToDestination:[(PDFActionGoTo *)action destination]];
    else if ([action isKindOfClass:[PDFActionURL class]]) {
        NSURL *url = [(PDFActionURL *)action URL];
        id<PDFViewDelegate> delegate = [self delegate];
        if ([delegate respondsToSelector:@selector(PDFViewWillClickOnLink:withURL:)])
            [delegate PDFViewWillClickOnLink:self withURL:url];
        // GUESS: without a delegate only web and mail links are opened, as the file is not trusted
        else if ([[NSArray arrayWithObjects:@"http", @"https", @"mailto", nil] containsObject:[[url scheme] lowercaseString]])
            [[NSWorkspace sharedWorkspace] openURL:url];
    } else if ([action isKindOfClass:[PDFActionNamed class]]) {
        id<PDFViewDelegate> delegate = [self delegate];
        switch ([(PDFActionNamed *)action name]) {
        case kPDFActionNamedNextPage: [self goToNextPage:nil]; break;
        case kPDFActionNamedPreviousPage: [self goToPreviousPage:nil]; break;
        case kPDFActionNamedFirstPage: [self goToFirstPage:nil]; break;
        case kPDFActionNamedLastPage: [self goToLastPage:nil]; break;
        case kPDFActionNamedZoomIn: [self zoomIn:nil]; break;
        case kPDFActionNamedZoomOut: [self zoomOut:nil]; break;
        case kPDFActionNamedFind:
            if ([delegate respondsToSelector:@selector(PDFViewPerformFind:)])
                [delegate PDFViewPerformFind:self];
            break;
        case kPDFActionNamedGoToPage:
            if ([delegate respondsToSelector:@selector(PDFViewPerformGoToPage:)])
                [delegate PDFViewPerformGoToPage:self];
            break;
        case kPDFActionNamedPrint:
            if ([delegate respondsToSelector:@selector(PDFViewPerformPrint:)])
                [delegate PDFViewPerformPrint:self];
            break;
        default: break; // there is no history
        }
    }
}

- (NSUInteger)_currentPageIndex
{
    return (_document != nil && _currentPage != nil) ? [_document indexForPage:_currentPage] : NSNotFound;
}

- (BOOL)canGoToFirstPage { NSUInteger i = [self _currentPageIndex]; return i != NSNotFound && i != 0; }
- (BOOL)canGoToLastPage { NSUInteger i = [self _currentPageIndex], c = [_document pageCount]; return i != NSNotFound && c > 0 && i != c - 1; }
- (BOOL)canGoToPreviousPage { NSUInteger i = [self _currentPageIndex]; return i != NSNotFound && i > 0; }
- (BOOL)canGoToNextPage { NSUInteger i = [self _currentPageIndex], c = [_document pageCount]; return i != NSNotFound && i + 1 < c; }

- (void)goToFirstPage:(id)sender { (void)sender; if ([_document pageCount] > 0) [self goToPage:[_document pageAtIndex:0]]; }
- (void)goToLastPage:(id)sender { (void)sender; NSUInteger c = [_document pageCount]; if (c > 0) [self goToPage:[_document pageAtIndex:c - 1]]; }
- (void)goToPreviousPage:(id)sender { (void)sender; if ([self canGoToPreviousPage]) [self goToPage:[_document pageAtIndex:[self _currentPageIndex] - 1]]; }
- (void)goToNextPage:(id)sender { (void)sender; if ([self canGoToNextPage]) [self goToPage:[_document pageAtIndex:[self _currentPageIndex] + 1]]; }

- (BOOL)canZoomIn { return _scaleFactor < _maxScaleFactor - 1e-6; }
- (BOOL)canZoomOut { return _scaleFactor > _minScaleFactor + 1e-6; }
- (void)zoomIn:(id)sender
{
    (void)sender;
    if (![self canZoomIn])
        return;
    _autoScales = NO;
    CGFloat next = (_scaleFactor > _maxScaleFactor / 1.5) ? _maxScaleFactor : (_scaleFactor * 1.5);
    [self _applyScale:next];
}
- (void)zoomOut:(id)sender
{
    (void)sender;
    if (![self canZoomOut])
        return;
    _autoScales = NO;
    [self _applyScale:_scaleFactor / 1.5];
}

- (void)setFrameSize:(NSSize)newSize
{
    // Placed once, when the new size has its scale: a layout in between would take the two for two changes.
    struct DarlingPDFViewState *state = _darlingState;
    BOOL layingOut = state != NULL && state->layingOut;
    if (state != NULL)
        state->layingOut = YES;
    [super setFrameSize:newSize];
    if (state != NULL)
        state->layingOut = layingOut;
    if (_autoScales)
        [self _updateAutoScale];
    [self _layoutPageView];
}

// -setBoundsOrigin: and -setBoundsSize: end here too. The page is centred in the bounds.
- (void)setBounds:(NSRect)bounds
{
    [super setBounds:bounds];
    [self _layoutPageView];
}

- (void)layoutDocumentView
{
    [self _updateAutoScale];
    [self setNeedsDisplay:YES];
}

- (NSSize)rowSizeForPage:(PDFPage *)page
{
    if (page == nil)
        return NSZeroSize;
    NSUInteger index = _document != nil ? [_document indexForPage:page] : NSNotFound;
    // GUESS: a page that is not in the document has no margins
    NSSize s = index == NSNotFound ? [self _darlingSizeOfPage:page] : [self _darlingRowSizeForPageAtIndex:index];
    return NSMakeSize(s.width * _scaleFactor, s.height * _scaleFactor);
}

- (NSSize)_darlingSizeOfPage:(PDFPage *)page
{
    return rotatedBoxSize([page boundsForBox:_displayBox], pageRotation90(page));
}

- (void)drawPage:(PDFPage *)page toContext:(CGContextRef)context
{
    if (page != nil && context != NULL)
        [page drawWithBox:_displayBox toContext:context];
}

- (void)drawRect:(NSRect)dirtyRect
{
    (void)dirtyRect;
    [(_backgroundColor ?: [NSColor grayColor]) setFill];
    NSRectFill([self bounds]);
}

// The highlighted selections and then the current one, over what drawPage:toContext: drew. The
// context has its origin at the page's; a selection draws in page space, which is turned here.
// None of it goes to a printer.
- (void)_darlingDrawSelectionsOfPage:(PDFPage *)page context:(CGContextRef)ctx
{
    if (![NSGraphicsContext currentContextDrawingToScreen])
        return;
    CGSize size = [page boundsForBox:_displayBox].size;
    CGContextSaveGState(ctx);
    CGContextConcatCTM(ctx, DarlingPDFPageTurn(pageRotation90(page), size));
    for (PDFSelection *selection in _darlingState->highlighted)
        [selection drawForPage:page withBox:_displayBox active:YES];
    [_currentSelection drawForPage:page withBox:_displayBox active:YES];
    CGContextRestoreGState(ctx);
}

// The pages, drawn by the document view: all of them in the continuous modes, else those of the current page's row.
// drawPage:toContext: stays the method of this view, for subclasses.
- (void)_darlingDrawPagesInContext:(CGContextRef)ctx rect:(NSRect)dirtyRect
{
    NSUInteger current = _currentPage != nil ? [_document indexForPage:_currentPage] : NSNotFound;
    if (current == NSNotFound)
        return;
    NSRange pages = [self _darlingIsContinuous] ? NSMakeRange(0, [_document pageCount])
                                                : [self _darlingRowOfPageAtIndex:current];
    for (NSUInteger i = pages.location; i < NSMaxRange(pages); i++) {
        // in the document view's coordinates, which the scroll view scales
        NSRect pageRect = [self _darlingPageRectInDocument:i];
        if (!NSIntersectsRect(pageRect, dirtyRect))
            continue;
        CGContextSaveGState(ctx);
        CGContextClipToRect(ctx, NSRectToCGRect(pageRect));
        CGContextSetRGBFillColor(ctx, 1.0, 1.0, 1.0, 1.0);
        CGContextFillRect(ctx, NSRectToCGRect(pageRect));
        CGContextTranslateCTM(ctx, pageRect.origin.x, pageRect.origin.y);
        PDFPage *page = [_document pageAtIndex:i];
        // what an override leaves in the graphics state does not move the selections
        CGContextSaveGState(ctx);
        [self drawPage:page toContext:ctx];
        CGContextRestoreGState(ctx);
        [self _darlingDrawSelectionsOfPage:page context:ctx];
        CGContextRestoreGState(ctx);
    }
}

- (NSPoint)convertPoint:(NSPoint)point toPage:(PDFPage *)page
{
    if (page == nil || _scaleFactor <= 0.0)
        return NSZeroPoint;
    NSRect pageRect = [self _pageRectInView:page];
    CGRect boxRect = [page boundsForBox:_displayBox];
    CGFloat vx = (point.x - pageRect.origin.x) / _scaleFactor;
    CGFloat vy = (point.y - pageRect.origin.y) / _scaleFactor;
    CGFloat dx = vx, dy = vy;
    switch (pageRotation90(page)) {
        case 90:  dx = boxRect.size.width - vy;  dy = vx; break;
        case 180: dx = boxRect.size.width - vx;  dy = boxRect.size.height - vy; break;
        case 270: dx = vy;                       dy = boxRect.size.height - vx; break;
        default: break;
    }
    return NSMakePoint(boxRect.origin.x + dx, boxRect.origin.y + dy);
}

- (NSPoint)convertPoint:(NSPoint)point fromPage:(PDFPage *)page
{
    if (page == nil)
        return NSZeroPoint;
    NSRect pageRect = [self _pageRectInView:page];
    CGRect boxRect = [page boundsForBox:_displayBox];
    CGFloat dx = point.x - boxRect.origin.x;
    CGFloat dy = point.y - boxRect.origin.y;
    CGFloat vx = dx, vy = dy;
    switch (pageRotation90(page)) {
        case 90:  vx = dy;                       vy = boxRect.size.width - dx; break;
        case 180: vx = boxRect.size.width - dx;  vy = boxRect.size.height - dy; break;
        case 270: vx = boxRect.size.height - dy; vy = dx; break;
        default: break;
    }
    return NSMakePoint(pageRect.origin.x + vx * _scaleFactor,
                       pageRect.origin.y + vy * _scaleFactor);
}

- (NSRect)convertRect:(NSRect)rect toPage:(PDFPage *)page
{
    if (page == nil)
        return NSZeroRect;
    return standardizeCorners([self convertPoint:rect.origin toPage:page],
                              [self convertPoint:NSMakePoint(NSMaxX(rect), NSMaxY(rect)) toPage:page]);
}

- (NSRect)convertRect:(NSRect)rect fromPage:(PDFPage *)page
{
    if (page == nil)
        return NSZeroRect;
    return standardizeCorners([self convertPoint:rect.origin fromPage:page],
                              [self convertPoint:NSMakePoint(NSMaxX(rect), NSMaxY(rect)) fromPage:page]);
}

- (PDFPage *)pageForPoint:(NSPoint)point nearest:(BOOL)nearest
{
    return [self _darlingPageAtPoint:point nearest:nearest];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
