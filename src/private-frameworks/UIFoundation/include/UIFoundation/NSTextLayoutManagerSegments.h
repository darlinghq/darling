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

#include <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#import <AppKit/NSTextLayoutManager.h>

@class NSTextContainer;

// The text segment API of NSTextLayoutManager (public, macOS 12), written from the public documentation.

typedef NS_ENUM(NSInteger, NSTextLayoutManagerSegmentType) {
    NSTextLayoutManagerSegmentTypeStandard = 0,
    NSTextLayoutManagerSegmentTypeSelection,
    NSTextLayoutManagerSegmentTypeHighlight,
};

typedef NS_OPTIONS(NSUInteger, NSTextLayoutManagerSegmentOptions) {
    NSTextLayoutManagerSegmentOptionsNone = 0,
    NSTextLayoutManagerSegmentOptionsRangeNotRequired = (1 << 0),
    NSTextLayoutManagerSegmentOptionsMiddleFragmentsExcluded = (1 << 1),
    NSTextLayoutManagerSegmentOptionsHeadSegmentExtended = (1 << 2),
    NSTextLayoutManagerSegmentOptionsTailSegmentExtended = (1 << 3),
    NSTextLayoutManagerSegmentOptionsUpstreamAffinity = (1 << 4),
};

@interface NSTextLayoutManager (UIFoundationTextSegments)

// Calls the block for each run of text on one line of the range, in order, until it returns NO. The frame is in the text
// container's coordinate space, as tall as the line; baselinePosition is the distance from the top of the frame to the
// baseline. An empty range gives one segment of zero width at its location: the caret. The range is nil with
// RangeNotRequired. Head and tail extension widen the first segment to the container's leading edge and the last to its
// trailing edge. MiddleFragmentsExcluded skips the segments of layout fragments between the first and the last. At a
// wrap point, the caret goes to the end of the earlier line with UpstreamAffinity and to the start of the next line
// without.
- (void) enumerateTextSegmentsInRange: (NSTextRange *) textRange
                                 type: (NSTextLayoutManagerSegmentType) type
                              options: (NSTextLayoutManagerSegmentOptions) options
                           usingBlock: (BOOL (^)(NSTextRange *textSegmentRange, CGRect textSegmentFrame,
                                                 CGFloat baselinePosition, NSTextContainer *textContainer)) block;

@end
