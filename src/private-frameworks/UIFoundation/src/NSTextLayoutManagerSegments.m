/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

// NSTextLayoutManager's text segments, written from the public TextKit 2 documentation: the rectangles of a range of text,
// one per line, from the NSTextLineFragments of the layout fragments the range touches.

#import <AppKit/NSTextContainer.h>
#import <UIFoundation/NSTextLayoutManagerFragments.h>
#import <UIFoundation/NSTextLayoutManagerSegments.h>
#import <UIFoundation/NSTextLineFragment.h>
#import "NSTextKit2-Private.h"

typedef struct {
    CGRect frame;
    CGFloat baseline;
    NSRange characters;
    NSUInteger fragmentOrdinal;
} TextSegment;

// The segment of the characters [from, to) of one line of a layout fragment (document offsets).
static TextSegment segmentForLine(NSTextLayoutFragment *fragment, NSTextLineFragment *line, NSUInteger from, NSUInteger to,
                                  NSUInteger fragmentOrdinal)
{
    NSUInteger elementStart = _NSTextOffsetOfLocation([[fragment textElement] elementRange].location);
    CGRect bounds = [line typographicBounds];
    CGFloat left = bounds.origin.x + [line locationForCharacterAtIndex: (NSInteger) (from - elementStart)].x;
    CGFloat right = bounds.origin.x + [line locationForCharacterAtIndex: (NSInteger) (to - elementStart)].x;
    TextSegment segment = {
        CGRectMake(left, CGRectGetMinY([fragment layoutFragmentFrame]) + bounds.origin.y, right - left, bounds.size.height),
        [line glyphOrigin].y,
        NSMakeRange(from, to - from),
        fragmentOrdinal,
    };
    return segment;
}

@implementation NSTextLayoutManager (UIFoundationTextSegments)

// The caret's segment: on the line holding the offset, or, at the start of a wrapped line, on the end of the line before it
// when the affinity is upstream. The end of the text is on its last line (the extra line after a final separator).
- (BOOL) _caretSegment: (TextSegment *) segment atOffset: (NSUInteger) offset upstream: (BOOL) upstream {
    NSTextLayoutFragment *fragment = [self textLayoutFragmentForLocation: [_NSTextRangeForCharacterRange(NSMakeRange(offset, 0)) location]];
    NSArray *lines = [fragment textLineFragments];
    if (fragment == nil || [lines count] == 0)
        return NO;
    NSUInteger elementStart = _NSTextOffsetOfLocation([[fragment textElement] elementRange].location);
    NSUInteger found = [lines count] - 1;
    for (NSUInteger index = 0; index < [lines count]; index++) {
        NSRange range = [[lines objectAtIndex: index] characterRange];
        if (offset < elementStart + NSMaxRange(range)) {
            found = index;
            break;
        }
    }
    if (upstream && found > 0 && offset == elementStart + [[lines objectAtIndex: found] characterRange].location)
        found--;
    *segment = segmentForLine(fragment, [lines objectAtIndex: found], offset, offset, 0);
    return YES;
}

- (void) enumerateTextSegmentsInRange: (NSTextRange *) textRange
                                 type: (NSTextLayoutManagerSegmentType) type
                              options: (NSTextLayoutManagerSegmentOptions) options
                           usingBlock: (BOOL (^)(NSTextRange *textSegmentRange, CGRect textSegmentFrame,
                                                 CGFloat baselinePosition, NSTextContainer *textContainer)) block
{
    NSUInteger rangeStart = _NSTextOffsetOfLocation([textRange location]);
    NSUInteger rangeEnd = _NSTextOffsetOfLocation([textRange endLocation]);
    NSTextContainer *container = [self textContainer];
    if (rangeStart == NSNotFound || rangeEnd == NSNotFound || rangeEnd > [self _textLength] || container == nil)
        return;

    // The segments of the range, line by line. The head and tail extension and the middle exclusion need to know which
    // come first and last, so the block is called once they are all known.
    NSMutableData *collected = [NSMutableData data];
    if (rangeStart == rangeEnd) {
        TextSegment caret;
        if ([self _caretSegment: &caret atOffset: rangeStart
                       upstream: (options & NSTextLayoutManagerSegmentOptionsUpstreamAffinity) != 0])
            [collected appendBytes: &caret length: sizeof(caret)];
    } else {
        __block NSUInteger ordinal = 0;
        [self enumerateTextLayoutFragmentsFromLocation: [textRange location]
                                               options: NSTextLayoutFragmentEnumerationOptionsEnsuresLayout
                                            usingBlock: ^BOOL (NSTextLayoutFragment *fragment) {
            NSUInteger elementStart = _NSTextOffsetOfLocation([[fragment textElement] elementRange].location);
            if (elementStart >= rangeEnd)
                return NO;
            for (NSTextLineFragment *line in [fragment textLineFragments]) {
                NSUInteger lineStart = elementStart + [line characterRange].location;
                NSUInteger from = MAX(rangeStart, lineStart);
                NSUInteger to = MIN(rangeEnd, lineStart + [line characterRange].length);
                if (from < to) {
                    TextSegment segment = segmentForLine(fragment, line, from, to, ordinal);
                    [collected appendBytes: &segment length: sizeof(segment)];
                }
            }
            ordinal++;
            return YES;
        }];
    }

    const TextSegment *segments = [collected bytes];
    NSUInteger count = [collected length] / sizeof(TextSegment);
    CGFloat containerWidth = [container containerSize].width;
    BOOL wantsRange = (options & NSTextLayoutManagerSegmentOptionsRangeNotRequired) == 0;
    for (NSUInteger index = 0; index < count; index++) {
        TextSegment segment = segments[index];
        if ((options & NSTextLayoutManagerSegmentOptionsMiddleFragmentsExcluded) && segment.fragmentOrdinal != 0 &&
            segment.fragmentOrdinal != segments[count - 1].fragmentOrdinal)
            continue;
        if (index == 0 && (options & NSTextLayoutManagerSegmentOptionsHeadSegmentExtended)) {
            segment.frame.size.width += segment.frame.origin.x;
            segment.frame.origin.x = 0;
        }
        if (index + 1 == count && (options & NSTextLayoutManagerSegmentOptionsTailSegmentExtended))
            segment.frame.size.width = containerWidth - segment.frame.origin.x;
        if (!block(wantsRange ? _NSTextRangeForCharacterRange(segment.characters) : nil, segment.frame, segment.baseline, container))
            break;
    }
}

@end
