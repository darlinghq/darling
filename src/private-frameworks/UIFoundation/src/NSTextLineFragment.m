/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <AppKit/NSAttributedString.h>
#import <CoreText/CoreText.h>
#import <UIFoundation/NSTextLineFragment.h>
#import <darling-stub-forwarding.h>
#include <math.h>

static CGRect sanitizeAttachmentRect(CGRect r) {
    if (CGRectIsNull(r) || !isfinite(r.origin.x) || !isfinite(r.origin.y) ||
        !isfinite(r.size.width) || !isfinite(r.size.height)) {
        return CGRectZero;
    }
    return r;
}

// One contiguous slice of a line fragment containing attachments: either a text run with its own CTLineRef or a
// single-character attachment slot whose width and baseline metrics come from its attachmentBounds rect.
@interface _NSTextLineSegment : NSObject {
@public
    NSRange _range;
    CGFloat _x;
    CGFloat _width;
    BOOL _isAttachment;
    CTLineRef _line;
}
@end

@implementation _NSTextLineSegment

- (void) dealloc {
    if (_line != NULL) {
        CFRelease(_line);
    }
    [super dealloc];
}

@end

// Metrics and positions come from a CTLine made from the attributed substring of the line fragment's range; the CTLine
// string index of a character is its index in attributedString minus characterRange.location.
@implementation NSTextLineFragment

@synthesize attributedString = _attributedString;
@synthesize characterRange = _characterRange;

- (instancetype) initWithAttributedString: (NSAttributedString *) attributedString range: (NSRange) range {
    return [self _initWithAttributedString: attributedString range: range attachmentBounds: nil];
}

- (instancetype) _initWithAttributedString: (NSAttributedString *) attributedString
                                     range: (NSRange) range
                          attachmentBounds: (NSDictionary *) attachmentBounds
{
    self = [super init];
    if (self == nil) {
        return nil;
    }
    if (attributedString == nil || range.location > [attributedString length] ||
        range.length > [attributedString length] - range.location) {
        [self release];
        [NSException raise: NSRangeException
                    format: @"NSTextLineFragment: range %@ is outside the attributed string",
                            NSStringFromRange(range)];
    }
    _attributedString = [attributedString copy];
    _characterRange = range;

    BOOL hasAttachmentInRange = NO;
    NSUInteger end = NSMaxRange(range);
    if (attachmentBounds != nil && [attachmentBounds count] > 0 && range.length > 0) {
        NSEnumerator *keyEnum = [attachmentBounds keyEnumerator];
        NSNumber *key;
        while ((key = [keyEnum nextObject]) != nil) {
            NSUInteger idx = [key unsignedIntegerValue];
            if (idx >= range.location && idx < end) {
                hasAttachmentInRange = YES;
                break;
            }
        }
    }

    if (!hasAttachmentInRange) {
        NSAttributedString *text = [_attributedString attributedSubstringFromRange: range];
        _line = CTLineCreateWithAttributedString((CFAttributedStringRef) text);
        _width = CTLineGetTypographicBounds((CTLineRef) _line, &_ascent, &_descent, &_leading);
    } else {
        _attachmentBounds = [attachmentBounds copy];
        NSMutableArray *segments = [[NSMutableArray alloc] init];
        CGFloat x = 0;
        CGFloat maxAscent = 0;
        CGFloat maxDescent = 0;
        CGFloat maxLeading = 0;
        NSUInteger runStart = range.location;
        NSUInteger i;
        for (i = range.location; i <= end; i++) {
            NSValue *attVal = (i < end) ? [_attachmentBounds objectForKey: [NSNumber numberWithUnsignedInteger: i]] : nil;
            if (i == end || attVal != nil) {
                if (i > runStart) {
                    NSRange textRange = NSMakeRange(runStart, i - runStart);
                    NSAttributedString *sub = [_attributedString attributedSubstringFromRange: textRange];
                    CTLineRef segLine = CTLineCreateWithAttributedString((CFAttributedStringRef) sub);
                    CGFloat a = 0;
                    CGFloat d = 0;
                    CGFloat l = 0;
                    CGFloat w = CTLineGetTypographicBounds(segLine, &a, &d, &l);
                    _NSTextLineSegment *seg = [[_NSTextLineSegment alloc] init];
                    seg->_range = textRange;
                    seg->_x = x;
                    seg->_width = w;
                    seg->_isAttachment = NO;
                    seg->_line = segLine;
                    [segments addObject: seg];
                    [seg release];
                    x += w;
                    if (a > maxAscent)
                        maxAscent = a;
                    if (d > maxDescent)
                        maxDescent = d;
                    if (l > maxLeading)
                        maxLeading = l;
                }
                if (attVal != nil) {
                    CGRect rect = sanitizeAttachmentRect(NSRectToCGRect([attVal rectValue]));
                    CGFloat w = rect.size.width > 0 ? rect.size.width : 0;
                    CGFloat a = rect.size.height + rect.origin.y;
                    if (a < 0)
                        a = 0;
                    CGFloat d = -rect.origin.y;
                    if (d < 0)
                        d = 0;
                    _NSTextLineSegment *seg = [[_NSTextLineSegment alloc] init];
                    seg->_range = NSMakeRange(i, 1);
                    seg->_x = x;
                    seg->_width = w;
                    seg->_isAttachment = YES;
                    seg->_line = NULL;
                    [segments addObject: seg];
                    [seg release];
                    x += w;
                    if (a > maxAscent)
                        maxAscent = a;
                    if (d > maxDescent)
                        maxDescent = d;
                }
                runStart = i + 1;
            }
        }
        _segments = [segments copy];
        [segments release];
        _width = x;
        _ascent = maxAscent;
        _descent = maxDescent;
        _leading = maxLeading;
    }

    if (_ascent + _descent == 0) {
        // An empty line still has the height of its font.
        NSUInteger at = range.location > 0 && range.length == 0 ? range.location - 1 : range.location;
        id font = at < [_attributedString length] ? [_attributedString attribute: NSFontAttributeName
                                                                         atIndex: at
                                                                  effectiveRange: NULL]
                                                  : nil;
        CTFontRef ctFont = font ? (CTFontRef) CFRetain((CTFontRef) font) : CTFontCreateWithName(CFSTR("Helvetica"), 12, NULL);
        _ascent = CTFontGetAscent(ctFont);
        _descent = CTFontGetDescent(ctFont);
        _leading = CTFontGetLeading(ctFont);
        CFRelease(ctFont);
    }
    return self;
}

- (instancetype) initWithString: (NSString *) string attributes: (NSDictionary *) attributes range: (NSRange) range {
    if (string == nil) {
        [self release];
        [NSException raise: NSInvalidArgumentException format: @"NSTextLineFragment: nil string"];
    }
    NSAttributedString *text = [[NSAttributedString alloc] initWithString: string attributes: attributes];
    self = [self initWithAttributedString: text range: range];
    [text release];
    return self;
}

- (void) dealloc {
    [_attributedString release];
    [_attachmentBounds release];
    [_segments release];
    if (_line != NULL) {
        CFRelease((CTLineRef) _line);
    }
    [super dealloc];
}

- (NSDictionary *) _attachmentBounds {
    return _attachmentBounds;
}

- (CGRect) typographicBounds {
    return CGRectMake(_origin.x, _origin.y, _width, _ascent + _descent + _leading);
}

- (void) _setTypographicOrigin: (CGPoint) origin {
    _origin = origin;
}

- (CGPoint) glyphOrigin {
    return CGPointMake(0, _ascent);
}

// The index is clamped to the line: before it is its start, after it is its end.
- (CFIndex) lineIndexForCharacterIndex: (NSInteger) index {
    NSInteger relative = index - (NSInteger) _characterRange.location;
    if (relative < 0) {
        return 0;
    }
    if (relative > (NSInteger) _characterRange.length) {
        return (CFIndex) _characterRange.length;
    }
    return (CFIndex) relative;
}

- (CGPoint) locationForCharacterAtIndex: (NSInteger) index {
    if (_segments != nil) {
        NSUInteger start = _characterRange.location;
        NSUInteger end = NSMaxRange(_characterRange);
        if (index <= (NSInteger) start) {
            return CGPointMake(0, _ascent);
        }
        if (index >= (NSInteger) end) {
            return CGPointMake(_width, _ascent);
        }
        NSUInteger target = (NSUInteger) index;
        NSUInteger count = [_segments count];
        NSUInteger idx;
        for (idx = 0; idx < count; idx++) {
            _NSTextLineSegment *seg = [_segments objectAtIndex: idx];
            if (target < NSMaxRange(seg->_range)) {
                if (seg->_isAttachment) {
                    return CGPointMake(seg->_x, _ascent);
                }
                CFIndex rel = (CFIndex) (target - seg->_range.location);
                CGFloat offset = CTLineGetOffsetForStringIndex(seg->_line, rel, NULL);
                return CGPointMake(seg->_x + offset, _ascent);
            }
        }
        return CGPointMake(_width, _ascent);
    }
    CGFloat offset = CTLineGetOffsetForStringIndex((CTLineRef) _line, [self lineIndexForCharacterIndex: index], NULL);
    return CGPointMake(offset, _ascent);
}

// The character whose glyph contains the point; a point left of the line gives its first character and one right of it
// its last. Offsets are taken to grow with the index, as in left-to-right text. An empty line has no character and
// gives characterRange.location.
- (NSInteger) characterIndexForPoint: (CGPoint) point {
    if (_segments != nil) {
        NSString *string = [_attributedString string];
        NSUInteger count = [_segments count];
        NSUInteger idx;
        for (idx = 0; idx < count; idx++) {
            _NSTextLineSegment *seg = [_segments objectAtIndex: idx];
            BOOL isLast = (idx + 1 == count);
            if (point.x < seg->_x + seg->_width || isLast) {
                if (seg->_isAttachment) {
                    return (NSInteger) seg->_range.location;
                }
                NSUInteger ci = seg->_range.location;
                NSUInteger segEnd = NSMaxRange(seg->_range);
                while (ci < segEnd) {
                    NSUInteger next = MIN(NSMaxRange([string rangeOfComposedCharacterSequenceAtIndex: ci]), segEnd);
                    CGFloat nextX = seg->_x + CTLineGetOffsetForStringIndex(seg->_line, (CFIndex) (next - seg->_range.location), NULL);
                    if (point.x < nextX || (next == segEnd && isLast)) {
                        return (NSInteger) ci;
                    }
                    ci = next;
                }
                if (seg->_range.length > 0) {
                    return (NSInteger) (segEnd - 1);
                }
            }
        }
        return (NSInteger) _characterRange.location;
    }
    NSString *string = [_attributedString string];
    NSUInteger index = _characterRange.location;
    NSUInteger end = NSMaxRange(_characterRange);
    while (index < end) {
        NSUInteger next = MIN(NSMaxRange([string rangeOfComposedCharacterSequenceAtIndex: index]), end);
        if (point.x < [self locationForCharacterAtIndex: (NSInteger) next].x || next == end) {
            return (NSInteger) index;
        }
        index = next;
    }
    return (NSInteger) index;
}

- (CGFloat) fractionOfDistanceThroughGlyphForPoint: (CGPoint) point {
    if (_characterRange.length == 0) {
        return 0;
    }
    NSUInteger index = (NSUInteger) [self characterIndexForPoint: point];
    NSUInteger next = MIN(NSMaxRange([[_attributedString string] rangeOfComposedCharacterSequenceAtIndex: index]),
                          NSMaxRange(_characterRange));
    CGFloat leading = [self locationForCharacterAtIndex: (NSInteger) index].x;
    CGFloat width = [self locationForCharacterAtIndex: (NSInteger) next].x - leading;
    if (width <= 0) {
        return 0;
    }
    CGFloat fraction = (point.x - leading) / width;
    return fraction < 0 ? 0 : (fraction > 1 ? 1 : fraction);
}

// The point is where the line fragment's top left corner goes (the typographic origin is for the layout fragment's use and
// does not move the line). A context whose y axis points down gets glyphs drawn with a
// flipped text matrix so that they stand upright and hang below the point; in a y-up context the line hangs below the
// point too, that is towards smaller y. The context's text matrix and position are left as they were.
- (void) drawAtPoint: (CGPoint) point inContext: (CGContextRef) context {
    CGAffineTransform savedMatrix = CGContextGetTextMatrix(context);
    BOOL flipped = CGContextGetCTM(context).d < 0;
    CGContextSaveGState(context);
    CGContextSetTextMatrix(context, flipped ? CGAffineTransformMake(1, 0, 0, -1, 0, 0) : CGAffineTransformIdentity);
    CGFloat baselineY = flipped ? point.y + _ascent : point.y - _ascent;
    if (_segments != nil) {
        NSUInteger count = [_segments count];
        NSUInteger idx;
        for (idx = 0; idx < count; idx++) {
            _NSTextLineSegment *seg = [_segments objectAtIndex: idx];
            if (seg->_isAttachment || seg->_line == NULL) {
                continue;
            }
            CGContextSetTextPosition(context, point.x + seg->_x, baselineY);
            CTLineDraw(seg->_line, context);
        }
    } else if (_line != NULL) {
        CGContextSetTextPosition(context, point.x, baselineY);
        CTLineDraw((CTLineRef) _line, context);
    }
    CGContextRestoreGState(context);
    CGContextSetTextMatrix(context, savedMatrix);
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
