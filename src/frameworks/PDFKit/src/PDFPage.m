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
#import <darling-stub-forwarding.h>

// The four image initialization option keys of PDFPage (macOS 13). The documentation gives no string values; reading the exported
// constants on macOS 26.7.3 shows each is its own symbol name, as for the PDFDocument write options.
// Test: tests/src/pdfkit_page_image_options.m
PDFPageImageInitializationOption const PDFPageImageInitializationOptionMediaBox = @"PDFPageImageInitializationOptionMediaBox";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionRotation = @"PDFPageImageInitializationOptionRotation";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionUpscaleIfSmaller = @"PDFPageImageInitializationOptionUpscaleIfSmaller";
PDFPageImageInitializationOption const PDFPageImageInitializationOptionCompressionQuality = @"PDFPageImageInitializationOptionCompressionQuality";

@implementation PDFPage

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
