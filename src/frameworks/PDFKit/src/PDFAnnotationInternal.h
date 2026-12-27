// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// What reads annotations from a file and what they are made of.

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFBorder.h>

@class PDFAction, PDFDocumentReader;

struct DarlingPDFAnnotationState {
    PDFPage *page; // a weak reference: the page keeps its annotations
    NSDictionary *values;
    PDFBorder *border;
    PDFAction *action;
    // of an annotation read from a file; the reader keeps the document the dictionary and stream are in
    PDFDocumentReader *reader;
    CGPDFDictionaryRef dictionary; // until the action has been read from it
    CGPDFStreamRef appearance;     // the normal one, NULL without
    BOOL leftOut;                  // drawWithBox:inContext: draws nothing
};

// How much may still be copied out of a file.
typedef struct {
    NSUInteger values, bytes;
} DarlingPDFReadBudget;

@interface PDFAnnotation (PDFKitInternal)
// Inside the lock of the reader. nil for a dictionary without a subtype.
- (nullable instancetype)_initWithCGPDFDictionary:(CGPDFDictionaryRef)dictionary
    reader:(PDFDocumentReader *)reader page:(PDFPage *)page budget:(DarlingPDFReadBudget *)budget;
// Set while the page draws what it has no time left for.
- (void)_setLeftOut:(BOOL)leftOut;
@end

@interface PDFBorder (PDFKitInternal)
- (instancetype)_initWithLineWidth:(CGFloat)lineWidth style:(PDFBorderStyle)style
                       dashPattern:(nullable NSArray *)dashPattern;
@end
