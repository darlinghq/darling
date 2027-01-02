/* Copyright (c) 2007 Christopher J. W. Lloyd

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#import "UIFoundation-ExtraIvars.h"
#import <AppKit/NSTextTableBlock.h>
#import <AppKit/NSTextTable.h>
#import <Foundation/NSCoder.h>
#import <Foundation/NSException.h>
#include <limits.h>
#include <stdint.h>

@interface NSTextBlock (UIFoundationCoding)
- initWithCoder: (NSCoder *) coder;
- (void) encodeWithCoder: (NSCoder *) coder;
@end

@implementation NSTextTableBlock

+ (BOOL) supportsSecureCoding {
    return YES;
}

- initWithTable: (NSTextTable *) table
           startingRow: (NSInteger) startingRow
               rowSpan: (NSInteger) rowSpan
        startingColumn: (NSInteger) startingColumn
            columnSpan: (NSInteger) columnSpan
{
    if ((self = [super init]) != nil) {
        UIF_EXTRA_NSTextTableBlock(self)->_table = [table retain];
        UIF_EXTRA_NSTextTableBlock(self)->_startingRow = startingRow;
        UIF_EXTRA_NSTextTableBlock(self)->_rowSpan = rowSpan;
        UIF_EXTRA_NSTextTableBlock(self)->_startingColumn = startingColumn;
        UIF_EXTRA_NSTextTableBlock(self)->_columnSpan = columnSpan;
    }
    return self;
}

- initWithCoder: (NSCoder *) coder {
    if ((self = [super initWithCoder: coder]) != nil) {
        @try {
            int64_t row = [coder decodeInt64ForKey: @"NSRowNum"];
            int64_t rowSpan = [coder decodeInt64ForKey: @"NSRowSpan"];
            int64_t column = [coder decodeInt64ForKey: @"NSColNum"];
            int64_t columnSpan = [coder decodeInt64ForKey: @"NSColSpan"];
            NSTextTable *table = [coder decodeObjectOfClass: [NSTextTable class] forKey: @"NSTable"];
            if (table == nil || row < 0 || column < 0 || rowSpan <= 0 || columnSpan <= 0 ||
                row > INT_MAX || column > INT_MAX || rowSpan > INT_MAX || columnSpan > INT_MAX)
                [NSException raise: NSInvalidArgumentException format: @"invalid NSTextTableBlock archive"];
            UIF_EXTRA_NSTextTableBlock(self)->_table = [table retain];
            UIF_EXTRA_NSTextTableBlock(self)->_startingRow = (int) row;
            UIF_EXTRA_NSTextTableBlock(self)->_rowSpan = (int) rowSpan;
            UIF_EXTRA_NSTextTableBlock(self)->_startingColumn = (int) column;
            UIF_EXTRA_NSTextTableBlock(self)->_columnSpan = (int) columnSpan;
        } @catch (NSException *exception) {
            [self release];
            @throw;
        }
    }
    return self;
}

// The copy is another cell of the same table.
- (id) copyWithZone: (NSZone *) zone {
    NSTextTableBlock *copy = [super copyWithZone: zone];
    if (copy != nil) {
        UIF_EXTRA_NSTextTableBlock(copy)->_table = [UIF_EXTRA_NSTextTableBlock(self)->_table retain];
        UIF_EXTRA_NSTextTableBlock(copy)->_startingRow = UIF_EXTRA_NSTextTableBlock(self)->_startingRow;
        UIF_EXTRA_NSTextTableBlock(copy)->_rowSpan = UIF_EXTRA_NSTextTableBlock(self)->_rowSpan;
        UIF_EXTRA_NSTextTableBlock(copy)->_startingColumn = UIF_EXTRA_NSTextTableBlock(self)->_startingColumn;
        UIF_EXTRA_NSTextTableBlock(copy)->_columnSpan = UIF_EXTRA_NSTextTableBlock(self)->_columnSpan;
    }
    return copy;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    [super encodeWithCoder: coder];
    // QUIRK: keyed table blocks always write the table and all four row and column fields under these names.
    // Evidence: a public-API archive from macOS 26.7.3 (tier 2). Test: uifoundation_paragraph_style_coding.
    [coder encodeObject: UIF_EXTRA_NSTextTableBlock(self)->_table forKey: @"NSTable"];
    [coder encodeInt: UIF_EXTRA_NSTextTableBlock(self)->_startingRow forKey: @"NSRowNum"];
    [coder encodeInt: UIF_EXTRA_NSTextTableBlock(self)->_rowSpan forKey: @"NSRowSpan"];
    [coder encodeInt: UIF_EXTRA_NSTextTableBlock(self)->_startingColumn forKey: @"NSColNum"];
    [coder encodeInt: UIF_EXTRA_NSTextTableBlock(self)->_columnSpan forKey: @"NSColSpan"];
}

- (NSTextTable *) table {
    return UIF_EXTRA_NSTextTableBlock(self)->_table;
}

- (NSInteger) startingRow {
    return UIF_EXTRA_NSTextTableBlock(self)->_startingRow;
}

- (NSInteger) rowSpan {
    return UIF_EXTRA_NSTextTableBlock(self)->_rowSpan;
}

- (NSInteger) startingColumn {
    return UIF_EXTRA_NSTextTableBlock(self)->_startingColumn;
}

- (NSInteger) columnSpan {
    return UIF_EXTRA_NSTextTableBlock(self)->_columnSpan;
}

- (NSRect) rectForLayoutAtPoint: (NSPoint) point inRect: (NSRect) rect
                  textContainer: (NSTextContainer *) container characterRange: (NSRange) range {
    return [[self table] rectForBlock: self layoutAtPoint: point inRect: rect
                        textContainer: container characterRange: range];
}

- (NSRect) boundsRectForContentRect: (NSRect) content inRect: (NSRect) rect
                     textContainer: (NSTextContainer *) container characterRange: (NSRange) range {
    return [[self table] boundsRectForBlock: self contentRect: content inRect: rect
                          textContainer: container characterRange: range];
}

- (void) drawBackgroundWithFrame: (NSRect) frame inView: (NSView *) view
                  characterRange: (NSRange) range layoutManager: (NSLayoutManager *) manager {
    [[self table] drawBackgroundForBlock: self withFrame: frame inView: view characterRange: range layoutManager: manager];
}

- (NSRect) _rectForLayoutAtPoint: (NSPoint) point inRect: (NSRect) rect
                   textContainer: (NSTextContainer *) container characterRange: (NSRange) range {
    return [super rectForLayoutAtPoint: point inRect: rect textContainer: container characterRange: range];
}

- (NSRect) _boundsRectForContentRect: (NSRect) content inRect: (NSRect) rect
                      textContainer: (NSTextContainer *) container characterRange: (NSRange) range {
    return [super boundsRectForContentRect: content inRect: rect textContainer: container characterRange: range];
}

- (void) _drawBackgroundWithFrame: (NSRect) frame inView: (NSView *) view
                    characterRange: (NSRange) range layoutManager: (NSLayoutManager *) manager {
    [super drawBackgroundWithFrame: frame inView: view characterRange: range layoutManager: manager];
}

- (void) dealloc {
    [UIF_EXTRA_NSTextTableBlock(self)->_table release];
    UIF_EXTRA_FREE(NSTextTableBlock, self);
    [super dealloc];
}

@end
