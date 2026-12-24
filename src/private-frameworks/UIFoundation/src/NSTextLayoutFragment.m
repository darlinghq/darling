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

// NSTextLayoutFragment, written from the public TextKit 2 documentation. A fragment is one paragraph element typeset by
// CoreText (CTTypesetter line breaking, CTLine through NSTextLineFragment); the NSCoreTypesetter stays untouched.

#import <AppKit/NSAttributedString.h>
#import <AppKit/NSColor.h>
#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSTextAttachment.h>
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTextLayoutManager.h>
#import <AppKit/NSView.h>
#import <CoreText/CoreText.h>
#import <UIFoundation/NSTextAttachmentViewProvider.h>
#import <UIFoundation/NSTextLineFragment.h>
#import "NSTextKit2-Private.h"
#import <darling-stub-forwarding.h>
#include <math.h>

static CGRect sanitizeAttachmentRect(CGRect r) {
    if (CGRectIsNull(r) || !isfinite(r.origin.x) || !isfinite(r.origin.y) ||
        !isfinite(r.size.width) || !isfinite(r.size.height))
        return CGRectZero;
    return r;
}

@interface NSTextContainer (UIFoundationExclusions)
- (NSArray *) exclusionPaths;
- (NSRect) _darlingRect: (NSRect) rect outsideExclusionsWithRemaining: (NSRectPointer) remaining;
@end

@implementation NSTextLayoutFragment

@synthesize layoutQueue = _layoutQueue;

- (instancetype) initWithTextElement: (NSTextElement *) textElement range: (NSTextRange *) rangeInElement {
    self = [super init];
    if (self == nil)
        return nil;
    _textElement = [textElement retain];
    _rangeInElement = [(rangeInElement ?: [textElement elementRange]) retain];
    _textLineFragments = [[NSArray alloc] init];
    _textAttachmentViewProviders = [[NSArray alloc] init];
    return self;
}

- (void) dealloc {
    [_textElement release];
    [_rangeInElement release];
    [_textLineFragments release];
    [_layoutQueue release];
    [_displayText release];
    [_textAttachmentViewProviders release];
    [_attachmentFrames release];
    [super dealloc];
}

- (NSTextLayoutManager *) textLayoutManager {
    return _textLayoutManager;
}

- (void) _setTextLayoutManager: (NSTextLayoutManager *) textLayoutManager {
    _textLayoutManager = textLayoutManager;
}

- (NSTextElement *) textElement {
    return _textElement;
}

- (NSTextRange *) rangeInElement {
    return _rangeInElement;
}

- (NSArray *) textLineFragments {
    return [[_textLineFragments copy] autorelease];
}

- (NSTextLayoutFragmentState) state {
    return _state;
}

- (CGRect) layoutFragmentFrame {
    return _layoutFragmentFrame;
}

- (CGRect) renderingSurfaceBounds {
    return _renderingSurfaceBounds;
}

- (CGFloat) leadingPadding {
    return _leadingPadding;
}

- (CGFloat) trailingPadding {
    return _trailingPadding;
}

- (CGFloat) topMargin {
    return _topMargin;
}

- (CGFloat) bottomMargin {
    return _bottomMargin;
}

- (NSArray *) textAttachmentViewProviders {
    return [[_textAttachmentViewProviders copy] autorelease];
}

- (CGRect) frameForTextAttachmentAtLocation: (id<NSTextLocation>) location {
    if (_attachmentFrames == nil || location == nil)
        return CGRectZero;
    NSUInteger offset = _NSTextOffsetOfLocation(location);
    if (offset == NSNotFound)
        return CGRectZero;
    NSValue *val = [_attachmentFrames objectForKey: [NSNumber numberWithUnsignedInteger: offset]];
    return val != nil ? NSRectToCGRect([val rectValue]) : CGRectZero;
}

- (void) invalidateLayout {
    [_textLineFragments release];
    _textLineFragments = [[NSArray alloc] init];
    [_displayText release];
    _displayText = nil;
    [_textAttachmentViewProviders release];
    _textAttachmentViewProviders = [[NSArray alloc] init];
    [_attachmentFrames release];
    _attachmentFrames = nil;
    _state = NSTextLayoutFragmentStateNone;
    // The fragments after this one move with it, so the manager lays them out again.
    NSUInteger start = _NSTextOffsetOfLocation([_rangeInElement location]);
    if (start != NSNotFound)
        [_textLayoutManager _invalidateFragmentsFromOffset: start];
}

// The part of the element's text this fragment shows, as a range of the paragraph's attributed string.
- (NSAttributedString *) _text: (NSRange *) range {
    NSAttributedString *text = [_textElement isKindOfClass: [NSTextParagraph class]]
                                       ? [(NSTextParagraph *) _textElement attributedString]
                                       : nil;
    if (text != nil && _displayText == nil) {
        // Text without a font is shown in the default font, as in the text system, so that it has lines to measure.
        NSMutableAttributedString *completed = [[text mutableCopy] autorelease];
        id defaultFont = [(id) CTFontCreateWithName(CFSTR("Helvetica"), 12, NULL) autorelease];
        [text enumerateAttribute: NSFontAttributeName
                         inRange: NSMakeRange(0, [text length])
                         options: 0
                      usingBlock: ^(id font, NSRange run, BOOL *stop) {
            if (font == nil)
                [completed addAttribute: NSFontAttributeName value: defaultFont range: run];
        }];
        _displayText = [completed copy];
    }
    text = _displayText ?: text;
    if (text == nil) {
        *range = NSMakeRange(0, 0);
        return [[[NSAttributedString alloc] initWithString: @""] autorelease];
    }
    NSUInteger elementStart = _NSTextOffsetOfLocation([[_textElement elementRange] location]);
    NSUInteger from = _NSTextOffsetOfLocation([_rangeInElement location]);
    NSUInteger to = _NSTextOffsetOfLocation([_rangeInElement endLocation]);
    if (elementStart == NSNotFound || from == NSNotFound || to == NSNotFound || from < elementStart ||
        to - elementStart > [text length]) {
        *range = NSMakeRange(0, [text length]);
    } else {
        *range = NSMakeRange(from - elementStart, to - from);
    }
    return text;
}

// Line separators that are not paragraph separators: they break a line inside a paragraph.
static NSCharacterSet *lineBreakCharacters(void) {
    static NSCharacterSet *characters;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        const unichar breaks[] = { 0x2028, 0x000B, 0x000C };
        characters = [[NSCharacterSet characterSetWithCharactersInString: [NSString stringWithCharacters: breaks length: 3]] retain];
    });
    return characters;
}

// The end of the next line that starts at `start`: as much as fits `available`, at least one character.
static NSUInteger lineEnd(CTTypesetterRef typesetter, NSString *string, NSRange range, NSUInteger start,
                          CGFloat available, BOOL wrapsByCharacter)
{
    CFIndex count = wrapsByCharacter ? CTTypesetterSuggestClusterBreak(typesetter, (CFIndex) start, available)
                                     : CTTypesetterSuggestLineBreak(typesetter, (CFIndex) start, available);
    NSUInteger end = start + (count > 0 ? (NSUInteger) count : [string rangeOfComposedCharacterSequenceAtIndex: start].length);
    return MIN(end, NSMaxRange(range));
}

// Segment-by-segment line breaking when a paragraph contains attachments: walks alternating text segments and
// 1-char attachment slots tracking remaining width, always consuming at least one character.
static NSUInteger lineEndWithAttachments(NSAttributedString *text, NSString *string, NSRange range,
                                         NSUInteger start, CGFloat available, BOOL wrapsByCharacter,
                                         NSDictionary *attachmentBounds)
{
    NSUInteger rangeEnd = NSMaxRange(range);
    NSUInteger pos = start;
    CGFloat remaining = available;
    while (pos < rangeEnd) {
        NSValue *attVal = [attachmentBounds objectForKey: [NSNumber numberWithUnsignedInteger: pos]];
        if (attVal != nil) {
            CGFloat attW = MAX(0, NSRectToCGRect([attVal rectValue]).size.width);
            if (pos > start && attW > remaining)
                break;
            pos += 1;
            remaining -= attW;
            if (remaining <= 0) {
                if (pos < rangeEnd) {
                    unichar ch = [string characterAtIndex: pos];
                    if (ch == '\r' && pos + 1 < rangeEnd && [string characterAtIndex: pos + 1] == '\n')
                        pos += 2;
                    else if (ch == '\n' || ch == '\r' || ch == 0x2029 || [lineBreakCharacters() characterIsMember: ch])
                        pos += 1;
                }
                break;
            }
            continue;
        }

        NSUInteger segEnd = pos + 1;
        while (segEnd < rangeEnd &&
               [attachmentBounds objectForKey: [NSNumber numberWithUnsignedInteger: segEnd]] == nil)
            segEnd++;
        BOOL hasHardBreak = NO;
        NSRange hardBreak = [string rangeOfCharacterFromSet: lineBreakCharacters()
                                                    options: 0
                                                      range: NSMakeRange(pos, segEnd - pos)];
        if (hardBreak.location != NSNotFound) {
            segEnd = NSMaxRange(hardBreak);
            hasHardBreak = YES;
        }
        NSAttributedString *sub = [text attributedSubstringFromRange: NSMakeRange(pos, segEnd - pos)];
        CTLineRef segLine = CTLineCreateWithAttributedString((CFAttributedStringRef) sub);
        CGFloat segWidth = CTLineGetTypographicBounds(segLine, NULL, NULL, NULL);
        CFRelease(segLine);
        if (segWidth <= remaining) {
            pos = segEnd;
            remaining -= segWidth;
            if (hasHardBreak)
                break;
            continue;
        }

        CTTypesetterRef segTS = CTTypesetterCreateWithAttributedString((CFAttributedStringRef) sub);
        CFIndex count = wrapsByCharacter ? CTTypesetterSuggestClusterBreak(segTS, 0, remaining)
                                         : CTTypesetterSuggestLineBreak(segTS, 0, remaining);
        CFRelease(segTS);
        if (count > 0 && pos > start) {
            NSAttributedString *prefix = [sub attributedSubstringFromRange: NSMakeRange(0, (NSUInteger) count)];
            CTLineRef prefixLine = CTLineCreateWithAttributedString((CFAttributedStringRef) prefix);
            CGFloat prefixWidth = CTLineGetTypographicBounds(prefixLine, NULL, NULL, NULL);
            CFRelease(prefixLine);
            if (prefixWidth > remaining)
                break;
        }
        if (count > 0)
            pos += (NSUInteger) count;
        else if (pos == start)
            pos += [string rangeOfComposedCharacterSequenceAtIndex: pos].length;
        break;
    }
    if (pos <= start && start < rangeEnd)
        pos = MIN(start + [string rangeOfComposedCharacterSequenceAtIndex: start].length, rangeEnd);
    return MIN(pos, rangeEnd);
}

- (void) _layoutForContainerWidth: (CGFloat) width padding: (CGFloat) padding originY: (CGFloat) originY {
    NSRange range;
    NSAttributedString *text = [self _text: &range];
    NSString *string = [text string];
    // An empty line at the end of a paragraph has that paragraph's style.
    NSUInteger styleIndex = range.length > 0 ? range.location : (range.location > 0 ? range.location - 1 : NSNotFound);
    NSParagraphStyle *style = styleIndex != NSNotFound && styleIndex < [text length]
            ? [text attribute: NSParagraphStyleAttributeName atIndex: styleIndex effectiveRange: NULL]
            : nil;

    // Lines are measured from the text's left edge: the padding and the indents come first.
    CGFloat inner = MAX(0, width - 2 * padding);
    // A positive tail indent is taken from the left edge of the text area (inside the padding); the documentation does not say
    // whether the leading margin is the container's edge or the text's.
    CGFloat rightEdge = [style tailIndent] > 0 ? [style tailIndent] : inner + [style tailIndent];
    NSLineBreakMode mode = [style lineBreakMode];
    BOOL wraps = mode == NSLineBreakByWordWrapping || mode == NSLineBreakByCharWrapping;
    CGFloat lineSpacing = [style lineSpacing];

    NSTextContainer *textContainer = [_textLayoutManager textContainer];
    NSView *parentView = (NSView *) [textContainer textView];
    NSUInteger elementStart = _NSTextOffsetOfLocation([[_textElement elementRange] location]);
    if (elementStart == NSNotFound)
        elementStart = 0;

    __block NSMutableDictionary *attachmentBounds = nil;
    __block NSMutableArray *providers = nil;
    if (range.length > 0) {
        CGFloat proposedWidth = MAX(0, rightEdge - [style firstLineHeadIndent]);
        CGRect proposedRect = CGRectMake(0, 0, proposedWidth, 0);
        [text enumerateAttribute: NSAttachmentAttributeName
                         inRange: range
                         options: 0
                      usingBlock: ^(id value, NSRange run, BOOL *stop) {
            if (value == nil || ![value isKindOfClass: [NSTextAttachment class]])
                return;
            NSTextAttachment *attachment = (NSTextAttachment *) value;
            BOOL allowsView = ![attachment respondsToSelector: @selector(allowsTextAttachmentView)] ||
                              [attachment allowsTextAttachmentView];
            NSUInteger runEnd = NSMaxRange(run);
            for (NSUInteger idx = run.location; idx < runEnd; idx++) {
                if ([string characterAtIndex: idx] != NSAttachmentCharacter)
                    continue;
                id<NSTextLocation> loc = [_NSTextOffsetLocation locationWithOffset: elementStart + idx];
                NSDictionary *attrs = [text attributesAtIndex: idx effectiveRange: NULL];
                NSTextAttachmentViewProvider *provider = nil;
                if (allowsView && _textLayoutManager != nil) {
                    provider = [_textLayoutManager _cachedAttachmentViewProviderForAttachment: attachment
                                                                                   parentView: parentView
                                                                                     location: loc
                                                                                textContainer: textContainer
                                                                           excludingProviders: providers];
                } else if (allowsView && [attachment respondsToSelector: @selector(viewProviderForParentView:location:textContainer:)]) {
                    provider = [attachment viewProviderForParentView: parentView
                                                            location: loc
                                                       textContainer: textContainer];
                }
                CGRect attBounds = CGRectZero;
                if (provider != nil && [provider tracksTextAttachmentViewBounds]) {
                    attBounds = sanitizeAttachmentRect([provider attachmentBoundsForAttributes: attrs
                                                                                      location: loc
                                                                                 textContainer: textContainer
                                                                          proposedLineFragment: proposedRect
                                                                                      position: CGPointZero]);
                    if (attBounds.size.width < 0 || attBounds.size.height < 0) {
                        NSView *v = [provider view];
                        if (v != nil) {
                            CGRect vb = sanitizeAttachmentRect(NSRectToCGRect([v bounds]));
                            if (attBounds.size.width < 0)
                                attBounds.size.width = vb.size.width;
                            if (attBounds.size.height < 0)
                                attBounds.size.height = vb.size.height;
                        }
                    }
                } else if ([attachment respondsToSelector: @selector(attachmentBoundsForAttributes:location:textContainer:proposedLineFragment:position:)]) {
                    attBounds = sanitizeAttachmentRect([attachment attachmentBoundsForAttributes: attrs
                                                                                        location: loc
                                                                                   textContainer: textContainer
                                                                            proposedLineFragment: proposedRect
                                                                                        position: CGPointZero]);
                }
                attBounds = sanitizeAttachmentRect(attBounds);
                attBounds.size.width = MAX(0, attBounds.size.width);
                attBounds.size.height = MAX(0, attBounds.size.height);
                if (attachmentBounds == nil)
                    attachmentBounds = [NSMutableDictionary dictionary];
                [attachmentBounds setObject: [NSValue valueWithRect: NSRectFromCGRect(attBounds)]
                                     forKey: [NSNumber numberWithUnsignedInteger: idx]];
                if (provider != nil) {
                    if (providers == nil)
                        providers = [NSMutableArray array];
                    [providers addObject: provider];
                }
            }
        }];
    }

    NSMutableArray *lines = [NSMutableArray array];
    NSMutableDictionary *frames = nil;
    CTTypesetterRef typesetter = (range.length > 0 && attachmentBounds == nil)
            ? CTTypesetterCreateWithAttributedString((CFAttributedStringRef) text)
            : NULL;
    NSUInteger start = range.location;
    CGFloat y = 0;
    CGRect surface = CGRectNull;
    do {
        CGFloat left = lines.count == 0 ? [style firstLineHeadIndent] : [style headIndent];
        CGFloat available = MAX(0, rightEdge - left);
        // Exclusion paths narrow the lines they cross; a line's height is estimated from the one before it.
        CGFloat shift = 0;
        if ([[textContainer exclusionPaths] count] > 0) {
            CGFloat estimate = lines.count > 0 ? [[lines lastObject] typographicBounds].size.height : 14;
            NSRect wanted = NSMakeRect(padding + left, originY + y, available, estimate);
            NSRect rest = NSZeroRect;
            NSRect free = [textContainer _darlingRect: wanted outsideExclusionsWithRemaining: &rest];
            if (rest.size.width > free.size.width)
                free = rest;
            if (free.size.width <= 0 && start < NSMaxRange(range) && y < 100000) {
                y += estimate;
                continue;
            }
            shift = free.origin.x - wanted.origin.x;
            available = free.size.width;
        }
        NSUInteger end = NSMaxRange(range);
        NSTextLineFragment *line = nil;
        if (wraps && start < end) {
            // One measure of the whole paragraph settles the common case of a line that fits; later lines only exist because
            // it did not, so they go straight to the typesetter (measuring the rest for each line would be quadratic).
            BOOL fits = NO;
            if (lines.count == 0) {
                NSTextLineFragment *rest = [[[NSTextLineFragment alloc] _initWithAttributedString: text
                                                                                            range: NSMakeRange(start, end - start)
                                                                                 attachmentBounds: attachmentBounds]
                        autorelease];
                fits = [rest typographicBounds].size.width <= available &&
                       [string rangeOfCharacterFromSet: lineBreakCharacters()
                                               options: 0
                                                 range: NSMakeRange(start, end - start)].location == NSNotFound;
                if (fits)
                    line = rest;
            }
            if (!fits) {
                if (attachmentBounds != nil)
                    end = lineEndWithAttachments(text, string, range, start, available, mode == NSLineBreakByCharWrapping, attachmentBounds);
                else
                    end = lineEnd(typesetter, string, range, start, available, mode == NSLineBreakByCharWrapping);
            }
        }
        if (line == nil) {
            line = [[[NSTextLineFragment alloc] _initWithAttributedString: text
                                                                    range: NSMakeRange(start, end - start)
                                                         attachmentBounds: attachmentBounds]
                    autorelease];
        }
        CGRect bounds = [line typographicBounds];
        CGFloat height = [style lineHeightMultiple] > 0 ? bounds.size.height * [style lineHeightMultiple] : bounds.size.height;
        height = MAX(height, [style minimumLineHeight]);
        if ([style maximumLineHeight] > 0)
            height = MIN(height, [style maximumLineHeight]);

        CGFloat x = padding + left + shift;
        NSTextAlignment alignment = [style alignment];
        if (alignment == NSTextAlignmentRight)
            x += available - bounds.size.width;
        else if (alignment == NSTextAlignmentCenter)
            x += (available - bounds.size.width) / 2;
        [line _setTypographicOrigin: CGPointMake(x, y)];
        if (attachmentBounds != nil) {
            NSRange lr = [line characterRange];
            NSUInteger lrEnd = NSMaxRange(lr);
            for (NSNumber *key in attachmentBounds) {
                NSUInteger localIdx = [key unsignedIntegerValue];
                if (localIdx < lr.location || localIdx >= lrEnd)
                    continue;
                CGRect ab = NSRectToCGRect([[attachmentBounds objectForKey: key] rectValue]);
                CGFloat fx = x + [line locationForCharacterAtIndex: (NSInteger) localIdx].x + ab.origin.x;
                CGFloat fy = y + [line glyphOrigin].y - (ab.size.height + ab.origin.y);
                CGRect frame = CGRectMake(fx, fy, ab.size.width, ab.size.height);
                if (frames == nil)
                    frames = [NSMutableDictionary dictionary];
                [frames setObject: [NSValue valueWithRect: NSRectFromCGRect(frame)]
                           forKey: [NSNumber numberWithUnsignedInteger: elementStart + localIdx]];
            }
        }
        [lines addObject: line];
        surface = CGRectUnion(surface, CGRectMake(x, y, bounds.size.width, height));
        y += height + lineSpacing;
        start = end;
    } while (start < NSMaxRange(range));
    if (typesetter != NULL)
        CFRelease(typesetter);

    [_textLineFragments release];
    _textLineFragments = [lines copy];
    [_textAttachmentViewProviders release];
    _textAttachmentViewProviders = providers != nil ? [providers copy] : [[NSArray alloc] init];
    [_attachmentFrames release];
    _attachmentFrames = [frames copy];
    _leadingPadding = padding;
    _trailingPadding = padding;
    _topMargin = [style paragraphSpacingBefore];
    _bottomMargin = [style paragraphSpacing];
    _layoutFragmentFrame = CGRectMake(0, originY, width, y - lineSpacing);
    _renderingSurfaceBounds = surface;
    _state = NSTextLayoutFragmentStateLayoutAvailable;
}

- (void) _setOriginY: (CGFloat) originY {
    _layoutFragmentFrame.origin = CGPointMake(0, originY);
}

// Underline and strikethrough: the style is the attribute's value as AppKit defines it (low bits the kind, 0x100 and up the
// pattern); the line is as thick as the font's underline and takes the underline or strikethrough colour, else the text's colour.
enum { DecorationKindMask = 0x0F, DecorationKindThick = 0x02, DecorationPatternMask = 0x700 };

static BOOL decorationIsDouble(NSInteger style) {
    // AppKit's NSUnderlineStyleDouble is 0x09.
    return (style & DecorationKindMask) == 0x09;
}

// Fills one decoration line from x0 to x1, centred on y, in the pattern of the style.
static void fillDecorationLine(CGContextRef context, NSInteger style, CGFloat x0, CGFloat x1, CGFloat y, CGFloat thickness) {
    CGFloat t = (style & DecorationKindMask) == DecorationKindThick ? 2 * thickness : thickness;
    if (!(t > 0))
        return;
    CGFloat dot[] = { 1, 2 }, dash[] = { 3, 2 }, dashDot[] = { 3, 2, 1, 2 }, dashDotDot[] = { 3, 2, 1, 2, 1, 2 };
    const CGFloat *cycle = NULL;
    size_t count = 0;
    switch (style & DecorationPatternMask) {
        case NSUnderlinePatternDot: cycle = dot; count = 2; break;
        case NSUnderlinePatternDash: cycle = dash; count = 2; break;
        case NSUnderlinePatternDashDot: cycle = dashDot; count = 4; break;
        case NSUnderlinePatternDashDotDot: cycle = dashDotDot; count = 6; break;
        default: break;
    }
    if (cycle == NULL) {
        CGContextFillRect(context, CGRectMake(x0, y - t / 2, x1 - x0, t));
        return;
    }
    size_t i = 0;
    for (CGFloat x = x0; x < x1; x += cycle[i++ % count] * t) {
        if (i % 2 == 0)
            CGContextFillRect(context, CGRectMake(x, y - t / 2, MIN(cycle[i % count] * t, x1 - x), t));
    }
}

// Draws the underlines and strikethroughs of the characters of `line`, whose text (the paragraph's, with any rendering
// attributes applied) is `text`. `origin` is where the line's top left corner goes.
- (void) _drawDecorationsOfLine: (NSTextLineFragment *) line
                           text: (NSAttributedString *) text
                         origin: (CGPoint) origin
                      inContext: (CGContextRef) context
{
    NSRange lineRange = [line characterRange];
    BOOL flipped = CGContextGetCTM(context).d < 0;
    // The baseline, and the direction away from the text towards the line's bottom.
    CGFloat down = flipped ? 1 : -1;
    CGFloat baseline = origin.y + down * [line glyphOrigin].y;
    [text enumerateAttributesInRange: lineRange
                             options: 0
                          usingBlock: ^(NSDictionary *attributes, NSRange run, BOOL *stop) {
        NSInteger underline = [[attributes objectForKey: NSUnderlineStyleAttributeName] integerValue];
        NSInteger strikethrough = [[attributes objectForKey: NSStrikethroughStyleAttributeName] integerValue];
        CTFontRef font = (CTFontRef) [attributes objectForKey: NSFontAttributeName];
        if ((underline & DecorationKindMask) == 0 && (strikethrough & DecorationKindMask) == 0)
            return;
        if (font == nil)
            return;
        CGFloat x0 = origin.x + [line locationForCharacterAtIndex: (NSInteger) run.location].x;
        CGFloat x1 = origin.x + [line locationForCharacterAtIndex: (NSInteger) NSMaxRange(run)].x;
        // A font without the metrics reports 0: its line is then a fourteenth of the size thick, 1.5 times that below the baseline,
        // and its x-height half the size.
        CGFloat size = CTFontGetSize(font);
        CGFloat thickness = CTFontGetUnderlineThickness(font) > 0 ? CTFontGetUnderlineThickness(font) : size / 14;
        CGFloat underlinePosition = CTFontGetUnderlinePosition(font) != 0 ? CTFontGetUnderlinePosition(font) : -1.5 * thickness;
        CGFloat xHeight = CTFontGetXHeight(font) > 0 ? CTFontGetXHeight(font) : size / 2;
        id foreground = [attributes objectForKey: (NSString *) kCTForegroundColorAttributeName];
        if (foreground == nil)
            foreground = (id) [[attributes objectForKey: NSForegroundColorAttributeName] CGColor];
        CGContextSaveGState(context);
        for (int pass = 0; pass < 2; pass++) {
            NSInteger style = pass == 0 ? underline : strikethrough;
            if ((style & DecorationKindMask) == 0)
                continue;
            NSColor *own = [attributes objectForKey: pass == 0 ? NSUnderlineColorAttributeName : NSStrikethroughColorAttributeName];
            id color = own != nil ? (id) [own CGColor] : foreground;
            if (color != nil)
                CGContextSetFillColorWithColor(context, (CGColorRef) color);
            // The font's underline position is negative below the baseline; the strikethrough crosses the middle of the lower
            // case letters.
            CGFloat y = pass == 0 ? baseline - down * underlinePosition
                                  : baseline - down * xHeight / 2;
            fillDecorationLine(context, style, x0, x1, y, thickness);
            if (decorationIsDouble(style))
                fillDecorationLine(context, style, x0, x1, y + down * 2 * thickness, thickness);
        }
        CGContextRestoreGState(context);
    }];
}

// The rendering attributes that change how characters are drawn.
static BOOL isDrawingKey(NSString *key) {
    return [key isEqualToString: NSForegroundColorAttributeName] || [key isEqualToString: NSBackgroundColorAttributeName] ||
           [key isEqualToString: NSUnderlineStyleAttributeName] || [key isEqualToString: NSUnderlineColorAttributeName] ||
           [key isEqualToString: NSStrikethroughStyleAttributeName] || [key isEqualToString: NSStrikethroughColorAttributeName];
}

// Draws the lines. The layout manager's rendering attributes are applied on top of the text's own: a background colour is
// filled under its characters (the text's own background colours too), a foreground colour is drawn instead of the text's, and
// underlines and strikethroughs, the text's or the rendering attributes', are drawn over the characters. Characters without a
// colour attribute are drawn in the context's fill colour.
- (void) drawAtPoint: (CGPoint) point inContext: (CGContextRef) context {
    NSRange paragraphRange;
    NSAttributedString *text = [self _text: &paragraphRange];
    NSUInteger elementStart = _NSTextOffsetOfLocation([[_textElement elementRange] location]);
    BOOL flipped = CGContextGetCTM(context).d < 0;
    for (NSTextLineFragment *line in _textLineFragments) {
        CGRect bounds = [line typographicBounds];
        CGPoint origin = CGPointMake(point.x + bounds.origin.x, point.y + bounds.origin.y);
        NSRange lineRange = [line characterRange];
        // The text with the rendering attributes of the line's characters in its own attributes; the foreground colours go
        // where the typesetter reads them.
        __block NSMutableAttributedString *shown = nil;
        if (_textLayoutManager != nil && elementStart != NSNotFound) {
            [_textLayoutManager _enumerateRenderingRunsInRange: NSMakeRange(elementStart + lineRange.location, lineRange.length)
                                                    usingBlock: ^(NSRange run, NSDictionary *attributes) {
                NSRange local = NSMakeRange(run.location - elementStart, run.length);
                for (NSString *key in attributes) {
                    if (!isDrawingKey(key))
                        continue;
                    if (shown == nil)
                        shown = [[text mutableCopy] autorelease];
                    id value = [attributes objectForKey: key];
                    if ([key isEqualToString: NSForegroundColorAttributeName]) {
                        key = (NSString *) kCTForegroundColorAttributeName;
                        value = (id) [value CGColor];
                    }
                    [shown addAttribute: key value: value range: local];
                }
            }];
        }
        NSAttributedString *shownText = shown ?: text;
        NSTextLineFragment *drawn = shown != nil
                ? [[[NSTextLineFragment alloc] _initWithAttributedString: shown
                                                                   range: lineRange
                                                        attachmentBounds: [line _attachmentBounds]] autorelease]
                : line;
        [shownText enumerateAttribute: NSBackgroundColorAttributeName
                              inRange: lineRange
                              options: 0
                           usingBlock: ^(id background, NSRange run, BOOL *stop) {
            if (background == nil)
                return;
            CGFloat left = [drawn locationForCharacterAtIndex: (NSInteger) run.location].x;
            CGFloat right = [drawn locationForCharacterAtIndex: (NSInteger) NSMaxRange(run)].x;
            CGContextSaveGState(context);
            CGContextSetFillColorWithColor(context, [background CGColor]);
            CGContextFillRect(context, CGRectMake(origin.x + left, flipped ? origin.y : origin.y - bounds.size.height,
                                                  right - left, bounds.size.height));
            CGContextRestoreGState(context);
        }];
        [drawn drawAtPoint: origin inContext: context];
        [self _drawDecorationsOfLine: drawn text: shownText origin: origin inContext: context];
    }
}

// Selectors this class does not implement yet answer zero instead of crashing the caller.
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
