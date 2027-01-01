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

#import <PDFKit/PDFViewLayout.h>
#import <PDFKit/PDFDocument.h>
#import <darling-stub-forwarding.h>
#import <objc/runtime.h>
#import "PDFViewInternal.h"

@implementation PDFViewLayout

- (void)_darlingSetPDFView:(PDFView *)view
{
    objc_storeWeak(&_darlingView, view);
}

- (void)dealloc
{
    objc_storeWeak(&_darlingView, nil);
    [super dealloc];
}

// A private name that Preview sends. Observed on macOS 26.7.3: given a page, the size at scale 1 of what the document
// view holds in the continuous modes, else of the page's row; zero for no page. Test: tests/src/pdfkit_view_layout.m
- (NSSize)contentSizeWithCurrentPage:(PDFPage *)page
{
    PDFView *view = objc_loadWeak(&_darlingView);
    NSUInteger index = page != nil && [view document] != nil ? [[view document] indexForPage:page] : NSNotFound;
    // GUESS: zero for a page of another document
    if (index == NSNotFound)
        return NSZeroSize;
    return [view _darlingIsContinuous] ? [view _darlingDocumentSize] : [view _darlingRowSizeForPageAtIndex:index];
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
