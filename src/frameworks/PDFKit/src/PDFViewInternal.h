// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// What PDFView and its document view call on each other.

#import <PDFKit/PDFDocumentView.h>
#import <PDFKit/PDFView.h>
#import <AppKit/NSScrollView.h>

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
- (NSSize)_darlingRowSizeForPageAtIndex:(NSUInteger)index;
- (NSSize)_darlingDocumentSize;
// Forgets the layout: what it is made of may have changed.
- (void)_darlingDropLayout;
// The page within the document view.
- (NSRect)_darlingPageRectInDocument:(NSUInteger)index;
// The row the page is in, within the document view.
- (NSRect)_darlingRowRectInDocument:(NSUInteger)index;
@end

// PDFViewScrollView.m
@interface DarlingPDFScrollView : NSScrollView
// Fills the given bounds with the document at the scale, the given document point at the top left where it can be.
// anchor is, in the document, the left and top of what is visible, or its centre in the directions asked for
- (void)darlingShowInBounds:(NSRect)bounds scale:(CGFloat)scale anchor:(NSPoint)anchor centreX:(BOOL)x centreY:(BOOL)y;
@end
