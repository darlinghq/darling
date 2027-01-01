/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// NSTextSelectionNavigation, written from the public documentation and black-box observation of the public API on
// macOS 27.3 (where each movement ends, affinity and anchor after extending, granularity expansion, deletion ranges).
// Everything about the text comes from the data source. Not done: visual and multiple selection modifiers (selections
// stay contiguous) and vertical text.

#import <UIFoundation/NSTextSelectionNavigation.h>
#import "NSTextKit2-Private.h"
#import <objc/runtime.h>
#include <math.h>

@interface NSTextSelection (UIFoundationTransient)
- (void) _darlingSetTransient: (BOOL) transient;
@end

// The column that vertical movement keeps, on the selections it returns.
static const char columnKey;

typedef struct {
    NSInteger offset;
    CGFloat x;
} Caret;

@implementation NSTextSelectionNavigation

@synthesize allowsNonContiguousRanges = _allowsNonContiguousRanges;
@synthesize rotatesCoordinateSystemForLayoutOrientation = _rotatesCoordinateSystemForLayoutOrientation;

- (instancetype) initWithDataSource: (id<NSTextSelectionDataSource>) dataSource {
    self = [super init];
    if (self != nil) {
        objc_storeWeak(&_dataSource, dataSource);
        _allowsNonContiguousRanges = YES;
    }
    return self;
}

- (void) dealloc {
    objc_storeWeak(&_dataSource, nil);
    [super dealloc];
}

- (id<NSTextSelectionDataSource>) textSelectionDataSource {
    return objc_loadWeak(&_dataSource);
}

// Nothing is cached.
- (void) flushLayoutCache {
}

#pragma mark Offsets

- (NSInteger) _offsetOf: (id<NSTextLocation>) location {
    id<NSTextSelectionDataSource> source = [self textSelectionDataSource];
    return [source offsetFromLocation: [[source documentRange] location] toLocation: location];
}

- (id<NSTextLocation>) _locationAt: (NSInteger) offset {
    id<NSTextSelectionDataSource> source = [self textSelectionDataSource];
    return [source locationFromLocation: [[source documentRange] location] withOffset: offset];
}

- (NSInteger) _length {
    return [self _offsetOf: [[[self textSelectionDataSource] documentRange] endLocation]];
}

- (NSTextRange *) _rangeFrom: (NSInteger) from to: (NSInteger) to {
    return [[[NSTextRange alloc] initWithLocation: [self _locationAt: from] endLocation: [self _locationAt: to]] autorelease];
}

- (NSRange) _unit: (NSTextSelectionGranularity) granularity atOffset: (NSInteger) offset {
    NSTextRange *range = [[self textSelectionDataSource] textRangeForSelectionGranularity: granularity
                                                                      enclosingLocation: [self _locationAt: offset]];
    if (range == nil)
        return NSMakeRange(offset, 0);
    NSInteger from = [self _offsetOf: [range location]];
    return NSMakeRange(from, [self _offsetOf: [range endLocation]] - from);
}

// The first substring of the given kind after (before, with reverse) the offset that moves past it: its start, end and
// the end of its enclosing range.
- (BOOL) _substring: (NSStringEnumerationOptions) options
         fromOffset: (NSInteger) offset
            reverse: (BOOL) reverse
      useEnclosing: (BOOL) useEnclosing
             result: (NSInteger *) result
               text: (NSString **) text
{
    __block BOOL found = NO;
    __block NSString *string = nil;
    [[self textSelectionDataSource] enumerateSubstringsFromLocation: [self _locationAt: offset]
                                                            options: options | (reverse ? NSStringEnumerationReverse : 0)
                                                         usingBlock: ^(NSString *substring, NSTextRange *substringRange,
                                                                       NSTextRange *enclosingRange, BOOL *stop) {
        NSTextRange *used = useEnclosing && !reverse ? enclosingRange : substringRange;
        NSInteger edge = [self _offsetOf: reverse ? [used location] : [used endLocation]];
        if (reverse ? edge >= offset : edge <= offset)
            return;
        *result = edge;
        string = [substring retain];
        found = YES;
        *stop = YES;
    }];
    if (text != NULL)
        *text = string;
    [string autorelease];
    return found;
}

// The line's end without the separator that ends it.
- (NSInteger) _contentEndOfLine: (NSRange) line {
    NSInteger end = NSMaxRange(line), before;
    NSString *last = nil;
    if (end > (NSInteger) line.location &&
        [self _substring: NSStringEnumerationByComposedCharacterSequences fromOffset: end reverse: YES useEnclosing: NO
                  result: &before text: &last] &&
        [last length] > 0 && [[NSCharacterSet newlineCharacterSet] characterIsMember: [last characterAtIndex: 0]])
        return before;
    return end;
}

- (NSInteger) _move: (NSInteger) offset destination: (NSTextSelectionNavigationDestination) destination forward: (BOOL) forward {
    NSInteger result, length = [self _length];
    NSInteger limit = forward ? length : 0;
    switch (destination) {
    case NSTextSelectionNavigationDestinationCharacter:
        return [self _substring: NSStringEnumerationByComposedCharacterSequences fromOffset: offset reverse: !forward
                   useEnclosing: NO result: &result text: NULL] ? result : limit;
    case NSTextSelectionNavigationDestinationWord:
        return [self _substring: NSStringEnumerationByWords fromOffset: offset reverse: !forward useEnclosing: NO
                         result: &result text: NULL] ? result : limit;
    case NSTextSelectionNavigationDestinationSentence:
        return [self _substring: NSStringEnumerationBySentences fromOffset: offset reverse: !forward useEnclosing: YES
                         result: &result text: NULL] ? result : limit;
    case NSTextSelectionNavigationDestinationParagraph:
        return [self _substring: NSStringEnumerationByParagraphs fromOffset: offset reverse: !forward useEnclosing: NO
                         result: &result text: NULL] ? result : limit;
    case NSTextSelectionNavigationDestinationLine: {
        NSRange line = [self _unit: NSTextSelectionGranularityLine atOffset: offset];
        if (forward) {
            NSInteger end = [self _contentEndOfLine: line];
            if (end > offset || NSMaxRange(line) >= (NSUInteger) length)
                return MAX(end, offset);
            return [self _contentEndOfLine: [self _unit: NSTextSelectionGranularityLine atOffset: NSMaxRange(line)]];
        }
        if ((NSInteger) line.location < offset || offset == 0)
            return line.location;
        return [self _unit: NSTextSelectionGranularityLine atOffset: offset - 1].location;
    }
    default:
        return limit;
    }
}

#pragma mark Carets

// The carets of the line that holds the offset, in a malloc'd buffer kept by the returned data.
- (NSData *) _caretsOfLineAtLocation: (id<NSTextLocation>) location {
    NSMutableData *carets = [NSMutableData data];
    [[self textSelectionDataSource] enumerateCaretOffsetsInLineFragmentAtLocation: location
        usingBlock: ^(CGFloat x, id<NSTextLocation> caretLocation, BOOL leadingEdge, BOOL *stop) {
            Caret caret = { [self _offsetOf: caretLocation], x };
            [carets appendBytes: &caret length: sizeof(caret)];
        }];
    return carets;
}

- (CGFloat) _xOfOffset: (NSInteger) offset {
    NSData *data = [self _caretsOfLineAtLocation: [self _locationAt: offset]];
    const Caret *carets = [data bytes];
    for (NSUInteger i = 0; i < [data length] / sizeof(Caret); i++) {
        if (carets[i].offset == offset)
            return carets[i].x;
    }
    return 0;
}

// The caret nearest x, or with `containing` the last caret at or left of x (the character under a point).
- (NSInteger) _offsetForX: (CGFloat) x carets: (NSData *) data containing: (BOOL) containing fallback: (NSInteger) fallback {
    const Caret *carets = [data bytes];
    NSUInteger count = [data length] / sizeof(Caret);
    if (count == 0)
        return fallback;
    NSInteger best = carets[0].offset;
    CGFloat distance = fabs(carets[0].x - x);
    for (NSUInteger i = 1; i < count; i++) {
        CGFloat d = fabs(carets[i].x - x);
        if (containing ? (carets[i].x <= x && i + 1 < count) : d < distance) {
            best = carets[i].offset;
            distance = d;
        }
    }
    return best;
}

#pragma mark Selections

- (NSTextSelection *) _selectionFrom: (NSInteger) anchor
                                  to: (NSInteger) focus
                            affinity: (NSTextSelectionAffinity) affinity
                         granularity: (NSTextSelectionGranularity) granularity
{
    NSTextRange *range = [self _rangeFrom: MIN(anchor, focus) to: MAX(anchor, focus)];
    return [[[NSTextSelection alloc] initWithRange: range affinity: affinity granularity: granularity] autorelease];
}

// Which end of a selection moves: the start when its affinity is upstream, else the end.
- (BOOL) _selection: (NSTextSelection *) selection anchor: (NSInteger *) anchor focus: (NSInteger *) focus {
    NSTextRange *first = [[selection textRanges] firstObject];
    NSTextRange *last = [[selection textRanges] lastObject];
    if (first == nil)
        return NO;
    NSInteger from = [self _offsetOf: [first location]], to = [self _offsetOf: [last endLocation]];
    BOOL upstream = from != to && [selection affinity] == NSTextSelectionAffinityUpstream;
    *anchor = upstream ? to : from;
    *focus = upstream ? from : to;
    return YES;
}

- (BOOL) _isForward: (NSTextSelectionNavigationDirection) direction atOffset: (NSInteger) offset {
    if (direction == NSTextSelectionNavigationDirectionForward)
        return YES;
    if (direction == NSTextSelectionNavigationDirectionBackward)
        return NO;
    BOOL rtl = [[self textSelectionDataSource] baseWritingDirectionAtLocation: [self _locationAt: offset]] ==
               NSTextSelectionNavigationWritingDirectionRightToLeft;
    return (direction == NSTextSelectionNavigationDirectionRight) != rtl;
}

- (NSTextSelection *) destinationSelectionForTextSelection: (NSTextSelection *) textSelection
                                                 direction: (NSTextSelectionNavigationDirection) direction
                                               destination: (NSTextSelectionNavigationDestination) destination
                                                 extending: (BOOL) extending
                                                  confined: (BOOL) confined
{
    NSInteger anchor, focus;
    if ([self textSelectionDataSource] == nil || ![self _selection: textSelection anchor: &anchor focus: &focus])
        return nil;
    NSInteger origin = focus, target;
    NSNumber *column = objc_getAssociatedObject(textSelection, &columnKey);
    BOOL vertical = direction == NSTextSelectionNavigationDirectionUp || direction == NSTextSelectionNavigationDirectionDown;
    NSTextSelectionAffinity affinity = NSTextSelectionAffinityDownstream;
    CGFloat x = 0;

    if (vertical) {
        NSRange line = [self _unit: NSTextSelectionGranularityLine atOffset: focus];
        x = column != nil ? [column doubleValue] : [self _xOfOffset: focus];
        NSInteger other = -1;
        if (direction == NSTextSelectionNavigationDirectionUp) {
            if (line.location > 0)
                other = line.location - 1;
            else
                target = 0;
        } else {
            // A line that ends with a separator is followed by another one, which may be empty.
            if (NSMaxRange(line) < (NSUInteger) [self _length] ||
                [self _contentEndOfLine: line] < (NSInteger) NSMaxRange(line))
                other = NSMaxRange(line);
            else
                target = [self _length];
        }
        if (other >= 0) {
            NSData *carets = [self _caretsOfLineAtLocation: [self _locationAt: other]];
            target = [self _offsetForX: x carets: carets containing: NO fallback: other];
            const Caret *values = [carets bytes];
            NSUInteger count = [carets length] / sizeof(Caret);
            if (count > 1 && values[count - 1].offset == target)
                affinity = NSTextSelectionAffinityUpstream;
        }
    } else {
        BOOL forward = [self _isForward: direction atOffset: focus];
        if (!extending && anchor != focus) {
            // A selection collapses to its edge in the direction of the movement; a character movement stops there.
            focus = forward ? MAX(anchor, focus) : MIN(anchor, focus);
            target = destination == NSTextSelectionNavigationDestinationCharacter
                             ? focus
                             : [self _move: focus destination: destination forward: forward];
        } else {
            target = [self _move: focus destination: destination forward: forward];
        }
        if (destination == NSTextSelectionNavigationDestinationLine && forward)
            affinity = NSTextSelectionAffinityUpstream;
    }

    if (confined) {
        NSRange paragraph = [self _unit: NSTextSelectionGranularityParagraph atOffset: origin];
        target = MAX((NSInteger) paragraph.location, MIN(target, [self _contentEndOfLine: paragraph]));
    }

    if (extending)
        affinity = target < anchor ? NSTextSelectionAffinityUpstream : NSTextSelectionAffinityDownstream;
    else
        anchor = target;
    NSTextSelection *result = [self _selectionFrom: anchor to: target affinity: affinity
                                       granularity: NSTextSelectionGranularityCharacter];
    if (vertical)
        objc_setAssociatedObject(result, &columnKey, [NSNumber numberWithDouble: x], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    else if (target != origin)
        [result setAnchorPositionOffset: [self _xOfOffset: target]];
    return result;
}

- (NSInteger) _offsetAtPoint: (CGPoint) point inContainerAtLocation: (id<NSTextLocation>) location containing: (BOOL) containing {
    NSTextRange *line = [[self textSelectionDataSource] lineFragmentRangeForPoint: point inContainerAtLocation: location];
    if (line == nil)
        return NSNotFound;
    NSInteger start = [self _offsetOf: [line location]];
    return [self _offsetForX: point.x carets: [self _caretsOfLineAtLocation: [line location]] containing: containing fallback: start];
}

- (NSArray *) textSelectionsInteractingAtPoint: (CGPoint) point
                         inContainerAtLocation: (id<NSTextLocation>) containerLocation
                                       anchors: (NSArray *) anchors
                                     modifiers: (NSTextSelectionNavigationModifier) modifiers
                                     selecting: (BOOL) selecting
                                        bounds: (CGRect) bounds
{
    if (!CGRectIsNull(bounds) && !CGRectIsEmpty(bounds)) {
        point.x = MAX(CGRectGetMinX(bounds), MIN(point.x, CGRectGetMaxX(bounds)));
        point.y = MAX(CGRectGetMinY(bounds), MIN(point.y, CGRectGetMaxY(bounds)));
    }
    NSInteger focus = [self _offsetAtPoint: point inContainerAtLocation: containerLocation containing: NO];
    if (focus == NSNotFound)
        return [NSArray array];
    NSInteger anchor = focus, anchorEnd;
    BOOL extends = (modifiers & NSTextSelectionNavigationModifierExtend) != 0 || selecting;
    if (extends && [anchors count] > 0)
        [self _selection: [anchors objectAtIndex: 0] anchor: &anchor focus: &anchorEnd];
    NSTextSelection *result = [self _selectionFrom: anchor to: focus
                                          affinity: focus < anchor ? NSTextSelectionAffinityUpstream
                                                                   : NSTextSelectionAffinityDownstream
                                       granularity: NSTextSelectionGranularityCharacter];
    [result setAnchorPositionOffset: [self _xOfOffset: anchor]];
    if (selecting)
        [result _darlingSetTransient: YES];
    return [NSArray arrayWithObject: result];
}

- (NSTextSelection *) textSelectionForSelectionGranularity: (NSTextSelectionGranularity) granularity
                                    enclosingTextSelection: (NSTextSelection *) textSelection
{
    NSInteger anchor, focus;
    if (![self _selection: textSelection anchor: &anchor focus: &focus])
        return textSelection;
    NSInteger from = MIN(anchor, focus), to = MAX(anchor, focus);
    NSRange first = [self _unit: granularity atOffset: from];
    NSRange last = to > from ? [self _unit: granularity atOffset: to - 1] : first;
    return [self _selectionFrom: first.location to: MAX(NSMaxRange(first), NSMaxRange(last))
                       affinity: NSTextSelectionAffinityDownstream granularity: granularity];
}

- (NSTextSelection *) textSelectionForSelectionGranularity: (NSTextSelectionGranularity) granularity
                                            enclosingPoint: (CGPoint) point
                                     inContainerAtLocation: (id<NSTextLocation>) location
{
    NSInteger offset = [self _offsetAtPoint: point inContainerAtLocation: location containing: YES];
    if (offset == NSNotFound)
        return nil;
    NSRange unit = [self _unit: granularity atOffset: offset];
    return [self _selectionFrom: unit.location to: NSMaxRange(unit)
                       affinity: NSTextSelectionAffinityDownstream granularity: granularity];
}

// Only text of the other writing direction needs a different insertion location; then it is the selection's start.
- (id<NSTextLocation>) resolvedInsertionLocationForTextSelection: (NSTextSelection *) textSelection
                                                writingDirection: (NSInteger) writingDirection
{
    id<NSTextLocation> location = [[[textSelection textRanges] firstObject] location];
    if (location == nil ||
        [[self textSelectionDataSource] baseWritingDirectionAtLocation: location] == writingDirection)
        return nil;
    return location;
}

- (NSArray *) deletionRangesForTextSelection: (NSTextSelection *) textSelection
                                   direction: (NSTextSelectionNavigationDirection) direction
                                 destination: (NSTextSelectionNavigationDestination) destination
                         allowsDecomposition: (BOOL) allowsDecomposition
{
    NSInteger anchor, focus;
    if (![self _selection: textSelection anchor: &anchor focus: &focus])
        return [NSArray array];
    if (anchor != focus)
        return [textSelection textRanges];
    if (direction == NSTextSelectionNavigationDirectionUp || direction == NSTextSelectionNavigationDirectionDown)
        return [NSArray array];
    BOOL forward = [self _isForward: direction atOffset: focus];
    NSInteger target = [self _move: focus destination: destination forward: forward];
    if (allowsDecomposition && !forward && destination == NSTextSelectionNavigationDestinationCharacter) {
        // Backspace takes the last code point of a composed sequence.
        NSString *text = nil;
        NSInteger start;
        if ([self _substring: NSStringEnumerationByComposedCharacterSequences fromOffset: focus reverse: YES
                useEnclosing: NO result: &start text: &text] && [text length] > 1) {
            NSUInteger last = [text length] - 1;
            NSInteger width = CFStringIsSurrogateLowCharacter([text characterAtIndex: last]) ? 2 : 1;
            target = focus - width;
        }
    }
    if (target == focus)
        return [NSArray array];
    return [NSArray arrayWithObject: [self _rangeFrom: MIN(focus, target) to: MAX(focus, target)]];
}

@end
