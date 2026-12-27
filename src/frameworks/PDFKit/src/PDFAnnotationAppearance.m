// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// Draws an annotation from its normal appearance (ISO 32000-1, 12.5.5), and without one a text markup
// (12.5.6.10) or the border a link asks for.
// Test: tests/src/pdfkit_appearances.m

#import <PDFKit/PDFAnnotation.h>
#import <PDFKit/PDFBorder.h>
#import <PDFKit/PDFDocument.h>
#import <Onyx2D/O2Context.h>
#import <Onyx2D/O2PDFDictionary.h>
#import <Onyx2D/O2PDFPage.h>
#import <Onyx2D/O2PDFStream.h>
#import "PDFAnnotationInternal.h"
#import "PDFPageInternal.h"
#import <AppKit/NSColor.h>
#import <AppKit/NSGraphics.h>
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
static BOOL isOutsideClip(CGRect clip, CGRect rect)
{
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

// A dash pattern that would take more strokes than this around a link is drawn solid: a file chooses both.
static const CGFloat maximumDashes = 10000;

@implementation PDFAnnotation (Drawing)

// The color to draw with, nil for one that the file says is transparent. GUESS: without a color a
// highlight is yellow and a line or border black.
- (NSColor *)_drawingColor:(NSColor *)fallback
{
    NSColor *color = [self color];
    if (!color) {
        id given = [self valueForAnnotationKey: PDFAnnotationKeyColor];
        if ([given isKindOfClass: [NSArray class]] && [given count] == 0)
            return nil;
        color = fallback;
    }
    return [color colorUsingColorSpaceName: NSDeviceRGBColorSpace];
}

// The fallbacks take nothing of how the caller last painted.
static void setPaintState(CGContextRef context, CGBlendMode blend)
{
    CGContextSetAlpha(context, 1);
    CGContextSetBlendMode(context, blend);
    CGContextSetLineCap(context, kCGLineCapButt);
    CGContextSetLineJoin(context, kCGLineJoinMiter);
}

// The points of a quadrilateral are in the order top left, top right, bottom left, bottom right of its
// text, as files write them, or around the outline from the bottom left, the order of ISO 32000-1 (GUESS).
// A highlight is the upright box around them; a line lies along the bottom or through the middle, a fourteenth of the height thick and
// at least 1 point (GUESS).
- (void)_drawMarkup:(NSString *)type inContext:(CGContextRef)context
{
    BOOL highlight = [type isEqualToString: @"Highlight"];
    NSColor *color = [self _drawingColor: highlight ? [NSColor yellowColor] : [NSColor blackColor]];
    NSArray *points = [self quadrilateralPoints];
    // GUESS: one that an application made without quadrilaterals marks its bounds
    if (!_darlingState->reader && ![self valueForAnnotationKey: PDFAnnotationKeyQuadPoints]) {
        CGFloat width = NSWidth([self bounds]), height = NSHeight([self bounds]);
        points = @[[NSValue valueWithPoint: NSMakePoint(0, height)], [NSValue valueWithPoint: NSMakePoint(width, height)],
            [NSValue valueWithPoint: NSZeroPoint], [NSValue valueWithPoint: NSMakePoint(width, 0)]];
    }
    if (!color)
        return;
    setPaintState(context, highlight ? kCGBlendModeMultiply : kCGBlendModeNormal);
    CGContextSetRGBFillColor(context, [color redComponent], [color greenComponent], [color blueComponent],
        [color alphaComponent]);
    NSPoint origin = [self bounds].origin;
    CGRect clip = CGContextGetClipBoundingBox(context);
    CGContextBeginPath(context);
    for (NSUInteger i = 0; i + 4 <= [points count]; i += 4) {
        CGPoint p[4];
        BOOL finite = YES;
        for (NSUInteger j = 0; j < 4; j++) {
            NSPoint point = [points[i + j] pointValue];
            p[j] = CGPointMake(origin.x + point.x, origin.y + point.y);
            finite = finite && isfinite(p[j].x) && isfinite(p[j].y);
        }
        if (!finite)
            continue;
        if (!highlight) {
            // around the outline, the two sides point opposite ways
            if ((p[1].x - p[0].x) * (p[3].x - p[2].x) + (p[1].y - p[0].y) * (p[3].y - p[2].y) < 0) {
                CGPoint left = p[0], right = p[1];
                p[0] = p[3], p[1] = p[2], p[2] = left, p[3] = right;
            }
            CGFloat dx = p[0].x - p[2].x, dy = p[0].y - p[2].y, height = hypot(dx, dy);
            if (!(height > 0 && isfinite(height)))
                continue;
            CGFloat thickness = MAX(1, height / 14);
            CGFloat lift = [type isEqualToString: @"StrikeOut"] ? (height - thickness) / 2 : 0;
            dx /= height, dy /= height;
            CGPoint left = p[2], right = p[3];
            p[0] = CGPointMake(left.x + dx * (lift + thickness), left.y + dy * (lift + thickness));
            p[1] = CGPointMake(right.x + dx * (lift + thickness), right.y + dy * (lift + thickness));
            p[2] = CGPointMake(left.x + dx * lift, left.y + dy * lift);
            p[3] = CGPointMake(right.x + dx * lift, right.y + dy * lift);
        }
        CGFloat minX = p[0].x, minY = p[0].y, maxX = p[0].x, maxY = p[0].y;
        for (NSUInteger j = 1; j < 4; j++) {
            minX = MIN(minX, p[j].x), maxX = MAX(maxX, p[j].x);
            minY = MIN(minY, p[j].y), maxY = MAX(maxY, p[j].y);
        }
        CGRect box = CGRectMake(minX, minY, maxX - minX, maxY - minY);
        if (!isFiniteRect(box) || isOutsideClip(clip, box))
            continue;
        if (highlight) {
            // all in one path, filled once: where two overlap, the colour is not multiplied twice
            CGContextAddRect(context, box);
        } else {
            CGContextMoveToPoint(context, p[0].x, p[0].y);
            CGContextAddLineToPoint(context, p[1].x, p[1].y);
            CGContextAddLineToPoint(context, p[3].x, p[3].y);
            CGContextAddLineToPoint(context, p[2].x, p[2].y);
            CGContextClosePath(context);
            CGContextFillPath(context);
        }
    }
    if (highlight)
        CGContextFillPath(context);
}

// Only a border that the file or the application gives: drawing the default of ISO 32000-1, 1 point,
// would box the links of many files (GUESS). Beveled and inset borders are drawn solid (GUESS).
- (void)_drawLinkBorderInContext:(CGContextRef)context
{
    PDFBorder *border = [self border];
    NSRect bounds = [self bounds];
    CGFloat width = MIN([border lineWidth], MIN(NSWidth(bounds), NSHeight(bounds)));
    NSColor *color = [self _drawingColor: [NSColor blackColor]];
    if (!(width > 0 && isFiniteRect(NSRectToCGRect(bounds))) || !color
            || isOutsideClip(CGContextGetClipBoundingBox(context), NSRectToCGRect(bounds)))
        return;
    setPaintState(context, kCGBlendModeNormal);
    CGContextSetRGBStrokeColor(context, [color redComponent], [color greenComponent], [color blueComponent],
        [color alphaComponent]);
    CGContextSetLineWidth(context, width);
    CGFloat lengths[16], sum = 0;
    NSArray *pattern = [border style] == kPDFBorderStyleDashed ? [border dashPattern] : nil;
    size_t count = [pattern count] <= 16 ? [pattern count] : 0;
    for (size_t i = 0; i < count; i++)
        sum += lengths[i] = [pattern[i] doubleValue];
    if (sum > 0 && 2 * (NSWidth(bounds) + NSHeight(bounds)) / sum <= maximumDashes)
        CGContextSetLineDash(context, 0, lengths, count);
    else
        CGContextSetLineDash(context, 0, NULL, 0);
    CGRect rect = CGRectInset(NSRectToCGRect(bounds), width / 2, width / 2);
    if ([border style] == kPDFBorderStyleUnderline) {
        CGContextBeginPath(context);
        CGContextMoveToPoint(context, NSMinX(bounds), CGRectGetMinY(rect));
        CGContextAddLineToPoint(context, NSMaxX(bounds), CGRectGetMinY(rect));
        CGContextStrokePath(context);
    } else {
        CGContextStrokeRect(context, rect);
    }
}

// The Matrix applied to the BBox, and the upright box around that fitted to the bounds. Draws nothing
// where this cannot be done.
- (void)_drawAppearance:(CGPDFStreamRef)appearance inContext:(CGContextRef)context
{
    NSRect bounds = [self bounds];
    // the matrix below fits the form into the bounds, so this is where it would be drawn
    if (!isFiniteRect(NSRectToCGRect(bounds)) || isOutsideClip(CGContextGetClipBoundingBox(context), NSRectToCGRect(bounds)))
        return;
    @synchronized (_darlingState->reader) {
        CGPDFDictionaryRef form = CGPDFStreamGetDictionary(appearance);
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
            (CGPDFPageRef)pageDrawing(appearance, _darlingState->reader->_documentRef));
    }
}

// The types drawn here when they have no appearance; all others are drawn from theirs only.
- (BOOL)_darlingDrawsWithoutAppearance
{
    return [@[@"Link", @"Highlight", @"Underline", @"StrikeOut"] containsObject: [self type]];
}

- (void)drawWithBox:(PDFDisplayBox)box inContext:(CGContextRef)context
{
    if (!context)
        return;
    PDFPage *page = [self page];
    CGPoint origin = page ? [page boundsForBox: box].origin : CGPointZero;
    CGContextSaveGState(context);
    @try {
        CGContextTranslateCTM(context, -origin.x, -origin.y);
        NSString *type = [self type];
        CGPDFStreamRef appearance = _darlingState->appearance;
        if (appearance)
            [self _drawAppearance: appearance inContext: context];
        else if ([self _darlingDrawsWithoutAppearance] && [type isEqualToString: @"Link"])
            [self _drawLinkBorderInContext: context];
        else if ([self _darlingDrawsWithoutAppearance])
            [self _drawMarkup: type inContext: context];
    } @finally {
        CGContextRestoreGState(context);
    }
}

@end
