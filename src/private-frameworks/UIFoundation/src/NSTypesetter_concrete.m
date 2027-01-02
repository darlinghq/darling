/* Copyright (c) 2006-2007 Christopher J. W. Lloyd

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

// Original - Christopher Lloyd <cjwl@objc.net>
#import <UIFoundation/UIFoundationGraphicsContext.h>
#import "UIFoundation-ExtraIvars.h"
#import "NSTypesetter_concrete.h"
#import "NSGlyphSequence.h"
#import "NSLayoutManager-Private.h"
#import <AppKit/NSAttributedString.h>
#import <AppKit/NSColor.h>
#import <AppKit/NSImage.h>
#import <AppKit/NSLayoutManager.h>
#import <AppKit/NSParagraphStyle.h>
#import <Foundation/NSRaise.h>
#import "NSRangeArray.h"
#import <AppKit/NSTextAttachment.h>
#import <AppKit/NSTextBlock.h>
#import <AppKit/NSTextTableBlock.h>
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTextStorage.h>
#import <AppKit/NSTextTab.h>
#include <pthread.h>

#import "NSBidiHelper.h"

@interface NSLayoutManager (DarlingBidi)
- (NSPoint) _fragmentLocationForGlyphAtIndex: (NSUInteger) glyphIndex;
@end
#import "NSTextAttachment-Private.h"
#import "NSTextContainer-Private.h"
#import "UITextLineLimits.h"

@interface NSLayoutManager (private)
- (void) _rollbackLatestFragment;
@end

@interface NSTypesetter_concrete (forward)
- (void) _updateBidiLevelsForRange: (NSRange) range;
- (uint8_t) _bidiBaseLevelOfParagraph: (NSRange) paragraph;
- (CGFloat) _spaceWidthAtCharacterIndex: (NSUInteger) characterIndex;
- (CGFloat) _widthOfColumnAtCharacterIndex: (NSUInteger) characterIndex terminators: (NSCharacterSet *) terminators limit: (CGFloat) limit;
- (BOOL) _spaceBetweenFragment: (NSRange) left andFragment: (NSRange) right lineEnd: (NSUInteger) lineEnd;
@end

// Text with no font attribute uses the fallback font AppKit provides. Without
// AppKit loaded there is none, and its glyphs take no space.
static NSPoint _positionOfGlyphWithoutFont(NSFont *font, SEL selector,
                                           NSGlyph glyph, NSGlyph previous,
                                           BOOL *isNominal)
{
    if (isNominal != NULL)
        *isNominal = YES;
    return NSZeroPoint;
}

struct _UIFActiveTypesetter {
    NSTypesetter *target;
    NSTypesetter_concrete *engine;
    struct _UIFActiveTypesetter *prev;
};

static pthread_key_t activeTypesetterKey;
static pthread_once_t activeTypesetterOnce = PTHREAD_ONCE_INIT;

static void initActiveTypesetterKey(void) {
    pthread_key_create(&activeTypesetterKey, NULL);
}

static struct _UIFActiveTypesetter *getActiveTypesetterHead(void) {
    pthread_once(&activeTypesetterOnce, initActiveTypesetterKey);
    return (struct _UIFActiveTypesetter *)pthread_getspecific(activeTypesetterKey);
}

static void setActiveTypesetterHead(struct _UIFActiveTypesetter *head) {
    pthread_once(&activeTypesetterOnce, initActiveTypesetterKey);
    pthread_setspecific(activeTypesetterKey, head);
}

@implementation NSTypesetter_concrete

+ (NSTypesetter_concrete *) _activeEngineForTypesetter: (NSTypesetter *) target {
    struct _UIFActiveTypesetter *node;
    for (node = getActiveTypesetterHead(); node != NULL; node = node->prev) {
        if (node->target == target)
            return node->engine;
    }
    return nil;
}

static NSUInteger characterIndexForLayoutGlyph(NSLayoutManager *lm, NSUInteger glyphIndex) {
    if (lm != nil && glyphIndex < [lm numberOfGlyphs])
        return [lm characterIndexForGlyphAtIndex: glyphIndex];
    return glyphIndex;
}

static NSWritingDirection resolvedWritingDirection(NSParagraphStyle *ps, uint8_t paraBidiLevel) {
    NSWritingDirection dir = ps != nil ? [ps baseWritingDirection] : NSWritingDirectionNatural;
    if (dir == NSWritingDirectionRightToLeft)
        return NSWritingDirectionRightToLeft;
    if (dir == NSWritingDirectionNatural && (paraBidiLevel & 1))
        return NSWritingDirectionRightToLeft;
    return NSWritingDirectionLeftToRight;
}

+ (void) _computeLineFragmentRect: (NSRectPointer) lineFragmentRect
                         usedRect: (NSRectPointer) lineFragmentUsedRect
                    remainingRect: (NSRectPointer) remainingRect
                 forTextContainer: (NSTextContainer *) container
                     proposedRect: (NSRect) proposedRect
                          atIndex: (NSUInteger) characterIndex
                 writingDirection: (NSWritingDirection) writingDirection
                      lineSpacing: (CGFloat) lineSpacing
           paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
            paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    NSRect localRem = NSZeroRect;
    NSRectPointer remPtr = remainingRect != NULL ? remainingRect : &localRem;
    *remPtr = NSZeroRect;
    NSRect rect = container != nil
            ? [container lineFragmentRectForProposedRect: proposedRect
                                                 atIndex: characterIndex
                                        writingDirection: writingDirection
                                           remainingRect: remPtr]
            : NSZeroRect;
    if (lineFragmentUsedRect != NULL && !NSIsEmptyRect(rect)) {
        NSRect lf = rect;
        NSRect used = rect;
        lf.size.height += lineSpacing + paragraphSpacingBefore + paragraphSpacingAfter;
        used.origin.y += paragraphSpacingBefore;
        used.size.height += lineSpacing;
        if (lineFragmentRect != NULL)
            *lineFragmentRect = lf;
        *lineFragmentUsedRect = used;
    } else {
        if (lineFragmentRect != NULL)
            *lineFragmentRect = rect;
        if (lineFragmentUsedRect != NULL)
            *lineFragmentUsedRect = rect;
    }
}

- (NSUInteger) _activeGlyphIndex {
    return _nextGlyphLocation;
}

- (NSRange) _activeParagraphGlyphRange {
    return _paragraphGlyphRange;
}

- (NSRange) _activeParagraphSeparatorGlyphRange {
    return _paragraphSeparatorGlyphRange;
}

- (void) _computeLineFragmentRect: (NSRectPointer) lineFragmentRect
                         usedRect: (NSRectPointer) lineFragmentUsedRect
                    remainingRect: (NSRectPointer) remainingRect
          forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                     proposedRect: (NSRect) proposedRect
                      lineSpacing: (CGFloat) lineSpacing
           paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
            paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    NSTextContainer *container = _container != nil ? _container : [self currentTextContainer];
    NSUInteger charIndex = characterIndexForLayoutGlyph(UIF_EXTRA_NSTypesetter(self)->_layoutManager,
                                                        startingGlyphIndex);
    NSWritingDirection dir = resolvedWritingDirection(UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle,
                                                      _currentParagraphBidiLevel);
    [NSTypesetter_concrete _computeLineFragmentRect: lineFragmentRect
                                           usedRect: lineFragmentUsedRect
                                      remainingRect: remainingRect
                                   forTextContainer: container
                                       proposedRect: proposedRect
                                            atIndex: charIndex
                                   writingDirection: dir
                                        lineSpacing: lineSpacing
                             paragraphSpacingBefore: paragraphSpacingBefore
                              paragraphSpacingAfter: paragraphSpacingAfter];
}

- (void) getLineFragmentRect: (NSRectPointer) lineFragmentRect
                       usedRect: (NSRectPointer) lineFragmentUsedRect
                  remainingRect: (NSRectPointer) remainingRect
        forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                   proposedRect: (NSRect) proposedRect
                    lineSpacing: (CGFloat) lineSpacing
         paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
          paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    [self _computeLineFragmentRect: lineFragmentRect
                            usedRect: lineFragmentUsedRect
                       remainingRect: remainingRect
             forStartingGlyphAtIndex: startingGlyphIndex
                        proposedRect: proposedRect
                         lineSpacing: lineSpacing
              paragraphSpacingBefore: paragraphSpacingBefore
               paragraphSpacingAfter: paragraphSpacingAfter];
}

- init {
    [super init];
    _layoutNextFragment =
            [self methodForSelector: @selector(layoutNextFragment)];
    _glyphCacheRange = NSMakeRange(0, 0);
    _glyphCacheCapacity = 256;
    _glyphCache =
            NSZoneMalloc([self zone], sizeof(NSGlyph) * _glyphCacheCapacity);
    _characterCache =
            NSZoneMalloc([self zone], sizeof(unichar) * _glyphCacheCapacity);

    _glyphRangesInLine = [NSRangeArray new];
    _paragraphGlyphRange = NSMakeRange(NSNotFound, 0);
    _paragraphSeparatorGlyphRange = NSMakeRange(0, 0);
    return self;
}

- (void) dealloc {
    NSZoneFree([self zone], _glyphCache);
    NSZoneFree([self zone], _characterCache);
    NSZoneFree([self zone], _bidiLevels);
    [_container release];

    [_glyphRangesInLine release];
    [super dealloc];
}

static void loadGlyphAndCharacterCacheForLocation(NSTypesetter_concrete *self,
                                                  NSUInteger location)
{
    NSUInteger length = MIN(self->_glyphCacheCapacity,
                            NSMaxRange(self->_attributesGlyphRange) - location);

    self->_glyphCacheRange = NSMakeRange(location, length);

    [UIF_EXTRA_NSTypesetter(self)->_string getCharacters: self->_characterCache
                           range: self->_glyphCacheRange];
    [UIF_EXTRA_NSTypesetter(self)->_layoutManager getGlyphs: self->_glyphCache
                              range: self->_glyphCacheRange];
}

#define DEBUG_TYPESETTER 0

// The height that the paragraph style gives a line of this natural height. As observed on macOS 26 (black-box), the maximum wins
// over the minimum, and a multiple that is not positive counts as none.
- (CGFloat) _lineHeightForNaturalHeight: (CGFloat) height {
    NSParagraphStyle *style = UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle;
    if ([style lineHeightMultiple] > 0)
        height *= [style lineHeightMultiple];
    height = MAX(height, [style minimumLineHeight]);
    return [style maximumLineHeight] > 0 ? MIN(height, [style maximumLineHeight]) : height;
}

// How far the glyphs of a fragment are raised above the baseline of their line, and the room that they need above and below it.
// As observed on macOS 26 (black-box), the origin of an attachment is raised by its bounds too.
- (CGFloat) _raiseOfGlyphs: (NSRange) range above: (CGFloat *) above below: (CGFloat *) below {
    NSDictionary *attributes = [UIF_EXTRA_NSTypesetter(self)->_attributedString attributesAtIndex: range.location
                                                                                  effectiveRange: NULL];
    NSLayoutManager *layoutManager = UIF_EXTRA_NSTypesetter(self)->_layoutManager;
    NSTypesetter *target = _targetTypesetter != nil ? _targetTypesetter : self;
    CGFloat raise = [target _raiseForAttributes: attributes inLayoutManager: layoutManager];
    NSTextAttachment *attachment = [attributes objectForKey: NSAttachmentAttributeName];
    if ([UIF_EXTRA_NSTypesetter(self)->_string characterAtIndex: range.location] != NSAttachmentCharacter)
        attachment = nil;

    *above = *below = 0;
    if (attachment == nil || [layoutManager _attachmentLinesHaveFontRoom]) {
        NSDictionary *metrics = [layoutManager _lineMetricsAttributesAtIndex: range.location] ?: attributes;
        NSFont *font = [target substituteFontForFont: NSFontAttributeInDictionary(metrics)];
        *above = _fontAscender;
        CGFloat height = _fontDefaultLineHeight;
        if (font != _font) {
            *above = NSLineBaselineOffsetForFont(font);
            height = ceilf([layoutManager _lineHeightForFont: font]);
        }
        *below = height - *above;
    }
    if (attachment == nil) {
        *above += MAX(raise, 0);
        *below += MAX(-raise, 0);
        return raise;
    }

    id<NSTextAttachmentCell> cell = [attachment attachmentCell];
    CGRect bounds;
    if (!NSTextAttachmentLayoutBounds(attachment, cell, attributes, range.location, &bounds)) {
        bounds.origin = NSPointToCGPoint([cell cellBaselineOffset]);
        bounds.size = NSSizeToCGSize([cell cellSize]);
    }
    *above = MAX(*above, CGRectGetMaxY(bounds) + MAX(raise, 0));
    *below = MAX(*below, MAX(-raise, 0) - bounds.origin.y);
    return raise + bounds.origin.y;
}

// Whether a space is between two fragments that are next to each other on a line, left first. A space that ends a fragment
// is on its right when the text reads left to right, on its left when it reads right to left. The space that ends the line
// is not between words, wherever the reordering put it.
- (BOOL) _spaceBetweenFragment: (NSRange) left andFragment: (NSRange) right lineEnd: (NSUInteger) lineEnd {
    NSString *string = UIF_EXTRA_NSTypesetter(self)->_string;
    BOOL leftIsRightToLeft = _bidiLevels != NULL && (_bidiLevels[left.location] & 1);
    BOOL rightIsRightToLeft = _bidiLevels != NULL && (_bidiLevels[right.location] & 1);
    return (!leftIsRightToLeft && NSMaxRange(left) != lineEnd && [string characterAtIndex: NSMaxRange(left) - 1] == ' ') ||
           (rightIsRightToLeft && NSMaxRange(right) != lineEnd && [string characterAtIndex: NSMaxRange(right) - 1] == ' ');
}

- (void) _addHeightOfGlyphs: (NSRange) range {
    // The newline after other glyphs adds nothing, whatever its font.
    if ((_maxAscender != 0 || _maxDescender != 0) && range.length == 1 &&
        [[NSCharacterSet newlineCharacterSet]
                characterIsMember: [UIF_EXTRA_NSTypesetter(self)->_string characterAtIndex: range.location]])
        return;
    CGFloat above, below;
    [self _raiseOfGlyphs: range above: &above below: &below];
    _maxAscender = MAX(_maxAscender, above);
    _maxDescender = MAX(_maxDescender, below);
}

// The part of a line, already without its padding, that the indents of the paragraph leave for text. As observed on macOS 26
// (black-box), indents are measured from the end of the padding, on the leading side of the paragraph, a head indent that is
// not positive counts as none, and where the indents leave no room the line starts at the tail indent with one character.
- (NSRect) _rectByIndentingRect: (NSRect) rect firstLine: (BOOL) firstLine {
    NSParagraphStyle *style = UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle;
    CGFloat head = MAX(firstLine ? [style firstLineHeadIndent] : [style headIndent], 0), tail = [style tailIndent];
    if (head == 0 && tail == 0)
        return rect;
    CGFloat end = tail > 0 ? MIN(tail, rect.size.width) : MAX(rect.size.width + tail, 0);
    CGFloat start = MIN(head, end);
    // A container does not return a line without a width.
    CGFloat width = MAX(end - start, 0.01);
    // Like the alignment, the direction moves nothing in a container without a width.
    if (_containerSize.width > 0 && resolvedWritingDirection(style, _currentParagraphBidiLevel) == NSWritingDirectionRightToLeft)
        start = rect.size.width - start - width;
    return NSMakeRect(rect.origin.x + start, rect.origin.y, width, rect.size.height);
}

// Then an empty line follows, whether or not the last character also ends a paragraph.
- (BOOL) _textEndsWithLineBreak {
    NSString *string = UIF_EXTRA_NSTypesetter(self)->_string;
    NSUInteger length = [string length];
    return length > 0 && [[NSCharacterSet newlineCharacterSet] characterIsMember: [string characterAtIndex: length - 1]];
}

// Whether the character is in the terminator of its paragraph, as NSString delimits paragraphs. A line separator ends
// its line only, so the spacing after a paragraph does not follow it.
static BOOL endsParagraph(NSString *string, NSUInteger characterIndex) {
    NSUInteger contentsEnd;
    [string getParagraphStart: NULL end: NULL contentsEnd: &contentsEnd forRange: NSMakeRange(characterIndex, 0)];
    return characterIndex >= contentsEnd;
}

// The container proposes a clipped rect. Decide whether the whole line fits once its largest glyph and spacing are known.
static NSRect rectWithUnclippedHeight(NSRect rect, CGFloat height, CGFloat containerHeight) {
    if (!NSIsEmptyRect(rect) && containerHeight > 0 && NSMaxY(rect) >= containerHeight)
        rect.size.height = MAX(rect.size.height, height);
    return rect;
}

// The text blocks that lay the lines of a paragraph out, or nil. Known gap, not macOS behaviour: the cells of a table are
// not laid out next to each other; they follow each other as paragraphs of the full width, and so do blocks in them.
static NSArray *layoutBlocks(NSParagraphStyle *style) {
    NSArray *blocks = [style textBlocks];
    for (NSTextBlock *block in blocks)
        if ([block isKindOfClass: [NSTextTableBlock class]])
            return nil;
    return [blocks count] > 0 ? blocks : nil;
}

- (NSArray *) _blocksAtGlyph: (NSUInteger) glyphIndex {
    NSLayoutManager *manager = UIF_EXTRA_NSTypesetter(self)->_layoutManager;
    NSUInteger index = characterIndexForLayoutGlyph(manager, glyphIndex);
    NSTextStorage *text = [manager textStorage];
    if (index >= [text length])
        return nil;
    return layoutBlocks([text attribute: NSParagraphStyleAttributeName atIndex: index effectiveRange: NULL]);
}

// The part of the container that blocks can take: the padding of the lines is outside of it.
- (NSRect) _rectForTextBlocks {
    CGFloat padding = [_container lineFragmentPadding];
    return NSMakeRect(padding, 0, MAX(_containerSize.width - 2 * padding, 0), _containerSize.height);
}

- (NSRect) _proposedRect: (NSRect) proposed forBlocksAtGlyph: (NSUInteger) glyphIndex {
    NSArray *blocks = layoutBlocks(UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle);
    if (blocks == nil)
        return proposed;
    NSRect available = [self _rectForTextBlocks];
    NSPoint point = proposed.origin;
    NSArray *previous = (!_firstLineInContainer && glyphIndex > 0) ? [self _blocksAtGlyph: glyphIndex - 1] : nil;
    for (NSTextBlock *block in blocks) {
        NSRect layout = [block rectForLayoutAtPoint: point inRect: available textContainer: _container
                                     characterRange: _paragraphGlyphRange];
        // A line after the first one of the block is right below the one before it.
        if (previous != nil && [previous indexOfObjectIdenticalTo: block] != NSNotFound)
            layout.origin.y = point.y;
        available = layout;
        point = available.origin;
    }
    CGFloat padding = [_container lineFragmentPadding];
    return NSMakeRect(NSMinX(available) - padding, NSMinY(available), NSWidth(available) + 2 * padding, NSHeight(proposed));
}

// Adds the line to the blocks it is in. Returns where the next line starts: below the blocks that end with this one.
- (CGFloat) _recordTextBlocksForLine: (NSRange) line {
    NSArray *blocks = layoutBlocks(UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle);
    if (blocks == nil)
        return NSMinY(_scanRect);
    NSLayoutManager *manager = UIF_EXTRA_NSTypesetter(self)->_layoutManager;
    NSRect fragment = [manager lineFragmentRectForGlyphAtIndex: line.location effectiveRange: NULL];
    // What each block was given to lay out in, from the outermost one.
    NSUInteger count = [blocks count];
    NSRect rects[count], layouts[count];
    NSRect available = [self _rectForTextBlocks];
    NSPoint point = NSMakePoint(0, NSMinY(fragment));
    for (NSUInteger i = 0; i < count; i++) {
        rects[i] = available;
        layouts[i] = [[blocks objectAtIndex: i] rectForLayoutAtPoint: point inRect: available textContainer: _container
                                                      characterRange: _paragraphGlyphRange];
        layouts[i].size.height += NSMinY(layouts[i]) - NSMinY(fragment);
        layouts[i].origin.y = NSMinY(fragment);
        available = layouts[i];
        point = available.origin;
    }
    NSArray *next = [self _blocksAtGlyph: NSMaxRange(line)];
    CGFloat bottom = NSMinY(_scanRect);
    NSRect content = NSMakeRect(NSMinX(available), NSMinY(fragment), NSWidth(available), NSHeight(fragment));
    // All of the lines of the block up to this one.
    if (line.location > 0) {
        NSRect before = [manager layoutRectForTextBlock: [blocks lastObject] atIndex: line.location - 1 effectiveRange: NULL];
        if (!NSIsEmptyRect(before) && NSMinY(before) < NSMinY(content)) {
            content.size.height = NSMaxY(content) - NSMinY(before);
            content.origin.y = NSMinY(before);
        }
    }
    for (NSUInteger i = count; i > 0; i--) {
        NSTextBlock *block = [blocks objectAtIndex: i - 1];
        NSRect bounds = [block boundsRectForContentRect: content inRect: rects[i - 1] textContainer: _container
                                         characterRange: line];
        // QUIRK: a block with another one in it is only as tall as that one: its own margin, border and padding above and
        // below move the text, but are not in the rectangle. Not documented. Evidence: black-box observation on macOS
        // 10.14.4 and 27.3 (tier 2). Test: cocotron's tests/appkit-text-system-apis.m
        if (i < count) {
            bounds.origin.y = NSMinY(content);
            bounds.size.height = NSHeight(content);
        }
        [manager _addLine: line toTextBlock: block depth: i - 1 bounds: bounds layout: layouts[i - 1]
            inTextContainer: _container];
        bounds = [manager boundsRectForTextBlock: block atIndex: line.location effectiveRange: NULL];
        if (next == nil || [next indexOfObjectIdenticalTo: block] == NSNotFound)
            bottom = MAX(bottom, NSMaxY(bounds));
        content = bounds;
    }
    return bottom;
}

- (void) _scanLineFragmentForProposedRect: (NSRect) proposedRect
                              remainingRect: (NSRectPointer) remainingRect
{
    NSTypesetter *target = _targetTypesetter != nil ? _targetTypesetter : self;

#if DEBUG_TYPESETTER
    NSLog(@"_scanLineFragmentForProposedRect: %@ remainingRect: %p",
          NSStringFromRect(proposedRect), remainingRect);

#define DEBUG_GETLINEFRAGMENTRECT 0
#endif

    _scanRect = proposedRect;

    CGFloat fragmentHeight = [self _lineHeightForNaturalHeight: _fontDefaultLineHeight];
    CGFloat wantedHeight = MAX(proposedRect.size.height, fragmentHeight);
    _scanRect.size.height = wantedHeight;

    // 1. Query the line fragment rect for a fresh line through the active typesetter
    //    (Pass 1: usedRect == NULL, matching macOS NSTypesetter/NSATSTypesetter).
    if ([_glyphRangesInLine count] == 0) {
        _lineProposedRect = [self _proposedRect: NSMakeRect(proposedRect.origin.x, proposedRect.origin.y,
                                                          proposedRect.size.width, wantedHeight)
                               forBlocksAtGlyph: _nextGlyphLocation];
        [target getLineFragmentRect: &_scanRect
                           usedRect: NULL
                      remainingRect: remainingRect
            forStartingGlyphAtIndex: _nextGlyphLocation
                       proposedRect: _lineProposedRect
                        lineSpacing: 0.0
             paragraphSpacingBefore: 0.0
              paragraphSpacingAfter: 0.0];
        if (_scanRect.size.height > wantedHeight)
            _scanRect.size.height = wantedHeight;
        if (_scanRect.size.height <= 0 || _scanRect.size.width <= 0)
            _scanRect = NSZeroRect;
        _scanRect = rectWithUnclippedHeight(_scanRect, wantedHeight, _containerSize.height);
        _lineInitialRect = _scanRect;
    } else {
        NSUInteger charIndex = characterIndexForLayoutGlyph(UIF_EXTRA_NSTypesetter(self)->_layoutManager,
                                                            _nextGlyphLocation);
        NSWritingDirection dir = resolvedWritingDirection(UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle,
                                                          _currentParagraphBidiLevel);
        _scanRect = [_container lineFragmentRectForProposedRect: _scanRect
                                                        atIndex: charIndex
                                               writingDirection: dir
                                                  remainingRect: remainingRect];
        _scanRect = rectWithUnclippedHeight(_scanRect, wantedHeight, _containerSize.height);
        if (_scanRect.origin.y > proposedRect.origin.y || _scanRect.size.height <= 0) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"don't move the rects down");
#endif
            _scanRect = NSZeroRect;
        }
    }
    if (NSEqualRects(_scanRect, NSZeroRect) == NO) {
#if DEBUG_GETLINEFRAGMENTRECT
        NSLog(@"applying padding: %f", _container.lineFragmentPadding);
#endif
        // Pad the first fragment of a line on both sides; later fragments
        // of the line are already bounded by _fullLineRect.
        if ([_glyphRangesInLine count] == 0) {
            _scanRect.origin.x += _container.lineFragmentPadding;
            _scanRect.size.width -= 2 * _container.lineFragmentPadding;
            if (_scanRect.size.width > 0)
                _scanRect = [self _rectByIndentingRect: _scanRect
                                             firstLine: _nextGlyphLocation == _paragraphGlyphRange.location];
            _fullLineRect = _scanRect;
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"_fullLineRect.size.width: %f", _fullLineRect.size.width);
#endif
        }

        // If adding the padding caused us to use up all the available width
        // then we're done.
        if (_scanRect.size.width <= 0.) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"which made _scanRect width too small");
#endif
            _scanRect = NSZeroRect;
        }
    }
    if (NSEqualRects(_scanRect, NSZeroRect)) {
        if ([_glyphRangesInLine count] == 0) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"no more room for another line - bailing");
#endif
            // No more room for another line
            return;
        } else {
            // No more room on that line - we will try next one - just reset the
            // scanRect location to the end of the line so the advanceScanRect
            // logic will continue from the right place
            _scanRect.origin.x = NSMaxX(_fullLineRect);
            _scanRect.origin.y = NSMinY(proposedRect);
            _scanRect.size.width = 0;
            _scanRect.size.height =
                    MAX(proposedRect.size.height, fragmentHeight);
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"No more room on that line - we will try next one. "
                  @"_scanRect now: %@",
                  NSStringFromRect(_scanRect));
#endif
        }
    }

    NSUInteger glyphIndex = 0;
    NSRange fragmentRange = NSMakeRange(_nextGlyphLocation, 0);
    CGFloat fragmentWidth = 0;

    NSRange wordWrapRange = NSMakeRange(_nextGlyphLocation, 0);
    CGFloat wordWrapWidth = 0;
    NSGlyph wordWrapPreviousGlyph = NSNullGlyph;
    NSRect fragmentRect = NSZeroRect;
    BOOL isNominal = YES, advanceScanRect = NO, endOfString = NO,
         endOfLine = NO;

    // 2. So we have our rect - now find out how many glyphs can fit - use the
    // fragmentRange and fragmentWidth to keep track

    for (; (glyphIndex = NSMaxRange(fragmentRange)) <
           NSMaxRange(_attributesGlyphRange);) {

#if DEBUG_GETLINEFRAGMENTRECT
        NSLog(@"Examining glyph index: %u", glyphIndex);
#endif

        NSGlyph glyph = NSNullGlyph;
        unichar character = 0;
        CGFloat glyphAdvance = 0, glyphMaxWidth = 0;
        BOOL fragmentExit = NO;

        _paragraphBreak = NO;
        fragmentRange.length++;
        _lineRange.length++;

#if DEBUG_GETLINEFRAGMENTRECT
        NSLog(@"   fragmentRange: %@", NSStringFromRange(fragmentRange));
        NSLog(@"   _lineRange: %@", NSStringFromRange(_lineRange));
#endif

        if (!NSLocationInRange(glyphIndex, _glyphCacheRange)) {

#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"loading glyph and character cache");
#endif

            loadGlyphAndCharacterCacheForLocation(self, glyphIndex);
        }

        glyph = _glyphCache[glyphIndex - _glyphCacheRange.location];
        character = _characterCache[glyphIndex - _glyphCacheRange.location];
        // TODO: there must be other chars to check for word wrapping
        if (character == ' ') {

#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"found a space char");
#endif

            // We can word wrap from here if needed
            wordWrapRange = fragmentRange;
            wordWrapWidth = fragmentWidth;
            wordWrapPreviousGlyph = _previousGlyph;
            // Keep the info so we can rollback to that point even if we switch
            // to another fragment
            _wordWrapWidth = wordWrapWidth;
            _wordWrapRange = wordWrapRange;
            _wordWrapPreviousGlyph = wordWrapPreviousGlyph;
            _wordWrapScanRect = _scanRect;
        }

        _UIFGlyphSequence *sequence =
                [UIF_EXTRA_NSTypesetter(self)->_layoutManager _glyphSequenceAtCharacterIndex: glyphIndex];
        if (sequence != nil) {
            // The first character takes the room of the sequence, the others none.
            glyphAdvance = glyphIndex == sequence->_range.location
                    ? _UIFKernedAdvance(_kerning, sequence->_width) : 0;
            glyphMaxWidth = 0;
            _previousGlyph = NSNullGlyph;
        } else if (character == NSAttachmentCharacter) {

#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"found an attachment char");
#endif

            NSTextAttachment *attachment =
                    [_attributes objectForKey: NSAttachmentAttributeName];
            id<NSTextAttachmentCell> cell = [attachment attachmentCell];
            NSSize size;
            CGRect bounds;
            if (NSTextAttachmentLayoutBounds(attachment, cell, _attributes, glyphIndex, &bounds)) {
                size = NSMakeSize(bounds.size.width, bounds.size.height);
            } else {
                size = [cell cellSize];
            }

            [self setAttachmentSize: size forGlyphRange: NSMakeRange(glyphIndex, 1)];
            /* An attachment has no glyph, so it must reserve its own width, after
             * the advance of the glyph before it. The wrapping tests add both
             * widths, so the maximum width must not count it again. */
            glyphAdvance = _positionOfGlyph(_font, @selector(positionOfGlyph:precededByGlyph:isNominal:),
                                            NSNullGlyph, _previousGlyph, &isNominal)
                                   .x + size.width;
            glyphMaxWidth = 0;
            _previousGlyph = NSNullGlyph;
        } else {
            if (glyph == NSControlGlyph) {
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"found a control glyph");
#endif
                fragmentWidth += _positionOfGlyph(_font, @selector(positionOfGlyph:precededByGlyph:isNominal:),
                                                  NSNullGlyph, _previousGlyph, &isNominal)
                                         .x;
                _previousGlyph = NSNullGlyph;

                switch ([target actionForControlCharacterAtIndex: glyphIndex]) {

                case NSTypesetterZeroAdvancementAction:
#if DEBUG_GETLINEFRAGMENTRECT
                    NSLog(@"action: NSTypesetterZeroAdvancementAction");
#endif
                    // do nothing
                    break;

                case NSTypesetterWhitespaceAction:
#if DEBUG_GETLINEFRAGMENTRECT
                    NSLog(@"action: NSTypesetterWhitespaceAction");
#endif
                    fragmentWidth += _whitespaceAdvancement;
                    break;

                case NSTypesetterHorizontalTabAction: {
#if DEBUG_GETLINEFRAGMENTRECT
                    NSLog(@"action: NSTypesetterHorizontalTabAction");
#endif
                    // Tab stops are measured from where text without an indent starts, after the line fragment padding
                    // (black-box observation on macOS 26; test: uifoundation_hit_test_tabs).
                    CGFloat margin = _container.lineFragmentPadding;
                    CGFloat x = _scanRect.origin.x + fragmentWidth - margin;
                    NSTextTab *tab =
                            [target textTabForGlyphLocation: x
                                           writingDirection:
                                                   [UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle
                                                           baseWritingDirection]
                                                maxLocation: NSMaxX(_scanRect) - margin];
                    CGFloat nextx;

                    if (tab != nil) {
                        // The text up to the next tab ends at a right tab stop, and has its middle at a center one. With
                        // column terminators (a decimal tab stop) what is before the first of them ends there. Text
                        // without the room for that follows the tab directly.
                        NSTextAlignment alignment = [tab alignment];
                        NSCharacterSet *terminators = [[tab options] objectForKey: NSTabColumnTerminatorsAttributeName];
                        nextx = [tab location];
                        if (alignment == NSRightTextAlignment || alignment == NSCenterTextAlignment ||
                            (alignment == NSNaturalTextAlignment && terminators != nil)) {
                            CGFloat share = alignment == NSCenterTextAlignment ? 0.5 : 1;
                            CGFloat width = [self _widthOfColumnAtCharacterIndex: glyphIndex + 1
                                    terminators: terminators
                                          limit: (nextx - x) / share];
                            nextx = MAX(x, nextx - width * share);
                        }
                    } else {
                        CGFloat interval =
                                [UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle defaultTabInterval];

                        if (interval > 0)
                            nextx = (((NSInteger)(x / interval)) + 1) *
                                    interval;
                        else
                            nextx = x;
                    }

                    fragmentWidth += nextx - x;
                } break;

                case NSTypesetterParagraphBreakAction:
#if DEBUG_GETLINEFRAGMENTRECT
                    NSLog(@"action: NSTypesetterParagraphBreakAction");
#endif
                    _paragraphBreak = YES;
                    advanceScanRect = YES;
                    break;
                case NSTypesetterLineBreakAction:
#if DEBUG_GETLINEFRAGMENTRECT
                    NSLog(@"action: NSTypesetterLineBreakAction");
#endif
                    advanceScanRect = YES;
                    break;
                case NSTypesetterContainerBreakAction:
#if DEBUG_GETLINEFRAGMENTRECT
                    NSLog(@"action: NSTypesetterContainerBreakAction");
#endif
                    advanceScanRect = YES;
                    break;
                }

                break;
            }

            glyphAdvance = _UIFKernedAdvance(
                    _kerning, _positionOfGlyph(_font, @selector(positionOfGlyph:precededByGlyph:isNominal:), glyph,
                                               _kerning.pairs ? _previousGlyph : NSNullGlyph, &isNominal)
                                      .x);
            if (!isNominal && fragmentRange.length > 1) {
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"found special kerning pair");
#endif
                _lineRange.length--;
                fragmentRange.length--;
                fragmentWidth += glyphAdvance;
                _previousGlyph = NSNullGlyph;
                fragmentExit = YES;
                break;
            }
            // Get the width of the glyph
            glyphMaxWidth = _positionOfGlyph(_font, @selector(positionOfGlyph:precededByGlyph:isNominal:),
                                             NSNullGlyph, glyph, &isNominal)
                                    .x;
        }

        switch (_lineBreakMode) {

        case NSLineBreakByWordWrapping:
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"_lineBreakMode: NSLineBreakByWordWrapping");
#endif
            // The spaces that end a wrapped line hang past it, as many as there are
            // (black-box observation on macOS 26.7.3; test: uifoundation_text_container_line_limits).
            if (_lineRange.length > 1 && character != ' ') {
                if (fragmentWidth + glyphAdvance + glyphMaxWidth >
                    _scanRect.size.width) {
#if DEBUG_GETLINEFRAGMENTRECT
                    NSLog(@"cumulative width is too large: %f > %f",
                          fragmentWidth + glyphAdvance + glyphMaxWidth,
                          _scanRect.size.width);
#endif
                    if (wordWrapWidth > 0) {
                        // Break the line at previously found wrap location, which is after the space
                        _lineRange.length =
                                NSMaxRange(wordWrapRange) - _lineRange.location;
                        fragmentRange = wordWrapRange;
                        fragmentWidth = wordWrapWidth + [self _spaceWidthAtCharacterIndex: NSMaxRange(wordWrapRange) - 1];
                        _previousGlyph = wordWrapPreviousGlyph;
                        wordWrapWidth = _wordWrapWidth = 0;
                    } else {
                        if ([_glyphRangesInLine count] != 0) {
                            // We need to rollback all of the previous fragments
                            // until one ending with a white space
                            //		 because words can span on several
                            // fragment because of some attribute changes
                            if (_wordWrapWidth > 0) {
                                _lineRange.length = NSMaxRange(_wordWrapRange) -
                                                    _lineRange.location;
                                // Rollback all fragments up to the previous
                                // wrapable one
                                do {
                                    NSRange range = [_glyphRangesInLine
                                            rangeAtIndex: [_glyphRangesInLine
                                                                  count] -
                                                          1];
                                    [UIF_EXTRA_NSTypesetter(self)->_layoutManager _rollbackLatestFragment];
                                    [_glyphRangesInLine
                                            removeRangeAtIndex:
                                                    [_glyphRangesInLine count] -
                                                    1];
                                    if (_wordWrapRange.location ==
                                        range.location) {
                                        break;
                                    }
                                } while ([_glyphRangesInLine count]);
                                _maxAscender = _maxDescender = 0;
                                for (NSInteger i = 0; i < [_glyphRangesInLine count]; i++)
                                    [self _addHeightOfGlyphs: [_glyphRangesInLine rangeAtIndex: i]];
                                _scanRect = _wordWrapScanRect;
                                fragmentRange = _wordWrapRange;
                                fragmentWidth = _wordWrapWidth +
                                                [self _spaceWidthAtCharacterIndex: NSMaxRange(_wordWrapRange) - 1];
                                _previousGlyph = _wordWrapPreviousGlyph;
                                wordWrapWidth = _wordWrapWidth = 0;
                            } else {
                                // We'll put the whole fragment on next line
                                // No more room on that line - we will try next
                                // one - just reset the scanRect location to the
                                // end of the line so the advanceScanRect logic
                                // will continue from the right place
                                _scanRect.origin.x = NSMaxX(_fullLineRect);
                                _scanRect.origin.y = NSMinY(proposedRect);
                                _scanRect.size.width = 0;
                                _scanRect.size.height =
                                        MAX(proposedRect.size.height,
                                            fragmentHeight);
                                _lineRange.length -= fragmentRange.length;
                                fragmentRange.length = 0;
                                fragmentWidth = 0;
                            }
                        } else {
                            // No wrapping location candidate - we'll just break
                            // the line at current glyph
                            _lineRange.length--;
                            fragmentRange.length--;
                        }
                    }
                    fragmentExit = YES;
                    advanceScanRect = YES;
                }
            }
            break;

        case NSLineBreakByCharWrapping:
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"_lineBreakMode: NSLineBreakByCharWrapping");
#endif
            if (_lineRange.length > 1) {
                if (fragmentWidth + glyphAdvance + glyphMaxWidth >
                    _scanRect.size.width) {
                    // Break the line at current glyph
                    _lineRange.length--;
                    fragmentRange.length--;
                    fragmentExit = YES;
                    advanceScanRect = YES;
                }
            }
            break;

        case NSLineBreakByClipping:
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"_lineBreakMode: NSLineBreakByClipping");
#endif
            // Nothing special to do
            break;

        case NSLineBreakByTruncatingHead:
        case NSLineBreakByTruncatingTail:
        case NSLineBreakByTruncatingMiddle:
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"_lineBreakMode: %d", _lineBreakMode);
#endif
            // TODO: implement these styles
            break;
        default:
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"_lineBreakMode: %d", _lineBreakMode);
#endif
            break;
        }

        if (fragmentExit == NO && _alignment == NSJustifiedTextAlignment) {
            if (character == ' ') {
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"making a new fragment after a space because of "
                      @"justified alignment");
#endif
                // Make a new fragment after a ' ' so we can insert some white
                // spaces to justify the line
                _previousGlyph = glyph;
                fragmentWidth += glyphAdvance;
                break;
            }
        }
        if (fragmentExit) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"exiting fragment");
#endif
            // The width is that of the glyphs that stay.
            _previousGlyph = NSNullGlyph;
            break;
        }
        _previousGlyph = glyph;
        fragmentWidth += glyphAdvance;
    }

#if DEBUG_GETLINEFRAGMENTRECT
    NSLog(@"---- looking at the fragment -----");
    NSLog(@"     fragmentRange: %@", NSStringFromRange(fragmentRange));
    NSLog(@"     fragmentWidth: %f", fragmentWidth);
    NSLog(@"     _lineRange: %@", NSStringFromRange(_lineRange));
#endif

    if (fragmentRange.length > 0) {
#if DEBUG_GETLINEFRAGMENTRECT
        NSLog(@"have a fragment...");
#endif
        _nextGlyphLocation = NSMaxRange(fragmentRange);

        if (_nextGlyphLocation >= _numberOfGlyphs) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"and at the end of the string...");
#endif
            endOfString = YES;
        } else {
            NSString *string = UIF_EXTRA_NSTypesetter(self)->_string;
            NSUInteger last = _nextGlyphLocation - 1;
            unichar character = [string characterAtIndex: last];
            BOOL beforeLineFeed = character == 0x0d && [string characterAtIndex: last + 1] == 0x0a;
            if (!beforeLineFeed && [[NSCharacterSet newlineCharacterSet] characterIsMember: character]) {
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"and at the end of the line...");
#endif
                endOfLine = YES;
            }
        }

        if (!advanceScanRect) {
            CGFloat glyphAdvance = _positionOfGlyph(_font, @selector(positionOfGlyph:precededByGlyph:isNominal:),
                                                    NSNullGlyph, _previousGlyph, &isNominal)
                                           .x;

            fragmentWidth += glyphAdvance;

#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"   added on glyphAdvance: %f", glyphAdvance);
            NSLog(@"   fragmentWidth now: %f", fragmentWidth);
#endif

            // This should be done only when switching font or something?
            if (glyphIndex == NSMaxRange(_attributesGlyphRange)) {
                _previousGlyph = NSNullGlyph;
            } else {
                // Break because of full justification
            }
        }
        [self _addHeightOfGlyphs: fragmentRange];
        // A line of nothing but an attachment without a size still is a line.
        CGFloat naturalHeight = _maxAscender + _maxDescender;
        CGFloat height = _lineHeight = [self _lineHeightForNaturalHeight: naturalHeight > 0 ? naturalHeight : _fontDefaultLineHeight];
        if (_scanRect.size.height != height) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"_scanRect height changed");
#endif
            // Check we still fit if something changed our height
            NSUInteger lineGlyph = [_glyphRangesInLine count] > 0
                    ? [_glyphRangesInLine rangeAtIndex: 0].location
                    : fragmentRange.location;
            NSUInteger charIndex = characterIndexForLayoutGlyph(UIF_EXTRA_NSTypesetter(self)->_layoutManager, lineGlyph);
            NSWritingDirection dir = resolvedWritingDirection(UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle,
                                                              _currentParagraphBidiLevel);
            _scanRect.size.height = height;
            _scanRect = [_container lineFragmentRectForProposedRect: _scanRect
                                                            atIndex: charIndex
                                                   writingDirection: dir
                                                      remainingRect: remainingRect];
            _scanRect = rectWithUnclippedHeight(_scanRect, height, _containerSize.height);
        }
        if (!NSEqualRects(_scanRect, NSZeroRect)) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"setting the fragment");
#endif
            [_glyphRangesInLine addRange: fragmentRange];
            [UIF_EXTRA_NSTypesetter(self)->_layoutManager setTextContainer: _container
                               forGlyphRange: fragmentRange];
            fragmentRect = _scanRect;
            fragmentRect.size.width = fragmentWidth;
            [UIF_EXTRA_NSTypesetter(self)->_layoutManager setLineFragmentRect: _scanRect
                                  forGlyphRange: fragmentRange
                                       usedRect: fragmentRect];
            [UIF_EXTRA_NSTypesetter(self)->_layoutManager setLocation: NSZeroPoint
                    forStartOfGlyphRange: fragmentRange];
        } else {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"no more room for text - bailing");
#endif
            // Can't fit any more text
            return;
        }
    } else if ([_glyphRangesInLine count] > 0) {
        // The whole fragment goes to the next line: this one stays as high as it was.
        _scanRect.size.height = proposedRect.size.height;
    }

    CGFloat finalY = _scanRect.origin.y;
    CGFloat totalH = _scanRect.size.height;
    if (advanceScanRect || endOfString) {
#if DEBUG_GETLINEFRAGMENTRECT
        NSLog(@"done with a line");
#endif
        // We're done with a line - compute paragraph/line spacing and Pass 2 rect, then adjust fragments.
        NSInteger i, count = [_glyphRangesInLine count];
        CGFloat alignmentDelta = 0;
        CGFloat baseH = _scanRect.size.height;
        CGFloat psb = 0.0, ls = 0.0, psa = 0.0;
        NSRect baseLineRect = _lineInitialRect;
        baseLineRect.size.height = baseH;
        NSRect finalRect = baseLineRect;

        if (count > 0) {
            NSRange firstFrag = [_glyphRangesInLine rangeAtIndex: 0];
            NSRange lastFrag = [_glyphRangesInLine rangeAtIndex: count - 1];
            NSUInteger lineStartGlyph = firstFrag.location;
            NSUInteger lineLastGlyph = NSMaxRange(lastFrag) > 0 ? NSMaxRange(lastFrag) - 1 : 0;

            if (lineStartGlyph == _paragraphGlyphRange.location) {
                psb = [target paragraphSpacingBeforeGlyphAtIndex: lineStartGlyph
                                  withProposedLineFragmentRect: baseLineRect];
            }
            if (!endOfString || [self _textEndsWithLineBreak]) {
                ls = [target lineSpacingAfterGlyphAtIndex: lineLastGlyph
                             withProposedLineFragmentRect: baseLineRect];
            }
            if (_paragraphBreak && endsParagraph(UIF_EXTRA_NSTypesetter(self)->_string,
                        characterIndexForLayoutGlyph(UIF_EXTRA_NSTypesetter(self)->_layoutManager, lineLastGlyph))) {
                psa = [target paragraphSpacingAfterGlyphAtIndex: lineLastGlyph
                                   withProposedLineFragmentRect: baseLineRect];
            }

            NSRect pass2Proposed = NSMakeRect(_lineProposedRect.origin.x, _lineProposedRect.origin.y,
                                              _lineProposedRect.size.width, baseH);
            NSRect finalUsedRect = baseLineRect;
            NSRect localPass2Rem = NSZeroRect;
            [target getLineFragmentRect: &finalRect
                               usedRect: &finalUsedRect
                          remainingRect: remainingRect != NULL ? remainingRect : &localPass2Rem
                forStartingGlyphAtIndex: lineStartGlyph
                           proposedRect: pass2Proposed
                            lineSpacing: ls
                 paragraphSpacingBefore: psb
                  paragraphSpacingAfter: psa];
        }

        finalY = finalRect.origin.y;
        CGFloat usedY = finalY + psb;
        _lineBaseline = usedY + _lineHeight - _maxDescender;
        totalH = baseH + ls + psb + psa;
        if (NSIsEmptyRect(finalRect)) {
            _scanRect = NSZeroRect;
            return;
        }
        // QUIRK: the last line of a container fits without its line spacing, which it then does not have. A first line
        // that only lacks room for its spacing ends with the container. A string that is drawn also leaves out the
        // paragraph spacing after its last line.
        // Evidence: black-box observation on macOS 26.7.3 (tier 2).
        // Tests: uifoundation_text_container_line_limits, appkit_draw_trailing_spacing.
        CGFloat usedCut = 0;
        CGFloat height = _containerSize.height;
        CGFloat after = [UIF_EXTRA_NSTypesetter(self)->_layoutManager _paragraphSpacingAfterLastLineFits] ? 0 : psa;
        if (height > 0 && finalY + totalH > height) {
            CGFloat needed = totalH - ls - (psa - after);
            if (_firstLineInContainer) {
                if (after == psa && finalY + totalH - ls - psa <= height) {
                    totalH = height - finalY;
                    usedCut = totalH - psb - psa - (baseH + ls);
                }
            } else if (UIFLineFits(NO, finalY + needed, height)) {
                totalH = needed;
                usedCut = -ls;
                if (after == 0)
                    psa = 0;
            } else {
                _scanRect = NSZeroRect;
                return;
            }
        }
        CGFloat usedH = baseH + ls + usedCut;
        CGFloat dx = finalRect.origin.x - _lineInitialRect.origin.x;

        // First, we need to reorder the fragments according to the bidi algo. A line that is left to right from end
        // to end stays as it was laid out.
        BOOL ordered = NO;
        for (NSInteger i = 0; _bidiLevels && i < count; ++i) {
            ordered = ordered || _bidiLevels[[_glyphRangesInLine rangeAtIndex: i].location] != 0;
        }
        BOOL spacesHangLeft = NO;
        if (ordered) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"reordering fragments for bidi");
#endif
            uint8_t levels[count];
            NSUInteger indexes[count];
            // The levels now that the line is known: its final whitespace takes the paragraph's level.
            NSUInteger lineStart = [_glyphRangesInLine rangeAtIndex: 0].location;
            NSRange line = NSMakeRange(lineStart,
                    NSMaxRange([_glyphRangesInLine rangeAtIndex: count - 1]) - lineStart);
            unichar *text = malloc(line.length * sizeof(unichar));
            uint8_t *resolved = malloc(line.length);
            [UIF_EXTRA_NSTypesetter(self)->_string getCharacters: text range: line];
            memcpy(resolved, _bidiLevels + line.location, line.length);
            NSBidiHelperResolveLine(_currentParagraphBidiLevel, text, resolved, line.length);
            for (NSInteger i = 0; i < count; ++i) {
                levels[i] = resolved[[_glyphRangesInLine rangeAtIndex: i].location - line.location];
                indexes[i] = i;
            }
            NSBidiHelperReorder(indexes, NULL, levels, count);

            // In a right-to-left paragraph the spaces that end the line hang to its left. Where they are part of a
            // left-to-right fragment that is displayed last, they are at the right end of the line instead, and hang
            // there like those of a left-to-right paragraph.
            spacesHangLeft = _currentParagraphBidiLevel == 1 &&
                    !(indexes[count - 1] == count - 1 && !(levels[count - 1] & 1));
            CGFloat hang = 0;
            for (NSUInteger i = line.length; spacesHangLeft && i > 0; i--) {
                if (text[i - 1] == ' ')
                    hang += [self _spaceWidthAtCharacterIndex: line.location + i - 1];
                else if (![[NSCharacterSet newlineCharacterSet] characterIsMember: text[i - 1]])
                    break;
            }
            free(text);
            free(resolved);

            NSRange range = [_glyphRangesInLine rangeAtIndex: 0];
            NSPoint currentLocation =
                    [UIF_EXTRA_NSTypesetter(self)->_layoutManager _fragmentLocationForGlyphAtIndex: range.location];
            currentLocation.x -= hang;
            for (NSInteger i = 0; i < count; ++i) {
                NSInteger idx = indexes[i];
                NSRange range = [_glyphRangesInLine rangeAtIndex: idx];
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"reordering fragment range: %@",
                      NSStringFromRange(range));
#endif
                NSRect usedRect = [UIF_EXTRA_NSTypesetter(self)->_layoutManager
                        lineFragmentUsedRectForGlyphAtIndex: range.location
                                             effectiveRange: NULL];
                NSRect rect = [UIF_EXTRA_NSTypesetter(self)->_layoutManager
                        lineFragmentRectForGlyphAtIndex: range.location
                                         effectiveRange: NULL];
                usedRect.origin = currentLocation;
                [UIF_EXTRA_NSTypesetter(self)->_layoutManager setLineFragmentRect: rect
                                      forGlyphRange: range
                                           usedRect: usedRect];
                [UIF_EXTRA_NSTypesetter(self)->_layoutManager setLocation: NSMakePoint(currentLocation.x - NSMinX(rect), 0)
                        forStartOfGlyphRange: range];
                currentLocation.x += usedRect.size.width;
            }
            // Reorder the ranges LtoR
            for (NSInteger i = 0; i < count; ++i) {
                NSInteger idx = indexes[i];
                [_glyphRangesInLine
                        addRange: [_glyphRangesInLine rangeAtIndex: idx]];
            }
            for (NSInteger i = 0; i < count; ++i) {
                [_glyphRangesInLine removeRangeAtIndex: 0];
            }
        }

        NSUInteger lineEnd = 0;
        for (NSInteger i = 0; i < count; ++i)
            lineEnd = MAX(lineEnd, NSMaxRange([_glyphRangesInLine rangeAtIndex: i]));

        // A line can end with a line break that has a fragment of its own, as one of the other direction.
        BOOL lastLine = endOfString || endOfLine ||
                (lineEnd > 0 && [[NSCharacterSet newlineCharacterSet] characterIsMember:
                        [UIF_EXTRA_NSTypesetter(self)->_string characterAtIndex:
                                characterIndexForLayoutGlyph(UIF_EXTRA_NSTypesetter(self)->_layoutManager,
                                        lineEnd - 1)]]);

        // The last line of a justified paragraph has the natural alignment: right only where the paragraph sets the
        // right-to-left writing direction (macOS 26.7.3).
        NSTextAlignment alignment = _alignment;
        if (alignment == NSJustifiedTextAlignment && lastLine &&
                [UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle baseWritingDirection] ==
                        NSWritingDirectionRightToLeft &&
                ![UIF_EXTRA_NSTypesetter(self)->_layoutManager _naturalAlignmentIsLeft]) {
            alignment = NSRightTextAlignment;
        }

        // Nothing to align within when the container sets no width: the text
        // starts at its left edge (macOS 26.7.3).
        if (alignment != NSLeftTextAlignment && _containerSize.width > 0) {
#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"adjusting for non-left alignment");
#endif
            // Find the total line width so we can adjust the rect x origin
            // according to the alignment
            CGFloat totalWidth = NSMaxX(_fullLineRect);

            CGFloat totalUsedWidth = 0;
            if (count) {
                NSRange range = [_glyphRangesInLine rangeAtIndex: count - 1];
                NSRect usedRect = [UIF_EXTRA_NSTypesetter(self)->_layoutManager
                        lineFragmentUsedRectForGlyphAtIndex: range.location
                                             effectiveRange: NULL];
                totalUsedWidth = NSMaxX(usedRect);

                // The spaces that a wrapped line ends with are not part of what is aligned.
                if (!endOfString && !endOfLine && !spacesHangLeft) {
                    for (NSUInteger glyph = NSMaxRange(range); glyph > range.location; glyph--) {
                        if (!NSLocationInRange(glyph - 1, _glyphCacheRange))
                            loadGlyphAndCharacterCacheForLocation(self, glyph - 1);
                        if (_characterCache[glyph - 1 - _glyphCacheRange.location] != ' ')
                            break;
                        totalUsedWidth -= [self _spaceWidthAtCharacterIndex: glyph - 1];
                    }
                }
            }

            // Calc the delta to apply to the origins so the alignment is
            // respected
            switch (alignment) {
            case NSRightTextAlignment:
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"NSRightTextAlignment");
#endif
                alignmentDelta = totalWidth - totalUsedWidth;
                break;

            case NSCenterTextAlignment:
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"NSCenterTextAlignment");
#endif
                alignmentDelta = (totalWidth - totalUsedWidth) / 2;
                break;

            case NSJustifiedTextAlignment:
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"NSJustifiedTextAlignment");
#endif
                if (!lastLine) {
                    NSInteger blankCount = 0;
                    // Find the number of fragments ending with a ' '
                    for (i = 1; i < count; i++) {
                        if ([self _spaceBetweenFragment: [_glyphRangesInLine rangeAtIndex: i - 1]
                                            andFragment: [_glyphRangesInLine rangeAtIndex: i]
                                                lineEnd: lineEnd]) {
                            blankCount++;
                        }
                    }
                    if (blankCount) {
                        alignmentDelta =
                                (totalWidth - totalUsedWidth) / blankCount;
                    }
                }
                break;

            default:
                break;
            }
        }

        NSInteger blankCount = 0;
        for (i = 0; i < count; i++) {

            NSRange range = [_glyphRangesInLine rangeAtIndex: i];

#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"adjusting glyph range: %@", NSStringFromRange(range));
#endif

            NSRect usedRect = [UIF_EXTRA_NSTypesetter(self)->_layoutManager
                    lineFragmentUsedRectForGlyphAtIndex: range.location
                                         effectiveRange: NULL];
            NSPoint location =
                    [UIF_EXTRA_NSTypesetter(self)->_layoutManager _fragmentLocationForGlyphAtIndex: range.location];

#if DEBUG_GETLINEFRAGMENTRECT
            NSLog(@"   usedRect: %@", NSStringFromRect(usedRect));
            NSLog(@"   location: %@", NSStringFromPoint(location));
#endif

            usedRect.origin.x += dx;
            usedRect.origin.y = usedY;
            usedRect.size.height = usedH;
            location.x += dx;
            CGFloat above, below;
            // Room that the paragraph style adds or takes is above the glyphs.
            location.y = _lineBaseline - [self _raiseOfGlyphs: range above: &above below: &below];
            // The line fragment padding is part of the line: the used rect
            // covers it on both ends of the line, around the glyphs.
            CGFloat padding = _container.lineFragmentPadding;
            if (i == 0) {
                usedRect.origin.x -= padding;
                usedRect.size.width += padding;
            }
            if (i + 1 == count) {
                usedRect.size.width += padding;
            }
            if (alignment == NSJustifiedTextAlignment) {
#if DEBUG_GETLINEFRAGMENTRECT
                NSLog(@"    NSJustifiedTextAlignment");
#endif
                if (i > 0) {
                    if ([self _spaceBetweenFragment: [_glyphRangesInLine rangeAtIndex: i - 1] andFragment: range
                                            lineEnd: lineEnd]) {
                        // Add some more pixels from here
                        blankCount++;
                    }
#if DEBUG_GETLINEFRAGMENTRECT
                    NSLog(@"    adjusting usedRect origin by delta: %f",
                          alignmentDelta * blankCount);
#endif
                    usedRect.origin.x += alignmentDelta * blankCount;
                    location.x += alignmentDelta * blankCount;
                }
            } else {
                usedRect.origin.x += alignmentDelta;
                location.x += alignmentDelta;
            }
            // Every part of a line has the rect of the whole line, with its spacing.
            NSRect line = NSMakeRect(NSMinX(finalRect), finalY, NSWidth(finalRect), totalH);
            // The used rect ends where the line does: what overflows it, as trailing spaces do, is not counted.
            if (_containerSize.width > 0) {
                CGFloat usedLeft = MIN(MAX(NSMinX(usedRect), NSMinX(line)), NSMaxX(line));
                usedRect.size.width = MAX(MIN(NSMaxX(usedRect), NSMaxX(line)) - usedLeft, 0);
                usedRect.origin.x = usedLeft;
            }
            [UIF_EXTRA_NSTypesetter(self)->_layoutManager setLineFragmentRect: line
                                  forGlyphRange: range
                                       usedRect: usedRect];
            // location is from the top left of the container, the layout manager takes it from that of the line.
            [UIF_EXTRA_NSTypesetter(self)->_layoutManager setLocation: NSMakePoint(location.x - NSMinX(line), location.y - NSMinY(line))
                    forStartOfGlyphRange: range];
        }
        _fullLineRect.origin.x += dx;
        // Some cleaning after we're done with the current line
        [_glyphRangesInLine removeAllRanges];
        _wordWrapWidth = 0;
        _wordWrapRange = NSMakeRange(0, 0);
    }

    if (advanceScanRect || endOfString)
        _lineCompleted = YES;

    if (advanceScanRect) {
        _lineRange.location = NSMaxRange(fragmentRange);
        _lineRange.length = 0;
        _scanRect.origin.x = 0;
        _scanRect.origin.y = finalY + totalH;
        _scanRect.size.width = 1e7; // That's what Cocoa is sending
        _scanRect.size.height = 0;
        _maxAscender = _maxDescender = 0;
#if DEBUG_GETLINEFRAGMENTRECT
        NSLog(@"advanced to next line, set _scanRect to: %@",
              NSStringFromRect(_scanRect));
#endif
    } else {
        _scanRect.origin.x += fragmentWidth;
        _scanRect.size.width = NSMaxX(_fullLineRect) - _scanRect.origin.x;
#if DEBUG_GETLINEFRAGMENTRECT
        NSLog(@"moved _scanRect to the end of the last fragment: %@",
              NSStringFromRect(_scanRect));
#endif
    }
}

- (void) layoutNextFragment {

#if DEBUG_TYPESETTER
    NSLog(@"layoutNextFragment");
#endif

    NSRect remainingRect = NSZeroRect;
    [self _scanLineFragmentForProposedRect: _scanRect remainingRect: &remainingRect];
}

// The width of a space with its own font and kerning: the current ones can be those of the word that did not fit after it.
- (CGFloat) _spaceWidthAtCharacterIndex: (NSUInteger) characterIndex {
    NSDictionary *attributes = [UIF_EXTRA_NSTypesetter(self)->_attributedString attributesAtIndex: characterIndex
                                                                                   effectiveRange: NULL];
    NSTypesetter *target = _targetTypesetter != nil ? _targetTypesetter : self;
    NSFont *font = [target substituteFontForFont: NSFontAttributeInDictionary(attributes)];
    unichar space = ' ';
    NSGlyph glyph = NSNullGlyph;
    [font getGlyphs: &glyph forCharacters: &space length: 1];
    return [font advancementForGlyph: glyph].width + _UIFKerningForAttributes(attributes).spacing;
}

// The width of the text from a character to the next tab, the end of the line or the first of the terminators. The
// measuring stops past the limit: the text does not fit before its tab stop then, however long it is.
- (CGFloat) _widthOfColumnAtCharacterIndex: (NSUInteger) characterIndex
                               terminators: (NSCharacterSet *) terminators
                                     limit: (CGFloat) limit
{
    NSAttributedString *attributedString = UIF_EXTRA_NSTypesetter(self)->_attributedString;
    NSString *string = [attributedString string];
    NSUInteger length = [string length];
    NSCharacterSet *newlines = [NSCharacterSet newlineCharacterSet];
    NSTypesetter *target = _targetTypesetter != nil ? _targetTypesetter : self;
    CGFloat width = 0;

    while (characterIndex < length && width <= limit) {
        NSRange run;
        NSDictionary *attributes = [attributedString attributesAtIndex: characterIndex effectiveRange: &run];
        NSFont *font = [target substituteFontForFont: NSFontAttributeInDictionary(attributes)];
        _UIFKerning kerning = _UIFKerningForAttributes(attributes);
        NSGlyph previous = NSNullGlyph;

        for (; characterIndex < NSMaxRange(run) && width <= limit; characterIndex++) {
            unichar character = [string characterAtIndex: characterIndex];
            if (character == '\t' || [newlines characterIsMember: character] || [terminators characterIsMember: character])
                return width;

            _UIFGlyphSequence *sequence =
                    [UIF_EXTRA_NSTypesetter(self)->_layoutManager _glyphSequenceAtCharacterIndex: characterIndex];
            if (sequence != nil) {
                if (characterIndex == sequence->_range.location)
                    width += _UIFKernedAdvance(kerning, sequence->_width);
                previous = NSNullGlyph;
            } else if (character == NSAttachmentCharacter) {
                NSTextAttachment *attachment = [attributes objectForKey: NSAttachmentAttributeName];
                id<NSTextAttachmentCell> cell = [attachment attachmentCell];
                CGRect bounds;
                width += NSTextAttachmentLayoutBounds(attachment, cell, attributes, characterIndex, &bounds)
                        ? bounds.size.width : [cell cellSize].width;
                previous = NSNullGlyph;
            } else {
                NSGlyph glyph = [UIF_EXTRA_NSTypesetter(self)->_layoutManager glyphAtIndex: characterIndex];
                if (glyph == NSControlGlyph || font == nil)
                    continue;
                width += _UIFGlyphAdvance(font, kerning, glyph, previous);
                previous = glyph;
            }
        }
    }
    return width;
}

- (void) fetchAttributes {

#if DEBUG_TYPESETTER
    NSLog(@"fetchAttributes");
#define DEBUG_FETCHATTRIBUTES 0
#endif

    NSFont *nextFont;
    NSUInteger characterIndex = _nextGlyphLocation; // FIX
    NSGlyph spaceGlyph;
    unichar space = ' ';

    _attributes = [UIF_EXTRA_NSTypesetter(self)->_attributedString attributesAtIndex: characterIndex
                                        effectiveRange: &_attributesRange];

#if DEBUG_FETCHATTRIBUTES
    NSLog(@"using attributes: %@ at characterIndex: %u effectiveRange: %@",
          _attributes, characterIndex, NSStringFromRange(_attributesRange));
#endif

    _currentBidiLevel = 0;

    if (_bidiLevels) {
        // We'll create a new fragment everytime the bidi level switches direction, and whitespace at another level
        // than the paragraph's gets one of its own: where a line is wrapped after it, it takes the paragraph's level
        // and is displayed at the end of the line. A fragment does not go past its paragraph.
        NSString *string = UIF_EXTRA_NSTypesetter(self)->_string;
        NSCharacterSet *whitespace = [NSCharacterSet whitespaceCharacterSet];
        NSCharacterSet *newlines = [NSCharacterSet newlineCharacterSet];
        _currentBidiLevel = _bidiLevels[characterIndex];
        unichar previous = [string characterAtIndex: characterIndex];
        BOOL apart = _currentBidiLevel != _currentParagraphBidiLevel && [whitespace characterIsMember: previous];
        NSUInteger max = NSMaxRange(_attributesRange);
        for (NSUInteger i = characterIndex + 1; i < max && ![newlines characterIsMember: previous]; ++i) {
            previous = [string characterAtIndex: i];
            BOOL nextApart = _bidiLevels[i] != _currentParagraphBidiLevel && [whitespace characterIsMember: previous];
            if (_bidiLevels[i] != _currentBidiLevel || nextApart != apart) {
                max = i;
            }
        }
        if ([newlines characterIsMember: previous]) {
            NSUInteger end = NSMaxRange([string lineRangeForRange: NSMakeRange(characterIndex, 0)]);
            max = MIN(max, end);
        }
        _attributesRange.length = max - _attributesRange.location;
    }
    _attributesGlyphRange = _attributesRange; // FIX

    _kerning = _UIFKerningForAttributes(_attributes);

    NSTypesetter *target = _targetTypesetter != nil ? _targetTypesetter : self;
    nextFont = [target substituteFontForFont: NSFontAttributeInDictionary(_attributes)];
    if (_font != nextFont) {
#if DEBUG_FETCHATTRIBUTES
        NSLog(@"switching font to %@", nextFont);
#endif
        _previousGlyph = NSNullGlyph;
        _font = nextFont;
        _fontAscender = NSLineBaselineOffsetForFont(_font);
        _fontDefaultLineHeight = ceilf([UIF_EXTRA_NSTypesetter(self)->_layoutManager _lineHeightForFont: _font]);
        _positionOfGlyph = (void *) [_font
                methodForSelector: @selector(positionOfGlyph:
                                             precededByGlyph:isNominal:)];
        if (_positionOfGlyph == NULL)
            _positionOfGlyph = _positionOfGlyphWithoutFont;

        [_font getGlyphs: &spaceGlyph forCharacters: &space length: 1];
        _whitespaceAdvancement = [_font advancementForGlyph: spaceGlyph].width;
    }

    UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle =
            [_attributes objectForKey: NSParagraphStyleAttributeName];
    if (UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle == nil) {
#if DEBUG_FETCHATTRIBUTES
        NSLog(@"using default paragraph style");
#endif
        UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle = [NSParagraphStyle defaultParagraphStyle];
    }
    if (target != self) {
        UIF_EXTRA_NSTypesetter(target)->_currentParagraphStyle =
                UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle;
    }
    _alignment = [UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle alignment];
    // 2 is no paragraph level: none has been found yet.
    if (!_bidiLevels) {
        _currentParagraphBidiLevel = 0;
    } else if (_currentParagraphBidiLevel > 1 || characterIndex == 0 ||
               [[NSCharacterSet newlineCharacterSet] characterIsMember:
                       [UIF_EXTRA_NSTypesetter(self)->_string characterAtIndex: characterIndex - 1]]) {
        NSRange paragraphRange = [UIF_EXTRA_NSTypesetter(self)->_string
                paragraphRangeForRange: NSMakeRange(characterIndex, 0)];
        _currentParagraphBidiLevel = [self _bidiBaseLevelOfParagraph: paragraphRange];
    }
    if (_alignment == NSNaturalTextAlignment) {
        // Natural alignment follows the paragraph's writing direction only when it is set: a natural one aligns left
        // whatever the text is (observed on macOS 26.7.3 with a left-to-right application).
        _alignment = [UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle baseWritingDirection] ==
                        NSWritingDirectionRightToLeft &&
                ![UIF_EXTRA_NSTypesetter(self)->_layoutManager _naturalAlignmentIsLeft] ?
                NSRightTextAlignment : NSLeftTextAlignment;
    }
    if ([UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle horizontalAlignment] == 1) {
        // Trailing: the end of the paragraph direction, which is explicit or, when natural, that of
        // the text of the paragraph.
        NSWritingDirection direction = [UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle baseWritingDirection];
        BOOL rightToLeft = direction == NSWritingDirectionRightToLeft ||
                (direction != NSWritingDirectionLeftToRight && (_currentParagraphBidiLevel & 1));
        _alignment = rightToLeft ? NSLeftTextAlignment : NSRightTextAlignment;
    }
    _lineBreakMode = [UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle lineBreakMode];
}

- (void) layoutGlyphsInLayoutManager: (NSLayoutManager *) layoutManager
                startingAtGlyphIndex: (NSUInteger) glyphIndex
            maxNumberOfLineFragments: (NSUInteger) maxNumLines
                      nextGlyphIndex: (NSUInteger *) nextGlyph
{
    [self _layoutGlyphsInLayoutManager: layoutManager
                  startingAtGlyphIndex: glyphIndex
                endingBeforeGlyphIndex: NSNotFound
              maxNumberOfLineFragments: maxNumLines
                        nextGlyphIndex: nextGlyph];
}

- (void) _layoutGlyphsInLayoutManager: (NSLayoutManager *) layoutManager
                 startingAtGlyphIndex: (NSUInteger) glyphIndex
               endingBeforeGlyphIndex: (NSUInteger) endGlyphIndex
             maxNumberOfLineFragments: (NSUInteger) maxNumLines
                       nextGlyphIndex: (NSUInteger *) nextGlyph
{
    [self _layoutGlyphsInLayoutManager: layoutManager
                  startingAtGlyphIndex: glyphIndex
                endingBeforeGlyphIndex: endGlyphIndex
              maxNumberOfLineFragments: maxNumLines
                        nextGlyphIndex: nextGlyph
                         forTypesetter: self];
}

- (void) _useTextContainer: (NSTextContainer *) container forTypesetter: (NSTypesetter *) target {
    [container retain];
    [_container release];
    _container = container;
    _containerSize = [container containerSize];
    UIF_EXTRA_NSTypesetter(self)->_currentTextContainer = container;
    UIF_EXTRA_NSTypesetter(target)->_currentTextContainer = container;
}

- (void) _startLineAtGlyph: (NSUInteger) glyphIndex y: (CGFloat) y {
    _nextGlyphLocation = glyphIndex;
    _lineRange = NSMakeRange(glyphIndex, 0);
    _scanRect = NSMakeRect(0, y, 1e7, 0);
    _previousGlyph = NSNullGlyph;
    _maxAscender = _maxDescender = 0;
    _wordWrapWidth = 0;
}

- (void) _layoutGlyphsBodyStartingAtGlyphIndex: (NSUInteger) glyphIndex
                         endingBeforeGlyphIndex: (NSUInteger) endGlyphIndex
                       maxNumberOfLineFragments: (NSUInteger) maxNumLines
                                 nextGlyphIndex: (NSUInteger *) nextGlyph
                                  forTypesetter: (NSTypesetter *) target
{
    NSUInteger length = [UIF_EXTRA_NSTypesetter(self)->_attributedString length];
    glyphIndex = MIN(glyphIndex, length);
    NSUInteger stopGlyph = MIN(endGlyphIndex, length);
    _currentBidiLevel = 0;
    _currentParagraphBidiLevel = 2;
    [self _updateBidiLevelsForRange: NSMakeRange(glyphIndex, MAX(stopGlyph, glyphIndex) - glyphIndex)];

    NSLayoutManager *manager = UIF_EXTRA_NSTypesetter(self)->_layoutManager;
    NSArray *containers = UIF_EXTRA_NSTypesetter(self)->_textContainers;
    NSUInteger containerLines = 0;
    BOOL endedContainer = NO;
    NSTextContainer *previous = [manager _laidTextContainerBeforeGlyphAtIndex: glyphIndex
                  lineCount: &containerLines endsContainer: &endedContainer];
    CGFloat y = previous != nil ? NSMaxY([manager lineFragmentRectForGlyphAtIndex: glyphIndex - 1 effectiveRange: NULL]) : 0;
    if (previous != nil && glyphIndex < length) {
        NSArray *blocks = [self _blocksAtGlyph: glyphIndex];
        for (NSTextBlock *block in [self _blocksAtGlyph: glyphIndex - 1]) {
            if (blocks == nil || [blocks indexOfObjectIdenticalTo: block] == NSNotFound)
                y = MAX(y, NSMaxY([manager boundsRectForTextBlock: block atIndex: glyphIndex - 1 effectiveRange: NULL]));
        }
    }
    NSUInteger containerIndex = previous != nil ? [containers indexOfObjectIdenticalTo: previous] : 0;
    [self _useTextContainer: [containers objectAtIndex: containerIndex] forTypesetter: target];
    NSUInteger limit = [_container maximumNumberOfLines];
    NSLineBreakMode containerMode = [_container lineBreakMode];
    _firstLineInContainer = previous == nil;
    if (previous != nil && !endedContainer)
        [manager _setContainerEndAtGlyphIndex: glyphIndex - 1 closed: NO];

    _numberOfGlyphs = length;
    _glyphCacheRange = NSMakeRange(0, 0);
    _attributesRange = NSMakeRange(0, 0);
    _attributesGlyphRange = NSMakeRange(0, 0);
    _attributes = nil;
    _font = nil;
    [_glyphRangesInLine removeAllRanges];
    [self _startLineAtGlyph: glyphIndex y: y];

    NSUInteger lines = 0, lineStart = glyphIndex, lastLineStart = glyphIndex;
    BOOL completedLine = NO;
    NSRect lastAvailable = NSZeroRect;
    NSTextAlignment lastAlignment = NSLeftTextAlignment;
    uint8_t lastBaseLevel = 0;
    CGFloat lastBaseline = 0;
    while (_nextGlyphLocation < length) {
        BOOL full = endedContainer || (limit != 0 && containerLines >= limit);

        if (!full) {
            if (_paragraphGlyphRange.location == NSNotFound ||
                _nextGlyphLocation < _paragraphGlyphRange.location ||
                _nextGlyphLocation >= NSMaxRange(_paragraphSeparatorGlyphRange)) {
                NSUInteger pStart = 0, pEnd = 0, pContentsEnd = 0;
                [UIF_EXTRA_NSTypesetter(self)->_string getParagraphStart: &pStart
                                                                     end: &pEnd
                                                             contentsEnd: &pContentsEnd
                                                                forRange: NSMakeRange(_nextGlyphLocation, 0)];
                _paragraphGlyphRange = NSMakeRange(pStart, pContentsEnd - pStart);
                _paragraphSeparatorGlyphRange = NSMakeRange(pContentsEnd, pEnd - pContentsEnd);
            }

            if (!NSLocationInRange(_nextGlyphLocation, _attributesRange))
                [self fetchAttributes];

            _lineCompleted = NO;
            ((void(*)(id, SEL))_layoutNextFragment)(self, NULL);

            full = NSEqualRects(_scanRect, NSZeroRect);
            if (full) {
                for (NSUInteger i = [_glyphRangesInLine count]; i > 0; i--)
                    [manager _rollbackLatestFragment];
                [_glyphRangesInLine removeAllRanges];
                [self _startLineAtGlyph: lineStart y: y];
            } else if (_lineCompleted) {
                lines++;
                containerLines++;
                _firstLineInContainer = NO;
                if (limit != 0)
                    [manager _setContainerLineCount: containerLines lastGlyph: _nextGlyphLocation - 1];
                lastLineStart = lineStart;
                lineStart = _nextGlyphLocation;
                y = [self _recordTextBlocksForLine: NSMakeRange(lastLineStart, lineStart - lastLineStart)];
                _scanRect.origin.y = y;
                completedLine = YES;
                if (UIFIsTruncatingLineBreakMode(containerMode)) {
                    lastAvailable = _fullLineRect;
                    lastAlignment = _alignment;
                    lastBaseLevel = _currentParagraphBidiLevel;
                    lastBaseline = _lineBaseline;
                }
                full = _nextGlyphLocation < length && ((limit != 0 && containerLines >= limit) ||
                        (_containerSize.height > 0 && y >= _containerSize.height));
            } else {
                continue;
            }
        }

        if (full) {
            NSUInteger normalEnd = _nextGlyphLocation;
            BOOL atLineLimit = limit != 0 && containerLines >= limit;
            // QUIRK: the last admitted line may take the rest of its paragraph, but a hard break ends it. A container
            // that is too low for the next line leaves the text to the next container, if there is one, unchanged.
            // Evidence: black-box observation on macOS 26.7.3 (tier 2).
            // Test: uifoundation_text_container_line_limits.
            if (completedLine && UIFIsTruncatingLineBreakMode(containerMode) &&
                    (atLineLimit || containerIndex + 1 == [containers count])) {
                _nextGlyphLocation = [manager _truncateLine: NSMakeRange(lastLineStart, _nextGlyphLocation - lastLineStart)
                                              availableRect: lastAvailable mode: containerMode alignment: lastAlignment
                                                  baseLevel: lastBaseLevel baseline: lastBaseline typesetter: target];
                if (limit != 0)
                    [manager _setContainerLineCount: containerLines lastGlyph: _nextGlyphLocation - 1];
            }
            if (_nextGlyphLocation >= length)
                break;
            BOOL hardBreak = _nextGlyphLocation > 0 &&
                    [[NSCharacterSet newlineCharacterSet] characterIsMember:
                            [UIF_EXTRA_NSTypesetter(self)->_string characterAtIndex: _nextGlyphLocation - 1]];
            _paragraphBreak = hardBreak &&
                    [target actionForControlCharacterAtIndex: _nextGlyphLocation - 1] == NSTypesetterParagraphBreakAction;
            if (!_firstLineInContainer && !endedContainer) {
                // A failed next line can fit after an edit, so only remember a definite container end.
                BOOL closed = normalEnd < _nextGlyphLocation || atLineLimit ||
                        (_containerSize.height > 0 && y >= _containerSize.height);
                [manager _setContainerEndAtGlyphIndex: _nextGlyphLocation - 1 closed: closed];
            }
            // QUIRK: text past a container's maximum number of lines does not go on to the next container.
            // Evidence: black-box observation on macOS 26.7.3 (tier 2).
            // Test: uifoundation_text_container_line_limits.
            if (atLineLimit || ++containerIndex == [containers count]) {
                [manager _finishedLayoutWithFullContainers];
                break;
            }

            // Start the next container at its own origin, with a new line count.
            [self _useTextContainer: [containers objectAtIndex: containerIndex] forTypesetter: target];
            limit = [_container maximumNumberOfLines];
            containerMode = [_container lineBreakMode];
            _firstLineInContainer = YES;
            endedContainer = completedLine = NO;
            containerLines = 0;
            lineStart = _nextGlyphLocation;
            y = 0;
            [self _startLineAtGlyph: lineStart y: y];
        }

        // A paragraph is laid out in one go so its lines do not depend on where an earlier call stopped.
        if ((_nextGlyphLocation >= stopGlyph && (_paragraphBreak || _nextGlyphLocation >= length)) ||
            (maxNumLines != 0 && lines >= maxNumLines))
            break;
    }
    if (nextGlyph != NULL)
        *nextGlyph = _nextGlyphLocation;

    if (_font == nil) {
        _font = [target substituteFontForFont: NSFontAttributeInDictionary(nil)];

#if DEBUGLAYOUTGLYPHSINLAYOUTMANAGER
        NSLog(@"_font is nil - defaulting to font: %@", _font);
#endif

        _fontAscender = NSLineBaselineOffsetForFont(_font);
        _fontDefaultLineHeight = ceilf([UIF_EXTRA_NSTypesetter(self)->_layoutManager _lineHeightForFont: _font]);
        _positionOfGlyph = (void *) [_font
                methodForSelector: @selector(positionOfGlyph:
                                             precededByGlyph:isNominal:)];
        if (_positionOfGlyph == NULL)
            _positionOfGlyph = _positionOfGlyphWithoutFont;
    }

    // The extra line fragment goes after the last line, so only a layout that reached the end of the text sets it.
    if (_nextGlyphLocation >= _numberOfGlyphs) {
        if (_numberOfGlyphs == 0 || [self _textEndsWithLineBreak]) {
            NSRect remainingRect; // Ignored for now
            _scanRect.size.height =
                    MAX(_scanRect.size.height, _fontDefaultLineHeight);
            _scanRect.size.height = [self _lineHeightForNaturalHeight: _scanRect.size.height];
            NSUInteger extraCharIndex = [UIF_EXTRA_NSTypesetter(self)->_string length];
            NSWritingDirection dir = resolvedWritingDirection(UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle,
                                                              _currentParagraphBidiLevel);
            _scanRect =
                    [_container lineFragmentRectForProposedRect: _scanRect
                                                        atIndex: extraCharIndex
                                               writingDirection: dir
                                                  remainingRect: &remainingRect];
            // The insertion point goes where text would start.
            NSRect usedRect = NSInsetRect(_scanRect, _container.lineFragmentPadding, 0);
            if (UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle) {
                BOOL firstLine = _numberOfGlyphs == 0 ||
                        [target actionForControlCharacterAtIndex: extraCharIndex - 1] != NSTypesetterLineBreakAction;
                usedRect = [self _rectByIndentingRect: usedRect firstLine: firstLine];
                if (_containerSize.width > 0 && _alignment == NSRightTextAlignment)
                    usedRect.origin.x = NSMaxX(usedRect);
                else if (_containerSize.width > 0 && _alignment == NSCenterTextAlignment)
                    usedRect.origin.x = NSMidX(usedRect);
            }
            // Like the used rect of a line, this one covers the padding on both sides of the insertion point.
            usedRect.origin.x -= _container.lineFragmentPadding;
            usedRect.size.width = 2 * _container.lineFragmentPadding;
            [UIF_EXTRA_NSTypesetter(self)->_layoutManager setExtraLineFragmentRect: _scanRect
                                            usedRect: usedRect
                                       textContainer: _container];
        } else {
            // QUIRK: without an extra line fragment its container is nil too. Not documented. Evidence: black-box
            // observation on macOS 26.7.3 (tier 2). Test: tests/src/uifoundation_layoutmanager_extra_line_fragment.m
            [UIF_EXTRA_NSTypesetter(self)->_layoutManager setExtraLineFragmentRect: NSZeroRect
                                            usedRect: NSZeroRect
                                       textContainer: nil];
        }
    }
}

// Lays out whole lines from glyphIndex until the line that contains the glyph before endGlyphIndex is done, or maxNumLines
// lines are (0: no limit), or the container is full. The first line starts below the line fragment of the glyph before
// glyphIndex, so layout continues where an earlier call stopped.
- (void) _layoutGlyphsInLayoutManager: (NSLayoutManager *) layoutManager
                 startingAtGlyphIndex: (NSUInteger) glyphIndex
               endingBeforeGlyphIndex: (NSUInteger) endGlyphIndex
             maxNumberOfLineFragments: (NSUInteger) maxNumLines
                       nextGlyphIndex: (NSUInteger *) nextGlyph
                        forTypesetter: (NSTypesetter *) target
{

#if DEBUG_TYPESETTER
    NSLog(@"layoutGlyphsInLayoutManager: %@ startingAtGlyphIndex: %u "
          @"maxNumberOfLineFragments: %u nextGlyphIndex: %p",
          layoutManager, glyphIndex, maxNumLines, nextGlyph);
#define DEBUG_LAYOUTGLYPHSINLAYOUTMANAGER 0
#endif

    if (nextGlyph != NULL)
        *nextGlyph = glyphIndex;
    if (target == nil)
        target = self;

    NSArray *containers = [layoutManager textContainers];
    if ([containers count] == 0)
        return;

    NSTextStorage *ts = [layoutManager textStorage];

    struct _UIFActiveTypesetter node;
    node.target = target;
    node.engine = self;
    node.prev = getActiveTypesetterHead();
    setActiveTypesetterHead(&node);

    NSLayoutManager *savedTargetLM = nil;
    NSArray *savedTargetContainers = nil;
    NSAttributedString *savedTargetAttrStr = nil;
    NSString *savedTargetStr = nil;
    NSTextContainer *savedTargetTC = nil;
    NSParagraphStyle *savedTargetPS = nil;

    if (target != self) {
        savedTargetLM = UIF_EXTRA_NSTypesetter(target)->_layoutManager;
        savedTargetContainers = UIF_EXTRA_NSTypesetter(target)->_textContainers;
        savedTargetAttrStr = UIF_EXTRA_NSTypesetter(target)->_attributedString;
        savedTargetStr = UIF_EXTRA_NSTypesetter(target)->_string;
        savedTargetTC = UIF_EXTRA_NSTypesetter(target)->_currentTextContainer;
        savedTargetPS = UIF_EXTRA_NSTypesetter(target)->_currentParagraphStyle;

        UIF_EXTRA_NSTypesetter(target)->_layoutManager = [layoutManager retain];
        UIF_EXTRA_NSTypesetter(target)->_textContainers = containers;
        UIF_EXTRA_NSTypesetter(target)->_attributedString = [ts retain];
        UIF_EXTRA_NSTypesetter(target)->_string = [ts string];
        UIF_EXTRA_NSTypesetter(target)->_currentTextContainer = nil;
        UIF_EXTRA_NSTypesetter(target)->_currentParagraphStyle = nil;
    }

    _targetTypesetter = target;
    _paragraphGlyphRange = NSMakeRange(NSNotFound, 0);
    _paragraphSeparatorGlyphRange = NSMakeRange(0, 0);

    @try {
        [layoutManager retain];
        [UIF_EXTRA_NSTypesetter(self)->_layoutManager release];
        UIF_EXTRA_NSTypesetter(self)->_layoutManager = layoutManager;
        UIF_EXTRA_NSTypesetter(self)->_textContainers = containers;
        [self setAttributedString: ts];

        [self _layoutGlyphsBodyStartingAtGlyphIndex: glyphIndex
                               endingBeforeGlyphIndex: endGlyphIndex
                             maxNumberOfLineFragments: maxNumLines
                                       nextGlyphIndex: nextGlyph
                                        forTypesetter: target];
    } @finally {
        setActiveTypesetterHead(node.prev);
        _targetTypesetter = nil;
        _paragraphGlyphRange = NSMakeRange(NSNotFound, 0);
        _paragraphSeparatorGlyphRange = NSMakeRange(0, 0);

        if (target != self) {
            [UIF_EXTRA_NSTypesetter(target)->_layoutManager release];
            [UIF_EXTRA_NSTypesetter(target)->_attributedString release];
            UIF_EXTRA_NSTypesetter(target)->_layoutManager = savedTargetLM;
            UIF_EXTRA_NSTypesetter(target)->_textContainers = savedTargetContainers;
            UIF_EXTRA_NSTypesetter(target)->_attributedString = savedTargetAttrStr;
            UIF_EXTRA_NSTypesetter(target)->_string = savedTargetStr;
            UIF_EXTRA_NSTypesetter(target)->_currentTextContainer = savedTargetTC;
            UIF_EXTRA_NSTypesetter(target)->_currentParagraphStyle = savedTargetPS;
        }

        UIF_EXTRA_NSTypesetter(self)->_currentParagraphStyle = nil;
        UIF_EXTRA_NSTypesetter(self)->_currentTextContainer = nil;
        _font = nil;
        _attributes = nil;

        [_container release];
        _container = nil;
        [self setAttributedString: nil];
        UIF_EXTRA_NSTypesetter(self)->_textContainers = nil;
        [UIF_EXTRA_NSTypesetter(self)->_layoutManager release];
        UIF_EXTRA_NSTypesetter(self)->_layoutManager = nil;
    }
}

- (void) _movePerGlyphDataFromIndex: (NSUInteger) glyphIndex by: (NSInteger) delta
{
    if (_bidiLevels == NULL || delta == 0 || glyphIndex >= _bidiLevelsCapacity) {
        return;
    }
    NSUInteger moved = _bidiLevelsCapacity - glyphIndex;
    if (delta > 0) {
        _bidiLevels = (uint8_t *) NSZoneRealloc([self zone], _bidiLevels, _bidiLevelsCapacity + delta);
        memmove(_bidiLevels + glyphIndex + delta, _bidiLevels + glyphIndex, moved);
        bzero(_bidiLevels + glyphIndex, delta);
        _bidiLevelsCapacity += delta;
    } else {
        // glyphIndex + delta is not before the edit, which the caller lays out again
        memmove(_bidiLevels + glyphIndex + delta, _bidiLevels + glyphIndex, moved);
        bzero(_bidiLevels + _bidiLevelsCapacity + delta, -delta);
    }
}

- (void) insertGlyphs: (const NSGlyph *) glyphs
                         length: (NSUInteger) length
        forStartingGlyphAtIndex: (NSUInteger) glyphIndex
                 characterIndex: (NSUInteger) characterIndex
{
    NSUnimplementedMethod();
}

- (void) setIntAttribute: (NSInteger) intAttribute
                   value: (NSInteger) value
         forGlyphAtIndex: (NSUInteger) glyphIndex;
{
    NSUnimplementedMethod();
}

- (NSUInteger) getGlyphsInRange: (NSRange) glyphRange
                         glyphs: (NSGlyph *) glyphs
               characterIndexes: (NSUInteger *) characterIndexes
              glyphInscriptions: (NSGlyphInscription *) glyphInscriptions
                    elasticBits: (BOOL *) elasticBits
                     bidiLevels: (unsigned char *) bidiLevels
{
#if DEBUG_TYPESETTER
    NSLog(@"getGlyphsInRange: %@ glyphs: %p characterIndexes: %p "
          @"glyphInscriptions: %p elasticBits: %p bidiLevels: %p",
          NSStringFromRange(glyphRange), glyphs, characterIndexes,
          glyphInscriptions, elasticBits, bidiLevels);
#define DEBUG_GETGLYPHSINRANGE 0
#endif

    NSLayoutManager *manager = UIF_EXTRA_NSTypesetter(self)->_layoutManager;
    if (manager != nil) {
        NSUInteger length = [manager numberOfGlyphs];
        if (glyphRange.location >= length)
            return 0;
        glyphRange.length = MIN(glyphRange.length, length - glyphRange.location);
    }
    NSUInteger result = glyphRange.length;
    if (glyphs != NULL && result != 0)
        result = [manager getGlyphs: glyphs range: glyphRange];
    if (characterIndexes) {
        for (NSInteger i = 0; i < glyphRange.length; ++i) {
            characterIndexes[i] = glyphRange.location + i;
        }
    }
    if (glyphInscriptions) {
        // Not supported for now
        for (NSInteger i = 0; i < glyphRange.length; ++i) {
            glyphInscriptions[i] = 0;
        }
    }
    if (elasticBits) {
        // Not supported for now
        for (NSInteger i = 0; i < glyphRange.length; ++i) {
            elasticBits[i] = NO;
        }
    }
    if (bidiLevels) {
        for (NSInteger i = 0; i < glyphRange.length; ++i) {
            if (_bidiLevels && glyphRange.location + i < _bidiLevelsCapacity) {
                bidiLevels[i] = _bidiLevels[glyphRange.location + i];
            } else {
                bidiLevels[i] = 0;
            }
        }
    }
    return result;
}

- (void) setBidiLevels: (const unsigned char *) bidiLevels
         forGlyphRange: (NSRange) glyphRange
{
#if DEBUG_TYPESETTER
    NSLog(@"setBidiLevels: %p forGlyphRange: %@", bidiLevels,
          NSStringFromRange(glyphRange));
#endif
    // Check if we're all left-to-right - if so, we don't have to use any bidi
    // level
    BOOL ltor = YES;
    if (_bidiLevels) {
        for (NSUInteger i = 0; ltor && i < _bidiLevelsCapacity; ++i) {
            if (!NSLocationInRange(i, glyphRange)) {
                ltor = _bidiLevels[i] == 0;
            }
        }
    }
    if (ltor) {
        for (NSUInteger i = 0; ltor && i < glyphRange.length; ++i) {
            ltor = bidiLevels[i] == 0;
        }
        if (ltor) {
            // Both the old data and the new one are Left-to-Right only - we
            // don't need any bidilevel
            if (_bidiLevels) {
                NSZoneFree([self zone], _bidiLevels);
                _bidiLevels = NULL;
            }
            return;
        }
    }
    // Both ltor & ltor
    if (_bidiLevels == NULL) {
        _bidiLevelsCapacity = MAX([UIF_EXTRA_NSTypesetter(self)->_attributedString length], 32);
        _bidiLevels = (uint8_t *) NSZoneMalloc(
                [self zone], _bidiLevelsCapacity * sizeof(uint8_t));
        // Anything new is left-to-right by default
        bzero(_bidiLevels, _bidiLevelsCapacity);
    }
    NSUInteger needed = MAX(NSMaxRange(glyphRange), [UIF_EXTRA_NSTypesetter(self)->_attributedString length]);
    if (_bidiLevelsCapacity < needed) {
        NSInteger newBidiLevelsCapacity =
                MAX(_bidiLevelsCapacity * 2, needed);
        _bidiLevels = (uint8_t *) NSZoneRealloc([self zone], _bidiLevels,
                                                newBidiLevelsCapacity *
                                                        sizeof(uint8_t));
        // Anything new is left-to-right by default
        bzero(_bidiLevels + _bidiLevelsCapacity,
              newBidiLevelsCapacity - _bidiLevelsCapacity);
        _bidiLevelsCapacity = newBidiLevelsCapacity;
    }
    memcpy(_bidiLevels + glyphRange.location, bidiLevels,
           glyphRange.length * sizeof(uint8_t));
}

- (NSWritingDirection) _baseWritingDirectionOfParagraph: (NSRange) paragraph {
    NSParagraphStyle *style = [[self attributedString] attribute: NSParagraphStyleAttributeName
                                                         atIndex: paragraph.location
                                                  effectiveRange: NULL];
    return style != nil ? [style baseWritingDirection] : NSWritingDirectionNatural;
}

- (uint8_t) _bidiBaseLevelOfParagraph: (NSRange) paragraph {
    unichar *buffer = malloc(paragraph.length * sizeof(unichar));
    [[[self attributedString] string] getCharacters: buffer range: paragraph];
    uint8_t level = NSBidiHelperBaseLevel(buffer, paragraph.length,
                                          [self _baseWritingDirectionOfParagraph: paragraph]);
    free(buffer);
    return level;
}

- (void) _updateBidiLevelsForRange: (NSRange) range {
#if DEBUG_TYPESETTER
    NSLog(@"_updateBidiLevelsForRange: %@", NSStringFromRange(range));
#endif
    NSString *string = [[self attributedString] string];
    range = [string paragraphRangeForRange: range];
    if (range.length == 0) {
        return;
    }
    uint8_t *bidiLevels = calloc(range.length, sizeof(uint8_t));
    unichar *buffer = malloc(range.length * sizeof(unichar));
    [string getCharacters: buffer range: range];

    for (NSUInteger start = range.location; start < NSMaxRange(range);) {
        NSRange paragraph = [string paragraphRangeForRange: NSMakeRange(start, 0)];
        const unichar *text = buffer + (start - range.location);
        NSWritingDirection direction = [self _baseWritingDirectionOfParagraph: paragraph];
        // Left-to-right text stays without levels.
        if (direction == NSWritingDirectionRightToLeft || NSBidiHelperNeedsBidi(text, paragraph.length)) {
            NSBidiHelperParagraph(NSBidiHelperBaseLevel(text, paragraph.length, direction), text,
                                  bidiLevels + (start - range.location), paragraph.length);
        }
        start = NSMaxRange(paragraph);
    }
    free(buffer);

    [self setBidiLevels: bidiLevels forGlyphRange: range];

    free(bidiLevels);
}
@end
