// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// What reads annotations from a file and what they are made of.

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFBorder.h>

// How much may still be copied out of a file.
typedef struct {
    NSUInteger values, bytes;
    unsigned reached; // 1 << DarlingPDFLimit, for each that left something out
} DarlingPDFReadBudget;

@interface PDFAnnotation (PDFKitInternal)
// Inside the lock of the reader. nil for a dictionary without a subtype.
- (nullable instancetype)_initWithCGPDFDictionary:(CGPDFDictionaryRef)dictionary
    reader:(PDFDocumentReader *)reader page:(PDFPage *)page budget:(DarlingPDFReadBudget *)budget;
@end

@interface PDFBorder (PDFKitInternal)
- (instancetype)_initWithLineWidth:(CGFloat)lineWidth style:(PDFBorderStyle)style
                       dashPattern:(nullable NSArray *)dashPattern;
@end
