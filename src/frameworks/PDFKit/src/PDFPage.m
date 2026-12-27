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
#import "PDFPageText.h"
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>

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

@implementation PDFPage

- (instancetype)init
{
    if ((self = [super init])) {
        _rotation = 0;
        _pageIndex = NSNotFound;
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
    BOOL locked;
    @autoreleasepool {
        PDFDocument *doc = objc_loadWeak(&_document);
        locked = [doc isLocked];
    }
    return _pageRef == NULL || locked;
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
    }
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
