// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Darling Developers
// The annotations of a page, from its /Annots (ISO 32000-1, 12.5). The file may be broken: how many
// are read and how much is copied out of them is bounded.
// Test: tests/src/pdfkit_links.m

#import <PDFKit/PDFPage.h>
#import <PDFKit/PDFAnnotation.h>
#import "PDFAnnotationInternal.h"
#import "PDFTargetReader.h"
#import "PDFPageInternal.h"

// GUESS: limits far above what a real page has.
static const size_t maximumAnnotations = 10000;
static const NSUInteger maximumValuesOfPage = 200000;
static const NSUInteger maximumBytesOfPage = 16 << 20;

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
            DarlingPDFReadBudget budget = {maximumValuesOfPage, maximumBytesOfPage};
            size_t count = MIN(CGPDFArrayGetCount(array), maximumAnnotations);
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
