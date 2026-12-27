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

@implementation NSTextTableBlock

- initWithTable: (NSTextTable *) table
           startingRow: (NSInteger) startingRow
               rowSpan: (NSInteger) rowSpan
        startingColumn: (NSInteger) startingColumn
            columnSpan: (NSInteger) columnSpan
{
    UIF_EXTRA_NSTextTableBlock(self)->_table = table;
    UIF_EXTRA_NSTextTableBlock(self)->_startingRow = startingRow;
    UIF_EXTRA_NSTextTableBlock(self)->_rowSpan = rowSpan;
    UIF_EXTRA_NSTextTableBlock(self)->_startingColumn = startingColumn;
    UIF_EXTRA_NSTextTableBlock(self)->_columnSpan = columnSpan;
    return self;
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

UIF_EXTRA_DEALLOC(NSTextTableBlock)

@end
