// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Draws an annotation from its normal appearance (ISO 32000-1, 12.5.5).
// Test: tests/src/pdfkit_appearances.m

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFDocument.h>
#import <Onyx2D/O2Context.h>
#import <Onyx2D/O2PDFDictionary.h>
#import <Onyx2D/O2PDFPage.h>
#import <Onyx2D/O2PDFStream.h>
#import "PDFAnnotationInternal.h"
#import "PDFPageInternal.h"
#include <math.h>

// The finite numbers of an array of this many.
static BOOL getArrayNumbers(CGPDFArrayRef array, CGFloat *numbers, size_t count)
{
    if (CGPDFArrayGetCount(array) != count)
        return NO;
    for (size_t i = 0; i < count; i++) {
        if (!CGPDFArrayGetNumber(array, i, &numbers[i]) || !isfinite(numbers[i]))
            return NO;
    }
    return YES;
}

static BOOL isFiniteRect(CGRect rect)
{
    return isfinite(rect.origin.x) && isfinite(rect.origin.y) && isfinite(rect.size.width)
        && isfinite(rect.size.height);
}

// Nothing of the rectangle is inside the clip. An empty or infinite clip box says nothing.
static BOOL isOutsideClip(CGContextRef context, CGRect rect)
{
    CGRect clip = CGContextGetClipBoundingBox(context);
    return !CGRectIsEmpty(clip) && !CGRectIsInfinite(clip) && !CGRectIntersectsRect(clip, rect);
}

// A page whose content only draws the form, so that Onyx2D applies its Matrix, BBox, group and resources
// to a state of its own.
static O2PDFPage *pageDrawing(CGPDFStreamRef form, CGPDFDocumentRef document)
{
    O2PDFDictionary *forms = [O2PDFDictionary pdfDictionary];
    O2PDFDictionary *resources = [O2PDFDictionary pdfDictionary];
    O2PDFDictionary *page = [O2PDFDictionary pdfDictionary];
    [forms setObjectForKey: "A" value: (O2PDFStream *)form];
    [resources setObjectForKey: "XObject" value: forms];
    [page setObjectForKey: "Resources" value: resources];
    [page setObjectForKey: "Contents" value: [O2PDFStream pdfStreamWithBytes: "/A Do" length: 5]];
    return [O2PDFPage pdfPageWithDocument: (O2PDFDocument *)document pageNumber: 0 dictionary: page];
}

@implementation PDFAnnotation (Drawing)

// The Matrix applied to the BBox, and the upright box around that fitted to the bounds. Draws nothing
// where this cannot be done.
- (void)_drawAppearanceInContext:(CGContextRef)context
{
    NSRect bounds = [self bounds];
    // the matrix below fits the form into the bounds, so this is where it would be drawn
    if (!isFiniteRect(NSRectToCGRect(bounds)) || isOutsideClip(context, NSRectToCGRect(bounds)))
        return;
    @synchronized (_darlingState->reader) {
        CGPDFDictionaryRef form = CGPDFStreamGetDictionary(_darlingState->appearance);
        CGPDFArrayRef array;
        CGFloat b[4], m[6] = {1, 0, 0, 1, 0, 0};
        if (!CGPDFDictionaryGetArray(form, "BBox", &array) || !getArrayNumbers(array, b, 4))
            return;
        // Do ignores a Matrix that does not have six entries, so this does too
        if (CGPDFDictionaryGetArray(form, "Matrix", &array) && CGPDFArrayGetCount(array) == 6
                && !getArrayNumbers(array, m, 6))
            return;
        if (m[0] * m[3] - m[1] * m[2] == 0)
            return;
        CGRect box = CGRectApplyAffineTransform(
            CGRectMake(MIN(b[0], b[2]), MIN(b[1], b[3]), fabs(b[2] - b[0]), fabs(b[3] - b[1])),
            CGAffineTransformMake(m[0], m[1], m[2], m[3], m[4], m[5]));
        CGFloat x = NSWidth(bounds) / box.size.width, y = NSHeight(bounds) / box.size.height;
        CGAffineTransform fit = CGAffineTransformMake(x, 0, 0, y,
            NSMinX(bounds) - box.origin.x * x, NSMinY(bounds) - box.origin.y * y);
        if (!(x > 0 && y > 0 && isfinite(x) && isfinite(y) && isfinite(fit.tx) && isfinite(fit.ty)))
            return;
        CGContextConcatCTM(context, fit);
        CGContextDrawPDFPage(context,
            (CGPDFPageRef)pageDrawing(_darlingState->appearance, _darlingState->reader->_documentRef));
    }
}

- (void)drawWithBox:(PDFDisplayBox)box inContext:(CGContextRef)context
{
    if (!context || _darlingState->leftOut)
        return;
    PDFPage *page = [self page];
    CGPoint origin = page ? [page boundsForBox: box].origin : CGPointZero;
    CGContextSaveGState(context);
    @try {
        CGContextTranslateCTM(context, -origin.x, -origin.y);
        if (_darlingState->appearance)
            [self _drawAppearanceInContext: context];
    } @finally {
        CGContextRestoreGState(context);
    }
}

@end
