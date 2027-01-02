/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import "PDFViewInternal.h"
#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFDocument.h>
#import "PDFPageInternal.h"
#import <CorePDF/PDFPageText.h>
#import "PDFSelectionInternal.h"
#import <AppKit/NSImage.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#include <math.h>

// The four image initialization option keys of PDFPage (macOS 13). The documentation gives no string values; reading the exported
// constants on macOS 26.7.3 shows each is its own symbol name, as for the PDFDocument write options.
// Test: tests/src/pdfkit_page_image_options.m
PDFPageImageInitializationOption const PDFPageImageInitializationOptionMediaBox = @"PDFPageImageInitializationOptionMediaBox";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionRotation = @"PDFPageImageInitializationOptionRotation";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionUpscaleIfSmaller = @"PDFPageImageInitializationOptionUpscaleIfSmaller";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionCompressionQuality = @"PDFPageImageInitializationOptionCompressionQuality";

// Exported strings observed via dlsym on Apple PDFKit; note doubled "Notification" on add/remove.
// Test: tests/src/pdfkit_preview_constants.m
NSNotificationName const PDFPageAnnotationAddedNotification = @"PDFPageAnnotationAddedNotificationNotification";
NSNotificationName const PDFPageAnnotationRemovedNotification = @"PDFPageAnnotationRemovedNotificationNotification";
NSNotificationName const PDFPageDrawingCompleteNotification = @"PDFPageDrawingComplete";
NSString * const PDFPageImageProperty_DarkModeRendering = @"PDFPageImageProperty_DarkModeRendering";
NSString * const PDFPageImageProperty_DrawAnnotations = @"PDFPageImageProperty_DrawAnnotations";
NSString * const PDFPageImageProperty_DrawBookmark = @"PDFPageImageProperty_DrawBookmark";
NSString * const PDFPageImageProperty_WithRotation = @"PDFPageImageProperty_WithRotation";

@interface PDFDocument (PDFPageIndexQuery)
- (NSUInteger)indexForPage:(PDFPage *)page;
@end

// The page an empty PDFPage (or a page of a locked document) reports: US letter.
// Observed on macOS 10.14.4.
static const CGRect defaultPageBounds = { { 0, 0 }, { 612, 792 } };

// QUIRK: an angle that is not a multiple of 90 is not rejected, it goes to the nearest
// multiple, halfway cases upwards (45 -> 90, -45 -> 0, -46 -> 270), both for -setRotation:
// and for a page's /Rotate (which CGPDFPageGetRotationAngle returns as written). The
// documentation only allows multiples of 90.
// Evidence: black-box observation on macOS 10.14.4. Test: tests/src/pdfkit_document.m.
static NSInteger normalizeRotation(NSInteger angle)
{
    NSInteger mod = angle % 360;
    if (mod < 0)
        mod += 360;
    return ((mod + 45) / 90 * 90) % 360;
}

// A box outside PDFDisplayBox raises NSRangeException, as observed on macOS 10.14.4.
static CGPDFBox displayBoxToCGBox(PDFDisplayBox box, NSString *method)
{
    switch (box) {
        case kPDFDisplayBoxMediaBox:
            return kCGPDFMediaBox;
        case kPDFDisplayBoxCropBox:
            return kCGPDFCropBox;
        case kPDFDisplayBoxBleedBox:
            return kCGPDFBleedBox;
        case kPDFDisplayBoxTrimBox:
            return kCGPDFTrimBox;
        case kPDFDisplayBoxArtBox:
            return kCGPDFArtBox;
        default:
            [NSException raise:NSRangeException format:@"%@: box is out of range", method];
            return kCGPDFMediaBox;
    }
}

// The longest side of a thumbnail, so that no size asked for can exhaust memory. The bitmap is 64 MB at
// most and is copied once into the image, so the peak is about twice that.
static const CGFloat maxThumbnailSide = 4096;

@implementation PDFPage

- (instancetype)init
{
    if ((self = [super init])) {
        _rotation = 0;
        _pageIndex = NSNotFound;
        _darlingState = calloc(1, sizeof *_darlingState);
    }
    return self;
}

- (instancetype)_initWithCGPDFPage:(CGPDFPageRef)pageRef document:(PDFDocument *)document
{
    if (pageRef == NULL) {
        [self release];
        return nil;
    }
    if ((self = [self init])) {
        _rotation = normalizeRotation(CGPDFPageGetRotationAngle(pageRef));
        _pageRef = CGPDFPageRetain(pageRef);
        _reader = [[document _reader] retain];
        objc_storeWeak(&_document, document);
    }
    return self;
}

- (void)_setDocument:(PDFDocument *)document
{
    objc_storeWeak(&_document, document);
}

- (void)dealloc
{
    objc_storeWeak(&_document, nil);
    if (_pageRef != NULL) {
        CGPDFPageRelease(_pageRef);
        _pageRef = NULL;
    }
    if (_darlingState != NULL) {
        [_darlingState->annotations release];
        [_darlingState->read release];
        free(_darlingState);
    }
    [_reader release]; // after the page: it keeps the CGPDFDocument
    [super dealloc];
}

- (CGPDFPageRef)pageRef
{
    return _pageRef;
}

- (PDFDocument *)document
{
    return objc_loadWeak(&_document);
}

- (NSUInteger)_pageIndex
{
    return _pageIndex;
}

- (void)_setPageIndex:(NSUInteger)index
{
    _pageIndex = index;
}

// The content of a locked document cannot be read: Onyx2D does not decrypt.
- (BOOL)_isUnreadable
{
    if (_pageRef == NULL)
        return YES;
    // not through the document, which the page may outlive
    @synchronized (_reader) {
        return _reader != nil && _reader->_documentRef != NULL && !CGPDFDocumentIsUnlocked(_reader->_documentRef);
    }
}

// Read on first use. nil for a page without content that can be read.
- (PDFPageText *)_pageText
{
    if ([self _isUnreadable])
        return nil;
    @synchronized (_reader) {
        NSNumber *key = [NSNumber numberWithUnsignedInteger:_pageIndex];
        PDFPageText *text = [_reader->_pageTexts objectForKey:key];
        if (text == nil) {
            text = [[[PDFPageText alloc] initWithPage:_pageRef] autorelease];
            [_reader->_pageTexts setObject:text forKey:key];
        }
        return text;
    }
}

- (NSString *)string
{
    return [[self _pageText] string];
}

- (NSUInteger)numberOfCharacters
{
    return [[self string] length];
}

- (CGRect)characterBoundsAtIndex:(NSInteger)index
{
    PDFPageText *text = [self _pageText];
    if (text == nil || index < 0)
        return CGRectZero;
    return [text boundsAtIndex:index];
}

// Of the boxes that hold the point (they overlap in rotated text), the one with the nearest middle.
- (NSInteger)characterIndexAtPoint:(CGPoint)point
{
    PDFPageText *text = [self _pageText];
    NSString *string = [text string];
    NSInteger found = -1;
    CGFloat nearest = INFINITY;
    for (NSUInteger i = 0; i < [string length]; i++) {
        CGRect bounds = [text boundsAtIndex:i];
        if ([string characterAtIndex:i] == '\n' || CGRectIsEmpty(bounds) || !CGRectContainsPoint(bounds, point))
            continue;
        CGFloat distance = hypot(point.x - CGRectGetMidX(bounds), point.y - CGRectGetMidY(bounds));
        if (distance < nearest) {
            found = i;
            nearest = distance;
        }
    }
    return found;
}

- (NSUInteger)_characterIndexInRect:(CGRect)rect atEnd:(BOOL)atEnd
{
    PDFPageText *text = [self _pageText];
    NSString *string = [text string];
    NSUInteger found = NSNotFound;
    CGRect best = CGRectZero;
    for (NSUInteger i = 0; i < [string length]; i++) {
        CGRect bounds = [text boundsAtIndex:i];
        if ([string characterAtIndex:i] == '\n' || CGRectIsEmpty(bounds) || !CGRectContainsRect(rect, bounds))
            continue;
        CGFloat above = CGRectGetMidY(bounds) - CGRectGetMidY(best);
        BOOL sameLine = fabs(above) < 0.5 * fmin(bounds.size.height, best.size.height);
        BOOL better = sameLine
            ? (atEnd ? CGRectGetMaxX(bounds) > CGRectGetMaxX(best) : CGRectGetMinX(bounds) < CGRectGetMinX(best))
            : (atEnd ? above < 0 : above > 0);
        if (found == NSNotFound || better) {
            found = i;
            best = bounds;
        }
    }
    return found;
}

- (NSUInteger)_characterIndexFromPoint:(CGPoint)point atEnd:(BOOL)atEnd
{
    PDFPageText *text = [self _pageText];
    NSString *string = [text string];
    NSUInteger found = NSNotFound;
    for (NSUInteger i = 0; i < [string length]; i++) {
        CGRect bounds = [text boundsAtIndex:i];
        if ([string characterAtIndex:i] == '\n' || CGRectIsEmpty(bounds))
            continue;
        BOOL inLine = CGRectGetMinY(bounds) <= point.y && point.y <= CGRectGetMaxY(bounds);
        CGFloat middle = CGRectGetMidX(bounds);
        if (atEnd) {
            if (CGRectGetMinY(bounds) >= point.y || (inLine && middle <= point.x))
                found = i;
        } else if (CGRectGetMaxY(bounds) <= point.y || (inLine && middle >= point.x)) {
            return i;
        }
    }
    return found;
}

// nil when nothing of the range is on the page.
static PDFSelection *selectionWithRange(PDFPage *page, NSRange range)
{
    PDFSelection *selection = [[[PDFSelection alloc] initWithDocument:[page document]] autorelease];
    [selection _addRange:range onPage:page];
    return [[selection pages] count] > 0 ? selection : nil;
}

- (PDFSelection *)selectionForRange:(NSRange)range
{
    NSUInteger length = [self numberOfCharacters];
    if (range.length == 0 || range.location >= length || range.length > length - range.location)
        [NSException raise:NSRangeException format:@"selectionForRange: %@ of %lu characters",
            NSStringFromRange(range), (unsigned long)length];
    return selectionWithRange(self, range);
}

// The characters whose middle is in the rectangle.
- (PDFSelection *)selectionForRect:(CGRect)rect
{
    PDFPageText *text = [self _pageText];
    NSString *string = [text string];
    PDFSelection *selection = [[[PDFSelection alloc] initWithDocument:[self document]] autorelease];
    NSUInteger start = NSNotFound, length = [string length];
    for (NSUInteger i = 0; i <= length; i++) {
        BOOL inside = NO;
        if (i < length && [string characterAtIndex:i] != '\n') {
            CGRect bounds = [text boundsAtIndex:i];
            inside = CGRectContainsPoint(rect, CGPointMake(CGRectGetMidX(bounds), CGRectGetMidY(bounds)));
        }
        if (inside && start == NSNotFound) {
            start = i;
        } else if (!inside && start != NSNotFound) {
            [selection _addRange:NSMakeRange(start, i - start) onPage:self];
            start = NSNotFound;
        }
    }
    return [[selection pages] count] > 0 ? selection : nil;
}

// Letters, digits and symbols; an apostrophe belongs to the word it stands inside.
static BOOL isWordUnit(NSString *string, NSUInteger index)
{
    NSCharacterSet *white = [NSCharacterSet whitespaceAndNewlineCharacterSet];
    NSCharacterSet *punctuation = [NSCharacterSet punctuationCharacterSet];
    unichar unit = [string characterAtIndex:index];
    if (unit == '\'' || unit == 0x2019) {
        if (index == 0 || index + 1 >= [string length])
            return NO;
        unichar before = [string characterAtIndex:index - 1], after = [string characterAtIndex:index + 1];
        return ![white characterIsMember:before] && ![punctuation characterIsMember:before] &&
            ![white characterIsMember:after] && ![punctuation characterIsMember:after];
    }
    return ![white characterIsMember:unit] && ![punctuation characterIsMember:unit];
}

- (PDFSelection *)selectionForWordAtPoint:(CGPoint)point
{
    NSInteger index = [self characterIndexAtPoint:point];
    NSString *string = [self string];
    if (index < 0 || [[NSCharacterSet whitespaceAndNewlineCharacterSet]
            characterIsMember:[string characterAtIndex:index]])
        return nil;
    NSUInteger start = index, end = index + 1;
    if (isWordUnit(string, index)) {
        while (start > 0 && isWordUnit(string, start - 1))
            start--;
        while (end < [string length] && isWordUnit(string, end))
            end++;
    }
    return selectionWithRange(self, NSMakeRange(start, end - start));
}

- (PDFSelection *)selectionForLineAtPoint:(CGPoint)point
{
    NSInteger index = [self characterIndexAtPoint:point];
    if (index < 0)
        return nil;
    NSString *string = [self string];
    NSUInteger start = index, end = index + 1;
    while (start > 0 && [string characterAtIndex:start - 1] != '\n')
        start--;
    while (end < [string length] && [string characterAtIndex:end] != '\n')
        end++;
    return selectionWithRange(self, NSMakeRange(start, end - start));
}

// From the first to the last character inside the rectangle that the two points span.
- (PDFSelection *)selectionFromPoint:(CGPoint)startPoint toPoint:(CGPoint)endPoint
{
    CGRect rect = CGRectStandardize(CGRectMake(startPoint.x, startPoint.y,
        endPoint.x - startPoint.x, endPoint.y - startPoint.y));
    NSUInteger first = [self _characterIndexInRect:rect atEnd:NO];
    if (first == NSNotFound)
        return nil;
    NSUInteger last = [self _characterIndexInRect:rect atEnd:YES];
    return selectionWithRange(self, NSMakeRange(MIN(first, last), MAX(first, last) - MIN(first, last) + 1));
}

- (NSString *)label
{
    if ([self _isUnreadable])
        return nil;
    NSUInteger idx = NSNotFound;
    @autoreleasepool {
        PDFDocument *doc = objc_loadWeak(&_document);
        if (doc != nil && [doc respondsToSelector:@selector(indexForPage:)])
            idx = [doc indexForPage:self];
    }
    if (idx != NSNotFound)
        return [NSString stringWithFormat:@"%lu", (unsigned long)(idx + 1)];
    if (_pageRef != NULL) {
        size_t pageNumber;
        @synchronized (_reader) {
            pageNumber = CGPDFPageGetPageNumber(_pageRef);
        }
        if (pageNumber > 0)
            return [NSString stringWithFormat:@"%zu", pageNumber];
    }
    return nil;
}

- (NSInteger)rotation
{
    return _rotation;
}

- (BOOL)_darlingIsTurned
{
    // a page of a locked document starts unturned
    return _rotation != (_pageRef != NULL ? normalizeRotation(CGPDFPageGetRotationAngle(_pageRef)) : 0);
}

- (void)setRotation:(NSInteger)rotation
{
    _rotation = normalizeRotation(rotation);
    DarlingPDFGeometryGeneration++;
}

- (CGRect)boundsForBox:(PDFDisplayBox)box
{
    CGPDFBox cgBox = displayBoxToCGBox(box, @"boundsForBox:");
    if ([self _isUnreadable])
        return defaultPageBounds;

    @synchronized (_reader) {
        CGRect rect = CGPDFPageGetBoxRect(_pageRef, cgBox);
        if (CGRectIsEmpty(rect) && cgBox != kCGPDFMediaBox)
            rect = CGPDFPageGetBoxRect(_pageRef, kCGPDFMediaBox);
        return rect;
    }
}

- (void)drawWithBox:(PDFDisplayBox)box toContext:(CGContextRef)context
{
    CGPDFBox cgBox = displayBoxToCGBox(box, @"drawWithBox:toContext:");
    if (context == NULL || [self _isUnreadable])
        return;

    CGSize size;
    @synchronized (_reader) {
        CGRect boxRect = CGPDFPageGetBoxRect(_pageRef, cgBox);
        if (CGRectIsEmpty(boxRect) && cgBox != kCGPDFMediaBox) {
            cgBox = kCGPDFMediaBox;
            boxRect = CGPDFPageGetBoxRect(_pageRef, cgBox);
        }
        if (CGRectIsEmpty(boxRect))
            return;

        NSInteger turns = (_rotation / 90) % 4;
        CGRect targetRect = (turns % 2)
            ? CGRectMake(0, 0, boxRect.size.height, boxRect.size.width)
            : CGRectMake(0, 0, boxRect.size.width, boxRect.size.height);
        int pageMod = CGPDFPageGetRotationAngle(_pageRef) % 360;
        int delta = (int)((_rotation - pageMod + 720) % 360);

        CGContextSaveGState(context);
        CGContextClipToRect(context, targetRect);
        CGAffineTransform transform = CGPDFPageGetDrawingTransform(_pageRef, cgBox, targetRect, delta, true);
        CGContextConcatCTM(context, transform);
        CGContextDrawPDFPage(context, _pageRef);
        CGContextRestoreGState(context);
        size = boxRect.size;
    }
    // outside the lock: an override may wait for a thread that reads the document
    [self _drawAnnotationsWithBox: box size: size context: context];
}

// GUESS: the documentation does not say how size is used. The image has the aspect ratio of the turned box
// and fits in size, at one pixel per point. A page whose content cannot be read is blank, as in PDFView.
- (NSImage *)thumbnailOfSize:(NSSize)size forBox:(PDFDisplayBox)box
{
    NSSize page = rotatedBoxSize([self boundsForBox:box], _rotation);
    // false for NaN too
    if (!(size.width > 0 && size.height > 0 && page.width > 0 && page.height > 0 && isfinite(page.width) && isfinite(page.height)))
        return [[[NSImage alloc] initWithSize:NSZeroSize] autorelease];

    CGFloat scale = MIN(MIN(size.width / page.width, size.height / page.height),
                        maxThumbnailSide / MAX(page.width, page.height));
    // Both sides are truncated, and there is no image below one pixel, as on macOS 26.7.3.
    size_t width = page.width * scale;
    size_t height = page.height * scale;
    if (width == 0 || height == 0)
        return [[[NSImage alloc] initWithSize:NSZeroSize] autorelease];

    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    // An explicit byte order: Onyx2D stores the default order as ABGR, unlike Apple's RGBA.
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, width * 4, colorSpace,
                                                 kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(colorSpace);
    if (context == NULL)
        return [[[NSImage alloc] initWithSize:NSZeroSize] autorelease];
    CGContextSetRGBFillColor(context, 1, 1, 1, 1);
    CGContextFillRect(context, CGRectMake(0, 0, width, height));
    CGContextScaleCTM(context, width / page.width, height / page.height);
    [self drawWithBox:box toContext:context];

    CGImageRef cgImage = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    NSImage *thumbnail = [[NSImage alloc] initWithCGImage:cgImage size:NSMakeSize(width, height)];
    CGImageRelease(cgImage);
    return [thumbnail autorelease];
}

// Private. Preview draws its sidebar thumbnails with it. INFERRED: the image is the one of thumbnailOfSize:forBox:.
// Preview passes PDFPageImageProperty_DarkModeRendering NO, _DrawAnnotations YES and _WithRotation YES. The options
// are not read: the image is always turned and never dark, and has the annotations once drawWithBox:toContext: draws them.
- (NSImage *)imageOfSize:(NSSize)size forBox:(PDFDisplayBox)box withOptions:(NSDictionary *)options
{
    return [self thumbnailOfSize:size forBox:box];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
