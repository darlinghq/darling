// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// What PDFView and its document view call on each other.

#import <PDFKit/PDFDocumentView.h>
#import <PDFKit/PDFView.h>

@interface PDFDocumentView (Darling)
- (void)_darlingSetPDFView:(PDFView *)view;
@end

@interface PDFView (DarlingDocumentView)
- (void)_darlingDrawCurrentPageInView:(NSView *)view context:(CGContextRef)context;
@end
