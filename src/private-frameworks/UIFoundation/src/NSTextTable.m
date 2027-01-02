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
#import <AppKit/NSTextTable.h>
#import <Foundation/NSCoder.h>
#import <Foundation/NSException.h>
#import <AppKit/NSTextTableBlock.h>
#import "NSTextBlockGeometry.h"
#include <limits.h>

@interface NSTextBlock (UIFoundationCoding)
- initWithCoder: (NSCoder *) coder;
- (void) encodeWithCoder: (NSCoder *) coder;
@end

@interface NSTextTableBlock (UIFoundationIndividualBlockGeometry)
- (NSRect) _rectForLayoutAtPoint: (NSPoint) point inRect: (NSRect) rect
                   textContainer: (NSTextContainer *) container characterRange: (NSRange) range;
- (NSRect) _boundsRectForContentRect: (NSRect) content inRect: (NSRect) rect
                      textContainer: (NSTextContainer *) container characterRange: (NSRange) range;
- (void) _drawBackgroundWithFrame: (NSRect) frame inView: (NSView *) view
                    characterRange: (NSRange) range layoutManager: (NSLayoutManager *) manager;
@end

@implementation NSTextTable

+ (BOOL) supportsSecureCoding {
    return YES;
}

- initWithCoder: (NSCoder *) coder {
    if ((self = [super initWithCoder: coder]) != nil) {
        @try {
            int64_t columns = [coder decodeInt64ForKey: @"NSNumCols"];
            int64_t flags = [coder decodeInt64ForKey: @"NSTableFlags"];
            if (columns < 0 || (uint64_t) columns > UINT_MAX || flags < 0 || flags > 7)
                [NSException raise: NSInvalidArgumentException format: @"invalid NSTextTable archive"];
            UIF_EXTRA_NSTextTable(self)->_numberOfColumns = (unsigned) columns;
            // QUIRK: table flags use bits 0, 1 and 2 for collapsed borders, hidden empty cells and fixed layout.
            // Evidence: public-API archives from macOS 26.7.3 (tier 2), interpreted with the public enum values.
            // Test: uifoundation_paragraph_style_coding.
            UIF_EXTRA_NSTextTable(self)->_collapsesBorders = (flags & 1) != 0;
            UIF_EXTRA_NSTextTable(self)->_hidesEmptyCells = (flags & 2) != 0;
            UIF_EXTRA_NSTextTable(self)->_layoutAlgorithm = (flags & 4) != 0
                    ? NSTextTableFixedLayoutAlgorithm : NSTextTableAutomaticLayoutAlgorithm;
        } @catch (NSException *exception) {
            [self release];
            @throw;
        }
    }
    return self;
}

- (id) copyWithZone: (NSZone *) zone {
    NSTextTable *copy = [super copyWithZone: zone];
    if (copy != nil) {
        UIF_EXTRA_NSTextTable(copy)->_numberOfColumns = UIF_EXTRA_NSTextTable(self)->_numberOfColumns;
        UIF_EXTRA_NSTextTable(copy)->_collapsesBorders = UIF_EXTRA_NSTextTable(self)->_collapsesBorders;
        UIF_EXTRA_NSTextTable(copy)->_hidesEmptyCells = UIF_EXTRA_NSTextTable(self)->_hidesEmptyCells;
        UIF_EXTRA_NSTextTable(copy)->_layoutAlgorithm = UIF_EXTRA_NSTextTable(self)->_layoutAlgorithm;
    }
    return copy;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    int flags = (UIF_EXTRA_NSTextTable(self)->_collapsesBorders ? 1 : 0) |
                (UIF_EXTRA_NSTextTable(self)->_hidesEmptyCells ? 2 : 0) |
                (UIF_EXTRA_NSTextTable(self)->_layoutAlgorithm == NSTextTableFixedLayoutAlgorithm ? 4 : 0);
    [super encodeWithCoder: coder];
    // QUIRK: both fields are present even when their values are zero. Evidence: a public-API archive from macOS
    // 26.7.3 (tier 2). Test: uifoundation_paragraph_style_coding.
    [coder encodeInteger: UIF_EXTRA_NSTextTable(self)->_numberOfColumns forKey: @"NSNumCols"];
    [coder encodeInt: flags forKey: @"NSTableFlags"];
}

- (NSUInteger) numberOfColumns {
    return UIF_EXTRA_NSTextTable(self)->_numberOfColumns;
}

- (BOOL) collapsesBorders {
    return UIF_EXTRA_NSTextTable(self)->_collapsesBorders;
}

- (BOOL) hidesEmptyCells {
    return UIF_EXTRA_NSTextTable(self)->_hidesEmptyCells;
}

- (NSTextTableLayoutAlgorithm) layoutAlgorithm {
    return UIF_EXTRA_NSTextTable(self)->_layoutAlgorithm;
}

- (void) setNumberOfColumns: (NSUInteger) numberOfColumns {
    UIF_EXTRA_NSTextTable(self)->_numberOfColumns = numberOfColumns;
}

- (void) setCollapsesBorders: (BOOL) yorn {
    UIF_EXTRA_NSTextTable(self)->_collapsesBorders = yorn;
}

- (void) setHidesEmptyCells: (BOOL) yorn {
    UIF_EXTRA_NSTextTable(self)->_hidesEmptyCells = yorn;
}

- (void) setLayoutAlgorithm: (NSTextTableLayoutAlgorithm) algorithm {
    UIF_EXTRA_NSTextTable(self)->_layoutAlgorithm = algorithm;
}

static NSRect columnRect(NSTextTable *table, NSTextTableBlock *block, NSRect rect) {
    NSInteger start = [block startingColumn], span = [block columnSpan];
    double offset, extent;
    if (block == nil || [block table] != table || start < 0 || span <= 0 ||
        !NSTextBlockColumnInterval([table numberOfColumns], start, span, NSWidth(rect), &offset, &extent))
        return NSZeroRect;
    rect.origin.x += offset;
    rect.size.width = extent;
    return rect;
}

- (NSRect) rectForBlock: (NSTextTableBlock *) block layoutAtPoint: (NSPoint) point inRect: (NSRect) rect
          textContainer: (NSTextContainer *) container characterRange: (NSRange) range {
    NSRect column = columnRect(self, block, rect);
    if (NSIsEmptyRect(column))
        return NSZeroRect;
    // Known gap, not macOS behaviour: the columns are equally wide whatever the widths of the cells say.
    point.x = MAX(point.x, NSMinX(column));
    return [block _rectForLayoutAtPoint: point inRect: column textContainer: container characterRange: range];
}

- (NSRect) boundsRectForBlock: (NSTextTableBlock *) block contentRect: (NSRect) content inRect: (NSRect) rect
            textContainer: (NSTextContainer *) container characterRange: (NSRange) range {
    NSRect column = columnRect(self, block, rect);
    if (NSIsEmptyRect(column))
        return NSZeroRect;
    return [block _boundsRectForContentRect: content inRect: column textContainer: container characterRange: range];
}

- (void) drawBackgroundForBlock: (NSTextTableBlock *) block withFrame: (NSRect) frame inView: (NSView *) view
                  characterRange: (NSRange) range layoutManager: (NSLayoutManager *) manager {
    if ([block table] != self || ([self hidesEmptyCells] && range.length == 0))
        return;
    [block _drawBackgroundWithFrame: frame inView: view characterRange: range layoutManager: manager];
}

UIF_EXTRA_DEALLOC(NSTextTable)

@end
