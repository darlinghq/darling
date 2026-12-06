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

// NSTextLayoutManager's layout fragments, written from the public TextKit 2 documentation. The fragments are made one
// paragraph at a time, in order, when a query needs them, and kept until an edit of the text or a change of the text
// container's width or padding drops the ones it affects.

#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTextStorage.h>
#import <UIFoundation/NSTextLayoutManagerFragments.h>
#import "NSTextKit2-Private.h"

@implementation NSTextLayoutManager (UIFoundationLayoutFragments)


- (NSTextContentStorage *) _contentStorage {
    NSTextContentManager *manager = [self textContentManager];
    return [manager isKindOfClass: [NSTextContentStorage class]] ? (NSTextContentStorage *) manager : nil;
}

- (NSUInteger) _textLength {
    return [[[[self _contentStorage] textStorage] string] length];
}

// Drops the fragments from the first one that an edit at `offset` can change: the one that holds the offset or comes after it,
// and the one that ends at the offset when nothing closes it for good (no separator, or a lone CR that a new LF extends).
// With 0 all of them.
- (void) _invalidateFragmentsFromOffset: (NSUInteger) offset {
    NSUInteger keep = 0;
    while (keep < [_laidOutFragments count]) {
        NSTextLayoutFragment *fragment = [_laidOutFragments objectAtIndex: keep];
        NSUInteger end = _NSTextOffsetOfLocation([[fragment rangeInElement] endLocation]);
        // A fragment that ends at the offset is kept when a separator ends it, unless that separator is a lone CR, which a
        // new LF at the offset would turn into a CRLF.
        NSTextRange *separator = [(NSTextParagraph *) [fragment textElement] paragraphSeparatorRange];
        if (end > offset || (end == offset && (separator == nil || [[[[self _contentStorage] textStorage] string] characterAtIndex: end - 1] == '\r')))
            break;
        keep++;
    }
    for (NSUInteger index = keep; index < [_laidOutFragments count]; index++)
        [[_laidOutFragments objectAtIndex: index] _setTextLayoutManager: nil];
    if (keep < [_laidOutFragments count])
        [_laidOutFragments removeObjectsInRange: NSMakeRange(keep, [_laidOutFragments count] - keep)];
    NSTextLayoutFragment *last = [_laidOutFragments lastObject];
    _laidOutLength = last ? _NSTextOffsetOfLocation([[last rangeInElement] endLocation]) : 0;
    _laidOutBottom = last ? CGRectGetMaxY([last layoutFragmentFrame]) : 0;
    _laidOutBottomMargin = last ? [last bottomMargin] : 0;
    [_extraLineFragment _setTextLayoutManager: nil];
    [_extraLineFragment release];
    _extraLineFragment = nil;
}

// YES when the layout can run: there is a content storage and a container. A change of the container's width or padding since
// the fragments were made drops them.
- (BOOL) _prepareLayout {
    if ([self _contentStorage] == nil || [self textContainer] == nil)
        return NO;
    CGFloat width = [[self textContainer] containerSize].width;
    CGFloat padding = [[self textContainer] lineFragmentPadding];
    if (width != _layoutWidth || padding != _layoutPadding || _laidOutFragments == nil) {
        [self _invalidateFragmentsFromOffset: 0];
        _layoutWidth = width;
        _layoutPadding = padding;
        if (_laidOutFragments == nil)
            _laidOutFragments = [[NSMutableArray alloc] init];
    }
    return YES;
}

- (BOOL) _layOutNextFragment {
    NSTextParagraph *paragraph = [[self _contentStorage] _paragraphElementAtOffset: _laidOutLength];
    if (paragraph == nil)
        return NO;
    NSTextLayoutFragment *fragment = [[[NSTextLayoutFragment alloc] initWithTextElement: paragraph range: nil] autorelease];
    [fragment _setTextLayoutManager: self];
    [fragment _layoutForContainerWidth: _layoutWidth padding: _layoutPadding originY: 0];
    [fragment _setOriginY: ([_laidOutFragments count] > 0 ? _laidOutBottom + _laidOutBottomMargin : 0) + [fragment topMargin]];
    [_laidOutFragments addObject: fragment];
    _laidOutLength = _NSTextOffsetOfLocation([[fragment rangeInElement] endLocation]);
    _laidOutBottom = CGRectGetMaxY([fragment layoutFragmentFrame]);
    _laidOutBottomMargin = [fragment bottomMargin];
    [self _validateRenderingAttributesForFragment: fragment];
    return YES;
}

// Lays out until the character at `offset` is in a fragment; NO when the text ends before it.
- (BOOL) _ensureFragmentsThroughOffset: (NSUInteger) offset {
    while (_laidOutLength <= offset) {
        if (![self _layOutNextFragment])
            return NO;
    }
    return YES;
}

- (void) _ensureAllFragments {
    while ([self _layOutNextFragment])
        ;
}

// The empty line after a final paragraph separator, or the only line of an empty text; nil when the text has no such line.
- (NSTextLayoutFragment *) _extraLineFragmentCreating {
    NSString *string = [[[self _contentStorage] textStorage] string];
    NSUInteger length = [string length];
    NSUInteger start = 0, end = 0, contentsEnd = 0;
    if (length > 0) {
        [string getParagraphStart: &start end: &end contentsEnd: &contentsEnd forRange: NSMakeRange(length - 1, 0)];
        if (end == contentsEnd)
            return nil;
    }
    if (_extraLineFragment == nil) {
        [self _ensureAllFragments];
        NSTextParagraph *paragraph = [[self _contentStorage] _paragraphElementAtOffset: length > 0 ? length - 1 : 0];
        if (paragraph == nil) {
            paragraph = [[[NSTextParagraph alloc] initWithAttributedString: nil] autorelease];
            [paragraph setTextContentManager: [self textContentManager]];
            [paragraph setElementRange: _NSTextRangeForCharacterRange(NSMakeRange(0, 0))];
        }
        // An empty line at the end of the last paragraph takes the height of that paragraph's last font.
        _extraLineFragment = [[NSTextLayoutFragment alloc] initWithTextElement: paragraph
                                                                         range: _NSTextRangeForCharacterRange(NSMakeRange(length, 0))];
        [_extraLineFragment _setTextLayoutManager: self];
        [_extraLineFragment _layoutForContainerWidth: _layoutWidth padding: _layoutPadding originY: 0];
        [_extraLineFragment _setOriginY: [_laidOutFragments count] > 0 ? _laidOutBottom + _laidOutBottomMargin : 0];
    }
    return _extraLineFragment;
}

// The index of the laid out fragment that contains the offset, or of the last one for the end of the text.
- (NSUInteger) _fragmentIndexForOffset: (NSUInteger) offset {
    if (![self _ensureFragmentsThroughOffset: offset])
        return [_laidOutFragments count] > 0 ? [_laidOutFragments count] - 1 : NSNotFound;
    NSUInteger low = 0, high = [_laidOutFragments count];
    while (low + 1 < high) {
        NSUInteger middle = (low + high) / 2;
        if (_NSTextOffsetOfLocation([[[_laidOutFragments objectAtIndex: middle] rangeInElement] location]) <= offset)
            low = middle;
        else
            high = middle;
    }
    return low;
}

- (void) _ensureFragmentsForRange: (NSTextRange *) range {
    if (![self _prepareLayout])
        return;
    NSUInteger length = [self _textLength];
    NSUInteger end = range == nil ? length : _NSTextOffsetOfLocation([range endLocation]);
    if (end == NSNotFound || end >= length) {
        [self _ensureAllFragments];
        // The empty line after a final separator, or of an empty text, is part of the laid out text.
        [self _extraLineFragmentCreating];
    }
    else
        [self _ensureFragmentsThroughOffset: end > 0 && ![range isEmpty] ? end - 1 : end];
}

- (NSRect) _usageBoundsOfLaidOutFragments {
    if (![self _prepareLayout])
        return NSZeroRect;
    NSMutableArray *fragments = [NSMutableArray arrayWithArray: _laidOutFragments];
    if (_extraLineFragment != nil)
        [fragments addObject: _extraLineFragment];
    CGRect used = CGRectNull;
    for (NSTextLayoutFragment *fragment in fragments) {
        CGRect frame = [fragment layoutFragmentFrame];
        used = CGRectUnion(used, CGRectOffset([fragment renderingSurfaceBounds], CGRectGetMinX(frame), CGRectGetMinY(frame)));
    }
    return CGRectIsNull(used) ? NSZeroRect : NSRectFromCGRect(used);
}

- (id<NSTextLocation>) enumerateTextLayoutFragmentsFromLocation: (id<NSTextLocation>) location
                                                        options: (NSTextLayoutFragmentEnumerationOptions) options
                                                     usingBlock: (BOOL (^)(NSTextLayoutFragment *layoutFragment)) block
{
    if (![self _prepareLayout])
        return location;
    BOOL reverse = (options & NSTextLayoutFragmentEnumerationOptionsReverse) != 0;
    BOOL wantsExtra = (options & NSTextLayoutFragmentEnumerationOptionsEnsuresExtraLineFragment) != 0;
    NSUInteger length = [self _textLength];
    NSUInteger offset = location == nil ? (reverse ? length : 0) : _NSTextOffsetOfLocation(location);
    if (offset == NSNotFound || offset > length)
        return location;

    // The next fragment is looked up by offset after every block call, since the block may edit the text, which drops
    // fragments; an edit before the walk's position moves the position with the text (see _shiftWalksForEditAt:).
    id<NSTextLocation> stopped = location;
    TextLayoutFragmentWalk walk = { offset, (TextLayoutFragmentWalk *) _activeWalks };
    _activeWalks = &walk;
    @try {
        if (!reverse) {
            while (walk.position < [self _textLength]) {
                NSUInteger index = [self _prepareLayout] ? [self _fragmentIndexForOffset: walk.position] : NSNotFound;
                if (index == NSNotFound)
                    return stopped;
                NSTextLayoutFragment *fragment = [_laidOutFragments objectAtIndex: index];
                stopped = [[[[fragment rangeInElement] endLocation] retain] autorelease];
                walk.position = _NSTextOffsetOfLocation(stopped);
                if (!block(fragment))
                    return stopped;
            }
            NSTextLayoutFragment *extra = wantsExtra && [self _prepareLayout] ? [self _extraLineFragmentCreating] : nil;
            if (extra != nil) {
                stopped = [[[[extra rangeInElement] endLocation] retain] autorelease];
                block(extra);
            }
            return stopped;
        }

        // Reverse: from the fragment holding the character before the location.
        NSTextLayoutFragment *extra = wantsExtra && offset == length ? [self _extraLineFragmentCreating] : nil;
        if (extra != nil) {
            stopped = [[[[extra rangeInElement] location] retain] autorelease];
            if (!block(extra))
                return stopped;
        }
        while (walk.position > 0 && walk.position <= [self _textLength]) {
            NSUInteger index = [self _prepareLayout] ? [self _fragmentIndexForOffset: walk.position - 1] : NSNotFound;
            if (index == NSNotFound)
                return stopped;
            NSTextLayoutFragment *fragment = [_laidOutFragments objectAtIndex: index];
            stopped = [[[[fragment rangeInElement] location] retain] autorelease];
            walk.position = _NSTextOffsetOfLocation(stopped);
            if (!block(fragment))
                break;
        }
        return stopped;
    } @finally {
        _activeWalks = walk.outer;
    }
}

// An edit of `editedLength` characters at `location` that changes the text's length by `delta` moves the position of every
// running enumeration that lies after it, so the enumeration goes on at the same text. A position inside the replaced
// characters goes back to the edit, to visit what is there now.
- (void) _shiftWalksForEditAt: (NSUInteger) location editedLength: (NSUInteger) editedLength changeInLength: (NSInteger) delta {
    NSInteger replacedEnd = (NSInteger) (location + editedLength) - delta;
    for (TextLayoutFragmentWalk *walk = _activeWalks; walk != NULL; walk = walk->outer) {
        if (walk->position <= location)
            continue;
        walk->position = (NSInteger) walk->position < replacedEnd ? location : (NSUInteger) ((NSInteger) walk->position + delta);
    }
}

- (NSTextLayoutFragment *) textLayoutFragmentForLocation: (id<NSTextLocation>) location {
    if (![self _prepareLayout])
        return nil;
    NSUInteger offset = _NSTextOffsetOfLocation(location);
    NSUInteger length = [self _textLength];
    if (offset == NSNotFound || offset > length)
        return nil;
    if (offset == length) {
        NSTextLayoutFragment *extra = [self _extraLineFragmentCreating];
        if (extra != nil)
            return extra;
    }
    NSUInteger index = [self _fragmentIndexForOffset: offset];
    return index == NSNotFound ? nil : [_laidOutFragments objectAtIndex: index];
}

- (NSTextLayoutFragment *) textLayoutFragmentForPosition: (CGPoint) position {
    if (![self _prepareLayout] || position.y < 0)
        return nil;
    while ([_laidOutFragments count] == 0 || _laidOutBottom + _laidOutBottomMargin <= position.y) {
        if (![self _layOutNextFragment])
            break;
    }
    // The frames stack downwards, so the first fragment whose bottom (with its margin) is below the point is found by bisection.
    NSUInteger low = 0, high = [_laidOutFragments count];
    while (low < high) {
        NSUInteger middle = (low + high) / 2;
        NSTextLayoutFragment *fragment = [_laidOutFragments objectAtIndex: middle];
        if (position.y < CGRectGetMaxY([fragment layoutFragmentFrame]) + [fragment bottomMargin])
            high = middle;
        else
            low = middle + 1;
    }
    if (low < [_laidOutFragments count])
        return [_laidOutFragments objectAtIndex: low];
    NSTextLayoutFragment *extra = [self _extraLineFragmentCreating];
    if (extra != nil && position.y < CGRectGetMaxY([extra layoutFragmentFrame]))
        return extra;
    return nil;
}

@end
