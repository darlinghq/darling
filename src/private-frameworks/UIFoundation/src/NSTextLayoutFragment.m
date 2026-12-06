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
    NSParagraphStyle *style = range.length > 0
            ? [text attribute: NSParagraphStyleAttributeName atIndex: range.location effectiveRange: NULL]
            : nil;

    // Lines are measured from the text's left edge: the padding and the indents come first.
    CGFloat inner = MAX(0, width - 2 * padding);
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
            // One measure of the whole rest settles the common case of a line that fits.
            NSTextLineFragment *rest = [[[NSTextLineFragment alloc] initWithAttributedString: text
                                                                                       range: NSMakeRange(start, end - start)]
                    autorelease];
            if ([rest typographicBounds].size.width > available ||
                [string rangeOfCharacterFromSet: lineBreakCharacters()
                                        options: 0
                                          range: NSMakeRange(start, end - start)].location != NSNotFound)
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

- (void) drawAtPoint: (CGPoint) point inContext: (CGContextRef) context {
    for (NSTextLineFragment *line in _textLineFragments) {
        CGRect bounds = [line typographicBounds];
        [line drawAtPoint: CGPointMake(point.x + bounds.origin.x, point.y + bounds.origin.y) inContext: context];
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
