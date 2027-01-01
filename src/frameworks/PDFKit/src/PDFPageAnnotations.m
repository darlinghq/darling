// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The annotations of a page, from its /Annots (ISO 32000-1, 12.5). The file may be broken: how many
// are read and how much is copied out of them is bounded.
// Test: tests/src/pdfkit_links.m

#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFAnnotation.h>
#import <AppKit/NSPrintOperation.h>
#import "PDFAnnotationInternal.h"
#import "PDFTargetReader.h"
#import "PDFPageInternal.h"
#import "PDFLimits.h"

// GUESS: limits far above what a real page has.
static const size_t maximumAnnotations = 10000;
static const NSUInteger maximumValuesOfPage = 400000;
static const NSUInteger maximumBytesOfPage = 16 << 20;
static const NSTimeInterval maximumSecondsOfPage = 10;
// Limits of a whole document: several times the annotations of a long book full of links.
static const size_t maximumAnnotationsOfDocument = 250000;
static const NSUInteger maximumValuesOfDocument = 8000000;
static const NSUInteger maximumBytesOfDocument = 128 << 20;

@implementation PDFPage (Annotations)

// Inside the lock of the reader.
- (NSArray *)_readAnnotations
{
    NSMutableArray *result = [NSMutableArray array];
    // one that is listed again is not read again
    CFMutableSetRef seen = CFSetCreateMutable(NULL, 0, NULL);
    NSException *failure = nil;
    @try {
        CGPDFDictionaryRef page = CGPDFPageGetDictionary(_pageRef), dictionary;
        CGPDFArrayRef array;
        if (page && CGPDFDictionaryGetArray(page, "Annots", &array)) {
            DarlingPDFReadBudget budget = {
                MIN(maximumValuesOfPage, maximumValuesOfDocument - _reader->_annotationValuesRead),
                MIN(maximumBytesOfPage, maximumBytesOfDocument - _reader->_annotationBytesRead)};
            DarlingPDFReadBudget before = budget;
            size_t count = CGPDFArrayGetCount(array);
            if (count > maximumAnnotations) {
                count = maximumAnnotations;
                DarlingPDFNoteLimit(&_reader->_limitsLogged, DarlingPDFLimitPageAnnotations);
            }
            size_t left = maximumAnnotationsOfDocument - _reader->_annotationsRead;
            if (count > left) {
                count = left;
                DarlingPDFNoteLimit(&_reader->_limitsLogged, DarlingPDFLimitDocumentAnnotations);
            }
            _reader->_annotationsRead += count;
            for (size_t i = 0; i < count; i++) {
                // one broken annotation does not lose the others
                @try {
                    if (CGPDFArrayGetDictionary(array, i, &dictionary) && DarlingPDFVisit(seen, dictionary)) {
                        PDFAnnotation *annotation = [[PDFAnnotation alloc] _initWithCGPDFDictionary: dictionary
                            reader: _reader page: self budget: &budget];
                        if (annotation)
                            [result addObject: annotation];
                        [annotation release];
                    }
                } @catch (NSException *exception) {
                    failure = exception;
                }
            }
            _reader->_annotationValuesRead += before.values - budget.values;
            _reader->_annotationBytesRead += before.bytes - budget.bytes;
            if (budget.reached & (1u << DarlingPDFLimitValues))
                DarlingPDFNoteLimit(&_reader->_limitsLogged, DarlingPDFLimitValues);
            if (budget.reached & (1u << DarlingPDFLimitBytes))
                DarlingPDFNoteLimit(&_reader->_limitsLogged, DarlingPDFLimitBytes);
        }
    } @catch (NSException *exception) {
        failure = exception;
    } @finally {
        CFRelease(seen);
    }
    if (failure)
        NSLog(@"PDFKit: annotations not fully read: %@", failure);
    return result;
}

- (void)_drawAnnotationsWithBox:(PDFDisplayBox)box size:(CGSize)size context:(CGContextRef)context
{
    if (![self displaysAnnotations])
        return;
    CGAffineTransform turn = DarlingPDFPageTurn([self rotation], size);
    CGRect shown = CGRectApplyAffineTransform(CGRectMake(0, 0, size.width, size.height), turn);
    // GUESS: the print flag counts during a print operation only; a bitmap is a display
    BOOL printing = [NSPrintOperation currentOperation] != nil;
    NSTimeInterval deadline = [[NSProcessInfo processInfo] systemUptime] + maximumSecondsOfPage;
    BOOL late = NO;
    IMP builtIn = [PDFAnnotation instanceMethodForSelector: @selector(drawWithBox:inContext:)];
    for (PDFAnnotation *annotation in [self annotations]) {
        @autoreleasepool {
            // each appearance has its own limits, so many of them could still hold up the application
            if (!late && [[NSProcessInfo processInfo] systemUptime] > deadline) {
                late = YES;
                NSLog(@"PDFKit: drawing a page's annotations took too long; the others are left out");
            }
            if (late && [annotation methodForSelector: @selector(drawWithBox:inContext:)] == builtIn)
                continue;
            // an override that raises with unmatched saves leaves them, and a surplus restore pops the caller's
            CGContextSaveGState(context);
            @try {
                if (![[annotation type] isEqualToString: @"Popup"]
                        && (printing ? [annotation shouldPrint] : [annotation shouldDisplay])) {
                    CGContextClipToRect(context, shown);
                    CGContextConcatCTM(context, turn);
                    [annotation drawWithBox: box inContext: context];
                }
            } @catch (NSException *exception) {
                NSLog(@"PDFKit: an annotation not drawn: %@", exception);
            } @finally {
                CGContextRestoreGState(context);
                CGContextBeginPath(context);
            }
        }
    }
}

- (NSArray<PDFAnnotation *> *)annotations
{
    // not kept: unlocking gives the document other pages
    if (_darlingState == NULL || [self _isUnreadable])
        return [NSArray array];
    @synchronized (_reader) {
        if (!_darlingState->annotations)
            _darlingState->annotations = [[self _readAnnotations] copy];
        return [[_darlingState->annotations retain] autorelease];
    }
}

- (BOOL)displaysAnnotations
{
    return _darlingState == NULL || !_darlingState->hidesAnnotations;
}

- (void)setDisplaysAnnotations:(BOOL)displaysAnnotations
{
    if (_darlingState != NULL)
        _darlingState->hidesAnnotations = !displaysAnnotations;
}

- (PDFAnnotation *)annotationAtPoint:(CGPoint)point
{
    // the later one in the file lies on top
    for (PDFAnnotation *annotation in [[self annotations] reverseObjectEnumerator]) {
        if ([annotation shouldDisplay] && ![[annotation type] isEqualToString: @"Popup"]
                && CGRectContainsPoint(NSRectToCGRect([annotation bounds]), point))
            return annotation;
    }
    return nil;
}

@end
