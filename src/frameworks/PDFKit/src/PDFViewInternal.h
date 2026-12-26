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
- (void)_darlingDrawCurrentPageInView:(NSView *)view context:(CGContextRef)context;
// The page's displayed size, turned as the page is.
- (NSSize)_darlingSizeOfPage:(PDFPage *)page;
@end

// PDFViewGeometry.m; all at scale 1.
@interface PDFView (DarlingGeometry)
- (BOOL)_darlingIsContinuous;
// The pages in the row of the page at the index.
- (NSRange)_darlingRowOfPageAtIndex:(NSUInteger)index;
- (NSSize)_darlingRowSizeForPageAtIndex:(NSUInteger)index;
- (NSSize)_darlingDocumentSize;
// The page within the document view.
- (NSRect)_darlingPageRectInDocument:(NSUInteger)index;
// The row the page is in, within the document view.
- (NSRect)_darlingRowRectInDocument:(NSUInteger)index;
@end

// PDFViewScrollView.m
@interface DarlingPDFScrollView : NSScrollView
// Fills the given bounds with the document at the scale, the given document point at the top left where it can be.
- (void)darlingShowInBounds:(NSRect)bounds scale:(CGFloat)scale topLeft:(NSPoint)topLeft;
@end
