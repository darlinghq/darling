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

#import <PDFKit/PDFBorder.h>
#import <darling-stub-forwarding.h>
#import "PDFAnnotationInternal.h"

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/pdfkit_documented_constants.m
PDFBorderKey PDFBorderKeyDashPattern = @"D";
PDFBorderKey PDFBorderKeyLineWidth = @"W";
PDFBorderKey PDFBorderKeyStyle = @"S";

struct DarlingPDFBorderState {
    CGFloat lineWidth;
    PDFBorderStyle style;
    NSArray *dashPattern;
};

@implementation PDFBorder

// ISO 32000-1 table 166: a solid line 1 point wide unless said otherwise.
- (instancetype)init
{
    if ((self = [super init])) {
        _darlingState = calloc(1, sizeof *_darlingState);
        _darlingState->lineWidth = 1;
    }
    return self;
}

- (instancetype)_initWithLineWidth:(CGFloat)lineWidth style:(PDFBorderStyle)style dashPattern:(NSArray *)dashPattern
{
    if ((self = [self init])) {
        _darlingState->lineWidth = lineWidth;
        _darlingState->style = style;
        _darlingState->dashPattern = [dashPattern copy];
    }
    return self;
}

- (void)dealloc
{
    if (_darlingState) {
        [_darlingState->dashPattern release];
        free(_darlingState);
    }
    [super dealloc];
}

- (CGFloat)lineWidth
{
    return _darlingState->lineWidth;
}

- (PDFBorderStyle)style
{
    return _darlingState->style;
}

- (NSArray *)dashPattern
{
    return _darlingState->dashPattern;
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
