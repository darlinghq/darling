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
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTextLayoutManager.h>
#import <CoreText/CoreText.h>
#import <UIFoundation/NSTextLineFragment.h>
#import "NSTextKit2-Private.h"
#import <darling-stub-forwarding.h>

@implementation NSTextLayoutFragment

@synthesize layoutQueue = _layoutQueue;

- (instancetype) initWithTextElement: (NSTextElement *) textElement range: (NSTextRange *) rangeInElement {
    self = [super init];
    if (self == nil)
        return nil;
    _textElement = [textElement retain];
    _rangeInElement = [(rangeInElement ?: [textElement elementRange]) retain];
    _textLineFragments = [[NSArray alloc] init];
    return self;
}

- (void) dealloc {
    [_textElement release];
    [_rangeInElement release];
    [_textLineFragments release];
    [_layoutQueue release];
    [_displayText release];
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

- (void) invalidateLayout {
    [_textLineFragments release];
    _textLineFragments = [[NSArray alloc] init];
    [_displayText release];
    _displayText = nil;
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

    NSMutableArray *lines = [NSMutableArray array];
    CTTypesetterRef typesetter = range.length > 0 ? CTTypesetterCreateWithAttributedString((CFAttributedStringRef) text) : NULL;
    NSUInteger start = range.location;
    CGFloat y = 0;
    CGRect surface = CGRectNull;
    do {
        CGFloat left = lines.count == 0 ? [style firstLineHeadIndent] : [style headIndent];
        CGFloat available = MAX(0, rightEdge - left);
        NSUInteger end = NSMaxRange(range);
        if (wraps && start < end) {
            // One measure of the whole paragraph settles the common case of a line that fits; later lines only exist because
            // it did not, so they go straight to the typesetter (measuring the rest for each line would be quadratic).
            BOOL fits = NO;
            if (lines.count == 0) {
                NSTextLineFragment *rest = [[[NSTextLineFragment alloc] initWithAttributedString: text
                                                                                           range: NSMakeRange(start, end - start)]
                        autorelease];
                fits = [rest typographicBounds].size.width <= available &&
                       [string rangeOfCharacterFromSet: lineBreakCharacters()
                                               options: 0
                                                 range: NSMakeRange(start, end - start)].location == NSNotFound;
            }
            if (!fits)
                end = lineEnd(typesetter, string, range, start, available, mode == NSLineBreakByCharWrapping);
        }
        NSTextLineFragment *line = [[[NSTextLineFragment alloc] initWithAttributedString: text
                                                                                   range: NSMakeRange(start, end - start)]
                autorelease];
        CGRect bounds = [line typographicBounds];
        CGFloat height = [style lineHeightMultiple] > 0 ? bounds.size.height * [style lineHeightMultiple] : bounds.size.height;
        height = MAX(height, [style minimumLineHeight]);
        if ([style maximumLineHeight] > 0)
            height = MIN(height, [style maximumLineHeight]);

        CGFloat x = padding + left;
        NSTextAlignment alignment = [style alignment];
        if (alignment == NSTextAlignmentRight)
            x += available - bounds.size.width;
        else if (alignment == NSTextAlignmentCenter)
            x += (available - bounds.size.width) / 2;
        [line _setTypographicOrigin: CGPointMake(x, y)];
        [lines addObject: line];
        surface = CGRectUnion(surface, CGRectMake(x, y, bounds.size.width, height));
        y += height + lineSpacing;
        start = end;
    } while (start < NSMaxRange(range));
    if (typesetter != NULL)
        CFRelease(typesetter);

    [_textLineFragments release];
    _textLineFragments = [lines copy];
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
    // AppKit's NSUnderlineStyleDouble is 0x09; the header this framework is built with counts the styles from 0 and has 3.
    NSInteger kind = style & DecorationKindMask;
    return kind == 0x09 || kind == 0x03;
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
        CGFloat thickness = CTFontGetUnderlineThickness(font);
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
            CGFloat y = pass == 0 ? baseline - down * CTFontGetUnderlinePosition(font)
                                  : baseline - down * CTFontGetXHeight(font) / 2;
            fillDecorationLine(context, style, x0, x1, y, thickness);
            if (decorationIsDouble(style))
                fillDecorationLine(context, style, x0, x1, y + down * 2 * thickness, thickness);
        }
        CGContextRestoreGState(context);
    }];
}

static BOOL isDecorationKey(NSString *key) {
    return [key isEqualToString: NSUnderlineStyleAttributeName] || [key isEqualToString: NSUnderlineColorAttributeName] ||
           [key isEqualToString: NSStrikethroughStyleAttributeName] || [key isEqualToString: NSStrikethroughColorAttributeName];
}

// Draws the lines. The layout manager's rendering attributes are applied on top of the text's own: a background colour is
// filled under its characters, a foreground colour is drawn instead of the text's, and underlines and strikethroughs, the
// text's or the rendering attributes', are drawn over the characters.
- (void) drawAtPoint: (CGPoint) point inContext: (CGContextRef) context {
    NSRange paragraphRange;
    NSAttributedString *text = [self _text: &paragraphRange];
    NSUInteger elementStart = _NSTextOffsetOfLocation([[_textElement elementRange] location]);
    BOOL flipped = CGContextGetCTM(context).d < 0;
    for (NSTextLineFragment *line in _textLineFragments) {
        CGRect bounds = [line typographicBounds];
        CGPoint origin = CGPointMake(point.x + bounds.origin.x, point.y + bounds.origin.y);
        NSRange lineRange = [line characterRange];
        // The rendering attributes that change how the characters are drawn, as (local range, attributes) pairs.
        __block NSMutableArray *overrides = nil;
        if (_textLayoutManager != nil && elementStart != NSNotFound) {
            [_textLayoutManager _enumerateRenderingRunsInRange: NSMakeRange(elementStart + lineRange.location, lineRange.length)
                                                    usingBlock: ^(NSRange run, NSDictionary *attributes) {
                NSRange local = NSMakeRange(run.location - elementStart, run.length);
                NSColor *background = [attributes objectForKey: NSBackgroundColorAttributeName];
                if (background != nil) {
                    CGFloat left = [line locationForCharacterAtIndex: (NSInteger) local.location].x;
                    CGFloat right = [line locationForCharacterAtIndex: (NSInteger) NSMaxRange(local)].x;
                    CGContextSaveGState(context);
                    CGContextSetFillColorWithColor(context, [background CGColor]);
                    CGContextFillRect(context, CGRectMake(origin.x + left, flipped ? origin.y : origin.y - bounds.size.height,
                                                          right - left, bounds.size.height));
                    CGContextRestoreGState(context);
                }
                NSMutableDictionary *changes = nil;
                for (NSString *key in attributes) {
                    if (![key isEqualToString: NSForegroundColorAttributeName] && !isDecorationKey(key))
                        continue;
                    if (changes == nil)
                        changes = [NSMutableDictionary dictionary];
                    [changes setObject: [attributes objectForKey: key] forKey: key];
                }
                if (changes != nil) {
                    if (overrides == nil)
                        overrides = [NSMutableArray array];
                    [overrides addObject: [NSArray arrayWithObjects: [NSValue valueWithRange: local], changes, nil]];
                }
            }];
        }
        NSTextLineFragment *drawn = line;
        NSAttributedString *shown = text;
        if (overrides != nil) {
            // The same line with the rendering attributes in the text's own: the foreground colours go where the typesetter
            // reads them.
            NSMutableAttributedString *coloured = [[text mutableCopy] autorelease];
            for (NSArray *entry in overrides) {
                NSRange range = [[entry objectAtIndex: 0] rangeValue];
                NSDictionary *changes = [entry objectAtIndex: 1];
                for (NSString *key in changes) {
                    id value = [changes objectForKey: key];
                    if ([key isEqualToString: NSForegroundColorAttributeName]) {
                        key = (NSString *) kCTForegroundColorAttributeName;
                        value = (id) [value CGColor];
                    }
                    [coloured addAttribute: key value: value range: range];
                }
            }
            shown = coloured;
            drawn = [[[NSTextLineFragment alloc] initWithAttributedString: coloured range: lineRange] autorelease];
        }
        [drawn drawAtPoint: origin inContext: context];
        [self _drawDecorationsOfLine: drawn text: shown origin: origin inContext: context];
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
