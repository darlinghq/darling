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

#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFDocument.h>
#import "PDFPageInternal.h"
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>

// The four image initialization option keys of PDFPage (macOS 13). The documentation gives no string values; reading the exported
// constants on macOS 26.7.3 shows each is its own symbol name, as for the PDFDocument write options.
// Test: tests/src/pdfkit_page_image_options.m
PDFPageImageInitializationOption const PDFPageImageInitializationOptionMediaBox = @"PDFPageImageInitializationOptionMediaBox";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionRotation = @"PDFPageImageInitializationOptionRotation";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionUpscaleIfSmaller = @"PDFPageImageInitializationOptionUpscaleIfSmaller";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionCompressionQuality = @"PDFPageImageInitializationOptionCompressionQuality";

@interface PDFDocument (PDFPageIndexQuery)
- (NSUInteger)indexForPage:(PDFPage *)page;
@end

static NSInteger normalizeRotation(NSInteger angle)
{
    if (angle % 90 != 0) {
        [NSException raise:NSInvalidArgumentException
                    format:@"PDFPage rotation must be a multiple of 90 degrees (got %ld)", (long)angle];
    }
    NSInteger mod = angle % 360;
    if (mod < 0)
        mod += 360;
    return mod;
}

static BOOL displayBoxToCGBox(PDFDisplayBox box, CGPDFBox *outBox)
{
    switch (box) {
        case kPDFDisplayBoxMediaBox:
            *outBox = kCGPDFMediaBox;
            return YES;
        case kPDFDisplayBoxCropBox:
            *outBox = kCGPDFCropBox;
            return YES;
        case kPDFDisplayBoxBleedBox:
            *outBox = kCGPDFBleedBox;
            return YES;
        case kPDFDisplayBoxTrimBox:
            *outBox = kCGPDFTrimBox;
            return YES;
        case kPDFDisplayBoxArtBox:
            *outBox = kCGPDFArtBox;
            return YES;
        default:
            return NO;
    }
}

@implementation PDFPage

- (instancetype)init
{
    if ((self = [super init])) {
        _rotation = 0;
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
        int rawRotation = CGPDFPageGetRotationAngle(pageRef);
        _rotation = (rawRotation % 90 == 0) ? normalizeRotation(rawRotation) : 0;
        _pageRef = CGPDFPageRetain(pageRef);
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

- (NSString *)label
{
    NSUInteger idx = NSNotFound;
    @autoreleasepool {
        PDFDocument *doc = objc_loadWeak(&_document);
        if (doc != nil && [doc respondsToSelector:@selector(indexForPage:)])
            idx = [doc indexForPage:self];
    }
    if (idx != NSNotFound)
        return [NSString stringWithFormat:@"%lu", (unsigned long)(idx + 1)];
    if (_pageRef != NULL) {
        size_t pageNumber = CGPDFPageGetPageNumber(_pageRef);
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
}

- (CGRect)boundsForBox:(PDFDisplayBox)box
{
    CGPDFBox cgBox;
    if (_pageRef == NULL || !displayBoxToCGBox(box, &cgBox))
        return CGRectZero;

    CGRect rect = CGPDFPageGetBoxRect(_pageRef, cgBox);
    if (CGRectIsEmpty(rect) && cgBox != kCGPDFMediaBox)
        rect = CGPDFPageGetBoxRect(_pageRef, kCGPDFMediaBox);
    return rect;
}

- (void)drawWithBox:(PDFDisplayBox)box toContext:(CGContextRef)context
{
    CGPDFBox cgBox;
    if (_pageRef == NULL || context == NULL || !displayBoxToCGBox(box, &cgBox))
        return;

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
