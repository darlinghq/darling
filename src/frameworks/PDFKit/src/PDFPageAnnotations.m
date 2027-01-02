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

// The reader of a page of a file; a page that an application made has none.
- (id)_darlingAnnotationsLock
{
    return (id)_reader ?: (id)self;
}

// Inside that lock.
- (NSArray *)_readAnnotations
{
    NSMutableArray *result = [NSMutableArray array];
    // one that is listed again is not read again
    CFMutableSetRef seen = CFSetCreateMutable(NULL, 0, NULL);
    // the annotation of each dictionary, and the pop-up dictionary of each that names one
    CFMutableDictionaryRef made = CFDictionaryCreateMutable(NULL, 0, NULL, NULL);
    CFMutableDictionaryRef popups = CFDictionaryCreateMutable(NULL, 0, NULL, NULL);
    NSException *failure = nil;
    @try {
        // a page that an application made has none
        CGPDFDictionaryRef page = _pageRef ? CGPDFPageGetDictionary(_pageRef) : NULL, dictionary;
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
                        if (annotation) {
                            [result addObject: annotation];
                            CFDictionaryAddValue(made, dictionary, annotation);
                            CGPDFDictionaryRef popup;
                            if (![[annotation type] isEqualToString: @"Popup"]
                                    && CGPDFDictionaryGetDictionary(dictionary, "Popup", &popup))
                                CFDictionaryAddValue(popups, annotation, popup);
                        }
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
    }
    @try {
        for (PDFAnnotation *annotation in result) {
            const void *dictionary = CFDictionaryGetValue(popups, annotation);
            PDFAnnotation *popup = dictionary ? (PDFAnnotation *)CFDictionaryGetValue(made, dictionary) : nil;
            if ([[popup type] isEqualToString: @"Popup"])
                [annotation _darlingLinkPopup: popup];
        }
    } @catch (NSException *exception) {
        failure = exception;
    } @finally {
        CFRelease(seen);
        CFRelease(made);
        CFRelease(popups);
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
    if (_darlingState == NULL || (_pageRef != NULL && [self _isUnreadable]))
        return [NSArray array];
    @synchronized ([self _darlingAnnotationsLock]) {
        if (!_darlingState->annotations) {
            _darlingState->annotations = [[self _readAnnotations] copy];
            _darlingState->read = [_darlingState->annotations retain];
        }
        return [[_darlingState->annotations retain] autorelease];
    }
}

// Puts a list with or without the annotation in place of the one that others may be going through. Checked
// and replaced under one lock, so that no change of another thread is lost. NO when it was so already.
- (BOOL)_darlingList:(PDFAnnotation *)annotation present:(BOOL)present
{
    NSArray *old;
    @synchronized ([self _darlingAnnotationsLock]) {
        NSMutableArray *list = [NSMutableArray arrayWithArray: _darlingState->annotations];
        if (([list indexOfObjectIdenticalTo: annotation] != NSNotFound) == present)
            return NO;
        if (present)
            [list addObject: annotation];
        else
            [list removeObjectIdenticalTo: annotation];
        old = _darlingState->annotations;
        _darlingState->annotations = [list copy];
    }
    // releasing may run an application's code
    [old release];
    return YES;
}

// A page of a locked document may have no page of the file.
- (BOOL)_darlingIsLocked
{
    return _pageRef != NULL ? [self _isUnreadable] : [[self document] isLocked];
}

// On top of the others, with its pop-up. GUESS: one that the page has stays where it is, and one of
// another page leaves that one. The documentation says nothing of the notification but its name.
- (void)addAnnotation:(PDFAnnotation *)annotation
{
    if (!annotation || _darlingState == NULL)
        return;
    if ([self _darlingIsLocked]) {
        NSLog(@"PDFKit: a locked page takes no annotation");
        return;
    }
    if ([[self annotations] indexOfObjectIdenticalTo: annotation] != NSNotFound)
        return;
    static BOOL told;
    if (_pageRef == NULL && !told) {
        told = YES;
        NSLog(@"PDFKit: a page that was not read from a file keeps its annotations but does not draw them");
    }
    [[annotation retain] autorelease];
    PDFPage *before = [annotation page];
    if (before != self)
        [before removeAnnotation: annotation];
    // an observer of that removal may have added it
    if (![self _darlingList: annotation present: YES])
        return;
    [annotation _darlingSetPage: self];
    [[NSNotificationCenter defaultCenter] postNotificationName: PDFPageAnnotationAddedNotification object: self];
    [self addAnnotation: [annotation popup]];
}

- (void)removeAnnotation:(PDFAnnotation *)annotation
{
    if (!annotation || _darlingState == NULL
            || [[self annotations] indexOfObjectIdenticalTo: annotation] == NSNotFound)
        return;
    // the caller may go on using it
    [[annotation retain] autorelease];
    // read while the annotation still leads to the document
    [annotation action];
    if (![self _darlingList: annotation present: NO])
        return;
    if ([annotation page] == self)
        [annotation _darlingSetPage: nil];
    [[NSNotificationCenter defaultCenter] postNotificationName: PDFPageAnnotationRemovedNotification object: self];
    [self removeAnnotation: [annotation popup]];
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
