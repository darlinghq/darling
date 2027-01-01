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
    CGPDFDictionaryRef states;     // of the normal one, NULL when it is not one of several
    BOOL highlighted;
    BOOL hasDest; // the file gives /Dest, which wins over /A, and neither was changed
};

// How much may still be copied out of a file.
typedef struct {
    NSUInteger values, bytes;
    unsigned reached; // 1 << DarlingPDFLimit, for each that left something out
} DarlingPDFReadBudget;

@interface PDFAnnotation (PDFKitInternal)
// Inside the lock of the reader. nil for a dictionary without a subtype.
- (nullable instancetype)_initWithCGPDFDictionary:(CGPDFDictionaryRef)dictionary
    reader:(PDFDocumentReader *)reader page:(PDFPage *)page budget:(DarlingPDFReadBudget *)budget;
- (void)_darlingSetPage:(nullable PDFPage *)page;
- (void)_darlingLinkPopup:(PDFAnnotation *)popup;
- (BOOL)_darlingDrawsWithoutAppearance;
@end

@interface PDFBorder (PDFKitInternal)
- (instancetype)_initWithLineWidth:(CGFloat)lineWidth style:(PDFBorderStyle)style
                       dashPattern:(nullable NSArray *)dashPattern;
@end
