// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// What PDFView and its document view call on each other.

#import <PDFKit/PDFDocumentView.h>
#import <PDFKit/PDFView.h>
#import <AppKit/NSScrollView.h>

// The size a box is shown with on a page turned by rot, which is 0, 90, 180 or 270.
static inline NSSize rotatedBoxSize(CGRect boxRect, NSInteger rot)
{
    return (rot == 90 || rot == 270)
        ? NSMakeSize(boxRect.size.height, boxRect.size.width)
        : NSMakeSize(boxRect.size.width, boxRect.size.height);
}

@interface PDFDocumentView (Darling)
- (void)_darlingSetPDFView:(PDFView *)view;
@end

@interface PDFView (DarlingDocumentView)
// Draws the pages the document view holds that meet the rectangle of its coordinates.
- (void)_darlingDrawPagesInContext:(CGContextRef)context rect:(NSRect)dirtyRect;
// The page's displayed size, turned as the page is.
- (NSSize)_darlingSizeOfPage:(PDFPage *)page;
@end

// Where a page is, at scale 1: its row in the document view (alone at the origin in the modes that are not continuous)
// and the size rowSizeForPage: gives.
typedef struct {
    NSRect row;
    NSSize size;
} DarlingPDFPagePlace;

// A place between characters: the page and the number of characters of it that come before.
typedef struct {
    NSUInteger page;
    NSUInteger caret;
} DarlingPDFPosition;

struct DarlingPDFViewState {
    NSScrollView *scrollView;
    // the page the scroll view was last moved to; not retained, only compared
    PDFPage *shownPage;
    BOOL layingOut;
    PDFDisplayDirection direction;
    // the layout of all pages, kept until the view is asked to redisplay or a page changes
    BOOL cached;
    unsigned generation;
    NSUInteger count;
    CGFloat widest;
    NSSize content; // the document view in the continuous modes
    DarlingPDFPagePlace *places;
    CGFloat shownScale; // of the last layout of this document; 0 before the first one
    NSSize shownSize;   // of the view's bounds then
    NSUInteger currentIndex; // of the current page, as of the last layout or scroll
    NSArray *notedPages;     // the visible pages last told of
    int holdingNotes;        // while an operation is under way, which tells of them at its end
    NSArray *highlighted;    // highlightedSelections
    // of the mouse: what stays selected while dragging, and what it last selected
    DarlingPDFPosition anchorStart, anchorEnd, selectedStart, selectedEnd;
    BOOL anchored; // by a click in the document shown
    BOOL dragging;
    PDFAnnotation *pressed; // under the mouse down, retained
    BOOL selectedByDrag;    // or with shift, since then
    NSTrackingArea *tracking; // for the cursor
    NSCursor *cursor;         // the one last set for the pointer, retained
    NSTimer *autoscroll;      // while a drag is outside the view
    NSPoint draggedTo;        // in the window
};

// Raised when a page is turned or a document unlocked, which a view does not have to be told to redisplay.
extern unsigned DarlingPDFGeometryGeneration __attribute__((visibility("hidden")));

// PDFViewGeometry.m; all at scale 1.
@interface PDFView (DarlingGeometry)
- (BOOL)_darlingIsContinuous;
// Single pages side by side.
- (BOOL)_darlingIsHorizontal;
// The pages in the row of the page at the index.
- (NSRange)_darlingRowOfPageAtIndex:(NSUInteger)index;
// Where all pages lie, made anew when something it is made of has changed.
- (const struct DarlingPDFViewState *)_darlingLayout;
- (NSSize)_darlingRowSizeForPageAtIndex:(NSUInteger)index;
- (NSSize)_darlingDocumentSize;
// Forgets the layout: what it is made of may have changed.
- (void)_darlingDropLayout;
// The page within the document view.
- (NSRect)_darlingPageRectInDocument:(NSUInteger)index;
// The row the page is in, within the document view.
- (NSRect)_darlingRowRectInDocument:(NSUInteger)index;
// The pages shown that meet the rectangle of the document view.
- (NSIndexSet *)_darlingPageIndexesInRect:(NSRect)rect;
// Of these pages the one in the row nearest to the point of the document view, and in that row the one nearest across.
- (NSUInteger)_darlingPageIndexNearest:(NSPoint)point among:(NSIndexSet *)indexes;
// The page that counts as current while this part of the document view is in sight.
- (NSUInteger)_darlingCurrentPageIndexForVisibleRect:(NSRect)visible;
@end

// PDFView.m: the user has scrolled, which is what turns the current page.
@interface PDFView (DarlingScrolling)
- (void)_darlingUserScrolled;
@end

// PDFView.m, for its categories.
@interface PDFView (DarlingSelecting)
- (void)_darlingPlaceIfStale;
- (void)_postNotification:(NSNotificationName)name;
@end

// PDFViewMouse.m
@interface PDFView (DarlingPointing)
// The topmost link at a point of the view, else the topmost annotation.
- (PDFAnnotation *)_darlingAnnotationAtPoint:(NSPoint)point;
- (BOOL)_darlingDragButtonIsDown;
@end

// PDFViewCursor.m
@interface PDFView (DarlingTracking)
- (void)_darlingStartTracking;
- (void)_darlingStopTracking;
- (void)_darlingDropCursor;
- (void)_darlingForgetCursor;
@end

// PDFViewScrollView.m
@interface DarlingPDFScrollView : NSScrollView
// Fills the given bounds with the document at the scale.
// The document point anchor comes, where it can, to the given fraction of what is visible, measured from its lower left.
- (void)darlingShowInBounds:(NSRect)bounds scale:(CGFloat)scale anchor:(NSPoint)anchor at:(NSPoint)fraction;
@end
