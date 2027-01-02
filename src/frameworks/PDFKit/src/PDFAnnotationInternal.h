// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// What reads annotations from a file and what they are made of.

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFBorder.h>

#import <PDFKit/PDFAction.h>

@class PDFDocumentReader;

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
    // Of a file's annotation, for saving: the values before the first change, and whether its appearance or action
    // was taken away, which the values do not show.
    NSDictionary *read;
    BOOL touched;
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
- (NSDictionary *)_darlingValues;
- (NSUInteger)flags;
- (BOOL)_darlingIsFromFile;
// Whether an annotation of a file holds what it did when read.
- (BOOL)_darlingIsAsRead;
@end

// An action can be changed where it is, which neither its annotation nor its outline item notices: it says so itself.
@interface PDFAction (PDFKitInternal)
- (void)_darlingSetChanged;
- (BOOL)_darlingChanged;
@end

@interface PDFBorder (PDFKitInternal)
- (instancetype)_initWithLineWidth:(CGFloat)lineWidth style:(PDFBorderStyle)style
                       dashPattern:(nullable NSArray *)dashPattern;
@end
