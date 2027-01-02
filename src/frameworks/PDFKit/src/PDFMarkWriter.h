// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Writes added text markups into a PDF file as an incremental update. Onyx2D and Foundation only.
// Test: tests/src/pdfkit_save.m

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

@class O2PDFDocument;

// One text markup to add.
@interface DarlingPDFMark : NSObject
{
@public
    NSUInteger pageIndex;
    NSString *subtype;  // Highlight, Underline or StrikeOut
    CGFloat rect[4];    // lower left and upper right corner
    NSArray *quads;     // NSNumber, eight a quadrilateral, in page space
    CGFloat color[4];   // device RGB and alpha
    NSUInteger flags;
    NSString *contents; // /Contents, /T and /M, each nil when not given
    NSString *userName;
    NSString *date;
}
@end

// The bytes of the opened document followed by the marks. nil, with the reason in our own words, when they cannot be
// added without harm to the file.
NSData *DarlingPDFWriteMarks(O2PDFDocument *document, NSArray *marks, NSString **reason);
