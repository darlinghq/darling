/* Copyright (c) 2006-2009 Christopher J. W. Lloyd <cjwl@objc.net>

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

#import <AppKit/NSGlyphGenerator.h>
#import <AppKit/NSImage.h>
#import <AppKit/NSLayoutManager.h>
#import <AppKit/NSTextBlock.h>
#import <AppKit/NSTextAttachment.h>
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTextStorage.h>
#import <AppKit/NSTextView.h>
#import <AppKit/NSTypesetter.h>
#import <AppKit/NSWindow.h>
#include <mach-o/dyld_priv.h>

#import "NSGlyphSequence.h"
#import <AppKit/NSAttributedString.h>
#import <AppKit/NSColor.h>
#import <AppKit/NSParagraphStyle.h>
#import <AppKit/NSShadow.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/NSKeyedArchiver.h>
#import <Foundation/NSRaise.h>
#import <Foundation/NSRaiseException.h>
#import <Foundation/NSRangeEntries.h>
#import <UIFoundation/UIFoundationGraphicsContext.h>

#import <objc/runtime.h>

#import <AppKit/NSATSTypesetter.h>

#import "NSBidiHelper.h"
#import "NSTextAttachment-Private.h"
#import "NSLayoutManager-Private.h"
#include <mach-o/dyld_priv.h>
#import "NSTypesetter_concrete.h"
#import "NSTextContainer-Private.h"
#import "UITextLineLimits.h"

// AppKit's UIFont wraps an NSFont without being one. UIFoundation cannot link AppKit, so it asks by selector.
@interface NSObject (UIFoundationWrappedFont)
- (NSFont *) _wrappedFont;
@end

typedef struct {
    NSRect rect;
    NSRect usedRect;
    NSPoint location;
    NSTextContainer *container;
    BOOL leftToRight;
    BOOL endsContainer;
    BOOL ellipsis;
    BOOL fillsWidth;
    NSUInteger containerLineCount;
    NSRange truncatedRange;
    NSRange reportedTruncatedRange;
    NSRange truncatedLine;
    CGFloat truncatedUsedX;
    CGFloat truncatedUsedWidth;
} NSGlyphFragment;

static NSRect reportedUsedRect(const NSGlyphFragment *fragment) {
    NSRect used = fragment->usedRect;
    if (fragment->truncatedRange.length != 0) {
        used.origin.x = fragment->truncatedUsedX;
        used.size.width = fragment->truncatedUsedWidth;
    }
    return used;
}

typedef struct {
    int _xxxNeedSomething;
} NSInvalidFragment;

// The four NSGlyphStorage members below are answered without the class declaring the protocol: macOS 26.7.3 and
// Mac OS X 10.14.4 answer them but report that NSLayoutManager does not conform to NSGlyphStorage at run time
// (+conformsToProtocol: and -conformsToProtocol: both NO), although the public header lists the protocol on a category.
@interface NSLayoutManager ()
- (NSRange) validateGlyphsAndLayoutForGlyphRange: (NSRange) glyphRange;
- (NSRange) _currentGlyphRangeForTextContainer: (NSTextContainer *) container;
@end

@interface NSTextContainer (NSTextContainer_layoutManagerDetach)
- (void) _darlingDetachFromLayoutManager: (NSLayoutManager *) layoutManager;
- (void) _darlingSetLayoutManagerFromArchive: (NSLayoutManager *) layoutManager;
@end

// Layout state the legacy ivar layout of NSLayoutManager has no room for, kept on the instance.
@interface UIFLayoutState : NSObject {
@public
    // A layout is in progress: the typesetter asks for the line fragments it has laid out itself.
    BOOL laying;
    // The container had no room for the next line, laying out again would go nowhere. Cleared by an invalidation.
    BOOL containerFull;
    // The last used rect of the container estimated the lines not laid out yet.
    BOOL usedRectEstimated;
    // The layout reached the end of the text after an estimate: the text views are as tall as the estimate said.
    BOOL needsResize;
    // -textStorage:edited:... brings the layout up to date itself, so the invalidation it sends does not drop it.
    BOOL suppressInvalidation;
    // Some range got the spelling state temporary attribute: until one does, removing it removes nothing.
    BOOL spellingStateSet;
    // Where the line fragment most recently set for a glyph range starts, for -_rollbackLatestFragment.
    NSUInteger lastInserted;
    // One more than the typesetter behavior that was set; 0: none was set.
    NSInteger behaviorPlusOne;
    // By block (not by its contents), the UIFTextBlockRects: sorted by glyph range, none overlapping.
    CFMutableDictionaryRef blockBounds;
    CFMutableDictionaryRef blockLayouts;
}
@end

@implementation UIFLayoutState
- (void) dealloc {
    if (blockBounds != NULL)
        CFRelease(blockBounds);
    if (blockLayouts != NULL)
        CFRelease(blockLayouts);
    [super dealloc];
}
@end

// The rectangle of a text block over a range of glyphs.
typedef struct {
    NSTextBlock *block;
    // Not retained; nil for a rectangle set from outside.
    NSTextContainer *container;
    NSRange range;
    NSRect rect;
    // How many blocks the block is in.
    NSUInteger depth;
} UIFTextBlockRect;

// The rectangles of one block. A text can have thousands of blocks, which an edit before them moves.
@interface UIFTextBlockRects : NSObject {
@public
    UIFTextBlockRect *rects;
    NSUInteger count, capacity;
}
@end

@implementation UIFTextBlockRects
- (void) dealloc {
    free(rects);
    [super dealloc];
}
@end

static void removeBlockRects(UIFTextBlockRects *entries, NSRange range) {
    NSUInteger end = NSMaxRange(range);
    memmove(entries->rects + range.location, entries->rects + end, (entries->count - end) * sizeof(*entries->rects));
    entries->count -= range.length;
}

// The position of the first rectangle that ends after index.
static NSUInteger firstBlockRectEndingAfter(UIFTextBlockRects *entries, NSUInteger index) {
    NSUInteger low = 0, high = entries->count;
    while (low < high) {
        NSUInteger middle = low + (high - low) / 2;
        if (NSMaxRange(entries->rects[middle].range) <= index)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// Valid until a rectangle of the block is set or dropped.
static UIFTextBlockRect *blockRectAtIndex(CFDictionaryRef table, NSTextBlock *block, NSUInteger index) {
    UIFTextBlockRects *entries = table != NULL && block != nil ? (UIFTextBlockRects *) CFDictionaryGetValue(table, block) : nil;
    if (entries == nil)
        return NULL;
    NSUInteger i = firstBlockRectEndingAfter(entries, index);
    return i < entries->count && entries->rects[i].range.location <= index ? &entries->rects[i] : NULL;
}

// Sets the rectangle of block over range. What was set for it over a part of range is dropped as a whole.
static void setBlockRect(CFMutableDictionaryRef *table, NSTextBlock *block, NSRange range, NSRect rect,
                         NSTextContainer *container, NSUInteger depth) {
    if (*table == NULL) {
        // The blocks are told apart by identity.
        CFDictionaryKeyCallBacks keys = kCFTypeDictionaryKeyCallBacks;
        keys.equal = NULL;
        keys.hash = NULL;
        *table = CFDictionaryCreateMutable(NULL, 0, &keys, &kCFTypeDictionaryValueCallBacks);
    }
    UIFTextBlockRects *entries = (UIFTextBlockRects *) CFDictionaryGetValue(*table, block);
    if (entries == nil) {
        entries = [[UIFTextBlockRects alloc] init];
        CFDictionarySetValue(*table, block, entries);
        [entries release];
    }
    NSUInteger i = firstBlockRectEndingAfter(entries, range.location), end = i;
    while (end < entries->count && entries->rects[end].range.location < NSMaxRange(range))
        end++;
    removeBlockRects(entries, NSMakeRange(i, end - i));
    if (entries->count == entries->capacity) {
        entries->capacity = entries->capacity != 0 ? entries->capacity * 2 : 1;
        entries->rects = reallocf(entries->rects, entries->capacity * sizeof(*entries->rects));
        if (entries->rects == NULL) {
            entries->count = entries->capacity = 0;
            [NSException raise: NSMallocException format: @"no memory for the rectangles of a text block"];
        }
    }
    memmove(entries->rects + i + 1, entries->rects + i, (entries->count - i) * sizeof(*entries->rects));
    entries->rects[i] = (UIFTextBlockRect) {block, container, range, rect, depth};
    entries->count++;
}

static void forEachBlock(CFDictionaryRef table, CFDictionaryApplierFunction function, void *context) {
    if (table != NULL)
        CFDictionaryApplyFunction(table, function, context);
}

typedef struct {
    NSRange range;
    CGFloat bottom;
    BOOL found;
} UIFTextBlockSearch;

static void searchBlockRects(const void *key, const void *value, void *context) {
    UIFTextBlockRects *entries = (UIFTextBlockRects *) value;
    UIFTextBlockSearch *search = context;
    NSRange range = search->range;
    for (NSUInteger i = firstBlockRectEndingAfter(entries, range.location);
            i < entries->count && entries->rects[i].range.location < NSMaxRange(range); i++) {
        search->range = NSUnionRange(search->range, entries->rects[i].range);
        if (entries->rects[i].container != nil)
            search->bottom = MAX(search->bottom, NSMaxY(entries->rects[i].rect));
        search->found = YES;
    }
}

static BOOL blockRectsIntersect(CFDictionaryRef table, NSRange range) {
    UIFTextBlockSearch search = {range, 0, NO};
    forEachBlock(table, searchBlockRects, &search);
    return search.found;
}

// The range with the whole of each block that has glyphs in it.
static NSRange rangeWithWholeBlocks(CFDictionaryRef table, NSRange range) {
    UIFTextBlockSearch search = {range, 0, NO};
    do {
        range = search.range;
        forEachBlock(table, searchBlockRects, &search);
    } while (!NSEqualRanges(search.range, range));
    return range;
}

// Where the lines of the range and the blocks they are in end, when the last of the lines ends at bottom.
static CGFloat bottomWithBlocks(CFDictionaryRef table, NSRange range, CGFloat bottom) {
    UIFTextBlockSearch search = {range, bottom, NO};
    forEachBlock(table, searchBlockRects, &search);
    return search.bottom;
}

static void findBlockOnBothSides(const void *key, const void *value, void *context) {
    UIFTextBlockRects *entries = (UIFTextBlockRects *) value;
    UIFTextBlockSearch *search = context;
    NSUInteger index = search->range.location, i = firstBlockRectEndingAfter(entries, index - 1);
    if (i < entries->count && entries->rects[i].range.location < index &&
            (NSMaxRange(entries->rects[i].range) > index ||
             (i + 1 < entries->count && entries->rects[i + 1].range.location == index)))
        search->found = YES;
}

// Whether the glyph at index and the one before it are in the same block.
static BOOL blockContinuesAtIndex(CFDictionaryRef table, NSUInteger index) {
    UIFTextBlockSearch search = {NSMakeRange(index, 0), 0, NO};
    if (index > 0)
        forEachBlock(table, findBlockOnBothSides, &search);
    return search.found;
}

static void dropBlockRects(const void *key, const void *value, void *context) {
    UIFTextBlockRects *entries = (UIFTextBlockRects *) value;
    NSRange range = *(NSRange *) context;
    NSUInteger i = firstBlockRectEndingAfter(entries, range.location), end = i;
    while (end < entries->count && entries->rects[end].range.location < NSMaxRange(range))
        end++;
    removeBlockRects(entries, NSMakeRange(i, end - i));
}

typedef struct {
    NSUInteger index;
    NSInteger delta;
    CGFloat shift;
} UIFTextBlockMove;

static void moveRectsOfBlock(const void *key, const void *value, void *context) {
    UIFTextBlockRects *entries = (UIFTextBlockRects *) value;
    const UIFTextBlockMove *move = context;
    for (NSUInteger i = firstBlockRectEndingAfter(entries, move->index); i < entries->count; i++) {
        entries->rects[i].range.location += move->delta;
        entries->rects[i].rect.origin.y += move->shift;
    }
}

// Moves the rectangles from the glyph at index on, which an edit before them moved.
static void moveBlockRects(CFDictionaryRef table, NSUInteger index, NSInteger delta, CGFloat shift) {
    UIFTextBlockMove move = {index, delta, shift};
    forEachBlock(table, moveRectsOfBlock, &move);
}

typedef struct {
    NSUInteger index;
    CGFloat top;
} UIFTextBlockCut;

static void truncateRectsOfBlock(const void *key, const void *value, void *context) {
    UIFTextBlockRects *entries = (UIFTextBlockRects *) value;
    const UIFTextBlockCut *cut = context;
    NSUInteger i = firstBlockRectEndingAfter(entries, cut->index);
    if (i < entries->count) {
        UIFTextBlockRect *entry = &entries->rects[i];
        if (entry->range.location < cut->index && entry->container != nil) {
            entry->range.length = cut->index - entry->range.location;
            if (NSMaxY(entry->rect) > cut->top)
                entry->rect.size.height = MAX(cut->top - NSMinY(entry->rect), 0);
            i++;
        }
    }
    removeBlockRects(entries, NSMakeRange(i, entries->count - i));
}

// Drops the rectangles from the glyph at index on. What is left of a block that goes over index ends at top, where the
// line of that glyph starts: laying the line out again makes the block as tall as it then is.
static void truncateBlockRects(CFMutableDictionaryRef table, NSUInteger index, CGFloat top) {
    UIFTextBlockCut cut = {index, top};
    if (index == 0 && table != NULL)
        CFDictionaryRemoveAllValues(table);
    else
        forEachBlock(table, truncateRectsOfBlock, &cut);
}

@interface NSLayoutManager (UIFoundationGlyphSequenceDrawing)
- (NSRange) _rangeWithWholeSequences: (NSRange) range;
- (CGFloat) _drawPlainGlyphsForSubGlyphRange: (NSRange) range
                                 forFragment: (NSGlyphFragment *) fragment
                                     atPoint: (NSPoint) origin
                             subRangeXOffset: (CGFloat) xOffset
                                 inContainer: (NSTextContainer *) container
                              withAttributes: (NSDictionary *) attributes
                                  usedHeight: (CGFloat) usedHeight;
@end

// The glyph sequences are kept by paragraph, the last one asked about also outside the dictionary as questions come in runs.
static const char sequencesKey;

@interface _UIFSequenceCache : NSObject {
    @public
    NSMutableDictionary *_paragraphs; // the start of a paragraph to its sequences, or NSNull
    NSRange _last;
    NSArray *_lastSequences;
}
@end

@implementation _UIFSequenceCache
- (void) dealloc {
    [_paragraphs release];
    [super dealloc];
}
@end

static void forgetGlyphSequences(NSLayoutManager *self) {
    objc_setAssociatedObject(self, &sequencesKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@implementation NSLayoutManager

// The sizes given by -setAttachmentSize:forGlyphRange:, as NSValues by glyph index. They hang off the instance because
// the legacy ivar layout of NSLayoutManager has no room for them.
static const char attachmentSizesKey;

static inline NSGlyphFragment *fragmentForGlyphRange(NSLayoutManager *self,
                                                     NSRange range)
{
    NSGlyphFragment *result = NSRangeEntryAtRange(self->_glyphFragments, range);

    if (result == NULL) {
        // That can happens in normal cases, so we don't want to crash or log
        // that. For example when some text can't be layout (too small
        // container...)
        //	[NSException raise:NSGenericException
        // format:@"fragmentForGlyphRange fragment is NULL for range %d
        //%d",range.location,range.length];
    }
    return result;
}

static inline NSGlyphFragment *fragmentAtGlyphIndex(NSLayoutManager *self,
                                                    NSUInteger index,
                                                    NSRange *effectiveRange)
{
    NSGlyphFragment *result =
            NSRangeEntryAtIndex(self->_glyphFragments, index, effectiveRange);

    if (result == NULL) {
        // That can happens in normal cases, so we don't want to crash or log
        // that. For example when some text can't be layout (too small
        // container...)
        //  [NSException raise:NSGenericException format:@"fragmentAtGlyphIndex
        //  fragment is NULL for index %d",index];
    }
    return result;
}

// QUIRK: the range answered for a glyph without a line fragment is that of the glyphs around it without one (a container
// that is full leaves the rest of the text without), and {NSNotFound, 0} for an index past the last glyph. Not documented.
// Evidence: black-box observation on macOS 26.7.3 x86_64 (tier 2). Test: tests/src/uifoundation_layoutmanager_unlaid_glyphs.m
static NSGlyphFragment *lineFragmentAtGlyphIndex(NSLayoutManager *self, NSUInteger index, NSRange *effectiveRange) {
    NSUInteger count = [self numberOfGlyphs];
    NSRange range = NSMakeRange(NSNotFound, 0);
    NSGlyphFragment *result = NULL;

    if (index < count) {
        result = fragmentAtGlyphIndex(self, index, &range);
        if (result == NULL && range.location == NSNotFound)
            range = NSMakeRange(0, count);
        else if (result == NULL && range.length > count - range.location)
            range.length = count - range.location;
    }
    if (effectiveRange != NULL)
        *effectiveRange = result != NULL && result->truncatedRange.length != 0 ? result->truncatedLine : range;
    return result;
}

static const char layoutStateKey;

static UIFLayoutState *layoutState(NSLayoutManager *self) {
    UIFLayoutState *state = objc_getAssociatedObject(self, &layoutStateKey);
    if (state == nil) {
        state = [[UIFLayoutState alloc] init];
        state->lastInserted = NSNotFound;
        objc_setAssociatedObject(self, &layoutStateKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [state release];
    }
    return state;
}

// The glyph fragments are sorted by glyph index, and by the position of their line, as the lines stack down. These
// helpers search them by entry number, so that a query about one place does not walk all the lines before it.
static inline NSGlyphFragment *fragmentAtEntry(NSLayoutManager *self, NSUInteger entry, NSRange *range) {
    NSRangeEnumerator state = {self->_glyphFragments, entry};
    NSGlyphFragment *fragment = NULL;
    NSRange ignore;
    if (!NSNextRangeEnumeratorEntry(&state, range != NULL ? range : &ignore, (void **) &fragment))
        return NULL;
    return fragment;
}

// The first entry whose glyph range ends after glyphIndex: the count when there is none.
static NSUInteger firstEntryEndingAfterGlyph(NSLayoutManager *self, NSUInteger glyphIndex) {
    NSUInteger low = 0, high = NSCountRangeEntries(self->_glyphFragments);
    while (low < high) {
        NSUInteger middle = low + (high - low) / 2;
        NSRange range;
        fragmentAtEntry(self, middle, &range);
        if (NSMaxRange(range) <= glyphIndex)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// The first entry whose line fragment rect ends below y: the count when there is none.
static NSUInteger firstEntryEndingBelowY(NSLayoutManager *self, CGFloat y, NSUInteger low, NSUInteger high) {
    while (low < high) {
        NSUInteger middle = low + (high - low) / 2;
        if (NSMaxY(fragmentAtEntry(self, middle, NULL)->rect) <= y)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// The glyphs from 0 to here have layout: layout is built from the start of the text on, line by line.
static NSUInteger laidOutGlyphEnd(NSLayoutManager *self) {
    NSUInteger count = NSCountRangeEntries(self->_glyphFragments);
    NSRange range = NSMakeRange(0, 0);
    if (count > 0)
        fragmentAtEntry(self, count - 1, &range);
    return NSMaxRange(range);
}

static CGFloat laidOutMaxY(NSLayoutManager *self) {
    NSUInteger count = NSCountRangeEntries(self->_glyphFragments);
    return count > 0 ? NSMaxY(fragmentAtEntry(self, count - 1, NULL)->rect) : 0;
}

// Drops the layout from the glyph at glyphIndex on, and the extra line fragment, which sits after the last line.
static void truncateLayout(NSLayoutManager *self, NSUInteger glyphIndex) {
    NSUInteger count = NSCountRangeEntries(self->_glyphFragments);
    NSUInteger first = firstEntryEndingAfterGlyph(self, glyphIndex);
    UIFLayoutState *state = layoutState(self);
    if (state->blockBounds != NULL) {
        CGFloat top = first < count ? NSMinY(fragmentAtEntry(self, first, NULL)->rect) : laidOutMaxY(self);
        truncateBlockRects(state->blockBounds, glyphIndex, top);
        truncateBlockRects(state->blockLayouts, glyphIndex, CGFLOAT_MAX);
    }
    while (count > first)
        NSRangeEntriesRemoveEntryAtIndex(self->_glyphFragments, --count);
    self->_extraLineFragmentRect = NSZeroRect;
    self->_extraLineFragmentUsedRect = NSZeroRect;
    self->_extraLineFragmentTextContainer = nil;
    state->containerFull = NO;
    if (glyphIndex == 0)
        self->_layoutInvalid = YES;
}

// Whether the typesetter can lay out a part of the text, below what is laid out before it.
static BOOL typesetterLaysOutParts(NSTypesetter *typesetter) {
    SEL layout = @selector(layoutGlyphsInLayoutManager:startingAtGlyphIndex:maxNumberOfLineFragments:nextGlyphIndex:);
    IMP imp = [typesetter methodForSelector: layout];
    return imp == [NSTypesetter instanceMethodForSelector: layout] ||
           imp == [NSATSTypesetter instanceMethodForSelector: layout] ||
           imp == [NSTypesetter_concrete instanceMethodForSelector: layout];
}

// Custom typesetter subclasses overriding line-fragment geometry or spacing hooks may adjust
// later paragraphs based on line count or row geometry, so incremental fragment shifting skips them.
static BOOL typesetterOverridesGeometryOrSpacing(NSTypesetter *typesetter) {
    Class base = [typesetter isKindOfClass: [NSATSTypesetter class]] ? [NSATSTypesetter class]
            : ([typesetter isKindOfClass: [NSTypesetter_concrete class]] ? [NSTypesetter_concrete class]
                                                                          : [NSTypesetter class]);
    SEL sels[4] = {
        @selector(getLineFragmentRect:usedRect:remainingRect:forStartingGlyphAtIndex:proposedRect:lineSpacing:paragraphSpacingBefore:paragraphSpacingAfter:),
        @selector(paragraphSpacingBeforeGlyphAtIndex:withProposedLineFragmentRect:),
        @selector(paragraphSpacingAfterGlyphAtIndex:withProposedLineFragmentRect:),
        @selector(lineSpacingAfterGlyphAtIndex:withProposedLineFragmentRect:),
    };
    int i;
    for (i = 0; i < 4; i++) {
        if ([typesetter methodForSelector: sels[i]] != [base instanceMethodForSelector: sels[i]])
            return YES;
    }
    return NO;
}

// QUIRK: screen fonts, with their whole-pixel advances, are the default only of programs linked against an SDK older
// than 10.8; a program linked against 10.8 or later gets exact advances, in its layout managers and so in
// -[NSString sizeWithAttributes:], boundingRect and cell sizes. Apple documents usesScreenFonts but not this.
// Evidence: black-box observation on macOS 10.14.4 and 27.3 of one program linked against SDK versions 10.7, 10.8,
// 10.14 and 27.0 (tier 2). Test: cocotron/tests/appkit-screen-font-metrics.m, built for both sides.
static BOOL usesScreenFontsByDefault(void) {
    return dyld_get_program_sdk_version() < 0x000a0800;
}

// The bits of NSLMFlags in the archives of the system. The typesetter behavior is not archived.
enum {
    UIFLayoutManagerAttachmentScaling = 0x3,
    UIFLayoutManagerBackgroundLayout = 0x4,
    UIFLayoutManagerShowsInvisibleCharacters = 0x8,
    UIFLayoutManagerShowsControlCharacters = 0x10,
    UIFLayoutManagerNoScreenFonts = 0x20,
    UIFLayoutManagerUsesFontLeading = 0x40,
    UIFLayoutManagerNonContiguousLayout = 0x80,
};

// Keys of our own for settings that NSLMFlags does not carry (or whose NSLMFlags bit reflects the archiving system).
// Written when the value is not the default.
static NSString *const kDefaultHyphenationKey = @"DarlingUsesDefaultHyphenation";
static NSString *const kScreenFontsKey = @"DarlingUsesScreenFonts";

- initWithCoder: (NSCoder *) coder {
    if (![coder allowsKeyedCoding]) {
        [self release];
        [NSException raise: NSInvalidArgumentException format: @"NSLayoutManager requires keyed coding"];
        return nil;
    }
    if ((self = [self init]) == nil)
        return nil;

    // The screen font bit says what the archiving system did; here it is a default of the system.
    int flags = [coder decodeIntForKey: @"NSLMFlags"];
    _defaultAttachmentScaling = flags & UIFLayoutManagerAttachmentScaling;
    _showsInvisibleCharacters = (flags & UIFLayoutManagerShowsInvisibleCharacters) != 0;
    _showsControlCharacters = (flags & UIFLayoutManagerShowsControlCharacters) != 0;
    [self setBackgroundLayoutEnabled: (flags & UIFLayoutManagerBackgroundLayout) != 0];
    [self setUsesFontLeading: (flags & UIFLayoutManagerUsesFontLeading) != 0];
    [self setAllowsNonContiguousLayout: (flags & UIFLayoutManagerNonContiguousLayout) != 0];
    if ([coder containsValueForKey: @"NSHyphenationFactor"])
        [self setHyphenationFactor: [coder decodeFloatForKey: @"NSHyphenationFactor"]];
    _usesDefaultHyphenation = [coder decodeBoolForKey: kDefaultHyphenationKey];
    if ([coder containsValueForKey: kScreenFontsKey])
        _doesNotUseScreenFonts = ![coder decodeBoolForKey: kScreenFontsKey];
    _delegate = [coder decodeObjectForKey: @"NSDelegate"];
    for (NSTextContainer *container in [coder decodeObjectForKey: @"NSTextContainers"]) {
        if ([_textContainers indexOfObjectIdenticalTo: container] != NSNotFound)
            continue;
        [_textContainers addObject: container];
        [container _darlingSetLayoutManagerFromArchive: self];
    }

    // Storage owns us. It can be absent when the manager was archived on its own.
    NSTextStorage *storage = [coder decodeObjectForKey: @"NSTextStorage"];
    [storage addLayoutManager: self];
    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    if (![coder allowsKeyedCoding])
        [NSException raise: NSInvalidArgumentException format: @"NSLayoutManager requires keyed coding"];
    int flags = (int) _defaultAttachmentScaling & UIFLayoutManagerAttachmentScaling;
    if ([self backgroundLayoutEnabled])
        flags |= UIFLayoutManagerBackgroundLayout;
    if (_showsInvisibleCharacters)
        flags |= UIFLayoutManagerShowsInvisibleCharacters;
    if (_showsControlCharacters)
        flags |= UIFLayoutManagerShowsControlCharacters;
    if (_doesNotUseScreenFonts)
        flags |= UIFLayoutManagerNoScreenFonts;
    if ([self usesFontLeading])
        flags |= UIFLayoutManagerUsesFontLeading;
    if ([self allowsNonContiguousLayout])
        flags |= UIFLayoutManagerNonContiguousLayout;
    [coder encodeInt: flags forKey: @"NSLMFlags"];
    if ([self hyphenationFactor] != 0)
        [coder encodeFloat: [self hyphenationFactor] forKey: @"NSHyphenationFactor"];
    if (_usesDefaultHyphenation)
        [coder encodeBool: YES forKey: kDefaultHyphenationKey];
    if ([self usesScreenFonts] != usesScreenFontsByDefault())
        [coder encodeBool: [self usesScreenFonts] forKey: kScreenFontsKey];
    [coder encodeObject: _textStorage forKey: @"NSTextStorage"];
    [coder encodeConditionalObject: _delegate forKey: @"NSDelegate"];
    [coder encodeObject: _textContainers forKey: @"NSTextContainers"];
}

- init {
    _doesNotUseScreenFonts = !usesScreenFontsByDefault();
    _defaultAttachmentScaling = NSImageScaleNone;
    _typesetter = [NSTypesetter new];
    _glyphGenerator = [[NSGlyphGenerator sharedGlyphGenerator] retain];
    _textContainers = [NSMutableArray new];
    _glyphFragments = NSCreateRangeToOwnedPointerEntries(2);
    _invalidFragments = NSCreateRangeToOwnedPointerEntries(2);
    _layoutInvalid = YES;
    _rectCacheCapacity = 16;
    _rectCacheCount = 0;
    _rectCache = NSZoneMalloc(NULL, sizeof(NSRect) * _rectCacheCapacity);
    return self;
}

- (void) dealloc {
    for (NSTextContainer *container in _textContainers)
        [container _darlingDetachFromLayoutManager: self];
    NSFreeRangeEntries(_rangeToTemporaryAttributes);
    _textStorage = nil;
    [_typesetter release];
    [_glyphGenerator release];
    [_textContainers release];
    [_textFont release];
    NSFreeRangeEntries(_glyphFragments);
    NSFreeRangeEntries(_invalidFragments);
    NSZoneFree(NULL, _rectCache);
    [super dealloc];
}

- (NSTextStorage *) textStorage {
    return [[_textStorage retain] autorelease];
}

- (NSGlyphGenerator *) glyphGenerator {
    return [[_glyphGenerator retain] autorelease];
}

- (NSTypesetter *) typesetter {
    return [[_typesetter retain] autorelease];
}

- delegate {
    return _delegate;
}

- (NSArray *) textContainers {
    return [[_textContainers retain] autorelease];
}

- (NSImageScaling) defaultAttachmentScaling {
    return _defaultAttachmentScaling;
}

- (void) setDefaultAttachmentScaling: (NSImageScaling) scaling {
    _defaultAttachmentScaling = scaling;
}

- (BOOL) usesDefaultHyphenation {
    return _usesDefaultHyphenation;
}

- (void) setUsesDefaultHyphenation: (BOOL) flag {
    _usesDefaultHyphenation = flag;
}

- (NSTextView *) firstTextView {
    for (NSTextContainer *container in _textContainers) {
        NSTextView *textView = [container textView];
        if (textView) {
            return textView;
        }
    }
    return nil;
}

- (NSTextView *) textViewForBeginningOfSelection {
    return [self firstTextView];
}

- (BOOL) layoutManagerOwnsFirstResponderInWindow: (NSWindow *) window {
    NSResponder *first = [window firstResponder];
    NSInteger i, count = [_textContainers count];

    for (i = 0; i < count; i++)
        if ([[_textContainers objectAtIndex: i] textView] == first)
            return YES;

    return NO;
}

- (void) setTextStorage: (NSTextStorage *) textStorage {

    if (textStorage == _textStorage) {
        return;
    }

    // The text storage owns the layout manager - so we can't retain
    _textStorage = textStorage;

    NSFreeRangeEntries(_rangeToTemporaryAttributes);

    _rangeToTemporaryAttributes = NSCreateRangeToCopiedObjectEntries(0);
    NSRangeEntryInsert(_rangeToTemporaryAttributes,
                       NSMakeRange(0, [_textStorage length]),
                       [NSDictionary dictionary]);

    forgetGlyphSequences(self);
    // The sizes belong to the glyphs of the old text.
    objc_setAssociatedObject(self, &attachmentSizesKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);

    truncateLayout(self, 0);
}

- (void) _textStorageIsGone: (NSTextStorage *) textStorage {
    if (_textStorage == textStorage)
        _textStorage = nil;
}

// Moves every layout manager of the current text storage, and their text views, to textStorage.
- (void) replaceTextStorage: (NSTextStorage *) textStorage {
    if (textStorage == nil)
        [NSException raise: NSInvalidArgumentException
                    format: @"-[NSLayoutManager replaceTextStorage:] nil text storage"];
    if (textStorage == _textStorage)
        return;

    NSTextStorage *oldStorage = [_textStorage retain];
    // Nib-loaded text views add their shared layout manager once each, so the old list can repeat it.
    NSMutableArray *layoutManagers = [NSMutableArray array];
    for (NSLayoutManager *layoutManager in [oldStorage layoutManagers]) {
        if ([layoutManagers indexOfObjectIdenticalTo: layoutManager] == NSNotFound)
            [layoutManagers addObject: layoutManager];
    }
    if ([layoutManagers indexOfObjectIdenticalTo: self] == NSNotFound)
        [layoutManagers addObject: self];

    for (NSLayoutManager *layoutManager in layoutManagers) {
        [textStorage addLayoutManager: layoutManager];
        [oldStorage removeLayoutManager: layoutManager];
        [layoutManager _updateTextViewsForTextStorage: textStorage];
    }
    [oldStorage release];
}

- (void) _updateTextViewsForTextStorage: (NSTextStorage *) textStorage {
    NSUInteger length = [textStorage length];
    for (NSTextContainer *container in [self textContainers]) {
        NSTextView *textView = [container textView];
        [textView _setTextStorage: textStorage];
        NSRange selection = [textView selectedRange];
        if (textView && NSMaxRange(selection) > length)
            [textView setSelectedRange: NSMakeRange(MIN(selection.location, length), 0)];
    }
    [self invalidateDisplayForCharacterRange: NSMakeRange(0, length)];
    // sizeToFit measures the text: with no storage there is none to measure.
    if (textStorage != nil)
        [self _sizeTextViews];
}

- (void) setGlyphGenerator: (NSGlyphGenerator *) generator {
    generator = [generator retain];
    [_glyphGenerator release];
    _glyphGenerator = generator;
}

- (void) setTypesetter: (NSTypesetter *) typesetter {
    if (_typesetter == typesetter)
        return;
    typesetter = typesetter != nil ? [typesetter retain] : [[NSATSTypesetter alloc] init];
    [_typesetter release];
    _typesetter = typesetter;
    truncateLayout(self, 0);
}

// QUIRK: the layout manager and its typesetter each have a behavior: neither setter changes the other's, and a new layout
// manager has the 10.4 one, which is also what NSTypesetterLatestBehavior sets. Not documented. Evidence: black-box
// observation on macOS 10.14.4 and 27.3 (tier 2), where the lines of plain text are also as tall with each of them.
// Test: cocotron's tests/appkit-text-system-apis.m
- (NSTypesetterBehavior) typesetterBehavior {
    NSInteger behavior = layoutState(self)->behaviorPlusOne;
    return behavior != 0 ? behavior - 1 : NSTypesetterBehavior_10_4;
}

- (void) setTypesetterBehavior: (NSTypesetterBehavior) behavior {
    if (behavior < NSTypesetterOriginalBehavior || behavior > NSTypesetterBehavior_10_4)
        behavior = NSTypesetterBehavior_10_4;
    layoutState(self)->behaviorPlusOne = behavior + 1;
}

- (float) hyphenationFactor {
    return [_typesetter hyphenationFactor];
}

- (void) setHyphenationFactor: (float) factor {
    [_typesetter setHyphenationFactor: factor];
}

- (void) setDelegate: delegate {
    _delegate = delegate;
}

- (BOOL) usesScreenFonts {
    return !_doesNotUseScreenFonts;
}

- (void) setUsesScreenFonts: (BOOL) yorn {
    if (yorn == [self usesScreenFonts])
        return;
    _doesNotUseScreenFonts = !yorn;
    forgetGlyphSequences(self);

    // The glyph advances, and with them the line fragments, depend on the fonts used for layout.
    NSRange all = NSMakeRange(0, [_textStorage length]);
    if (all.length > 0) {
        [self invalidateLayoutForCharacterRange: all isSoft: NO actualCharacterRange: NULL];
        [self invalidateDisplayForCharacterRange: all];
    }
}

// The font the layout, the glyph rects and the drawing use for a font of the
// text. With usesScreenFonts, that is the font's screen variant, which lays
// out with the advances macOS uses on screen (whole pixels up to 16 pt, exact
// above); otherwise the font itself, with exact advances.
- (NSFont *) _layoutFontForFont: (NSFont *) font {
    if ([font respondsToSelector: @selector(_wrappedFont)])
        font = [(id) font _wrappedFont];
    if (font == nil || _doesNotUseScreenFonts)
        return font;
    NSFont *screenFont = [font screenFontWithRenderingMode: NSFontDefaultRenderingMode];
    return screenFont != nil ? screenFont : font;
}

- (NSFont *) substituteFontForFont: (NSFont *) font {
    return [self _layoutFontForFont: font];
}

- (void) textContainerChangedTextView: (NSTextContainer *) container {
    if ([_textContainers indexOfObjectIdenticalTo: container] != NSNotFound) {
        [self textContainerChangedGeometry: container];
        [[container textView] setNeedsDisplay: YES];
    }
}

- (BOOL) showsControlCharacters {
    return _showsControlCharacters;
}

- (void) setShowsControlCharacters: (BOOL) flag {
    _showsControlCharacters = flag;
}

- (BOOL) showsInvisibleCharacters {
    return _showsInvisibleCharacters;
}

- (void) setShowsInvisibleCharacters: (BOOL) flag {
    _showsInvisibleCharacters = flag;
}

- (BOOL) usesFontLeading {
    return _usesFontLeading;
}

- (void) setUsesFontLeading: (BOOL) flag {
    _usesFontLeading = flag;
}

- (BOOL) backgroundLayoutEnabled {
    return _backgroundLayoutEnabled;
}

- (void) setBackgroundLayoutEnabled: (BOOL) flag {
    _backgroundLayoutEnabled = flag;
}

- (NSFont *) textFont {
    return _textFont;
}

- (void) setTextFont: (NSFont *) font {
    [_textFont autorelease];
    _textFont = [font retain];
}

// Only the last container truncates a line because the next one does not fit its height.
static void relayoutTruncatingContainer(NSLayoutManager *self, NSTextContainer *container) {
    if (UIFIsTruncatingLineBreakMode([container lineBreakMode]))
        [self textContainerChangedGeometry: container];
}

- (void) addTextContainer: (NSTextContainer *) container {
    NSTextContainer *last = [_textContainers lastObject];
    [_textContainers addObject: container];
    [container setLayoutManager: self];
    layoutState(self)->containerFull = NO;
    if (last != nil)
        relayoutTruncatingContainer(self, last);
}

- (void) removeTextContainerAtIndex: (NSUInteger) index {
    NSTextContainer *container = [_textContainers objectAtIndex: index];
    [self textContainerChangedGeometry: container];
    [container _darlingDetachFromLayoutManager: self];
    [_textContainers removeObjectAtIndex: index];
    if (index != 0 && index == [_textContainers count])
        relayoutTruncatingContainer(self, [_textContainers lastObject]);
}

- (void) insertTextContainer: (NSTextContainer *) container
                     atIndex: (NSUInteger) index
{
    NSTextContainer *last = [_textContainers lastObject];
    [_textContainers insertObject: container atIndex: index];
    [container setLayoutManager: self];
    [self textContainerChangedGeometry: container];
    if (last != nil && index == [_textContainers count] - 1)
        relayoutTruncatingContainer(self, last);
}

- (void) insertGlyph: (NSGlyph) glyph
          atGlyphIndex: (NSUInteger) glyphIndex
        characterIndex: (NSUInteger) characterIndex
{
}

- (void) replaceGlyphAtIndex: (NSUInteger) glyphIndex
                   withGlyph: (NSGlyph) glyph
{
}

- (void) deleteGlyphsInRange: (NSRange) glyphRange {
}

- (void) setCharacterIndex: (NSUInteger) characterIndex
           forGlyphAtIndex: (NSUInteger) glyphIndex
{
}

- (void) setNotShownAttribute: (BOOL) notShown
              forGlyphAtIndex: (NSUInteger) glyphIndex
{
}

static NSMutableDictionary *attachmentSizes(NSLayoutManager *self, BOOL create) {
    NSMutableDictionary *sizes = objc_getAssociatedObject(self, &attachmentSizesKey);
    if (sizes == nil && create) {
        sizes = [NSMutableDictionary dictionary];
        objc_setAssociatedObject(self, &attachmentSizesKey, sizes, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return sizes;
}

// After an edit that replaced `oldRange` (in the string as it was) with text `delta` longer: the sizes of glyphs the
// edit replaced are dropped, because layout sets them again, and the glyphs after it move along.
static void adjustAttachmentSizes(NSLayoutManager *self, NSRange oldRange, NSInteger delta) {
    NSMutableDictionary *sizes = attachmentSizes(self, NO);
    if ([sizes count] == 0)
        return;
    NSMutableDictionary *adjusted = [NSMutableDictionary dictionary];
    for (NSNumber *key in sizes) {
        NSUInteger glyphIndex = [key unsignedIntegerValue];
        if (glyphIndex < oldRange.location)
            [adjusted setObject: [sizes objectForKey: key] forKey: key];
        else if (glyphIndex >= NSMaxRange(oldRange))
            [adjusted setObject: [sizes objectForKey: key]
                         forKey: [NSNumber numberWithUnsignedInteger: glyphIndex + delta]];
    }
    objc_setAssociatedObject(self, &attachmentSizesKey, adjusted, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (void) setAttachmentSize: (NSSize) size forGlyphRange: (NSRange) glyphRange {
    if (NSMaxRange(glyphRange) > [self numberOfGlyphs])
        [NSException raise: NSRangeException
                    format: @"-[NSLayoutManager setAttachmentSize:forGlyphRange:]: range %@ beyond the %lu glyphs",
                            NSStringFromRange(glyphRange), (unsigned long) [self numberOfGlyphs]];
    if (glyphRange.length == 0)
        return;
    NSMutableDictionary *sizes = attachmentSizes(self, YES);
    NSValue *value = [NSValue valueWithSize: size];
    for (NSUInteger i = glyphRange.location; i < NSMaxRange(glyphRange); i++)
        [sizes setObject: value forKey: [NSNumber numberWithUnsignedInteger: i]];
}

- (NSSize) attachmentSizeForGlyphAtIndex: (NSUInteger) glyphIndex {
    NSValue *value = [attachmentSizes(self, NO) objectForKey: [NSNumber numberWithUnsignedInteger: glyphIndex]];
    return value != nil ? [value sizeValue] : NSMakeSize(-1, -1);
}

- (void) setDrawsOutsideLineFragment: (BOOL) drawsOutside
                     forGlyphAtIndex: (NSUInteger) glyphIndex
{
}

#pragma mark NSGlyphStorage

// The layout options NSGlyphStorage documents as a bit mask (NSGlyphGenerator.h):
// NSShowControlGlyphs (1 << 0), NSShowInvisibleGlyphs (1 << 1) and
// NSWantsBidiLevels (1 << 2). They are named here because our
// NSGlyphGenerator.h does not declare them yet; replace them with the public
// names once the header declaring them is in the submodule.
enum {
    UIFLayoutOptionShowControlGlyphs = (1 << 0),
    UIFLayoutOptionShowInvisibleGlyphs = (1 << 1),
};

- (NSAttributedString *) attributedString {
    return [self textStorage];
}

// QUIRK: NSWantsBidiLevels is never part of the answer. The documentation does not say when a layout manager sets it.
// Evidence (tier 2): black-box observation on macOS 26.7.3 and Mac OS X 10.14.4 (x86_64): a layout manager with a text
// storage answers 0 by default, 1 with showsControlCharacters, 2 with showsInvisibleCharacters and 3 with both, never 4.
// Test: uifoundation_layoutmanager_glyph_storage.m, the CHECKs on layoutOptions.
- (NSUInteger) layoutOptions {
    NSUInteger options = 0;

    if ([self showsControlCharacters])
        options |= UIFLayoutOptionShowControlGlyphs;
    if ([self showsInvisibleCharacters])
        options |= UIFLayoutOptionShowInvisibleGlyphs;
    return options;
}

// Known gap, not macOS behaviour (there the glyphs are inserted): -insertGlyphs:length:forStartingGlyphAtIndex:characterIndex: is
// documented as a bulk insert into the glyph cache. This layout manager has no
// glyph cache (glyph i is always character i, produced from the font on
// demand), so the glyphs are accepted and dropped, like
// -insertGlyph:atGlyphIndex:characterIndex:. This is a deliberate gap in the
// documented contract with no evidence tier, not an observed behaviour of the
// original; it can go once a glyph cache exists.
// Test: uifoundation_layoutmanager_glyph_storage.m, the CHECKs "glyphs
// unchanged by the no-op members" and "numberOfGlyphs unchanged" (in-range
// calls only).
- (void) insertGlyphs: (const NSGlyph *) glyphs
                         length: (NSUInteger) length
        forStartingGlyphAtIndex: (NSUInteger) glyphIndex
                 characterIndex: (NSUInteger) characterIndex
{
}

// Known gap, not macOS behaviour: the attributes of a glyph (soft, elastic, bidirectional level, inscription) cannot be
// set, like -setNotShownAttribute:forGlyphAtIndex:. They are what the glyph generator gives the glyph. An attribute of a
// subclass is the subclass's to keep, as documented.
- (void) setIntAttribute: (NSInteger) intAttribute
                   value: (NSInteger) value
         forGlyphAtIndex: (NSUInteger) glyphIndex
{
}

// QUIRK: -1 for an attribute that is not one of the system's and for a glyph past the end, whatever was set before. Not
// documented. Evidence: black-box observation on macOS 10.14.4 and 27.3 (tier 2).
// Test: cocotron's tests/appkit-text-system-apis.m
- (NSInteger) intAttribute: (NSInteger) attribute forGlyphAtIndex: (NSUInteger) glyphIndex {
    if (glyphIndex >= [self numberOfGlyphs])
        return -1;
    switch (attribute) {
        case NSGlyphAttributeSoft:
        case NSGlyphAttributeInscribe:
            return 0;
        case NSGlyphAttributeElastic:
            return [[_textStorage string] characterAtIndex: [self characterIndexForGlyphAtIndex: glyphIndex]] == ' ';
        case NSGlyphAttributeBidiLevel: {
            unsigned char level = 0;
            [self getGlyphsInRange: NSMakeRange(glyphIndex, 1) glyphs: NULL characterIndexes: NULL
                 glyphInscriptions: NULL elasticBits: NULL bidiLevels: &level];
            return level;
        }
        default:
            return -1;
    }
}

- (_UIFGlyphSequence *) _glyphSequenceAtCharacterIndex: (NSUInteger) charIndex {
    _UIFSequenceCache *cache = objc_getAssociatedObject(self, &sequencesKey);
    if (cache == nil) {
        cache = [[[_UIFSequenceCache alloc] init] autorelease];
        cache->_paragraphs = [[NSMutableDictionary alloc] init];
        objc_setAssociatedObject(self, &sequencesKey, cache, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (!NSLocationInRange(charIndex, cache->_last)) {
        if (charIndex >= [_textStorage length])
            return nil;
        NSRange paragraph = [[_textStorage string] paragraphRangeForRange: NSMakeRange(charIndex, 0)];
        NSNumber *key = [NSNumber numberWithUnsignedInteger: paragraph.location];
        id sequences = [cache->_paragraphs objectForKey: key];
        if (sequences == nil) {
            sequences = _UIFGlyphSequencesInParagraph(_textStorage, paragraph, self);
            if (sequences == nil)
                sequences = [NSNull null];
            [cache->_paragraphs setObject: sequences forKey: key];
        }
        cache->_last = paragraph;
        cache->_lastSequences = sequences == [NSNull null] ? nil : sequences;
    }
    // They are in order, and a paragraph of a script that joins its letters has many.
    NSUInteger low = 0, high = [cache->_lastSequences count];
    while (low < high) {
        NSUInteger middle = (low + high) / 2;
        _UIFGlyphSequence *sequence = [cache->_lastSequences objectAtIndex: middle];
        if (charIndex < sequence->_range.location)
            high = middle;
        else if (charIndex >= NSMaxRange(sequence->_range))
            low = middle + 1;
        else
            return sequence;
    }
    return nil;
}

- (NSUInteger) numberOfGlyphs {
    return [_textStorage length];
}

// The typesetter takes back the fragments of the line it is laying out when a word turns out to need the next line. They
// are the ones it set last, which are not the last entries when it relays out paragraphs in the middle of the layout.
- (void) _rollbackLatestFragment {
    UIFLayoutState *state = layoutState(self);
    NSUInteger count = NSCountRangeEntries(_glyphFragments);
    NSUInteger entry = NSNotFound;
    NSRange range = NSMakeRange(0, 0);
    if (state->lastInserted != NSNotFound) {
        entry = firstEntryEndingAfterGlyph(self, state->lastInserted);
        if (entry < count)
            fragmentAtEntry(self, entry, &range);
        if (entry >= count || range.location != state->lastInserted)
            entry = NSNotFound;
    }
    if (entry == NSNotFound || count == 0)
        [NSException raise: NSInternalInconsistencyException
                    format: @"-[NSLayoutManager _rollbackLatestFragment]: no line fragment was set before"];
    NSRangeEntriesRemoveEntryAtIndex(_glyphFragments, entry);
    state->lastInserted = NSNotFound;
    if (entry > 0) {
        fragmentAtEntry(self, entry - 1, &range);
        state->lastInserted = range.location;
    }
}

- (NSTextContainer *) _laidTextContainerBeforeGlyphAtIndex: (NSUInteger) index
                                                lineCount: (NSUInteger *) lineCount
                                            endsContainer: (BOOL *) endsContainer {
    NSGlyphFragment *fragment = index != 0 ? fragmentAtGlyphIndex(self, index - 1, NULL) : NULL;
    if (fragment == NULL)
        return nil;
    *lineCount = fragment->containerLineCount;
    *endsContainer = fragment->endsContainer;
    return fragment->container;
}

- (void) _setContainerLineCount: (NSUInteger) lineCount lastGlyph: (NSUInteger) glyphIndex {
    NSGlyphFragment *fragment = fragmentAtGlyphIndex(self, glyphIndex, NULL);
    if (fragment != NULL)
        fragment->containerLineCount = lineCount;
}

- (void) _setContainerEndAtGlyphIndex: (NSUInteger) glyphIndex closed: (BOOL) closed {
    NSGlyphFragment *fragment = fragmentAtGlyphIndex(self, glyphIndex, NULL);
    if (fragment != NULL)
        fragment->endsContainer = closed;
}

- (void) _finishedLayoutWithFullContainers {
    layoutState(self)->containerFull = YES;
}

- (NSFont *) _fontForGlyphRange: (NSRange) glyphRange {
    NSRange characterRange = [self characterRangeForGlyphRange: glyphRange
                                              actualGlyphRange: NULL];
    NSDictionary *attributes =
            [_textStorage attributesAtIndex: characterRange.location
                             effectiveRange: NULL];

    return [self _layoutFontForFont: NSFontAttributeInDictionary(attributes)];
}

#define DEBUG_LM_LAYOUT 0

- (_UIFKerning) _kerningForGlyphRange: (NSRange) glyphRange {
    NSRange characterRange = [self characterRangeForGlyphRange: glyphRange actualGlyphRange: NULL];
    return _UIFKerningForAttributes([_textStorage attributesAtIndex: characterRange.location effectiveRange: NULL]);
}

// The first character of a sequence has its glyph, the others have none.
- (void) _replaceGlyphs: (NSGlyph *) glyphs ofSequencesInRange: (NSRange) range {
    for (NSUInteger i = 0; i < range.length; i++) {
        _UIFGlyphSequence *sequence = [self _glyphSequenceAtCharacterIndex: range.location + i];
        if (sequence != nil)
            glyphs[i] = range.location + i == sequence->_range.location ? sequence->_glyphs[0] : NSNullGlyph;
    }
}

- (NSUInteger) getGlyphs: (NSGlyph *) glyphs range: (NSRange) glyphRange {

#if DEBUG_LM_LAYOUT
    NSLog(@"getGlyphs: %p range: %@", glyphs, NSStringFromRange(glyphRange));
#define DEBUG_getGlyphs_range 0
#endif

    NSRange characterRange = [self characterRangeForGlyphRange: glyphRange
                                              actualGlyphRange: NULL];
    NSFont *font = [self _fontForGlyphRange: glyphRange];
    unichar buffer[characterRange.length];

    [[_textStorage string] getCharacters: buffer range: characterRange];
    [font getGlyphs: glyphs
            forCharacters: buffer
                   length: characterRange.length];
    [self _replaceGlyphs: glyphs ofSequencesInRange: characterRange];

#if DEBUG_getGlyphs_range
    NSLog(@"returning %u", glyphRange.length);
#endif

    return glyphRange.length;
}

- (NSUInteger) getOrderedGlyphs: (NSGlyph *) glyphs
                          range: (NSRange) glyphRange
                      baseLevel: (uint8_t) baseLevel
                          order: (NSUInteger *) order
{

#if DEBUG_LM_LAYOUT
    NSLog(@"getOrderedGlyphs: %p range: %@ baseLevel: %u order: %p", glyphs,
          NSStringFromRange(glyphRange), baseLevel, order);
#define DEBUG_getOrderedGlyphs_range_baseLevel_order 0
#endif

    uint8_t bidiLevels[glyphRange.length];
    NSUInteger result = [self getGlyphsInRange: glyphRange
                                        glyphs: NULL
                              characterIndexes: NULL
                             glyphInscriptions: NULL
                                   elasticBits: NULL
                                    bidiLevels: bidiLevels];
    BOOL needsOrdering = baseLevel & 1;

    for (NSInteger i = 0; i < glyphRange.length && !needsOrdering; i++) {
        if (bidiLevels[i] & 1) {
            needsOrdering = YES;
            break;
        }
    }
    if (order) {
        for (NSInteger i = 0; i < glyphRange.length; i++) {
            order[i] = i;
        }
    }
    if (needsOrdering) {
        // Reorder the chars & do mirroring, and get the glyphs from that result

        // Get the char for the range
        NSRange characterRange = [self characterRangeForGlyphRange: glyphRange
                                                  actualGlyphRange: NULL];
        unichar buffer[characterRange.length];
        [[_textStorage string] getCharacters: buffer range: characterRange];

        NSUInteger visual[characterRange.length];
        for (NSUInteger i = 0; i < characterRange.length; i++) {
            visual[i] = i;
        }
        NSBidiHelperReorder(visual, buffer, bidiLevels, characterRange.length);
        NSBidiHelperMirror(buffer, bidiLevels, characterRange.length);

        NSFont *font = [self _fontForGlyphRange: glyphRange];
        NSGlyph logical[characterRange.length];
        result = [font getGlyphs: logical
                   forCharacters: buffer
                          length: characterRange.length];
        [self _replaceGlyphs: logical ofSequencesInRange: characterRange];
        for (NSUInteger i = 0; i < characterRange.length; i++) {
            glyphs[i] = logical[visual[i]];
            if (order) {
                order[i] = visual[i];
            }
        }
    } else {
        result = [self getGlyphs: glyphs range: glyphRange];
    }
    return result;
}

- (NSUInteger) getGlyphsInRange: (NSRange) range
                         glyphs: (NSGlyph *) glyphs
               characterIndexes: (NSUInteger *) charIndexes
              glyphInscriptions: (NSGlyphInscription *) inscriptions
                    elasticBits: (BOOL *) elasticBits
{

#if DEBUG_LM_LAYOUT
    NSLog(@"getGlyphsInRange: %@ glyphs: p characterIndexes: %p "
          @"glyphInscriptions: %p elasticBits: %p",
          NSStringFromRange(range), glyphs, charIndexes, inscriptions,
          elasticBits);
#endif

    return [self getGlyphsInRange: range
                           glyphs: glyphs
                 characterIndexes: charIndexes
                glyphInscriptions: inscriptions
                      elasticBits: elasticBits
                       bidiLevels: NULL];
}

- (NSUInteger) getGlyphsInRange: (NSRange) range
                         glyphs: (NSGlyph *) glyphs
               characterIndexes: (NSUInteger *) charIndexes
              glyphInscriptions: (NSGlyphInscription *) inscriptions
                    elasticBits: (BOOL *) elasticBits
                     bidiLevels: (unsigned char *) bidiLevels
{

#if DEBUG_LM_LAYOUT
    NSLog(@"getGlyphsInRange: %@ glyphs: p characterIndexes: %p "
          @"glyphInscriptions: %p elasticBits: %p bidiLevels: %p",
          NSStringFromRange(range), glyphs, charIndexes, inscriptions,
          elasticBits, bidiLevels);
#endif

    NSUInteger result = 0;
    if (glyphs) {
        result = [self getGlyphs: glyphs range: range];
    }
    // Actually ask to the typesetter for anything else - it's the one knowing
    // all the dirty details
    [_typesetter getGlyphsInRange: range
                           glyphs: NULL
                 characterIndexes: charIndexes
                glyphInscriptions: inscriptions
                      elasticBits: elasticBits
                       bidiLevels: bidiLevels];
    return result;
}

- (NSTextContainer *) textContainerForGlyphAtIndex: (NSUInteger) glyphIndex
                                    effectiveRange:
                                            (NSRangePointer) effectiveGlyphRange
{

#if DEBUG_LM_LAYOUT
    NSLog(@"textContainerForGlyphAtIndex: %u effectiveRange: %p", glyphIndex,
          effectiveGlyphRange);
#define DEBUG_textContainerForGlyphAtIndex_effectiveRange 0
#endif

    [self validateGlyphsAndLayoutForGlyphRange: NSMakeRange(glyphIndex, 1)];
    NSGlyphFragment *fragment =
            lineFragmentAtGlyphIndex(self, glyphIndex, glyphIndex < [self numberOfGlyphs] ? effectiveGlyphRange : NULL);
    if (fragment == NULL) {

#if DEBUG_textContainerForGlyphAtIndex_effectiveRange
        NSLog(@"no fragment found - bailing...");
#endif

        return nil;
    }

    if (effectiveGlyphRange) {
        *effectiveGlyphRange =
                [self _currentGlyphRangeForTextContainer: fragment->container];
    }

#if DEBUG_textContainerForGlyphAtIndex_effectiveRange
    NSLog(@"found container: %@", fragment->container);
#endif

    return fragment->container;
}

- (NSRect) lineFragmentRectForGlyphAtIndex: (NSUInteger) glyphIndex
                            effectiveRange: (NSRangePointer) effectiveGlyphRange
{

#if DEBUG_LM_LAYOUT
    NSLog(@"lineFragmentRectForGlyphAtIndex: %u effectiveRange: %p", glyphIndex,
          effectiveGlyphRange);
#define DEBUG_lineFragmentRectForGlyphAtIndex_effectiveRange 0
#endif

    [self validateGlyphsAndLayoutForGlyphRange: NSMakeRange(glyphIndex, 1)];
    NSGlyphFragment *fragment =
            lineFragmentAtGlyphIndex(self, glyphIndex, effectiveGlyphRange);

    if (fragment == NULL) {

#if DEBUG_lineFragmentRectForGlyphAtIndex_effectiveRange
        NSLog(@"fragment not found returning zero rect");
#endif

        return NSZeroRect;
    }

#if DEBUG_lineFragmentRectForGlyphAtIndex_effectiveRange
    NSLog(@"returning rect: %@", NSStringFromRect(fragment->rect));
#endif

    return fragment->rect;
}

// The advance of a glyph; an attachment is as wide as it was laid out, whatever the advance of its glyph is.
static CGFloat glyphAdvance(NSLayoutManager *self, NSFont *font, _UIFKerning kerning, NSDictionary *attachmentSizes,
                            NSUInteger glyphIndex, NSGlyph glyph, NSGlyph previousGlyph) {
    _UIFGlyphSequence *sequence = [self _glyphSequenceAtCharacterIndex: glyphIndex];
    if (sequence != nil)
        return glyphIndex == sequence->_range.location ? _UIFKernedAdvance(kerning, sequence->_width) : 0;
    if ([attachmentSizes count] > 0) {
        NSValue *size = [attachmentSizes objectForKey: [NSNumber numberWithUnsignedInteger: glyphIndex]];
        if (size != nil)
            return [size sizeValue].width;
    }
    return _UIFGlyphAdvance(font, kerning, glyph == NSControlGlyph ? NSNullGlyph : glyph, previousGlyph);
}

// A synthetic glyph uses the line's first font, including its screen advances. CoreText supplies a missing ellipsis.
static CGFloat ellipsisForFont(NSFont *font, CGGlyph *glyph, CTFontRef *fallback) {
    unichar character = 0x2026;
    NSGlyph primary = NSNullGlyph;
    *glyph = 0;
    *fallback = NULL;
    if (font == nil)
        return 0;
    [font getGlyphs: &primary forCharacters: &character length: 1];
    if (primary != NSNullGlyph && primary != NSControlGlyph) {
        *glyph = primary;
        return [font advancementForGlyph: primary].width;
    }
    NSString *string = [NSString stringWithCharacters: &character length: 1];
    *fallback = CTFontCreateForString((CTFontRef) font, (CFStringRef) string, CFRangeMake(0, 1));
    if (*fallback == NULL)
        return 0;
    CTFontGetGlyphsForCharacters(*fallback, &character, glyph, 1);
    CGSize advance = CGSizeZero;
    if (*glyph != 0)
        CTFontGetAdvancesForGlyphs(*fallback, kCTFontOrientationHorizontal, glyph, &advance, 1);
    return advance.width;
}

typedef struct {
    NSLayoutManager *manager;
    NSTypesetter *typesetter;
    NSString *string;
    NSDictionary *attachments;
    CGFloat left;
    CGFloat right;
} UIFTruncationContext;

static CGFloat truncationAdvance(UIFTruncationContext *context, NSUInteger index, CGFloat pen,
                                 NSGlyph previous, NSGlyph *glyph) {
    NSLayoutManager *manager = context->manager;
    NSTextStorage *storage = [manager textStorage];
    NSDictionary *attributes = [storage attributesAtIndex: index effectiveRange: NULL];
    unichar character = [context->string characterAtIndex: index];
    *glyph = NSNullGlyph;
    if (character == '\t') {
        NSParagraphStyle *style = [attributes objectForKey: NSParagraphStyleAttributeName] ?: [NSParagraphStyle defaultParagraphStyle];
        CGFloat x = context->left + pen;
        NSTextTab *tab = [context->typesetter textTabForGlyphLocation: x writingDirection: [style baseWritingDirection]
                                                       maxLocation: context->right];
        CGFloat interval = [style defaultTabInterval];
        CGFloat stop = tab != nil ? [tab location] : interval > 0 ? (floor(x / interval) + 1) * interval : x;
        return MAX(stop - x, 0);
    }
    if (character == NSAttachmentCharacter) {
        NSTextAttachment *attachment = [attributes objectForKey: NSAttachmentAttributeName];
        id<NSTextAttachmentCell> cell = [attachment attachmentCell];
        CGRect bounds;
        NSSize size = NSTextAttachmentLayoutBounds(attachment, cell, attributes, index, &bounds)
                ? NSSizeFromCGSize(bounds.size) : [cell cellSize];
        [manager setAttachmentSize: size forGlyphRange: NSMakeRange(index, 1)];
        return size.width;
    }
    [manager getGlyphs: glyph range: NSMakeRange(index, 1)];
    NSFont *font = [context->typesetter substituteFontForFont: NSFontAttributeInDictionary(attributes)];
    return glyphAdvance(manager, font, _UIFKerningForAttributes(attributes), context->attachments, index, *glyph, previous);
}

static UIFLineCluster truncationCluster(void *data, size_t index, size_t lower, size_t upper, double pen) {
    UIFTruncationContext *context = data;
    _UIFGlyphSequence *sequence = [context->manager _glyphSequenceAtCharacterIndex: index];
    NSRange cluster = sequence != nil ? sequence->_range : [context->string rangeOfComposedCharacterSequenceAtIndex: index];
    NSUInteger start = MAX(cluster.location, lower), end = MIN(NSMaxRange(cluster), upper);
    NSGlyph previous = NSNullGlyph;
    CGFloat width = 0;
    bool space = true;
    for (NSUInteger i = start; i < end; i++) {
        unichar character = [context->string characterAtIndex: i];
        space = space && (character == ' ' || character == '\t');
        NSGlyph glyph;
        width += truncationAdvance(context, i, pen + width, previous, &glyph);
        previous = glyph;
    }
    UIFLineCluster result = {start, end, MAX(width, 0), space};
    return result;
}

typedef struct {
    NSRange range;
    CGFloat width;
    CGFloat x;
} UIFTruncatedRun;

- (NSUInteger) _truncateLine: (NSRange) line availableRect: (NSRect) available mode: (NSLineBreakMode) mode
                    alignment: (NSTextAlignment) alignment baseLevel: (uint8_t) baseLevel
                     baseline: (CGFloat) baseline typesetter: (NSTypesetter *) typesetter {
    NSString *string = [_textStorage string];
    NSUInteger end, contentsEnd;
    [string getLineStart: NULL end: &end contentsEnd: &contentsEnd forRange: NSMakeRange(line.location, 0)];
    if (NSMaxRange(line) >= contentsEnd)
        return NSMaxRange(line);

    NSGlyphFragment *first = fragmentAtGlyphIndex(self, line.location, NULL);
    NSTextContainer *container = first->container;
    NSRect rect = first->rect;
    NSRect used = first->usedRect;
    // The typesetter's available width already excludes insets and indents.
    CGFloat padding = [container lineFragmentPadding];
    UIFTruncationContext context = {self, typesetter, string, attachmentSizes(self, NO),
                                    NSMinX(available) - padding, NSMaxX(available) - padding};

    NSFont *font = [typesetter substituteFontForFont:
            NSFontAttributeInDictionary([_textStorage attributesAtIndex: line.location effectiveRange: NULL])];
    CGGlyph glyph;
    CTFontRef fallback;
    CGFloat ellipsisWidth = ellipsisForFont(font, &glyph, &fallback);
    if (fallback != NULL)
        CFRelease(fallback);

    UIFHiddenLineRange cut = UIFChooseHiddenLineRange(line.location, contentsEnd, NSWidth(available) - ellipsisWidth,
            mode != NSLineBreakByTruncatingHead, mode != NSLineBreakByTruncatingTail, truncationCluster, &context);
    NSRange hidden = NSMakeRange(cut.start, cut.end - cut.start);
    NSRange fullLine = NSMakeRange(line.location, end - line.location);
    NSMutableData *runData = [NSMutableData data];
    NSMutableData *levelData = [NSMutableData data];
    CGFloat width = 0;
    for (NSUInteger index = line.location; index < end;) {
        uint8_t level = baseLevel;
        CGFloat advance = 0;
        NSUInteger next;
        if (index == hidden.location) {
            next = NSMaxRange(hidden);
            advance = ellipsisWidth;
        } else if (index >= contentsEnd) {
            next = end;
        } else {
            NSRange attributes;
            [_textStorage attributesAtIndex: index effectiveRange: &attributes];
            NSUInteger stop = MIN(NSMaxRange(attributes), index < hidden.location ? hidden.location : contentsEnd);
            [typesetter getGlyphsInRange: NSMakeRange(index, 1) glyphs: NULL characterIndexes: NULL
                       glyphInscriptions: NULL elasticBits: NULL bidiLevels: &level];
            NSGlyph previous = NSNullGlyph;
            next = index;
            do {
                NSGlyph current;
                advance += truncationAdvance(&context, next, width + advance, previous, &current);
                BOOL endsRun = current == NSControlGlyph || [string characterAtIndex: next] == '\t' ||
                        [string characterAtIndex: next] == NSAttachmentCharacter;
                next++;
                if (endsRun || next == stop)
                    break;
                uint8_t nextLevel = baseLevel;
                [typesetter getGlyphsInRange: NSMakeRange(next, 1) glyphs: NULL characterIndexes: NULL
                           glyphInscriptions: NULL elasticBits: NULL bidiLevels: &nextLevel];
                if (nextLevel != level)
                    break;
                previous = current;
            } while (next < stop);
        }
        UIFTruncatedRun run = {NSMakeRange(index, next - index), advance, 0};
        [runData appendBytes: &run length: sizeof(run)];
        [levelData appendBytes: &level length: sizeof(level)];
        width += advance;
        index = next;
    }

    NSUInteger count = [levelData length];
    NSMutableData *orderData = [NSMutableData dataWithLength: count * sizeof(NSUInteger)];
    NSUInteger *order = [orderData mutableBytes];
    UIFTruncatedRun *runs = [runData mutableBytes];
    uint8_t *levels = [levelData mutableBytes];
    for (NSUInteger i = 0; i < count; i++)
        order[i] = i;
    NSBidiHelperReorder(order, NULL, levels, count);
    CGFloat x = NSMinX(available);
    if (alignment == NSRightTextAlignment)
        x += MAX(NSWidth(available) - width, 0);
    else if (alignment == NSCenterTextAlignment)
        x += MAX(NSWidth(available) - width, 0) / 2;
    CGFloat usedX = x - padding, usedWidth = MIN(width, NSWidth(available)) + 2 * padding;
    // QUIRK: only a hidden end of the line is reported as truncated, with its terminator. A head or middle ellipsis
    // answers NSNotFound, and the container uses the whole width of such a line when spaces were dropped with it.
    // Evidence: black-box observation on macOS 26.7.3 (tier 2).
    // Test: uifoundation_text_container_line_limits.
    BOOL hidesEnd = cut.end == contentsEnd;
    NSRange reported = hidesEnd ? NSMakeRange(hidden.location, end - hidden.location) : NSMakeRange(NSNotFound, 0);
    for (NSUInteger i = 0; i < count; i++) {
        runs[order[i]].x = x;
        x += runs[order[i]].width;
    }

    // Replace the wrapped runs with the visible runs and one fragment that owns the hidden range.
    NSUInteger entry = firstEntryEndingAfterGlyph(self, line.location);
    NSUInteger after = firstEntryEndingAfterGlyph(self, NSMaxRange(line));
    while (after > entry)
        NSRangeEntriesRemoveEntryAtIndex(_glyphFragments, --after);
    for (NSUInteger i = 0; i < count; i++) {
        UIFTruncatedRun run = runs[i];
        [self setTextContainer: container forGlyphRange: run.range];
        NSGlyphFragment *fragment = fragmentForGlyphRange(self, run.range);
        fragment->truncatedRange = hidden;
        fragment->reportedTruncatedRange = reported;
        fragment->fillsWidth = !hidesEnd && cut.droppedSpace;
        fragment->truncatedLine = fullLine;
        fragment->truncatedUsedX = usedX;
        fragment->truncatedUsedWidth = usedWidth;
        fragment->ellipsis = NSEqualRanges(run.range, hidden);
        if (fragment->ellipsis)
            fragment->leftToRight = !(baseLevel & 1);
        NSDictionary *attributes = [_textStorage attributesAtIndex: run.range.location effectiveRange: NULL];
        CGFloat rise = fragment->ellipsis ? 0 : [typesetter _raiseForAttributes: attributes inLayoutManager: self];
        NSRect runUsed = NSMakeRect(run.x, NSMinY(used), run.width, NSHeight(used));
        [self setLineFragmentRect: rect forGlyphRange: run.range usedRect: runUsed];
        [self setLocation: NSMakePoint(run.x - NSMinX(rect), baseline - rise - NSMinY(rect))
                forStartOfGlyphRange: run.range];
    }
    return end;
}

static CGFloat _glyphRunWidth(NSLayoutManager *self, NSFont *font, _UIFKerning kerning, NSDictionary *attachmentSizes, NSUInteger firstGlyph,
                              const NSUInteger *order, const NSGlyph *glyphs, NSInteger length);

// A tab ends its fragment and takes the rest of it.
- (BOOL) _fragment: (NSGlyphFragment *) fragment range: (NSRange) range endsWithTabAt: (CGFloat *) end {
    NSUInteger lastCharacter = [self characterIndexForGlyphAtIndex: NSMaxRange(range) - 1];
    if (!fragment->leftToRight || lastCharacter >= [_textStorage length] ||
        [[_textStorage string] characterAtIndex: lastCharacter] != '\t')
        return NO;
    *end = NSMaxX(fragment->usedRect);
    // The used rect of the last fragment of a line also covers the line fragment padding.
    NSRange nextRange;
    NSGlyphFragment *next = fragmentAtGlyphIndex(self, NSMaxRange(range), &nextRange);
    if (next == NULL || next->container != fragment->container || NSMinY(next->usedRect) != NSMinY(fragment->usedRect))
        *end -= [fragment->container lineFragmentPadding];
    return YES;
}

// The glyphs of the line that has the fragment, and where the leftmost and the rightmost of its fragments start. A range that
// starts in the fragment and ends inside the line needs none of that, so the search stops there: a line can have many runs.
- (NSRange) _lineOfFragment: (NSGlyphFragment *) fragment range: (NSRange) range forRange: (NSRange) wanted
                   leftmost: (CGFloat *) left rightmost: (CGFloat *) right {
    NSUInteger start = range.location, end = NSMaxRange(range), count = [self numberOfGlyphs];
    BOOL startsHere = wanted.location >= start;
    NSGlyphFragment *other;
    *left = *right = fragment->location.x;
    while (end < count && (other = fragmentAtGlyphIndex(self, end, &range)) != NULL && other->container == fragment->container &&
           NSEqualRects(other->rect, fragment->rect)) {
        if (startsHere && end >= NSMaxRange(wanted))
            return NSMakeRange(start, NSMaxRange(range) - start);
        end = NSMaxRange(range);
        *left = MIN(*left, other->location.x);
        *right = MAX(*right, other->location.x);
    }
    while (start > 0 && (other = fragmentAtGlyphIndex(self, start - 1, &range)) != NULL && other->container == fragment->container &&
           NSEqualRects(other->rect, fragment->rect)) {
        start = range.location;
        *left = MIN(*left, other->location.x);
        *right = MAX(*right, other->location.x);
    }
    return NSMakeRange(start, end - start);
}

// Where the fragment that has the glyph starts: its leftmost glyph, whatever its direction.
- (NSPoint) _fragmentLocationForGlyphAtIndex: (NSUInteger) glyphIndex {
    [self validateGlyphsAndLayoutForGlyphRange: NSMakeRange(glyphIndex, 1)];
    NSRange effectiveRange;
    NSGlyphFragment *fragment = fragmentAtGlyphIndex(self, glyphIndex, &effectiveRange);
    return fragment != NULL ? fragment->location : NSZeroPoint;
}

// The whitespace that hangs past an end of its line is at that end, inside the padding.
- (NSPoint) _location: (NSPoint) location ofHangingGlyphAtIndex: (NSUInteger) glyphIndex
             fragment: (NSGlyphFragment *) fragment {
    CGFloat left = [fragment->container lineFragmentPadding];
    CGFloat right = NSWidth(fragment->rect) - left;
    if ([fragment->container containerSize].width <= 0 || (location.x >= left && location.x <= right))
        return location;
    NSString *string = [_textStorage string];
    NSCharacterSet *spaces = [NSCharacterSet whitespaceCharacterSet];
    NSUInteger end = [self characterIndexForGlyphAtIndex: glyphIndex];
    while (end < [string length] && [spaces characterIsMember: [string characterAtIndex: end]])
        end++;
    // Only whitespace with nothing else after it on the line hangs.
    if (end < [string length] &&
            ![[NSCharacterSet newlineCharacterSet] characterIsMember: [string characterAtIndex: end]]) {
        NSGlyphFragment *next = fragmentAtGlyphIndex(self, [self glyphIndexForCharacterAtIndex: end], NULL);
        if (next == NULL || NSMinY(next->rect) == NSMinY(fragment->rect))
            return location;
    }
    location.x = location.x < left ? left : right;
    return location;
}

- (NSPoint) locationForGlyphAtIndex: (NSUInteger) glyphIndex {

#if DEBUG_LM_LAYOUT
    NSLog(@"locationForGlyphAtIndex: %u", glyphIndex);
#define DEBUG_locationForGlyphAtIndex 0
#endif

    [self validateGlyphsAndLayoutForGlyphRange: NSMakeRange(glyphIndex, 1)];
    NSRange effectiveRange;
    NSGlyphFragment *fragment = fragmentAtGlyphIndex(self, glyphIndex, &effectiveRange);

    if (fragment == NULL) {

#if DEBUG_locationForGlyphAtIndex
        NSLog(@"fragment not found - bailing...");
#endif

        return NSZeroPoint;
    }

#if DEBUG_locationForGlyphAtIndex
    NSLog(@"returning location: %@", NSStringFromPoint(fragment->location));
#endif

    // The location is relative to the line fragment rect; it is kept relative to the container.
    NSPoint location = NSMakePoint(fragment->location.x - fragment->rect.origin.x,
                                   fragment->location.y - fragment->rect.origin.y);

    // In a right-to-left run the glyphs on the left are those displayed there.
    // QUIRK: the ellipsis stands at the first hidden glyph, the other hidden glyphs are at its end.
    // Evidence: black-box observation on macOS 26.7.3 (tier 2).
    // Test: uifoundation_text_container_line_limits.
    if (fragment->ellipsis) {
        if (glyphIndex > effectiveRange.location)
            location.x += NSWidth(fragment->usedRect);
        return location;
    }
    if (!fragment->leftToRight) {
        NSGlyph glyphs[effectiveRange.length];
        NSUInteger order[effectiveRange.length];
        NSUInteger left = 0;
        [self getOrderedGlyphs: glyphs range: effectiveRange baseLevel: 0 order: order];
        while (left < effectiveRange.length && order[left] != glyphIndex - effectiveRange.location)
            left++;
        if (left > 0 && left < effectiveRange.length) {
            NSFont *font = [self _fontForGlyphRange: effectiveRange];
            _UIFKerning kerning = [self _kerningForGlyphRange: effectiveRange];
            NSDictionary *sizes = attachmentSizes(self, NO);
            location.x += _glyphRunWidth(self, font, kerning, sizes, effectiveRange.location, order, glyphs, left);
            // A mark follows its base here too, and the spacing of the base comes after both.
            if (glyphAdvance(self, font, kerning, sizes, glyphIndex, glyphs[left], NSNullGlyph) == 0)
                location.x -= kerning.spacing;
        }
        return [self _location: location ofHangingGlyphAtIndex: glyphIndex fragment: fragment];
    }

    // The location of a glyph is the start of its nominally spaced run plus the advances of the glyphs before it.
    if (fragment->leftToRight && glyphIndex > effectiveRange.location) {
        NSRange through = NSMakeRange(effectiveRange.location, glyphIndex + 1 - effectiveRange.location);
        NSGlyph glyphs[through.length];
        NSUInteger count = [self getGlyphs: glyphs range: through];
        NSFont *font = [self _fontForGlyphRange: through];
        _UIFKerning kerning = [self _kerningForGlyphRange: through];
        NSDictionary *sizes = attachmentSizes(self, NO);
        if (count > 0 && glyphs[count - 1] == NSControlGlyph) {
            // A tab or a newline has no advance of its own.
            location.x += _glyphRunWidth(self, font, kerning, sizes, through.location, NULL, glyphs, count - 1);
        } else if (count > 0) {
            CGFloat advance = glyphAdvance(self, font, kerning, sizes, glyphIndex, glyphs[count - 1], NSNullGlyph);
            // The width through the glyph itself, less the glyph's own advance: what precedes it, kerning included. The spacing
            // of a base comes after its marks.
            location.x += _glyphRunWidth(self, font, kerning, sizes, through.location, NULL, glyphs, count) -
                          (advance != 0 ? advance : kerning.spacing);
        }
    }

    return [self _location: location ofHangingGlyphAtIndex: glyphIndex fragment: fragment];
}

- (NSRect) lineFragmentUsedRectForGlyphAtIndex: (NSUInteger) glyphIndex
                                effectiveRange:
                                        (NSRangePointer) effectiveGlyphRange
{

#if DEBUG_LM_LAYOUT
    NSLog(@"lineFragmentUsedRectForGlyphAtIndex: %u effectiveRange: %p",
          glyphIndex, effectiveGlyphRange);
#define DEBUG_lineFragmentUsedRectForGlyphAtIndex_effectiveRange 0
#endif

    [self validateGlyphsAndLayoutForGlyphRange: NSMakeRange(glyphIndex, 1)];
    NSGlyphFragment *fragment =
            lineFragmentAtGlyphIndex(self, glyphIndex, effectiveGlyphRange);

    if (fragment == NULL) {

#if DEBUG_lineFragmentUsedRectForGlyphAtIndex_effectiveRange
        NSLog(@"fragment not found - bailing...");
#endif

        return NSZeroRect;
    }

#if DEBUG_lineFragmentUsedRectForGlyphAtIndex_effectiveRange
    NSLog(@"returning rect: %@", NSStringFromRect(fragment->usedRect));
#endif

    return reportedUsedRect(fragment);
}

- (NSRange) _truncatedRangeAtGlyphIndex: (NSUInteger) glyphIndex {
    [self validateGlyphsAndLayoutForGlyphRange: NSMakeRange(glyphIndex, 1)];
    NSGlyphFragment *fragment = fragmentAtGlyphIndex(self, glyphIndex, NULL);
    return fragment != NULL && fragment->truncatedRange.length != 0
            ? fragment->reportedTruncatedRange : NSMakeRange(NSNotFound, 0);
}

- (NSRange) _hiddenRangeAtGlyphIndex: (NSUInteger) glyphIndex {
    [self validateGlyphsAndLayoutForGlyphRange: NSMakeRange(glyphIndex, 1)];
    NSGlyphFragment *fragment = fragmentAtGlyphIndex(self, glyphIndex, NULL);
    return fragment != NULL ? fragment->truncatedRange : NSMakeRange(0, 0);
}

#if !__BLOCKS__
// The PowerPC build omits the category that uses Blocks.
- (NSRange) truncatedGlyphRangeInLineFragmentForGlyphAtIndex: (NSUInteger) glyphIndex {
    return [self _truncatedRangeAtGlyphIndex: glyphIndex];
}
#endif

#if __BLOCKS__
- (void) enumerateLineFragmentsForGlyphRange: (NSRange) glyphRange
                                  usingBlock: (void (^)(NSRect lineRect, NSRect usedRect,
                                                        NSTextContainer *textContainer,
                                                        NSRange lineGlyphRange,
                                                        BOOL *stop)) block
{
    [self validateGlyphsAndLayoutForGlyphRange: glyphRange];

    // Glyph fragments are runs sorted by glyph index; consecutive runs sharing a
    // line fragment rect form one line. Start at the line of the first glyph.
    NSRangeEnumerator state = NSRangeEntryEnumerator(_glyphFragments);
    NSUInteger startEntry = firstEntryEndingAfterGlyph(self, glyphRange.location);
    while (startEntry > 0) {
        NSGlyphFragment *previous = fragmentAtEntry(self, startEntry - 1, NULL);
        NSGlyphFragment *current = fragmentAtEntry(self, startEntry, NULL);
        if (current == NULL || !NSEqualRects(previous->rect, current->rect) || previous->container != current->container)
            break;
        startEntry--;
    }
    state.index = startEntry;
    NSRange range, lineRange = NSMakeRange(0, 0);
    NSGlyphFragment *fragment, *line = NULL;
    NSRect usedRect = NSZeroRect;
    BOOL more, stop = NO;

    do {
        more = NSNextRangeEnumeratorEntry(&state, &range, (void **) &fragment);
        if (line != NULL && (!more || !NSEqualRects(fragment->rect, line->rect) ||
                             fragment->container != line->container))
        {
            if (NSIntersectionRange(lineRange, glyphRange).length > 0)
                block(line->rect, usedRect, line->container, lineRange, &stop);
            if (NSMaxRange(lineRange) >= NSMaxRange(glyphRange))
                break;
            line = NULL;
        }
        if (more && line == NULL) {
            line = fragment;
            lineRange = range;
            usedRect = reportedUsedRect(fragment);
        } else if (more) {
            lineRange = NSUnionRange(lineRange, range);
            if (fragment->truncatedRange.length == 0)
                usedRect = NSUnionRect(usedRect, fragment->usedRect);
        }
    } while (more && !stop);

    // QUIRK: the glyphs that no container has a line for are visited once, with empty rects and no container.
    // Evidence: black-box observation on macOS 26.7.3 (tier 2).
    // Test: uifoundation_text_container_line_limits.
    NSUInteger laid = laidOutGlyphEnd(self), count = [self numberOfGlyphs];
    if (!stop && layoutState(self)->containerFull && laid < count && NSMaxRange(glyphRange) > laid)
        block(NSZeroRect, NSZeroRect, nil, NSMakeRange(laid, count - laid), &stop);
}
#endif /* __BLOCKS__ */

// Lays out the lines of range again, at most limit of them, whole paragraphs otherwise. Returns what was laid out.
- (NSRange) _layoutCharactersInRange: (NSRange) range usingTypesetter: (NSTypesetter *) typesetter
        maximumNumberOfLineFragments: (NSUInteger) limit {
    UIFLayoutState *state = layoutState(self);
    if (range.length == 0 || limit == 0 || state->laying || [_textContainers count] == 0)
        return NSMakeRange(range.location, 0);

    // Glyph indexes are character indexes.
    NSUInteger end = NSMaxRange([[_textStorage string] paragraphRangeForRange: range]);
    [self _layoutThroughGlyphIndex: range.location + 1 belowY: -CGFLOAT_MAX];
    if (range.location >= laidOutGlyphEnd(self))
        return NSMakeRange(range.location, 0);
    NSRange line;
    [self lineFragmentRectForGlyphAtIndex: range.location effectiveRange: &line];
    NSUInteger start = line.location, next = start;
    truncateLayout(self, start);
    _layoutInvalid = NO;
    state->laying = YES;
    @try {
        [typesetter _layoutGlyphsInLayoutManager: self startingAtGlyphIndex: start endingBeforeGlyphIndex: end
                        maxNumberOfLineFragments: limit nextGlyphIndex: &next];
    } @finally {
        state->laying = NO;
    }
    return NSMakeRange(start, MAX(next, start) - start);
}

// Lays out, line by line from where the layout ends, until the glyph before target is laid out and the laid out lines
// reach down to y (-CGFLOAT_MAX: any), or the text ends. Layout that is there is kept: an edit brings it up to date.
- (void) _layoutThroughGlyphIndex: (NSUInteger) target belowY: (CGFloat) y {
    UIFLayoutState *state = layoutState(self);

    // The typesetter asks for line fragment rects and glyph locations while it lays out, and those queries validate the
    // layout themselves.
    if (state->laying || [_textContainers count] == 0)
        return;

    NSUInteger length = [_textStorage length];
    BOOL fromScratch = _layoutInvalid;
    if (fromScratch) {
        _layoutInvalid = NO;
        NSResetRangeEntries(_glyphFragments);
        _extraLineFragmentRect = NSZeroRect;
        _extraLineFragmentUsedRect = NSZeroRect;
        _extraLineFragmentTextContainer = nil;
        state->containerFull = NO;
    }
    NSUInteger end = laidOutGlyphEnd(self);
    BOOL advanced = NO;
    BOOL usesParts = typesetterLaysOutParts(_typesetter);

    state->laying = YES;
    @try {
        if (length == 0) {
            // Empty text has no line, only the extra line fragment.
            if (fromScratch) {
                NSUInteger next = 0;
                [_typesetter layoutGlyphsInLayoutManager: self startingAtGlyphIndex: 0 maxNumberOfLineFragments: 0 nextGlyphIndex: &next];
                advanced = YES;
            }
        } else if (!usesParts) {
            // A typesetter of the application lays out the whole text, from the start.
            if (end < length && !state->containerFull) {
                NSResetRangeEntries(_glyphFragments);
                NSUInteger next = 0;
                [_typesetter layoutGlyphsInLayoutManager: self startingAtGlyphIndex: 0 maxNumberOfLineFragments: 0 nextGlyphIndex: &next];
                advanced = YES;
                state->containerFull = laidOutGlyphEnd(self) < length;
            }
        } else {
            while (end < length && !state->containerFull && (end < target || laidOutMaxY(self) < y)) {
                NSUInteger next = end;
                [_typesetter _layoutGlyphsInLayoutManager: self
                                     startingAtGlyphIndex: end
                                   endingBeforeGlyphIndex: MIN(length, end + 4096)
                                 maxNumberOfLineFragments: 0
                                           nextGlyphIndex: &next];
                advanced = YES;
                NSUInteger laidEnd = laidOutGlyphEnd(self);
                // A typesetter that laid nothing out has no room for more.
                if (next <= end || laidEnd <= end)
                    state->containerFull = YES;
                end = laidEnd;
            }
        }
    } @catch (id exception) {
        state->laying = NO;
        _layoutInvalid = YES;
        @throw;
    }
    state->laying = NO;

    if (!advanced)
        return;
    end = laidOutGlyphEnd(self);
    BOOL atEnd = end >= length;
    if ([_delegate respondsToSelector: @selector(layoutManager:didCompleteLayoutForTextContainer:atEnd:)] &&
        (atEnd || state->containerFull))
    {
        [_delegate layoutManager: self didCompleteLayoutForTextContainer: [_textContainers lastObject] atEnd: atEnd];
    }
    if ((atEnd || state->containerFull) && state->usedRectEstimated) {
        // The text views are as tall as the estimate said, which the lines now laid out replace.
        state->usedRectEstimated = NO;
        state->needsResize = YES;
        [self _resizeTextViewsLater];
    }
}

- (void) _resizeTextViewsLater {
#if __BLOCKS__
    dispatch_async(dispatch_get_main_queue(), ^{
        [self _sizeTextViewsIfNeeded];
    });
#else
    // The ppc slice has no Blocks or libdispatch.
    [self performSelectorOnMainThread: @selector(_sizeTextViewsIfNeeded)
                           withObject: nil
                        waitUntilDone: NO
                                modes: [NSArray arrayWithObject: NSRunLoopCommonModes]];
#endif
}

- (NSRange) validateGlyphsAndLayoutForGlyphRange: (NSRange) glyphRange {

#if DEBUG_LM_LAYOUT
    NSLog(@"validateGlyphsAndLayoutForGlyphRange: %@",
          NSStringFromRange(glyphRange));
#endif

    [self _layoutThroughGlyphIndex: NSMaxRange(glyphRange) belowY: -CGFLOAT_MAX];
    return glyphRange;
}

- (void) validateGlyphsAndLayoutForContainer: (NSTextContainer *) container {
#if DEBUG_LM_LAYOUT
    NSLog(@"validateGlyphsAndLayoutForContainer: %@", container);
#endif
    // The whole text: the container is as long as the text.
    [self _layoutThroughGlyphIndex: NSUIntegerMax belowY: -CGFLOAT_MAX];
}

// What text drawn to an unflipped context is placed by: the height of the whole text, exact. A flipped context places
// text from the top and has no use for it, so a long text is not laid out for it.
- (CGFloat) _usedHeightForContainer: (NSTextContainer *) container flipped: (BOOL) flipped {
    if (flipped)
        return 0;
    [self validateGlyphsAndLayoutForContainer: container];
    return [self usedRectForTextContainer: container].size.height;
}

- (NSRect) usedRectForTextContainer: (NSTextContainer *) container {

#if DEBUG_LM_LAYOUT
    NSLog(@"usedRectForTextContainer: %@", container);
#define DEBUG_usedRectForTextContainer 0
#endif

    UIFLayoutState *state = layoutState(self);
    BOOL estimates = NO;
    if (_allowsNonContiguousLayout && [_textContainers count] == 1 && [container maximumNumberOfLines] == 0) {
        // The lines not laid out are estimated, from the ones that are, so the first look at a long text does not lay
        // it all out. Enough of it is laid out for the estimate to rest on something.
        [self _layoutThroughGlyphIndex: 4096 belowY: -CGFLOAT_MAX];
        estimates = laidOutGlyphEnd(self) < [_textStorage length] && !state->containerFull;
    } else {
        [self validateGlyphsAndLayoutForContainer: container];
    }
    {

#if DEBUG_usedRectForTextContainer
        NSLog(@"done validating, now calcing used rect");
#endif

        NSRect result = NSZeroRect;
        BOOL assignFirst = YES;
        NSRangeEnumerator enumerator = NSRangeEntryEnumerator(_glyphFragments);
        NSRange range;
        NSGlyphFragment *fragment;

        while (NSNextRangeEnumeratorEntry(&enumerator, &range,
                                          (void **) &fragment)) {
            if (fragment->container == container) {
                NSRect rect = reportedUsedRect(fragment);
                if (fragment->fillsWidth) {
                    rect.origin.x = NSMinX(fragment->rect);
                    rect.size.width = NSWidth(fragment->rect);
                }
#if DEBUG_usedRectForTextContainer
                NSLog(@"fragmentRange: %@ has width: %f",
                      NSStringFromRange(range), rect.size.width);
#endif
                if (assignFirst) {
                    result = rect;
                    assignFirst = NO;
                } else {
                    result = NSUnionRect(result, rect);
                }
            }
        }

        if (!assignFirst && container == _extraLineFragmentTextContainer) {
            // The empty line after the text is used too. Its rect has no width when there is no padding, and
            // NSUnionRect() would leave it out.
            NSRect extra = _extraLineFragmentUsedRect;
            CGFloat minX = MIN(NSMinX(result), NSMinX(extra)), minY = MIN(NSMinY(result), NSMinY(extra));
            result = NSMakeRect(minX, minY, MAX(NSMaxX(result), NSMaxX(extra)) - minX,
                    MAX(NSMaxY(result), NSMaxY(extra)) - minY);
        }

        if (assignFirst) {

#if DEBUG_usedRectForTextContainer
            NSLog(@"no fragments so checking for _extraLineFragment...");
#endif

            // if empty, use the extra rect
            if (container == _extraLineFragmentTextContainer) {
                NSRect extra = _extraLineFragmentUsedRect;
                // The used rect of empty text is as wide as the padding on
                // both sides of the line, so nothing at all without padding.
                extra.origin.x = 0;
                extra.size.width = 2 * [container lineFragmentPadding];

                result = extra;

#if DEBUG_usedRectForTextContainer
                NSLog(@"result: %@", NSStringFromRect(result));
#endif

            } else {

#if DEBUG_usedRectForTextContainer
                NSLog(@"container is no the _extraLineFragmentTextContainer");
#endif
            }
        }

        layoutState(self)->usedRectEstimated = estimates;
        if (estimates && !assignFirst) {
            // The lines to come are as tall as the last one, and as long as the average of the laid out ones.
            NSUInteger laidEnd = laidOutGlyphEnd(self);
            CGFloat lineHeight = fragmentAtEntry(self, NSCountRangeEntries(_glyphFragments) - 1, NULL)->rect.size.height;
            CGFloat laidLines = lineHeight > 0 ? MAX(1, laidOutMaxY(self) / lineHeight) : 1;
            CGFloat remainingLines = ([_textStorage length] - laidEnd) / ((CGFloat) laidEnd / laidLines);
            result.size.height += remainingLines * lineHeight;
        }

#if DEBUG_usedRectForTextContainer
        NSLog(@"result: %@", NSStringFromRect(result));
        NSLog(@"result.size.width: %f", result.size.width);
#endif

        return result;
    }
}

- (NSRect) extraLineFragmentRect {
    return _extraLineFragmentRect;
}

- (NSRect) extraLineFragmentUsedRect {
    return _extraLineFragmentUsedRect;
}

- (NSTextContainer *) extraLineFragmentTextContainer {
    return _extraLineFragmentTextContainer;
}

- (BOOL) allowsNonContiguousLayout {
    return _allowsNonContiguousLayout;
}

- (void) setTextContainer: (NSTextContainer *) container
            forGlyphRange: (NSRange) glyphRange
{

#if DEBUG_LM_LAYOUT
    NSLog(@"setTextContainer: %@ forGlyphRange: %@", container,
          NSStringFromRange(glyphRange));
#define DEBUG_setTextContainer_forGlyphRange 0
#endif

    NSGlyphFragment *insert = NSZoneCalloc(NULL, 1, sizeof(NSGlyphFragment));
    insert->container = container;
    // Get the direction for the fragment
    uint8_t bidiLevel = 0;
    [_typesetter getGlyphsInRange: NSMakeRange(glyphRange.location, 1)
                           glyphs: NULL
                 characterIndexes: NULL
                glyphInscriptions: NULL
                      elasticBits: NULL
                       bidiLevels: &bidiLevel];

#if DEBUG_setTextContainer_forGlyphRange
    NSLog(@"text direction: %@"(bidiLevel & 1) ? @"Right to left"
                                               : @"Left to right");
#endif

    insert->leftToRight = (bidiLevel & 1) == 0;
    NSRangeEntryInsert(_glyphFragments, glyphRange, insert);
    layoutState(self)->lastInserted = glyphRange.location;
}

- (void) setLineFragmentRect: (NSRect) rect
               forGlyphRange: (NSRange) range
                    usedRect: (NSRect) usedRect
{

#if DEBUG_LM_LAYOUT
    NSLog(@"setLineFragmentRect: %@ forGlyphRange: %@ usedRect: %@",
          NSStringFromRect(rect), NSStringFromRange(range),
          NSStringFromRect(usedRect));
#define DEBUG_setLineFragmentRect_forGlyphRange_usedRect 0
#endif

    NSGlyphFragment *fragment = fragmentForGlyphRange(self, range);

    if (fragment == NULL) {
#if DEBUG_setLineFragmentRect_forGlyphRange_usedRect
        NSLog(@"fragment not found - bailing...");
#endif
        return;
    }

    fragment->rect = rect;
    fragment->usedRect = usedRect;
}

- (void) setLocation: (NSPoint) location forStartOfGlyphRange: (NSRange) range {

#if DEBUG_LM_LAYOUT
    NSLog(@"setLocation: %@ forStartOfGlyphRange: %@",
          NSStringFromPoint(location), NSStringFromRange(range));
#define DEBUG_setLocation_forStartOfGlyphRange 0
#endif

    NSGlyphFragment *fragment = fragmentForGlyphRange(self, range);

    if (fragment == NULL) {
#if DEBUG_setLocation_forStartOfGlyphRange
        NSLog(@"fragment not found - bailing...");
#endif
        return;
    }

    fragment->location = NSMakePoint(fragment->rect.origin.x + location.x, fragment->rect.origin.y + location.y);
}

// The glyphs from each of the indexes to the next one follow the glyph that was placed. Known gap, not macOS behaviour: a
// glyph inside a run that is laid out right to left, or that was truncated, keeps its place.
- (void) setLocations: (const NSPoint *) locations
  startingGlyphIndexes: (const NSUInteger *) glyphIndexes
                 count: (NSUInteger) count
         forGlyphRange: (NSRange) range
{
    if (locations == NULL || glyphIndexes == NULL || count == 0)
        return;
    UIFLayoutState *state = layoutState(self);
    for (NSUInteger i = 0; i < count; i++) {
        NSUInteger index = glyphIndexes[i];
        if (index >= [self numberOfGlyphs] || !NSLocationInRange(index, range))
            continue;
        NSRange fragmentRange;
        NSGlyphFragment *fragment = fragmentAtGlyphIndex(self, index, &fragmentRange);
        if (fragment != NULL && index != fragmentRange.location && fragment->leftToRight &&
            !fragment->ellipsis && fragment->truncatedRange.length == 0) {
            NSGlyphFragment *first = NSZoneMalloc(NULL, sizeof(*first));
            NSGlyphFragment *second = NSZoneMalloc(NULL, sizeof(*second));
            *first = *fragment;
            *second = *fragment;
            BOOL laying = state->laying;
            state->laying = YES;
            NSPoint oldLocation;
            @try {
                oldLocation = [self locationForGlyphAtIndex: index];
            } @finally {
                state->laying = laying;
            }
            CGFloat split = NSMinX(first->rect) + oldLocation.x;
            CGFloat right = NSMaxX(first->usedRect);
            if (split > NSMinX(first->usedRect) && split < right) {
                first->usedRect.size.width = split - NSMinX(first->usedRect);
                second->usedRect.origin.x = split;
                second->usedRect.size.width = right - split;
            }
            first->endsContainer = NO;
            NSRangeEntriesRemoveEntryAtIndex(_glyphFragments, firstEntryEndingAfterGlyph(self, index));
            NSRangeEntryInsert(_glyphFragments, NSMakeRange(fragmentRange.location, index - fragmentRange.location), first);
            fragmentRange = NSMakeRange(index, NSMaxRange(fragmentRange) - index);
            NSRangeEntryInsert(_glyphFragments, fragmentRange, second);
            fragment = second;
        }
        if (fragment != NULL && index == fragmentRange.location)
            [self setLocation: locations[i] forStartOfGlyphRange: fragmentRange];
    }
}

// The line at range, which the typesetter laid out, is part of block: bounds are those the line alone gives the block.
- (void) _addLine: (NSRange) range toTextBlock: (NSTextBlock *) block depth: (NSUInteger) depth bounds: (NSRect) bounds
           layout: (NSRect) layout inTextContainer: (NSTextContainer *) container {
    UIFLayoutState *state = layoutState(self);
    if (range.location > 0) {
        UIFTextBlockRect *before = blockRectAtIndex(state->blockBounds, block, range.location - 1);
        UIFTextBlockRect *layoutBefore = blockRectAtIndex(state->blockLayouts, block, range.location - 1);
        if (before != NULL && layoutBefore != NULL && before->container == container &&
            NSMaxRange(before->range) == range.location) {
            before->range.length += range.length;
            before->rect = NSUnionRect(before->rect, bounds);
            layoutBefore->range = before->range;
            return;
        }
    }
    setBlockRect(&state->blockBounds, block, range, bounds, container, depth);
    setBlockRect(&state->blockLayouts, block, range, layout, container, depth);
}

static BOOL isGlyphRange(NSLayoutManager *self, NSRange range) {
    NSUInteger count = [self numberOfGlyphs];
    return range.length != 0 && range.location <= count && range.length <= count - range.location;
}

- (void) setBoundsRect: (NSRect) rect forTextBlock: (NSTextBlock *) block glyphRange: (NSRange) range {
    if (block != nil && isGlyphRange(self, range))
        setBlockRect(&layoutState(self)->blockBounds, block, range, rect, nil, 0);
}

- (void) setLayoutRect: (NSRect) rect forTextBlock: (NSTextBlock *) block glyphRange: (NSRange) range {
    if (block != nil && isGlyphRange(self, range))
        setBlockRect(&layoutState(self)->blockLayouts, block, range, rect, nil, 0);
}

static NSRect blockRectWithEffectiveRange(CFDictionaryRef table, NSTextBlock *block, NSUInteger index, NSRangePointer effective) {
    UIFTextBlockRect *entry = blockRectAtIndex(table, block, index);
    if (effective != NULL)
        *effective = entry != NULL ? entry->range : NSMakeRange(NSNotFound, 0);
    return entry != NULL ? entry->rect : NSZeroRect;
}

// QUIRK: only the very range a rectangle was set for has it; a part of it has none. Not documented. Evidence: black-box
// observation on macOS 10.14.4 and 27.3 (tier 2). Test: cocotron's tests/appkit-text-system-apis.m
static NSRect blockRectForRange(CFDictionaryRef table, NSTextBlock *block, NSRange range) {
    UIFTextBlockRect *entry = blockRectAtIndex(table, block, range.location);
    return entry != NULL && NSEqualRanges(entry->range, range) ? entry->rect : NSZeroRect;
}

- (NSRect) boundsRectForTextBlock: (NSTextBlock *) block glyphRange: (NSRange) range {
    return blockRectForRange(layoutState(self)->blockBounds, block, range);
}

- (NSRect) layoutRectForTextBlock: (NSTextBlock *) block glyphRange: (NSRange) range {
    return blockRectForRange(layoutState(self)->blockLayouts, block, range);
}

- (NSRect) boundsRectForTextBlock: (NSTextBlock *) block atIndex: (NSUInteger) index
                   effectiveRange: (NSRangePointer) effectiveRange {
    return blockRectWithEffectiveRange(layoutState(self)->blockBounds, block, index, effectiveRange);
}

- (NSRect) layoutRectForTextBlock: (NSTextBlock *) block atIndex: (NSUInteger) index
                   effectiveRange: (NSRangePointer) effectiveRange {
    return blockRectWithEffectiveRange(layoutState(self)->blockLayouts, block, index, effectiveRange);
}

// Glyphs are made when they are asked for: only the glyph sequences made so far can be out of date.
- (void) invalidateGlyphsOnLayoutInvalidationForGlyphRange: (NSRange) range {
    forgetGlyphSequences(self);
}

- (void) setExtraLineFragmentRect: (NSRect) fragmentRect
                         usedRect: (NSRect) usedRect
                    textContainer: (NSTextContainer *) container
{

#if DEBUG_LM_LAYOUT
    NSLog(@"setExtraLineFragmentRect: %@ usedRect: %@ textContainer: %@",
          NSStringFromRect(fragmentRect), NSStringFromRect(usedRect),
          container);
#endif

    _extraLineFragmentRect = fragmentRect;
    _extraLineFragmentUsedRect = usedRect;
    _extraLineFragmentTextContainer = container;
}

- (void) invalidateGlyphsForCharacterRange: (NSRange) charRange
                            changeInLength: (NSInteger) delta
                      actualCharacterRange: (NSRangePointer) actualRange
{

#if DEBUG_LM_LAYOUT
    NSLog(@"invalidateGlyphsForCharacterRange: %@ changeInLength: %d "
          @"actualCharacterRange: %p",
          NSStringFromRange(charRange), delta, actualRange);
#endif

    if (actualRange != NULL)
        *actualRange = charRange;
}

// The range whose layout goes when charRange's does: whole paragraphs, as a
// change can move every line of the paragraphs it touches. An empty range
// stays as it is.
static NSRange paragraphsForInvalidation(NSTextStorage *storage, NSRange charRange)
{
    NSUInteger length = [storage length];
    if (charRange.length == 0 || charRange.location >= length)
        return charRange;
    if (NSMaxRange(charRange) > length)
        charRange.length = length - charRange.location;
    return [[storage string] paragraphRangeForRange: charRange];
}

- (void) invalidateLayoutForCharacterRange: (NSRange) charRange
                      actualCharacterRange: (NSRangePointer) actualRange
{
    [self invalidateLayoutForCharacterRange: charRange
                                     isSoft: NO
                       actualCharacterRange: actualRange];
}

- (void) invalidateLayoutForCharacterRange: (NSRange) charRange
                                    isSoft: (BOOL) isSoft
                      actualCharacterRange: (NSRangePointer) actualRangep
{
    forgetGlyphSequences(self);
    NSRange actualRange = paragraphsForInvalidation(_textStorage, charRange);
    if (actualRangep != NULL)
        *actualRangep = actualRange;

#if DEBUG_LM_LAYOUT
    NSLog(@"invalidateLayoutForCharacterRange: %@ isSoft: %@ "
          @"actualCharacterRange: %p",
          NSStringFromRange(charRange), isSoft ? @"YES" : @"NO", actualRangep);
#endif

    if (layoutState(self)->suppressInvalidation)
        return;

    // The lines after the paragraphs change place with them, so the layout goes from the first paragraph on, and comes
    // back when it is needed.
    NSUInteger length = [_textStorage length];
    NSUInteger start = MIN(actualRange.location, length);
    if (start < length)
        start = [[_textStorage string] paragraphRangeForRange: NSMakeRange(start, 0)].location;
    truncateLayout(self, start);
}

- (void) invalidateDisplayForGlyphRange: (NSRange) glyphRange {

#if DEBUG_LM_LAYOUT
    NSLog(@"invalidateDisplayForGlyphRange: %@", NSStringFromRange(glyphRange));
#endif

    NSRange characterRange = [self characterRangeForGlyphRange: glyphRange
                                              actualGlyphRange: NULL];

    [self invalidateDisplayForCharacterRange: characterRange];
}

- (void) invalidateDisplayForCharacterRange: (NSRange) charRange {

#if DEBUG_LM_LAYOUT
    NSLog(@"invalidateDisplayForCharacterRange: %@",
          NSStringFromRange(charRange));
#define DEBUG_invalidateDisplayForCharacterRange 0
#endif

    NSInteger i, count = [_textContainers count];

    //   charRange=[self validateGlyphsAndLayoutForGlyphRange:charRange];

    for (i = 0; i < count; i++) {
        NSTextContainer *container = [_textContainers objectAtIndex: i];
        NSTextView *textView = [container textView];

        [textView setNeedsDisplay: YES];

#if DEBUG_invalidateDisplayForCharacterRange
        NSLog(@"told textView: %@ to redisplay", textView);
#endif
    }
    // FIX
}

// must be a more official way to do this
- (void) fixupSelectionInRange: (NSRange) range
                changeInLength: (NSInteger) changeInLength
{

#if DEBUG_LM_LAYOUT
    NSLog(@"fixupSelectionInRange: %@ changeInLength: %d",
          NSStringFromRange(range), changeInLength);
#define DEBUG_fixupSelectionInRange_changeInLength 0
#endif

    NSInteger i, count = [_textContainers count];
    NSUInteger textLength = [_textStorage length];

    for (i = 0; i < count; i++) {
        NSTextContainer *container = [_textContainers objectAtIndex: i];
        NSTextView *textView = [container textView];
        if (textView) {
            NSRange selectedRange = [textView selectedRange];
            if (selectedRange.location == NSNotFound)
                continue;
            NSRange fixedRange = selectedRange;
            if (fixedRange.location > textLength) {
                fixedRange.location = textLength;
                fixedRange.length = 0;
            } else if (fixedRange.length > textLength - fixedRange.location) {
                fixedRange.length = textLength - fixedRange.location;
            }
            if (!NSEqualRanges(selectedRange, fixedRange)) {
                [textView setSelectedRange: fixedRange];
            }
        }
    }
}

- (void) _sizeTextViewsIfNeeded {
    UIFLayoutState *state = layoutState(self);
    if (!state->needsResize)
        return;
    state->needsResize = NO;
    [self _sizeTextViews];
}

- (void) _sizeTextViews {
    layoutState(self)->needsResize = NO;
    for (NSTextContainer *container in [NSArray arrayWithArray: _textContainers])
        [[container textView] sizeToFit];
}

// The largest range of text a edit relays out on the spot: a larger one is laid out when it is needed.
#define MAX_EAGER_RELAYOUT_GLYPHS 8192

// An edit replaced range (in the text as it is now) with text that is changeInLength longer than what it replaced.
// Layout does not go from the paragraphs the edit touched on: the lines of those paragraphs are laid out again, and the
// lines after them move by the glyphs the edit added and by the height it gave the paragraphs, which is cheaper than
// laying them out and does not need them to be laid out at all.
// Returns whether the layout is complete to the end of the text after the update, which the delegate is told of.
- (BOOL) _updateLayoutForEditedRange: (NSRange) range changeInLength: (NSInteger) delta {
    if (_layoutInvalid)
        return NO;

    // Editing that changed nothing sends no range: the text storage marks it with (-1, -1).
    if (range.location == NSNotFound || range.location == NSUIntegerMax)
        return NO;

    UIFLayoutState *state = layoutState(self);
    NSString *string = [_textStorage string];
    NSUInteger length = [string length];
    NSUInteger laidEnd = laidOutGlyphEnd(self);
    // An edit at the very end changes the last line: it, and the extra line fragment after it, are laid out again.
    NSUInteger start = MIN(range.location, length > 0 ? length - 1 : 0);
    if (start < length)
        start = [string paragraphRangeForRange: NSMakeRange(start, 0)].location;
    // Nothing is laid out from the edit on: only what the end of the text added to the last line has to go.
    if (start >= laidEnd) {
        truncateLayout(self, start);
        return NO;
    }

    // The paragraphs the edit touched, in the text as it is now and as it was.
    NSUInteger editEnd = MIN(NSMaxRange(range), length);
    NSUInteger end = length;
    if (editEnd < length)
        end = NSMaxRange([string paragraphRangeForRange: NSMakeRange(editEnd, 0)]);
    NSInteger oldEnd = (NSInteger) end - delta;
    NSUInteger editedStart = start;
    // A text block is as tall as all of its lines: it is laid out as a whole.
    BOOL blocks = state->blockBounds != NULL && oldEnd > (NSInteger) start &&
            blockRectsIntersect(state->blockBounds, NSMakeRange(start, oldEnd - start + 1));
    if (blocks) {
        NSRange whole = rangeWithWholeBlocks(state->blockBounds, NSMakeRange(start, oldEnd - start));
        start = whole.location;
        oldEnd = NSMaxRange(whole);
        end = oldEnd + delta;
    }

    NSUInteger first = firstEntryEndingAfterGlyph(self, start);
    NSUInteger last = oldEnd > (NSInteger) start ? firstEntryEndingAfterGlyph(self, oldEnd - 1) : first;
    NSRange firstRange = NSMakeRange(NSNotFound, 0), lastRange = NSMakeRange(NSNotFound, 0);
    NSTextContainer *container = [_textContainers count] > 0 ? [_textContainers objectAtIndex: 0] : nil;
    BOOL patchable = oldEnd > (NSInteger) start && (NSUInteger) oldEnd < laidEnd && end - start <= MAX_EAGER_RELAYOUT_GLYPHS &&
            last < NSCountRangeEntries(_glyphFragments) && typesetterLaysOutParts(_typesetter) &&
            !typesetterOverridesGeometryOrSpacing(_typesetter) &&
            container != nil && [container class] == [NSTextContainer class] &&
            [container isSimpleRectangularTextContainer] && [container maximumNumberOfLines] == 0 &&
            [_textContainers count] == 1 && !state->containerFull && !UIFIsTruncatingLineBreakMode([container lineBreakMode]);
    if (patchable) {
        fragmentAtEntry(self, first, &firstRange);
        fragmentAtEntry(self, last, &lastRange);
        // The lines are laid out by paragraph, which the paragraphs before and after the edit then still are.
        patchable = firstRange.location == start && NSMaxRange(lastRange) == (NSUInteger) oldEnd;
    }
    if (!patchable) {
        // A block that went on here can now end before: its last paragraph makes it as tall as it then is.
        if (blocks && blockContinuesAtIndex(state->blockBounds, editedStart))
            editedStart = [string paragraphRangeForRange: NSMakeRange(editedStart - 1, 0)].location;
        truncateLayout(self, editedStart);
        return NO;
    }
    // A block after the paragraphs, or the one they are in, has room around its lines.
    NSRange oldRange = NSMakeRange(start, oldEnd - start);
    CGFloat oldBlockBottom = blocks ? bottomWithBlocks(state->blockBounds, oldRange, NSMaxY(fragmentAtEntry(self, last, NULL)->rect)) : 0;
    if (blocks) {
        forEachBlock(state->blockBounds, dropBlockRects, &oldRange);
        forEachBlock(state->blockLayouts, dropBlockRects, &oldRange);
    }

    // Take the lines of the paragraphs away and move the glyph ranges of the lines after them.
    NSUInteger removed = last - first + 1;
    while (removed-- > 0)
        NSRangeEntriesRemoveEntryAtIndex(_glyphFragments, last--);
    CGFloat oldBottom = first < NSCountRangeEntries(_glyphFragments) ? fragmentAtEntry(self, first, NULL)->rect.origin.y : 0;
    if (blocks)
        oldBottom = oldBlockBottom;
    if (delta != 0) {
        NSRangeEntriesExpandAndWipe(_glyphFragments, NSMakeRange((NSUInteger) oldEnd, 0), delta);
        [_typesetter _movePerGlyphDataFromIndex: (NSUInteger) oldEnd by: delta];
        moveBlockRects(state->blockBounds, (NSUInteger) oldEnd, delta, 0);
        moveBlockRects(state->blockLayouts, (NSUInteger) oldEnd, delta, 0);
    }

    // Lay the paragraphs out again.
    NSUInteger next = start;
    state->laying = YES;
    @try {
        [_typesetter _layoutGlyphsInLayoutManager: self
                             startingAtGlyphIndex: start
                           endingBeforeGlyphIndex: end
                         maxNumberOfLineFragments: 0
                                   nextGlyphIndex: &next];
    } @catch (id exception) {
        state->laying = NO;
        truncateLayout(self, start);
        @throw;
    }
    state->laying = NO;
    NSUInteger after = firstEntryEndingAfterGlyph(self, end);
    NSRange afterRange = NSMakeRange(NSNotFound, 0);
    if (after < NSCountRangeEntries(_glyphFragments))
        fragmentAtEntry(self, after, &afterRange);
    if (next != end || after == 0 || afterRange.location != end ||
        blockContinuesAtIndex(state->blockBounds, end)) {
        // The lines did not come out as the paragraphs, or a block now goes on after them: what is after them is not where
        // the layout says.
        truncateLayout(self, start);
        return NO;
    }

    // The lines after the paragraphs move down, or up, by what the paragraphs grew by.
    CGFloat shift = bottomWithBlocks(state->blockBounds, NSMakeRange(start, end - start),
                                     NSMaxY(fragmentAtEntry(self, after - 1, NULL)->rect)) - oldBottom;
    if (shift != 0) {
        NSUInteger count = NSCountRangeEntries(_glyphFragments);
        for (NSUInteger entry = after; entry < count; entry++) {
            NSGlyphFragment *fragment = fragmentAtEntry(self, entry, NULL);
            fragment->rect.origin.y += shift;
            fragment->usedRect.origin.y += shift;
            fragment->location.y += shift;
        }
        moveBlockRects(state->blockBounds, end, 0, shift);
        moveBlockRects(state->blockLayouts, end, 0, shift);
        if (!NSEqualRects(_extraLineFragmentRect, NSZeroRect)) {
            _extraLineFragmentRect.origin.y += shift;
            _extraLineFragmentUsedRect.origin.y += shift;
        }
        // Lines moved down past the end of the container are not lines of it.
        CGFloat limit = [container containerSize].height;
        if (limit > 0 && laidOutMaxY(self) > limit)
            truncateLayout(self, start);
    }
    return laidOutGlyphEnd(self) >= length;
}

- (void) textStorage: (NSTextStorage *) storage
                  edited: (NSUInteger) editedMask
                   range: (NSRange) range
          changeInLength: (NSInteger) changeInLength
        invalidatedRange: (NSRange) invalidateRange
{

#if DEBUG_LM_LAYOUT
    NSLog(@"textStorage: %@ edited: %u range: %@ changeInLength: %d "
          @"invalidatedRange: %@",
          storage, editedMask, NSStringFromRange(range), changeInLength,
          NSStringFromRange(invalidateRange));
#define DEBUG_textStorage_edited_range_changeInLength_invalidatedRange 0
#endif

    NSRange actualRange;

    // `range` is the edited range after the edit; the old one is as long as it was before. Glyph indexes are
    // character indexes (-characterIndexForGlyphAtIndex: is the identity), so the sizes move with the characters. This
    // comes before the layout is brought up to date, which sets the sizes of the attachments of the paragraphs it lays out.
    adjustAttachmentSizes(self, NSMakeRange(range.location, range.length - changeInLength), changeInLength);
    forgetGlyphSequences(self);

    // The invalidation reaches subclasses, but this method knows what the edit moved, so it keeps what the edit left
    // alone (see -_updateLayoutForEditedRange:changeInLength:).
    UIFLayoutState *state = layoutState(self);
    state->suppressInvalidation = YES;
    @try {
        [self invalidateGlyphsForCharacterRange: invalidateRange
                                 changeInLength: changeInLength
                           actualCharacterRange: &actualRange];

        [self invalidateLayoutForCharacterRange: actualRange
                                         isSoft: NO
                           actualCharacterRange: &actualRange];
    } @finally {
        state->suppressInvalidation = NO;
    }
    BOOL completed = [self _updateLayoutForEditedRange: invalidateRange.location == NSNotFound ? range : NSUnionRange(range, invalidateRange)
                                        changeInLength: changeInLength];

    [self invalidateDisplayForCharacterRange: actualRange];
    [self _sizeTextViews];

    [self fixupSelectionInRange: range changeInLength: changeInLength];

    // We also have to fix the temporary attributes on that range
    if (editedMask & NSTextStorageEditedCharacters) {
#if DEBUG_textStorage_edited_range_changeInLength_invalidatedRange
        NSLog(@"fixing temporary attributes on that range...");
#endif
        // Update the temporary attributes ranges according to the changes
        NSRange oldRange = range;
        oldRange.length -= changeInLength;
        NSRangeEntriesExpandAndWipe(_rangeToTemporaryAttributes, oldRange,
                                    changeInLength);
        // And clear the attributes for the new part
        if (range.length) {
#if DEBUG_textStorage_edited_range_changeInLength_invalidatedRange
            NSLog(@"clear the attributes for the new part...");
#endif
            [self setTemporaryAttributes: nil forCharacterRange: range];
        }
        NSRangeEntriesVerify(_rangeToTemporaryAttributes,
                             [_textStorage length]);
    }

    // Last, so that a delegate that colours the edited text finds the temporary attributes where the edit left them.
    if (completed && [_delegate respondsToSelector: @selector(layoutManager:didCompleteLayoutForTextContainer:atEnd:)])
        [_delegate layoutManager: self didCompleteLayoutForTextContainer: [_textContainers lastObject] atEnd: YES];
}

- (void) textContainerChangedGeometry: (NSTextContainer *) container {

#if DEBUG_LM_LAYOUT
    NSLog(@"textContainerChangedGeometry: %@", container);
#endif

    NSUInteger index = [_textContainers indexOfObjectIdenticalTo: container];
    if (index == NSNotFound)
        return;
    if (index == 0) {
        [self invalidateLayoutForCharacterRange: NSMakeRange(0, [_textStorage length])
                                        isSoft: NO actualCharacterRange: NULL];
        return;
    }
    NSUInteger count = NSCountRangeEntries(_glyphFragments);
    for (NSUInteger entry = 0; entry < count; entry++) {
        NSRange range;
        NSGlyphFragment *fragment = fragmentAtEntry(self, entry, &range);
        if ([_textContainers indexOfObjectIdenticalTo: fragment->container] >= index) {
            truncateLayout(self, range.location);
            return;
        }
    }
    layoutState(self)->containerFull = NO;
}

- (void) ensureLayoutForTextContainer: (NSTextContainer *) container {

#if DEBUG_LM_LAYOUT
    NSLog(@"ensureLayoutForTextContainer: %@", container);
#endif

    [self validateGlyphsAndLayoutForContainer: container];
    // A caller that asks for the whole layout goes on to place things by the text: its views are as tall as the text.
    // Not while a view draws: that goes through the main queue.
    if (_UIFoundationCurrentCGContext() == NULL)
        [self _sizeTextViewsIfNeeded];
}

- (void) ensureLayoutForGlyphRange: (NSRange) glyphRange {
    [self validateGlyphsAndLayoutForGlyphRange: glyphRange];
}

- (void) ensureLayoutForCharacterRange: (NSRange) charRange {
    NSRange glyphRange = [self glyphRangeForCharacterRange: charRange actualCharacterRange: NULL];
    [self validateGlyphsAndLayoutForGlyphRange: glyphRange];
}

- (NSRange) _laidEntriesForContainer: (NSTextContainer *) container {
    if ([_textContainers count] == 1)
        return NSMakeRange(0, container == [_textContainers objectAtIndex: 0] ? NSCountRangeEntries(_glyphFragments) : 0);
    NSRange glyphs = [self _currentGlyphRangeForTextContainer: container];
    if (glyphs.length == 0)
        return NSMakeRange(0, 0);
    NSUInteger start = firstEntryEndingAfterGlyph(self, glyphs.location);
    return NSMakeRange(start, firstEntryEndingAfterGlyph(self, NSMaxRange(glyphs)) - start);
}

- (NSUInteger) glyphIndexForPoint: (NSPoint) point
                       inTextContainer: (NSTextContainer *) container
        fractionOfDistanceThroughGlyph: (CGFloat *) fraction
{

#if DEBUG_LM_LAYOUT
    NSLog(@"glyphIndexForPoint: %@ inTextContainer: %@ "
          @"fractionOfDistanceThroughGlyph: %p",
          NSStringFromPoint(point), container, fraction);
#define DEBUG_glyphIndexForPoint_inTextContainer_fractionOfDistanceThroughGlyph \
    0
#endif

    // The lines down to the point are laid out, and only the lines from the one holding it on are looked at.
    if ([_textContainers count] > 1)
        [self validateGlyphsAndLayoutForContainer: container];
    else
        [self _layoutThroughGlyphIndex: 0 belowY: point.y + 1];
    if ([_textContainers count] == 1 && laidOutGlyphEnd(self) < [_textStorage length] && NSCountRangeEntries(_glyphFragments) > 0) {
        // The line holding the point is not the last one laid out, so that what is after its end is known.
        [self _layoutThroughGlyphIndex: 0 belowY: point.y + 1 + fragmentAtEntry(self, NSCountRangeEntries(_glyphFragments) - 1, NULL)->rect.size.height];
    }
    NSUInteger endOfFragment = 0;
    NSUInteger result =
            NSMaxRange([self _currentGlyphRangeForTextContainer: container]);
    NSRange range;
    NSGlyphFragment *fragment;
    NSRangeEnumerator state;
    // Fragments are in glyph order, but bidi lines are reordered visually:
    // the point is left of its line only if it is left of every fragment.
    BOOL leftOfLine = YES;
    CGFloat lineMinX = CGFLOAT_MAX;
    NSUInteger lineStart = NSNotFound;
    // Likewise the point is right of its line if it is right of every fragment's glyphs.
    CGFloat lineMaxX = -CGFLOAT_MAX;
    NSUInteger lineEnd = NSNotFound;

    if (fraction != NULL)
        *fraction = 0;

    state = NSRangeEntryEnumerator(_glyphFragments);
    NSRange entries = [self _laidEntriesForContainer: container];
    state.index = firstEntryEndingBelowY(self, point.y, entries.location, NSMaxRange(entries));

    while (state.index < NSMaxRange(entries) && NSNextRangeEnumeratorEntry(&state, &range, (void **) &fragment)) {
        if (point.y < NSMinY(fragment->rect)) {
            // Otherwise a click in the line's left padding would return
            // the end of the line.
            if (leftOfLine && lineStart != NSNotFound) {
                return lineStart;
            }
            if (lineEnd != NSNotFound && point.x >= lineMaxX) {
                endOfFragment = lineEnd;
            }
            if (endOfFragment > 0) {
                // if we're at the end of a line we want to back up before the
                // newline This is a very ugly way to do it
                if ([[_textStorage string]
                            characterAtIndex: endOfFragment - 1] == '\n') {
#if DEBUG_glyphIndexForPoint_inTextContainer_fractionOfDistanceThroughGlyph
                    NSLog(@"backing up before the newline");
#endif
                    endOfFragment--;
                }
            }
#if DEBUG_glyphIndexForPoint_inTextContainer_fractionOfDistanceThroughGlyph
            NSLog(@"early returning: %u", endOfFragment);
#endif

            return endOfFragment;
        }

        if (point.y < NSMaxY(fragment->rect) &&
            point.y >= NSMinY(fragment->rect)) {
            // The fragment rect and the used rect also cover the line
            // fragment padding, the glyphs start at the fragment location
            if (point.x >= fragment->location.x &&
                point.x < NSMaxX(fragment->usedRect)) {

#if DEBUG_glyphIndexForPoint_inTextContainer_fractionOfDistanceThroughGlyph
                NSLog(@"point: %@ is inside the fragment",
                      NSStringFromPoint(point));
#endif

                if (fragment->ellipsis) {
                    CGFloat width = NSMaxX(fragment->usedRect) - fragment->location.x;
                    CGFloat part = width > 0 ? (point.x - fragment->location.x) / width : 0;
                    if (fraction != NULL)
                        *fraction = fragment->leftToRight ? part : 1 - part;
                    return range.location;
                }
                NSRect glyphRect = fragment->usedRect;
                glyphRect.origin.x = fragment->location.x;
                NSGlyph glyphs[range.length];
                NSUInteger order[range.length];
                NSFont *font = [self _fontForGlyphRange: range];
                _UIFKerning kerning = [self _kerningForGlyphRange: range];
                NSUInteger i, length = [self getOrderedGlyphs: glyphs
                                                        range: range
                                                    baseLevel: 0
                                                        order: order];
                BOOL ltor = fragment->leftToRight;

                glyphRect.size.width = 0;
                NSGlyph previousGlyph = NSNullGlyph;
                NSDictionary *sizes = attachmentSizes(self, NO);
                CGFloat tabEnd = 0;
                BOOL endsWithTab = [self _fragment: fragment range: range endsWithTabAt: &tabEnd];

                for (i = 0; i < length; i++) {
                    NSGlyph glyph = glyphs[i];
                    BOOL isTab = endsWithTab && i + 1 == length;
                    CGFloat advance = isTab ? MAX(tabEnd - NSMinX(glyphRect), 0)
                            : glyphAdvance(self, font, kerning, sizes, range.location + order[i], glyph, previousGlyph);

                    if (glyph != NSControlGlyph || advance > 0) {
                        // The same advance, kerning included, as the typesetter laid the glyph out with.
                        previousGlyph = glyph == NSControlGlyph ? NSNullGlyph : glyph;

                        glyphRect.size.width = advance;

                        if (point.x >= NSMinX(glyphRect) &&
                            point.x <= NSMaxX(glyphRect)) {
                            if (fraction != NULL) {
                                *fraction = glyphRect.size.width > 0
                                                    ? (point.x - glyphRect.origin.x) /
                                                              glyphRect.size.width
                                                    : 0;
                                if (ltor == NO) {
                                    // Right-to-left is flipped horizontally
                                    *fraction = 1. - *fraction;
                                }
                            }
#if DEBUG_glyphIndexForPoint_inTextContainer_fractionOfDistanceThroughGlyph
                            NSLog(@"found the glyph - returning: %u",
                                  range.location + order[i]);
#endif
                            return range.location + order[i];
                        }

                        glyphRect.origin.x += advance;
                        glyphRect.size.width = 0;
                    }
                }
            }
            // We're on a line with fragments, but no inside a segment - that's
            // still a candidate

            // For the cases we hit a line at the left or right of all fragments
            if (point.x < fragment->location.x) {
                if (fragment->leftToRight) {
                    result = range.location;
                } else {
                    result = NSMaxRange(range);
                }
                if (fragment->location.x < lineMinX) {
                    lineMinX = fragment->location.x;
                    lineStart = result;
                }
            } else {
                leftOfLine = NO;
            }
            if (NSMaxX(fragment->usedRect) > lineMaxX) {
                lineMaxX = NSMaxX(fragment->usedRect);
                lineEnd = fragment->leftToRight ? NSMaxRange(range) : range.location;
            }
            endOfFragment = NSMaxRange(range);
        }
    }

#if DEBUG_glyphIndexForPoint_inTextContainer_fractionOfDistanceThroughGlyph
    NSLog(@"returning: %u", result);
#endif

    if (leftOfLine && lineStart != NSNotFound) {
        return lineStart;
    }
    if (lineEnd != NSNotFound && point.x >= lineMaxX) {
        return lineEnd;
    }
    return result;
}

/* Apple's documentation claims
 * glyphIndexForPoint:inTextContainer:fractionOfDistanceThroughGlyph: is
 * implemented using these two methods. Verify. The method was split in two for
 * the sake of Java, inefficient to keep it split */
- (NSUInteger) glyphIndexForPoint: (NSPoint) point
                  inTextContainer: (NSTextContainer *) container
{

#if DEBUG_LM_LAYOUT
    NSLog(@"glyphIndexForPoint: %@ inTextContainer: %@",
          NSStringFromPoint(point), container);
#endif

    CGFloat fraction;

    return [self glyphIndexForPoint: point
                           inTextContainer: container
            fractionOfDistanceThroughGlyph: &fraction];
}

- (CGFloat) fractionOfDistanceThroughGlyphForPoint: (NSPoint) point
                                   inTextContainer:
                                           (NSTextContainer *) container
{

#if DEBUG_LM_LAYOUT
    NSLog(@"fractionOfDistanceThroughGlyphForPoint: %@ inTextContainer: %@",
          NSStringFromPoint(point), container);
#define DEBUG_fractionOfDistanceThroughGlyphForPoint_inTextContainer 0
#endif

    CGFloat fraction;

    [self glyphIndexForPoint: point
                           inTextContainer: container
            fractionOfDistanceThroughGlyph: &fraction];

    return fraction;
}

// A glyph is one character here, so the character under the point is the glyph under it and the distance between the
// insertion points around the character is the distance through the glyph.
- (NSUInteger) characterIndexForPoint: (NSPoint) point
                       inTextContainer: (NSTextContainer *) container
        fractionOfDistanceBetweenInsertionPoints: (CGFloat *) partialFraction
{
    CGFloat fraction = 0;
    NSUInteger glyphIndex = [self glyphIndexForPoint: point
                                     inTextContainer: container
                      fractionOfDistanceThroughGlyph: &fraction];

    // A point after the last line gives the glyph count; the character nearest to it is the last one.
    NSUInteger count = [self numberOfGlyphs];
    if (glyphIndex >= count && count > 0) {
        glyphIndex = count - 1;
        fraction = 1;
    }
    if (partialFraction != NULL)
        *partialFraction = fraction;
    return [self characterIndexForGlyphAtIndex: glyphIndex];
}

// Returns the current glyph range for the given container
- (NSRange) _currentGlyphRangeForTextContainer: (NSTextContainer *) container {

#if DEBUG_LM_LAYOUT
    NSLog(@"_currentGlyphRangeForTextContainer: %@", container);
#define DEBUG__currentGlyphRangeForTextContainer 0
#endif

    // The layout of the one container is the layout of the text from its start on.
    if ([_textContainers count] == 1)
        return container == [_textContainers objectAtIndex: 0] ? NSMakeRange(0, laidOutGlyphEnd(self)) : NSMakeRange(0, 0);

    NSRange result = NSMakeRange(0, 0);
    BOOL assignFirst = YES;
    NSRangeEnumerator state = NSRangeEntryEnumerator(_glyphFragments);
    NSRange range;
    NSGlyphFragment *fragment;

    while (NSNextRangeEnumeratorEntry(&state, &range, (void **) &fragment)) {
        if (fragment->container == container) {
            if (assignFirst) {
                result = range;
                assignFirst = NO;
            } else {
                result = NSUnionRange(result, range);
            }
        }
    }
#if DEBUG__currentGlyphRangeForTextContainer
    NSLog(@"returning: %@", NSStringFromRange(result));
#endif

    return result;
}

// Validate the glyphs and layout if needed and returns the glyph range for the
// given container
- (NSRange) glyphRangeForTextContainer: (NSTextContainer *) container {
#if DEBUG_LM_LAYOUT
    NSLog(@"glyphRangeForTextContainer: %@", container);
#endif
    [self validateGlyphsAndLayoutForContainer: container];
    return [self _currentGlyphRangeForTextContainer: container];
}

- (NSRange) glyphRangeForCharacterRange: (NSRange) charRange
                   actualCharacterRange: (NSRangePointer) actualCharRange
{

#if DEBUG_LM_LAYOUT
    NSLog(@"glyphRangeForCharacterRange: %@ actualCharacterRange: %p",
          NSStringFromRange(charRange), actualCharRange);
#endif

    // As on macOS 26.7.3 (black-box), a range with part of a composed sequence gets all of it.
    charRange = [self _rangeWithWholeSequences: charRange];
    if (actualCharRange != NULL)
        *actualCharRange = charRange;

    return charRange;
}

- (NSRange) _rangeWithWholeSequences: (NSRange) range {
    if (range.length == 0 || NSMaxRange(range) > [_textStorage length])
        return range;
    NSString *string = [_textStorage string];
    _UIFGlyphSequence *first = [self _glyphSequenceAtCharacterIndex: range.location];
    _UIFGlyphSequence *last = [self _glyphSequenceAtCharacterIndex: NSMaxRange(range) - 1];
    NSUInteger start = first != nil ? first->_range.location : range.location;
    NSUInteger end = last != nil ? NSMaxRange(last->_range) : NSMaxRange(range);
    if (start > 0 && CFStringIsSurrogateLowCharacter([string characterAtIndex: start]) &&
        CFStringIsSurrogateHighCharacter([string characterAtIndex: start - 1]))
        start--;
    if (end < [_textStorage length] && CFStringIsSurrogateLowCharacter([string characterAtIndex: end]) &&
        CFStringIsSurrogateHighCharacter([string characterAtIndex: end - 1]))
        end++;
    return NSMakeRange(start, end - start);
}

- (NSRange) glyphRangeForBoundingRect: (NSRect) bounds
                      inTextContainer: (NSTextContainer *) container
{

#if DEBUG_LM_LAYOUT
    NSLog(@"glyphRangeForBoundingRect: %@ inTextContainer: %@",
          NSStringFromRect(bounds), container);
#define DEBUG_glyphRangeForBoundingRect_inTextContainer 0
#endif

    // Only the lines down to the rect are laid out, and only the ones that reach into it are looked at.
    if ([_textContainers count] > 1)
        [self validateGlyphsAndLayoutForContainer: container];
    else
        [self _layoutThroughGlyphIndex: 0 belowY: NSMaxY(bounds)];
    {
        NSRange result = NSMakeRange(NSNotFound, 0);
        NSRange entries = [self _laidEntriesForContainer: container];
        NSUInteger end = NSMaxRange(entries);

        for (NSUInteger entry = firstEntryEndingBelowY(self, NSMinY(bounds), entries.location, end); entry < end; entry++) {
            NSRange range;
            NSGlyphFragment *fragment = fragmentAtEntry(self, entry, &range);

            if (NSMinY(fragment->rect) >= NSMaxY(bounds))
                break;
            if (fragment->container == container) {
                NSRect check = fragment->rect;

                if (NSIntersectsRect(bounds, check)) {
                    NSRange extend = range;

                    if (result.location == NSNotFound)
                        result = extend;
                    else
                        result = NSUnionRange(result, extend);
                }
            }
        }
#if DEBUG_glyphRangeForBoundingRect_inTextContainer
        NSLog(@"returning: %@", NSStringFromRange(result));
#endif
        return result;
    }
}

- (NSRange) glyphRangeForBoundingRectWithoutAdditionalLayout: (NSRect) bounds
                                             inTextContainer:
                                                     (NSTextContainer *)
                                                             container
{
    return NSMakeRange(0, 0);
}

- (NSRange) rangeOfNominallySpacedGlyphsContainingIndex: (NSUInteger) glyphIndex
{
    return NSMakeRange(0, 0);
}

- (NSRect) boundingRectForGlyphRange: (NSRange) glyphRange
                     inTextContainer: (NSTextContainer *) container
{

#if DEBUG_LM_LAYOUT
    NSLog(@"boundingRectForGlyphRange: %@ inTextContainer: %@",
          NSStringFromRange(glyphRange), container);
#define DEBUG_boundingRectForGlyphRange_inTextContainer 0
#endif

    glyphRange = [self validateGlyphsAndLayoutForGlyphRange: glyphRange]; {
        NSRect result = NSZeroRect;
        NSUInteger i, rectCount = 0;
        NSRect *rects = [self rectArrayForGlyphRange: glyphRange
                            withinSelectedGlyphRange: NSMakeRange(NSNotFound, 0)
                                     inTextContainer: container
                                           rectCount: &rectCount];

        for (i = 0; i < rectCount; i++) {
            if (i == 0)
                result = rects[i];
            else
                result = NSUnionRect(result, rects[i]);
        }
#if DEBUG_boundingRectForGlyphRange_inTextContainer
        NSLog(@"returning: %@", NSStringFromRect(result));
#endif
        return result;
    }
}

// The width of the glyphs of a line fragment. The used rect of a fragment
// also covers the container's line fragment padding, so the extent of the
// glyphs themselves is derived from the fragment's location instead.
static CGFloat _glyphRunWidth(NSLayoutManager *self, NSFont *font, _UIFKerning kerning, NSDictionary *attachmentSizes, NSUInteger firstGlyph,
                              const NSUInteger *order, const NSGlyph *glyphs, NSInteger length) {
    CGFloat total = 0;
    NSGlyph previousGlyph = NSNullGlyph;

    for (NSInteger i = 0; i < length; i++) {
        total += glyphAdvance(self, font, kerning, attachmentSizes, firstGlyph + (order != NULL ? order[i] : i), glyphs[i],
                              previousGlyph);
        previousGlyph = glyphs[i] == NSControlGlyph ? NSNullGlyph : glyphs[i];
    }
    return total;
}

static inline void _appendRectToCache(NSLayoutManager *self, NSRect rect) {
    if (self->_rectCacheCount >= self->_rectCacheCapacity) {
        self->_rectCacheCapacity *= 2;
        self->_rectCache =
                NSZoneRealloc(NULL, self->_rectCache,
                              sizeof(NSRect) * self->_rectCacheCapacity);
    }

    self->_rectCache[self->_rectCacheCount++] = rect;
}

- (NSRect *) rectArrayForGlyphRange: (NSRange) glyphRange
           withinSelectedGlyphRange: (NSRange) selGlyphRange
                    inTextContainer: (NSTextContainer *) container
                          rectCount: (NSUInteger *) rectCount
{

#if DEBUG_LM_LAYOUT
    NSLog(@"rectArrayForGlyphRange: %@ withinSelectedGlyphRange: %@ "
          @"inTextContainer: %@ rectCount: %p",
          NSStringFromRange(glyphRange), NSStringFromRange(selGlyphRange),
          container, rectCount);
#define DEBUG_rectArrayForGlyphRange_withinSelectedGlyphRange_inTextContainer_rectCount \
    0
#endif

    NSRange remainder =
            (selGlyphRange.location == NSNotFound) ? glyphRange : selGlyphRange;
    // An empty range is asked about at the glyph that follows it, so that glyph has its line.
    [self _layoutThroughGlyphIndex: MAX(NSMaxRange(glyphRange), glyphRange.location + 1) belowY: -CGFLOAT_MAX];
    if (selGlyphRange.location != NSNotFound)
        [self _layoutThroughGlyphIndex: MAX(NSMaxRange(selGlyphRange), selGlyphRange.location + 1) belowY: -CGFLOAT_MAX];

    // As observed on macOS 26 (black-box), for a selection and for any other range: what goes on to the next line, or has the
    // end of its paragraph, fills the line to its end, and what comes from the line before fills it from its start. The
    // spacing between lines is filled only within the range. Test: tests/src/uifoundation_range_rects.m
    NSUInteger start = remainder.location, end = NSMaxRange(remainder);
    NSRange line = NSMakeRange(0, 0);
    CGFloat leftmost = 0, rightmost = 0;

    _rectCacheCount = 0;
    do {
        NSRange range;
        // Get the fragment to the range to process
        NSGlyphFragment *fragment =
                fragmentAtGlyphIndex(self, remainder.location, &range);

        if (fragment == NULL) {

#if DEBUG_rectArrayForGlyphRange_withinSelectedGlyphRange_inTextContainer_rectCount
            NSLog(@"fragment not found at index: %u - bailing",
                  remainder.location);
#endif

            break;
        } else if (fragment->container == container && fragment->ellipsis) {
            // QUIRK: each hidden glyph has the box of the ellipsis, so a background on hidden text is drawn under it.
            // Evidence: black-box observation on macOS 26.7.3 (tier 2).
            // Test: uifoundation_text_container_line_limits.
            _appendRectToCache(self, NSMakeRect(fragment->location.x, NSMinY(fragment->usedRect),
                    remainder.length == 0 ? 0 : NSWidth(fragment->usedRect), NSHeight(fragment->usedRect)));
        } else if (fragment->container == container) {
#if DEBUG_rectArrayForGlyphRange_withinSelectedGlyphRange_inTextContainer_rectCount
            NSLog(@"This existing range is %@\n", NSStringFromRange(range));
#endif

            // The part of the that we are interested in - start with the full
            // rect, we'll change it if we don't want the full fragment
            NSRect fill = fragment->rect;
            if (NSLocationInRange(remainder.location, range)) {
                // Part of the line fragment to process
                NSRange intersect;
                if (remainder.length > 0)
                    intersect = NSIntersectionRange(remainder, range);
                else // NSIntersectionRange's returned location is undefined for
                     // 0-length ranges
                    intersect = NSMakeRange(remainder.location, 0);

#if DEBUG_rectArrayForGlyphRange_withinSelectedGlyphRange_inTextContainer_rectCount
                NSLog(@"found a sub range to process: %@",
                      NSStringFromRange(intersect));
#endif

                // We only want part of that fragment - so check the part we
                // want by getting the interesting glyphs locations

                // Start from the glyphs themselves - we're not interested in
                // any potential white space lead (the used rect also covers
                // the line fragment padding)
                if (!NSLocationInRange(range.location, line))
                    line = [self _lineOfFragment: fragment range: range forRange: NSMakeRange(start, end - start)
                                      leftmost: &leftmost rightmost: &rightmost];
                BOOL truncated = fragment->truncatedRange.length != 0;
                BOOL goesOn = !truncated && end > NSMaxRange(line);
                BOOL comesFrom = !truncated && start < line.location && range.location == line.location;
                CGFloat top = NSMinY(start < line.location ? fragment->rect : fragment->usedRect);
                CGFloat bottom = NSMaxY(goesOn ? fragment->rect : fragment->usedRect);
                fill.origin.y = top;
                fill.size.height = bottom - top;
                fill.origin.x = fragment->location.x;

                NSGlyph glyphs[range.length], previousGlyph = NSNullGlyph;
                NSUInteger order[range.length];
                NSInteger i, length = [self getOrderedGlyphs: glyphs
                                                       range: range
                                                   baseLevel: 0
                                                       order: order];
                NSFont *font = [self _fontForGlyphRange: range];
                _UIFKerning kerning = [self _kerningForGlyphRange: range];
                NSDictionary *sizes = attachmentSizes(self, NO);
                CGFloat advance;

                BOOL ltor = fragment->leftToRight;

                // Starts with a 0 width - we'll grow it with the width of the
                // glyphs from our intersect range
                fill.size.width = 0;

                CGFloat glyphsRight =
                        fragment->location.x +
                        _glyphRunWidth(self, font, kerning, sizes, range.location, order, glyphs, length);
                CGFloat lineLeft = NSMinX(fragment->rect) + [container lineFragmentPadding];
                CGFloat lineRight = NSMaxX(fragment->rect) - [container lineFragmentPadding];
                NSUInteger lastCharacter = [self characterIndexForGlyphAtIndex: NSMaxRange(range) - 1];
                BOOL toLineEnd = !truncated && NSMaxRange(range) == NSMaxRange(line) && NSMaxRange(range) <= end &&
                        (goesOn || (lastCharacter < [_textStorage length] &&
                                    [[NSCharacterSet newlineCharacterSet]
                                            characterIsMember: [[_textStorage string] characterAtIndex: lastCharacter]]));

                // Where the whitespace at the end of this part starts.
                NSUInteger spaces = NSMaxRange(range);
                while (spaces > range.location) {
                    NSUInteger character = [self characterIndexForGlyphAtIndex: spaces - 1];
                    if (character >= [_textStorage length] || ![[NSCharacterSet whitespaceAndNewlineCharacterSet]
                                characterIsMember: [[_textStorage string] characterAtIndex: character]])
                        break;
                    spaces--;
                }

                if (ltor) {
                    CGFloat pen = fragment->location.x, textEnd = pen;
                    for (i = 0; i < length; i++) {
                        NSGlyph glyph = glyphs[i];

                        if (glyph == NSControlGlyph)
                            glyph = NSNullGlyph;

                        advance = glyphAdvance(self, font, kerning, sizes, range.location + i, glyph, previousGlyph);
                        pen += advance;
                        if (range.location + i < spaces)
                            textEnd = pen;
                        if (range.location + i < intersect.location) {
                            // Not yet part of intersect - advance the fill rect
                            // origin
                            fill.origin.x += advance;
                        } else if (range.location + i <
                                   NSMaxRange(intersect)) {
                            // Part of intersect - grow the width (the glyph
                            // at the end of the range is not part of it)
                            fill.size.width += advance;
                        }
                        previousGlyph = glyph;
                    }
                    CGFloat right = NSMaxX(fill);
                    if (NSMaxRange(range) <= end)
                        [self _fragment: fragment range: range endsWithTabAt: &right];
                    // Text of the other direction can be on that side of it.
                    if (toLineEnd && fragment->location.x == rightmost)
                        right = MAX(right, lineRight);
                    if (comesFrom && fragment->location.x == leftmost)
                        fill.origin.x = MIN(fill.origin.x, lineLeft);
                    // The whitespace that hangs past the end of the line has no box out there.
                    if (spaces < NSMaxRange(range) && NSMaxRange(range) == NSMaxRange(line) &&
                            [container containerSize].width > 0 && textEnd <= lineRight + 0.01) {
                        right = MIN(right, lineRight);
                        fill.origin.x = MIN(fill.origin.x, lineRight);
                    }
                    fill.size.width = right - fill.origin.x;
                } else {
                    // Start from the right
                    fill.origin.x = glyphsRight;
                    NSGlyph logical[range.length];
                    for (i = 0; i < length; i++) {
                        logical[order[i]] = glyphs[i];
                    }
                    for (i = 0; i < length; i++) {
                        NSGlyph glyph = logical[i];

                        if (glyph == NSControlGlyph)
                            glyph = NSNullGlyph;

                        advance = glyphAdvance(self, font, kerning, sizes, range.location + i, glyph, previousGlyph);
                        if (range.location + i < intersect.location) {
                            // Not yet part of intersect - advance the fill rect
                            // origin to the left
                            fill.origin.x -= advance;
                        } else if (range.location + i <
                                   NSMaxRange(intersect)) {
                            // Part of intersect - grow the width to the left
                            fill.size.width += advance;
                            fill.origin.x -= advance;
                        }
                        previousGlyph = glyph;
                    }
                    CGFloat right = NSMaxX(fill);
                    if (toLineEnd && fragment->location.x == leftmost)
                        fill.origin.x = MIN(fill.origin.x, lineLeft);
                    if (comesFrom && fragment->location.x == rightmost)
                        right = MAX(right, lineRight);
                    fill.size.width = right - fill.origin.x;
                }

                range = intersect;
            }

#if DEBUG_rectArrayForGlyphRange_withinSelectedGlyphRange_inTextContainer_rectCount
            NSLog(@"appending rect to cache: %@", NSStringFromRect(fill));
#endif

            _appendRectToCache(self, fill);
        }
        // Remove the range we just processed
        NSUInteger next = MIN(NSMaxRange(range), end);
        remainder = NSMakeRange(next, end - next);

    } while (remainder.length > 0);

    *rectCount = _rectCacheCount;

#if DEBUG_rectArrayForGlyphRange_withinSelectedGlyphRange_inTextContainer_rectCount
    NSLog(@"returning %d rects", *rectCount);
#endif

    return _rectCache;
}

- (NSUInteger) characterIndexForGlyphAtIndex: (NSUInteger) glyphIndex {
    // Validate glyphs;

    return glyphIndex;
}

- (NSUInteger) glyphIndexForCharacterAtIndex: (NSUInteger) charIndex {
    return charIndex;
}

- (NSRange) characterRangeForGlyphRange: (NSRange) glyphRange
                       actualGlyphRange: (NSRangePointer) actualGlyphRange
{
    // As the other way round, a caller that asks for the actual range gets whole clusters (black-box, macOS 26.7.3). The
    // layout manager's own callers, which do not ask, get the characters of just the glyphs.
    if (actualGlyphRange != NULL) {
        glyphRange = [self _rangeWithWholeSequences: glyphRange];
        *actualGlyphRange = glyphRange;
    }

    return glyphRange;
}

- (NSRect *) rectArrayForCharacterRange: (NSRange) characterRange
           withinSelectedCharacterRange: (NSRange) selectedCharRange
                        inTextContainer: (NSTextContainer *) container
                              rectCount: (NSUInteger *) rectCount
{

#if DEBUG_LM_LAYOUT
    NSLog(@"rectArrayForCharacterRange: %@ withinSelectedCharacterRange: %@ "
          @"inTextContainer: %@ rectCount: %p",
          NSStringFromRange(characterRange),
          NSStringFromRange(selectedCharRange), container, rectCount);
#endif

    NSRange glyphRange = [self glyphRangeForCharacterRange: characterRange
                                      actualCharacterRange: NULL];
    NSRange glyphSelRange = [self glyphRangeForCharacterRange: selectedCharRange
                                         actualCharacterRange: NULL];

    return [self rectArrayForGlyphRange: glyphRange
               withinSelectedGlyphRange: glyphSelRange
                        inTextContainer: container
                              rectCount: rectCount];
}

// The glyphs are laid out from the start of the text on, up to the glyph before this one; the number of glyphs when all are.
- (NSUInteger) firstUnlaidGlyphIndex {
    // QUIRK: after the last container fills, the glyphs with no line still count as processed.
    // Evidence: black-box observation on macOS 26.7.3 (tier 2).
    // Test: uifoundation_text_container_line_limits.
    return layoutState(self)->containerFull ? [self numberOfGlyphs] : laidOutGlyphEnd(self);
}

- (NSUInteger) firstUnlaidCharacterIndex {
    return [self characterIndexForGlyphAtIndex: [self firstUnlaidGlyphIndex]];
}

- (void) getFirstUnlaidCharacterIndex: (NSUInteger *) charIndex
                           glyphIndex: (NSUInteger *) glyphIndex
{
    *charIndex = [self firstUnlaidCharacterIndex];
    *glyphIndex = [self firstUnlaidGlyphIndex];
}

#define DEBUG_LM_DRAWING 0

// UIFoundation draws into the context AppKit has made current, which it gets
// through the provider AppKit registers. Without one there is nothing to draw
// into and these do nothing.

// Fills the rectangle with the current fill colour, replacing what is there.
static void _fillRect(NSRect rect) {
    CGContextRef context = _UIFoundationCurrentCGContext();
    if (context == NULL)
        return;
    CGContextSaveGState(context);
    CGContextSetBlendMode(context, kCGBlendModeCopy);
    CGContextFillRect(context, NSRectToCGRect(rect));
    CGContextRestoreGState(context);
}

// Strokes the lines with the current stroke colour, using the given width,
// cap and dash pattern and the default join, miter limit and flatness.
static void _strokeLines(CGPathRef path, CGFloat lineWidth, CGLineCap lineCap,
                         const CGFloat *dashes, size_t dashCount)
{
    CGContextRef context = _UIFoundationCurrentCGContext();
    if (context == NULL)
        return;
    CGContextSaveGState(context);
    CGContextSetLineWidth(context, lineWidth);
    CGContextSetMiterLimit(context, 10.0);
    CGContextSetFlatness(context, 0.6);
    CGContextSetLineCap(context, lineCap);
    CGContextSetLineJoin(context, kCGLineJoinMiter);
    CGContextSetLineDash(context, 0.0, dashes, dashCount);
    CGContextBeginPath(context);
    CGContextAddPath(context, path);
    CGContextStrokePath(context);
    CGContextRestoreGState(context);
}

// The implementations below, to tell whether a subclass (or a program that replaces methods) has its own.
static IMP ownShowPackedGlyphs, ownShowCGGlyphs, ownShowCGGlyphsWithMatrix;

#define SHOW_PACKED_GLYPHS @selector(showPackedGlyphs:length:glyphRange:atPoint:font:color:printingAdjustment:)
#define SHOW_CG_GLYPHS @selector(showCGGlyphs:positions:count:font:textMatrix:attributes:inContext:)
#define SHOW_CG_GLYPHS_WITH_MATRIX @selector(showCGGlyphs:positions:count:font:matrix:attributes:inContext:)

+ (void) load {
    ownShowPackedGlyphs = class_getMethodImplementation(self, SHOW_PACKED_GLYPHS);
    ownShowCGGlyphs = class_getMethodImplementation(self, SHOW_CG_GLYPHS);
    ownShowCGGlyphsWithMatrix = class_getMethodImplementation(self, SHOW_CG_GLYPHS_WITH_MATRIX);
}

// The positions are where the glyphs go in user space: textMatrix, which turns the glyphs over in a flipped view, does not
// apply to them.
- (void) showCGGlyphs: (const CGGlyph *) glyphs positions: (const CGPoint *) positions count: (NSInteger) count
                 font: (NSFont *) font textMatrix: (CGAffineTransform) textMatrix
           attributes: (NSDictionary *) attributes inContext: (CGContextRef) context
{
    if (glyphs == NULL || positions == NULL || count <= 0 || font == nil || context == NULL)
        return;
    CGContextSaveGState(context);
    CGContextSetTextMatrix(context, textMatrix);
    if (CGAffineTransformIsIdentity(textMatrix)) {
        CTFontDrawGlyphs((CTFontRef) font, glyphs, positions, count, context);
    } else {
        CGAffineTransform inverse = CGAffineTransformInvert(textMatrix);
        NSMutableData *data = [NSMutableData dataWithLength: count * sizeof(CGPoint)];
        CGPoint *converted = [data mutableBytes];
        for (NSInteger i = 0; i < count; i++)
            converted[i] = CGPointApplyAffineTransform(positions[i], inverse);
        CTFontDrawGlyphs((CTFontRef) font, glyphs, converted, count, context);
    }
    CGContextRestoreGState(context);
}

// What macOS had before 10.15.
- (void) showCGGlyphs: (const CGGlyph *) glyphs positions: (const NSPoint *) positions count: (NSUInteger) count
                 font: (NSFont *) font matrix: (NSAffineTransform *) textMatrix
           attributes: (NSDictionary *) attributes inContext: (NSGraphicsContext *) graphicsContext
{
    CGAffineTransform matrix = CGAffineTransformIdentity;
    if (textMatrix != nil) {
        NSAffineTransformStruct values = [textMatrix transformStruct];
        matrix = CGAffineTransformMake(values.m11, values.m12, values.m21, values.m22, values.tX, values.tY);
    }
    [self showCGGlyphs: glyphs positions: (const CGPoint *) positions count: count font: font textMatrix: matrix
            attributes: attributes inContext: (CGContextRef) [graphicsContext graphicsPort]];
}

// Draws glyphs with the colour that is set, through the method a subclass overrides.
// QUIRK: an override of the method with matrix: is called rather than one of its replacement. Not documented. Evidence:
// black-box observation on macOS 10.14.4 (tier 2); macOS 27.3 calls the one with textMatrix: only.
// Test: cocotron's tests/appkit-text-system-apis.m
- (void) _showCGGlyphs: (const CGGlyph *) glyphs positions: (const CGPoint *) positions count: (NSUInteger) count
                  font: (NSFont *) font attributes: (NSDictionary *) attributes inContext: (CGContextRef) context
{
    CGAffineTransform matrix = CGContextGetTextMatrix(context);
    matrix.tx = matrix.ty = 0;
    if ([self methodForSelector: SHOW_CG_GLYPHS_WITH_MATRIX] != ownShowCGGlyphsWithMatrix) {
        NSAffineTransform *transform = [NSAffineTransform transform];
        NSAffineTransformStruct values = {matrix.a, matrix.b, matrix.c, matrix.d, 0, 0};
        [transform setTransformStruct: values];
        [self showCGGlyphs: glyphs positions: (const NSPoint *) positions count: count font: font matrix: transform
                attributes: attributes inContext: _UIFoundationCurrentGraphicsContext()];
    } else {
        [self showCGGlyphs: glyphs positions: positions count: count font: font textMatrix: matrix
                attributes: attributes inContext: context];
    }
}

- (BOOL) _overridesShowCGGlyphs {
    return [self methodForSelector: SHOW_CG_GLYPHS] != ownShowCGGlyphs ||
           [self methodForSelector: SHOW_CG_GLYPHS_WITH_MATRIX] != ownShowCGGlyphsWithMatrix;
}

// Shows the glyphs of a run whose first one is at point. With attributes they go through -showCGGlyphs:..., which a
// subclass overrides; without, they are drawn in one operation.
- (void) _showGlyphs: (const CGGlyph *) glyphs count: (NSUInteger) count glyphRange: (NSRange) glyphRange
             atPoint: (NSPoint) point font: (NSFont *) font color: (NSColor *) color attributes: (NSDictionary *) attributes
{
    CGContextRef context = _UIFoundationCurrentCGContext();
    if (context == NULL || count == 0)
        return;
    // Sets the font, its size and the text matrix in the current context.
    [font set];
    if (color)
        [color setFill];
    else
        [_UIFoundationTextColorForRole(_UIFoundationTextColorRoleControlText) setFill];
    CGSize advances[count];
    [font getAdvancements: advances forCGGlyphs: glyphs count: count];
    // The pair kerning the layout gave a glyph moves the glyphs after it, and so does spacing; a mark stays on its base.
    if (count > 1) {
        _UIFKerning kerning = [self _kerningForGlyphRange: glyphRange];
        for (NSUInteger i = 1; i < count; ++i)
            advances[i - 1].width += _UIFGlyphAdvance(font, kerning, glyphs[i], glyphs[i - 1]) - advances[i].width;
    }

    if (attributes != nil) {
        CGPoint positions[count];
        CGPoint position = NSPointToCGPoint(point);
        for (NSUInteger i = 0; i < count; i++) {
            positions[i] = position;
            position.x += advances[i].width;
        }
        [self _showCGGlyphs: glyphs positions: positions count: count font: font attributes: attributes inContext: context];
        return;
    }
    CGContextSetTextPosition(context, point.x, point.y);
    CGContextShowGlyphsWithAdvances(context, glyphs, advances, count);
}

- (void) showPackedGlyphs: (char *) glyphs
                    length: (NSUInteger) length
                glyphRange: (NSRange) glyphRange
                   atPoint: (NSPoint) point
                      font: (NSFont *) font
                     color: (NSColor *) color
        printingAdjustment: (NSSize) printingAdjustment
{
    [self _showGlyphs: (const CGGlyph *) glyphs count: length / sizeof(CGGlyph) glyphRange: glyphRange atPoint: point
                 font: font color: color attributes: nil];
}

// Most layout managers override none of the methods that show glyphs, and their text takes the short way.
- (void) _drawPackedGlyphs: (char *) glyphs length: (NSUInteger) length range: (NSRange) range atPoint: (NSPoint) point
                      font: (NSFont *) font attributes: (NSDictionary *) attributes
{
    NSColor *color = NSForegroundColorAttributeInDictionary(attributes);
    if ([self _overridesShowCGGlyphs])
        [self _showGlyphs: (const CGGlyph *) glyphs count: length / sizeof(CGGlyph) glyphRange: range atPoint: point
                     font: font color: color attributes: attributes ?: [NSDictionary dictionary]];
    else if ([self methodForSelector: SHOW_PACKED_GLYPHS] != ownShowPackedGlyphs)
        [self showPackedGlyphs: glyphs length: length glyphRange: range atPoint: point font: font color: color
            printingAdjustment: NSZeroSize];
    else
        [self _showGlyphs: (const CGGlyph *) glyphs count: length / sizeof(CGGlyph) glyphRange: range atPoint: point
                     font: font color: color attributes: nil];
}

- (void) drawSelectionAtPoint: (NSPoint) origin {

#if DEBUG_LM_DRAWING
    NSLog(@"drawSelectionAtPoint: %@", NSStringFromPoint(origin));
#define DEBUG_LM_DRAWSELECTIONATPOINT 0
#endif

    NSTextView *textView = [self textViewForBeginningOfSelection];
    NSColor *selectedColor = [[textView selectedTextAttributes]
            objectForKey: NSBackgroundColorAttributeName];
    NSRange range;
    NSRect *rectArray;
    NSUInteger i, rectCount = 0;

    if (textView == nil)
        return;

    range = [textView selectedRange];
    if (range.length == 0)
        return;

    rectArray = [self rectArrayForGlyphRange: range
                    withinSelectedGlyphRange: range
                             inTextContainer: [textView textContainer]
                                   rectCount: &rectCount];

#if DEBUG_LM_DRAWSELECTIONATPOINT
    NSLog(@"    rectArray: %@", rectArray);
#endif

    if (selectedColor == nil)
        selectedColor = _UIFoundationTextColorForRole(
                _UIFoundationTextColorRoleSelectedTextBackground);

    if (rectCount == 0)
        return;

    NSMutableData *fillData = [NSMutableData dataWithLength: sizeof(NSRect) * rectCount];
    NSRect *fills = [fillData mutableBytes];

    for (i = 0; i < rectCount; i++) {
        fills[i] = rectArray[i];
        fills[i].origin.x += origin.x;
        fills[i].origin.y += origin.y;
    }
    [selectedColor setFill];
    [self fillBackgroundRectArray: fills count: rectCount forCharacterRange: range color: selectedColor];
}

- (void) fillBackgroundRectArray: (const NSRect *) rectArray
                          count: (NSUInteger) rectCount
              forCharacterRange: (NSRange) charRange
                          color: (NSColor *) color
{
    // The colour is already the fill colour of the graphics state: drawing sets it before the call, and a subclass
    // may set another one before calling super.
    for (NSUInteger i = 0; i < rectCount; i++)
        _fillRect(rectArray[i]);
}

static int compareTextBlockDepth(const void *first, const void *second) {
    const UIFTextBlockRect *a = first, *b = second;
    NSUInteger x = a->depth, y = b->depth;
    if (x == y) {
        x = a->range.location;
        y = b->range.location;
    }
    return x < y ? -1 : x > y;
}

typedef struct {
    NSRange range;
    NSTextContainer *container;
    NSMutableData *drawn;
} UIFTextBlockCollection;

static void collectBlockRects(const void *key, const void *value, void *context) {
    UIFTextBlockRects *entries = (UIFTextBlockRects *) value;
    UIFTextBlockCollection *collection = context;
    for (NSUInteger i = firstBlockRectEndingAfter(entries, collection->range.location);
            i < entries->count && entries->rects[i].range.location < NSMaxRange(collection->range); i++) {
        UIFTextBlockRect *entry = &entries->rects[i];
        if (entry->container == nil || entry->container == collection->container)
            [collection->drawn appendBytes: entry length: sizeof(*entry)];
    }
}

// The text blocks that have glyphs in the range, an outer one before those in it.
- (void) _drawTextBlocksInGlyphRange: (NSRange) glyphRange inTextContainer: (NSTextContainer *) container
                             atPoint: (NSPoint) origin flipped: (BOOL) flipped usedHeight: (CGFloat) usedHeight {
    CFDictionaryRef table = layoutState(self)->blockBounds;
    if (table == NULL)
        return;
    UIFTextBlockCollection collection = {glyphRange, container, [NSMutableData data]};
    forEachBlock(table, collectBlockRects, &collection);
    // A copy: a block can draw itself, and then also ask for layout.
    UIFTextBlockRect *drawn = [collection.drawn mutableBytes];
    NSUInteger count = [collection.drawn length] / sizeof(*drawn);
    qsort(drawn, count, sizeof(*drawn), compareTextBlockDepth);
    for (NSUInteger i = 0; i < count; i++)
        [[drawn[i].block retain] autorelease];
    for (NSUInteger i = 0; i < count; i++) {
        NSRect frame = drawn[i].rect;
        if (NSIsEmptyRect(frame))
            continue;
        if (!flipped)
            frame.origin.y = usedHeight - NSMaxY(frame);
        NSRange characters = [self characterRangeForGlyphRange: drawn[i].range actualGlyphRange: NULL];
        [drawn[i].block drawBackgroundWithFrame: NSOffsetRect(frame, origin.x, origin.y) inView: [container textView]
                                 characterRange: characters layoutManager: self];
    }
}

- (void) drawBackgroundForGlyphRange: (NSRange) glyphRange
                             atPoint: (NSPoint) origin
{

#if DEBUG_LM_DRAWING
    NSLog(@"drawBackgroundForGlyphRange: %@ atPoint: %@",
          NSStringFromRange(glyphRange), NSStringFromPoint(origin));
#define DEBUG_LM_DRAWBACKGROUNDFORGLYPHRANGE 0
#endif

    glyphRange = [self validateGlyphsAndLayoutForGlyphRange: glyphRange]; {
        // The effective range is all the glyphs of the container: only the ones asked for are drawn.
        NSRange containerRange;
        NSTextContainer *container =
                [self textContainerForGlyphAtIndex: glyphRange.location
                                    effectiveRange: &containerRange];
        if (container == nil) {
            return;
        }
        glyphRange = NSIntersectionRange(glyphRange, containerRange);
        NSRange characterRange = [self characterRangeForGlyphRange: glyphRange
                                                  actualGlyphRange: NULL];
        NSUInteger location = characterRange.location;
        NSUInteger limit = NSMaxRange(characterRange);
        BOOL isFlipped = _UIFoundationCurrentContextIsFlipped();
        CGFloat usedHeight = [self _usedHeightForContainer: container flipped: isFlipped];
        [self _drawTextBlocksInGlyphRange: glyphRange inTextContainer: container
                                atPoint: origin flipped: isFlipped usedHeight: usedHeight];

        while (location < limit) {
            NSRange effectiveRange;
            NSDictionary *attributes =
                    [_textStorage attributesAtIndex: location
                                     effectiveRange: NULL];
            // Changes of other attributes do not divide a background: it would have gaps between the lines.
            [_textStorage attribute: NSBackgroundColorAttributeName
                             atIndex: location
               longestEffectiveRange: &effectiveRange
                             inRange: NSMakeRange(location, limit - location)];

            // Only the characters that are drawn matter: a run of attributes can be the whole of a long text.
            effectiveRange = NSIntersectionRange(characterRange, effectiveRange);

            // Cut the range where temporary attributes start or end, so that they get the right places. The temporary
            // attributes are looked at run by run.
            for (NSUInteger tempOffset = effectiveRange.location; tempOffset < NSMaxRange(effectiveRange);) {
                NSRange tempEffectiveRange = NSMakeRange(0, 0);
                NSDictionary *tempAttrs = [self temporaryAttributesAtCharacterIndex: tempOffset
                                                                     effectiveRange: &tempEffectiveRange];
                NSUInteger tempEnd = MAX(NSMaxRange(tempEffectiveRange), tempOffset + 1);
                if ([tempAttrs count] > 0) {
                    NSUInteger end = tempOffset > location ? tempOffset : MIN(tempEnd, NSMaxRange(effectiveRange));
                    effectiveRange.length = end - effectiveRange.location;
                    break;
                }
                tempOffset = tempEnd;
            }

            NSRange tempEffectiveRange = NSMakeRange(0, 0);
            NSDictionary *tempAttrs = [self
                    temporaryAttributesAtCharacterIndex: location
                                         effectiveRange: &tempEffectiveRange];
            if ([tempAttrs count] > 0) {
                // Merge in the temporary attributes
                BOOL checkTemporaryAttributesUsage = [_delegate
                        respondsToSelector: @selector
                        (layoutManager:
                                shouldUseTemporaryAttributes:forDrawingToScreen
                                                            :atCharacterIndex
                                                            :effectiveRange:)];
                if (checkTemporaryAttributesUsage) {
                    tempAttrs = [_delegate layoutManager: self
                            shouldUseTemporaryAttributes: tempAttrs
                                      forDrawingToScreen:
                                              _UIFoundationCurrentContextIsDrawingToScreen()
                                        atCharacterIndex: location
                                          effectiveRange: NULL];
                }
                NSMutableDictionary *dict =
                        [[attributes mutableCopy] autorelease];
                [dict addEntriesFromDictionary: tempAttrs];
                attributes = dict;
            }

            NSColor *color =
                    [attributes objectForKey: NSBackgroundColorAttributeName];

            effectiveRange =
                    NSIntersectionRange(characterRange, effectiveRange);

            if (color != nil) {
                NSUInteger i, rectCount;
                NSRect *rects = [self
                          rectArrayForCharacterRange: effectiveRange
                        withinSelectedCharacterRange: NSMakeRange(NSNotFound, 0)
                                     inTextContainer: container
                                           rectCount: &rectCount];

                NSMutableData *fillData = [NSMutableData dataWithLength: sizeof(NSRect) * rectCount];
                NSRect *fills = [fillData mutableBytes];

                for (i = 0; i < rectCount; i++) {
                    NSRect fill = rects[i];

                    if (!isFlipped)
                        fill.origin.y =
                                usedHeight - (fill.origin.y + fill.size.height);

                    fill.origin.x += origin.x;
                    fill.origin.y += origin.y;

                    fills[i] = fill;
                }
                if (rectCount > 0) {
                    [color setFill];
                    [self fillBackgroundRectArray: fills
                                            count: rectCount
                                forCharacterRange: effectiveRange
                                            color: color];
                }
            }

            location = NSMaxRange(effectiveRange);
        }
    }
    [self drawSelectionAtPoint: origin];
}

// The colour of a line drawn over text (underline, strikethrough): the attribute `key`, else the text's foreground
// colour, else the default text colour. Temporary attributes count, as they do for the text itself.
- (NSColor *) _overprintColorForAttribute: (NSString *) key
                         atCharacterIndex: (NSUInteger) index
{
    NSDictionary *attributes = [_textStorage attributesAtIndex: index
                                                effectiveRange: NULL];
    NSDictionary *tmpAttrs = [self temporaryAttributesAtCharacterIndex: index
                                                        effectiveRange: NULL];
    if ([tmpAttrs count] > 0) {
        BOOL checkTemporaryAttributesUsage = [_delegate
                respondsToSelector: @selector
                (layoutManager:
                        shouldUseTemporaryAttributes:forDrawingToScreen
                                                    :atCharacterIndex
                                                    :effectiveRange:)];
        if (checkTemporaryAttributesUsage) {
            tmpAttrs = [_delegate layoutManager: self
                    shouldUseTemporaryAttributes: tmpAttrs
                              forDrawingToScreen: _UIFoundationCurrentContextIsDrawingToScreen()
                                atCharacterIndex: index
                                  effectiveRange: NULL];
        }
        NSMutableDictionary *dict = [[attributes mutableCopy] autorelease];
        [dict addEntriesFromDictionary: tmpAttrs];
        attributes = dict;
    }

    NSColor *color = [attributes objectForKey: key];
    if (color == nil)
        color = NSForegroundColorAttributeInDictionary(attributes);
    return color;
}

// Lines that decorate text follow the baseline of the text, as on macOS 26 (black-box), and not the line, which can be higher.
// Answers how far the bottom of the glyph's own font is above the bottom of its line, and the line height of that font.
- (CGFloat) _riseOfGlyphAtIndex: (NSUInteger) glyphIndex inLineRect: (NSRect) rect height: (CGFloat *) height {
    NSDictionary *attributes = [[self textStorage] attributesAtIndex: [self characterIndexForGlyphAtIndex: glyphIndex]
                                                      effectiveRange: NULL];
    NSFont *font = [self _layoutFontForFont: NSFontAttributeInDictionary(attributes)];
    *height = ceilf([self _lineHeightForFont: font]);
    CGFloat top = NSMinY(rect) + [self locationForGlyphAtIndex: glyphIndex].y - NSLineBaselineOffsetForFont(font);
    return NSMaxY(rect) - (top + *height);
}

- (void) drawUnderlineForGlyphRange: (NSRange) glyphRange
                      underlineType: (NSInteger) underlineVal
                     baselineOffset: (CGFloat) baselineOffset
                   lineFragmentRect: (NSRect) lineRect
             lineFragmentGlyphRange: (NSRange) lineGlyphRange
                    containerOrigin: (NSPoint) containerOrigin
{
#if DEBUG_LM_DRAWING
    NSLog(@"drawUnderlineForGlyphRange: %@ underlineType: %@ baselineOffset: "
          @"%f "
          @"lineFragmentRect: %@ lineFragmentGlyphRange: %@ containerOrigin: "
          @"%@",
          NSStringFromRange(glyphRange), underlineVal, baselineOffset,
          NSStringFromRect(lineRect), NSStringFromRange(lineGlyphRange),
          NSStringFromPoint(containerOrigin));
#define DEBUG_LM_DRAWUNDERLINEFORGLYPHRANGE 0
#endif

    NSUInteger i, rectCount;
    NSRange characterRange = [self characterRangeForGlyphRange: glyphRange
                                              actualGlyphRange: NULL];
    BOOL isFlipped = _UIFoundationCurrentContextIsFlipped();
    NSTextContainer *container =
            [self textContainerForGlyphAtIndex: glyphRange.location
                                effectiveRange: NULL];

    NSRect *rects = [self rectArrayForCharacterRange: characterRange
                        withinSelectedCharacterRange: NSMakeRange(NSNotFound, 0)
                                     inTextContainer: container
                                           rectCount: &rectCount];

    CGFloat height, rise = rectCount > 0 ? [self _riseOfGlyphAtIndex: glyphRange.location inLineRect: rects[0] height: &height] : 0;

    CGMutablePathRef path = CGPathCreateMutable();

    // Lots more stylistic options available than just this
    CGFloat lineWidth = (underlineVal & NSUnderlineStyleThick) ? 1 : .5;
    CGFloat lineDash[] = {.75, 3.25};
    size_t lineDashCount = (underlineVal & NSUnderlinePatternDash)
                                   ? sizeof(lineDash) / sizeof(lineDash[0])
                                   : 0;

    NSPoint origin = containerOrigin;

    for (i = 0; i < rectCount; i++) {
        NSRect fill = rects[i];

        fill.origin.y += isFlipped ? fill.size.height - rise - 1 : rise;

        fill.origin.x += origin.x;
        fill.origin.y +=
                origin.y + baselineOffset -
                .5; // .5 so it's better aligned on pixels - looks sharper
        CGFloat width = fill.size.width;
        CGPathMoveToPoint(path, NULL, fill.origin.x, fill.origin.y);
        CGPathAddLineToPoint(path, NULL, fill.origin.x + width, fill.origin.y);
    }

    NSColor *underlineColor =
            [self _overprintColorForAttribute: NSUnderlineColorAttributeName
                             atCharacterIndex: characterRange.location];
    [underlineColor set];
    _strokeLines(path, lineWidth, kCGLineCapSquare, lineDash, lineDashCount);
    CGPathRelease(path);
}

// The part of glyphRange without the white space that starts and ends its line. Space between words stays, also at the end of
// the range.
// A method and not a Block: the ppc slice is built with a GCC that has no Blocks.
- (BOOL) _isOuterSpaceGlyph: (NSUInteger) glyph {
    unichar c = [[[self textStorage] string] characterAtIndex: [self characterIndexForGlyphAtIndex: glyph]];
    return c != 0x00A0 && [[NSCharacterSet whitespaceAndNewlineCharacterSet] characterIsMember: c];
}

- (NSRange) _rangeWithoutOuterSpace: (NSRange) glyphRange inLine: (NSRange) line {
    while (line.length > 0 && [self _isOuterSpaceGlyph: line.location]) {
        line.location++;
        line.length--;
    }
    while (line.length > 0 && [self _isOuterSpaceGlyph: NSMaxRange(line) - 1])
        line.length--;
    return NSIntersectionRange(glyphRange, line);
}

- (void) underlineGlyphRange: (NSRange) glyphRange
                 underlineType: (NSInteger) underlineVal
              lineFragmentRect: (NSRect) lineRect
        lineFragmentGlyphRange: (NSRange) lineGlyphRange
               containerOrigin: (NSPoint) containerOrigin
{
    // A full implementation would honor options like NSUnderlineByWord.
    glyphRange = [self _rangeWithoutOuterSpace: glyphRange inLine: lineGlyphRange];
    if (glyphRange.length == 0)
        return;
    [self drawUnderlineForGlyphRange: glyphRange
                       underlineType: underlineVal
                      baselineOffset: 0
                    lineFragmentRect: lineRect
              lineFragmentGlyphRange: lineGlyphRange
                     containerOrigin: containerOrigin];
}

- (void) drawStrikethroughForGlyphRange: (NSRange) glyphRange
                      strikethroughType: (NSInteger) strikethroughVal
                         baselineOffset: (CGFloat) baselineOffset
                       lineFragmentRect: (NSRect) lineRect
                 lineFragmentGlyphRange: (NSRange) lineGlyphRange
                        containerOrigin: (NSPoint) containerOrigin
{
#if DEBUG_LM_DRAWING
    NSLog(@"drawStrikethroughForGlyphRange: %@ strikethroughType: %@ "
          @"baselineOffset: %f lineFragmentRect: %@ lineFragmentGlyphRange: %@ "
          @"containerOrigin: %@",
          NSStringFromRange(glyphRange), strikethroughVal, baselineOffset,
          NSStringFromRect(lineRect), NSStringFromRange(lineGlyphRange),
          NSStringFromPoint(containerOrigin));
#define DEBUG_LM_DRAWSTRIKETHROUGHFORGLYPHRANGE 0
#endif

    NSUInteger i, rectCount;
    NSRange characterRange = [self characterRangeForGlyphRange: glyphRange
                                              actualGlyphRange: NULL];
    BOOL isFlipped = _UIFoundationCurrentContextIsFlipped();
    NSTextContainer *container =
            [self textContainerForGlyphAtIndex: glyphRange.location
                                effectiveRange: NULL];
    NSRect *rects = [self rectArrayForCharacterRange: characterRange
                        withinSelectedCharacterRange: NSMakeRange(NSNotFound, 0)
                                     inTextContainer: container
                                           rectCount: &rectCount];

    CGFloat height, rise = rectCount > 0 ? [self _riseOfGlyphAtIndex: glyphRange.location inLineRect: rects[0] height: &height] : 0;

    CGMutablePathRef path = CGPathCreateMutable();

    // Lots more stylistic options available than just this
    CGFloat lineWidth = (strikethroughVal & NSUnderlineStyleThick) ? 1 : .5;
    CGFloat lineDash[] = {.75, 3.25};
    size_t lineDashCount = (strikethroughVal & NSUnderlinePatternDash)
                                   ? sizeof(lineDash) / sizeof(lineDash[0])
                                   : 0;

    NSPoint origin = containerOrigin;

    for (i = 0; i < rectCount; i++) {
        NSRect fill = rects[i];

        fill.origin.y += isFlipped ? fill.size.height - rise - height / 2 : rise + height / 2;

        fill.origin.x += origin.x;
        fill.origin.y += origin.y + baselineOffset;
        CGFloat width = fill.size.width;
        CGPathMoveToPoint(path, NULL, fill.origin.x, fill.origin.y);
        CGPathAddLineToPoint(path, NULL, fill.origin.x + width, fill.origin.y);
    }

    NSColor *strikethroughColor =
            [self _overprintColorForAttribute: NSStrikethroughColorAttributeName
                             atCharacterIndex: characterRange.location];
    [strikethroughColor set];
    _strokeLines(path, lineWidth, kCGLineCapSquare, lineDash, lineDashCount);
    CGPathRelease(path);
}

- (void) strikethroughGlyphRange: (NSRange) glyphRange
               strikethroughType: (NSInteger) strikethroughVal
                lineFragmentRect: (NSRect) lineRect
          lineFragmentGlyphRange: (NSRange) lineGlyphRange
                 containerOrigin: (NSPoint) containerOrigin
{
    // A full implementation would honor options like NSUnderlineByWord.
    glyphRange = [self _rangeWithoutOuterSpace: glyphRange inLine: lineGlyphRange];
    if (glyphRange.length == 0)
        return;
    [self drawStrikethroughForGlyphRange: glyphRange
                       strikethroughType: strikethroughVal
                          baselineOffset: 0
                        lineFragmentRect: lineRect
                  lineFragmentGlyphRange: lineGlyphRange
                         containerOrigin: containerOrigin];
}

- (void) drawSpellingState: (NSNumber *) spellingState
                glyphRange: (NSRange) glyphRange
                 container: (NSTextContainer *) container
                    origin: (NSPoint) origin
{
#if DEBUG_LM_DRAWING
    NSLog(@"drawSpellingState: %@ glyphRange: %@ container: %p origin: %@",
          spellingState, NSStringFromRange(glyphRange), container,
          NSStringFromPoint(origin));
#define DEBUG_LM_DRAWSPELLINGSTATE 0
#endif
    if ([container textView] == nil) {
        // Don't draw anything if we aren't editing
        return;
    }
    NSUInteger i, rectCount;
    NSRange characterRange = [self characterRangeForGlyphRange: glyphRange
                                              actualGlyphRange: NULL];
    BOOL isFlipped = _UIFoundationCurrentContextIsFlipped();
    CGFloat usedHeight = [self _usedHeightForContainer: container flipped: isFlipped];
    NSRect *rects = [self rectArrayForCharacterRange: characterRange
                        withinSelectedCharacterRange: NSMakeRange(NSNotFound, 0)
                                     inTextContainer: container
                                           rectCount: &rectCount];

    CGMutablePathRef path = CGPathCreateMutable();
    CGFloat lineDash[] = {.75, 3.25};

    for (i = 0; i < rectCount; i++) {
        NSRect fill = rects[i];

        if (isFlipped)
            fill.origin.y += (fill.size.height - 1);

        fill.origin.x += origin.x + 2; // some margin because of the line cap
        fill.origin.y += origin.y;
        CGFloat width = fill.size.width;
        CGPathMoveToPoint(path, NULL, fill.origin.x, fill.origin.y);
        CGPathAddLineToPoint(path, NULL, fill.origin.x + width, fill.origin.y);
    }
    [_UIFoundationTextColorForRole(_UIFoundationTextColorRoleSpellingIndicator)
            setStroke];
    _strokeLines(path, 2., kCGLineCapRound, lineDash,
                 sizeof(lineDash) / sizeof(lineDash[0]));
    CGPathRelease(path);
}

- (NSColor *) _selectedColor {
    NSTextView *textView = [self textViewForBeginningOfSelection];
    NSColor *selectedColor = [[textView selectedTextAttributes]
            objectForKey: NSForegroundColorAttributeName];

    if (selectedColor == nil) {
        selectedColor = _UIFoundationTextColorForRole(
                _UIFoundationTextColorRoleSelectedText);
    }
    return selectedColor;
}

- (void) _drawGlyphs: (NSGlyph *) glyphs
                length: (NSUInteger) length
                 range: (NSRange) range
               atPoint: (NSPoint) point
           inContainer: (NSTextContainer *) container
        withAttributes: (NSDictionary *) attributes
                origin: (NSPoint) origin
{
#if DEBUG_LM_DRAWING
    NSLog(@"_drawGlyphs: %p length: %d range: %@ atPoint: %@ inContainer: %p "
          @"withAttributes: %@ origin: %@",
          glyphs, length, NSStringFromRange(range), NSStringFromPoint(point),
          container, attributes, NSStringFromPoint(origin));
#define DEBUG_LM_DRAWGLYPHS 0
#endif

    NSFont *font = [self _layoutFontForFont: NSFontAttributeInDictionary(attributes)];

    // First draw the packed glyphs
    char packedGlyphs[length * 2]; // Specs says length*4+1 but needed buffer
                                   // size is at max length*2 on Cocotron
    NSInteger packedGlyphsLength = NSConvertGlyphsToPackedGlyphs(
            glyphs, length, NSNativeShortGlyphPacking, packedGlyphs);

    // The run's NSShadowAttributeName shadow is in effect while its glyphs are shown, and only then.
    NSShadow *shadow = [attributes objectForKey: NSShadowAttributeName];
    CGContextRef shadowContext = shadow != nil ? _UIFoundationCurrentCGContext() : NULL;
    if (shadowContext != NULL) {
        CGContextSaveGState(shadowContext);
        [shadow set];
    }
    [self _drawPackedGlyphs: packedGlyphs length: packedGlyphsLength
                      range: range atPoint: point font: font attributes: attributes];
    if (shadowContext != NULL)
        CGContextRestoreGState(shadowContext);

    [self _decorateGlyphRange: range inContainer: container withAttributes: attributes origin: origin];
}

// Underline, strikethrough and spelling marks of glyphs that were just drawn.
- (void) _decorateGlyphRange: (NSRange) glyphRange
                 inContainer: (NSTextContainer *) container
              withAttributes: (NSDictionary *) attributes
                      origin: (NSPoint) origin
{
    // Next take a look at the overprinting options
    BOOL underline = [[attributes objectForKey: NSUnderlineStyleAttributeName]
            boolValue];
    BOOL strikeThru = [[attributes
            objectForKey: NSStrikethroughStyleAttributeName] boolValue];

    if (underline || strikeThru) {
        NSRange run;
        NSRect lineRect = [self lineFragmentRectForGlyphAtIndex: glyphRange.location effectiveRange: NULL];
        NSGlyphFragment *fragment = fragmentAtGlyphIndex(self, glyphRange.location, &run);
        if (fragment == NULL)
            return;
        CGFloat left, right;
        NSRange lineGlyphRange = [self _lineOfFragment: fragment
                                         range: run
                                      forRange: NSMakeRange(0, [self numberOfGlyphs])
                                      leftmost: &left
                                     rightmost: &right];

        if (underline) {
            [self underlineGlyphRange: glyphRange
                             underlineType: NSUnderlineStyleThick
                          lineFragmentRect: lineRect
                    lineFragmentGlyphRange: lineGlyphRange
                           containerOrigin: origin];
        }

        if (strikeThru) {
            [self strikethroughGlyphRange: glyphRange
                         strikethroughType: NSUnderlineStyleThick
                          lineFragmentRect: lineRect
                    lineFragmentGlyphRange: lineGlyphRange
                           containerOrigin: origin];
        }
    }

    NSNumber *spellingState =
            [attributes objectForKey: NSSpellingStateAttributeName];
    if (spellingState != nil) {
        [self drawSpellingState: spellingState
                     glyphRange: glyphRange
                      container: container
                         origin: origin];
    }
}

- (void) _drawAttachment: (NSTextAttachment *) attachment
        atCharacterIndex: (NSUInteger) index
                 atPoint: (NSPoint) point
{
#if DEBUG_LM_DRAWING
    NSLog(@"_drawAttachment: %@ atCharacterIndex: %d atPoint: %@", attachment,
          index, NSStringFromPoint(point));
#define DEBUG_LM_DRAWATTACHMENT 0
#endif
    id<NSTextAttachmentCell> cell = [attachment attachmentCell];
    NSRect frame;

    // The typesetter raised `point` above the baseline by the vertical offset of the attachment: it is its bottom.
    CGFloat offset;
    CGRect bounds;
    NSDictionary *attributes = [[self textStorage] attributesAtIndex: index effectiveRange: NULL];
    if (NSTextAttachmentLayoutBounds(attachment, cell, attributes, index, &bounds)) {
        offset = bounds.origin.x;
        frame.size = NSSizeFromCGSize(bounds.size);
    } else {
        offset = [cell cellBaselineOffset].x;
        frame.size = [cell cellSize];
    }
    frame.origin.x = point.x + offset;

    // _drawGlyphsForSubGlyphRange: computes `point` using _UIFoundationCurrentContextIsFlipped()
    // (including NSStringDrawer / NSTextField, where textView is nil).
    if (_UIFoundationCurrentContextIsFlipped())
        frame.origin.y = point.y - frame.size.height;
    else
        frame.origin.y = point.y;

    [self showAttachmentCell: (NSCell *) cell inRect: frame characterIndex: index];
}

- (void) showAttachmentCell: (NSCell *) cell
                     inRect: (NSRect) rect
             characterIndex: (NSUInteger) attachmentIndex
{
    NSTextView *textView = [self textViewForBeginningOfSelection];

    if ([cell respondsToSelector: @selector(drawWithFrame:inView:characterIndex:layoutManager:)])
        [(id<NSTextAttachmentCell>) cell drawWithFrame: rect
                                                inView: textView
                                        characterIndex: attachmentIndex
                                         layoutManager: self];
    else
        [cell drawWithFrame: rect inView: textView];
}

// Draws a sequence with the glyphs and fonts that CoreText chose for it. Answers the distance from the fragment origin after it.
- (CGFloat) _drawGlyphSequence: (_UIFGlyphSequence *) sequence
                   forFragment: (NSGlyphFragment *) fragment
                       atPoint: (NSPoint) origin
               subRangeXOffset: (CGFloat) xOffset
                   inContainer: (NSTextContainer *) container
                withAttributes: (NSDictionary *) attributes
                    usedHeight: (CGFloat) usedHeight
{
    CGContextRef context = _UIFoundationCurrentCGContext();
    BOOL isFlipped = _UIFoundationCurrentContextIsFlipped();
    NSPoint point = fragment->location;
    if (!isFlipped)
        point.y = usedHeight - point.y;
    point.x += origin.x + xOffset;
    point.y += origin.y;

    if (context != NULL) {
        CGContextSaveGState(context);
        [(NSShadow *) [attributes objectForKey: NSShadowAttributeName] set];
        [NSForegroundColorAttributeInDictionary(attributes) setFill];
        CGAffineTransform textMatrix = CGContextGetTextMatrix(context);
        CGContextTranslateCTM(context, point.x, point.y);
        if (isFlipped)
            CGContextScaleCTM(context, 1, -1);
        CGContextSetTextMatrix(context, CGAffineTransformIdentity);
        for (NSUInteger i = 0; i < sequence->_count; i++)
            [self _showCGGlyphs: &sequence->_glyphs[i] positions: &sequence->_positions[i] count: 1
                           font: (NSFont *) sequence->_fonts[i] attributes: attributes inContext: context];
        CGContextSetTextMatrix(context, textMatrix);
        CGContextRestoreGState(context);
    }
    [self _decorateGlyphRange: sequence->_range inContainer: container withAttributes: attributes origin: origin];
    return xOffset + _UIFKernedAdvance(_UIFKerningForAttributes(attributes), sequence->_width);
}

// Draws a run of glyphs: the sequences in it by themselves, what is between them together, in the order they are displayed.
- (CGFloat) _drawGlyphsForSubGlyphRange: (NSRange) range
                            forFragment: (NSGlyphFragment *) fragment
                                atPoint: (NSPoint) origin
                        subRangeXOffset: (CGFloat) xOffset
                            inContainer: (NSTextContainer *) container
                         withAttributes: (NSDictionary *) attributes
                             usedHeight: (CGFloat) usedHeight
{
    NSUInteger start = range.location, end = NSMaxRange(range);
    BOOL ltor = fragment->leftToRight;
    while (start < end) {
        NSUInteger index = ltor ? start : end - 1;
        _UIFGlyphSequence *sequence = [self _glyphSequenceAtCharacterIndex: index];
        NSRange part;
        if (sequence != nil) {
            part = NSIntersectionRange(sequence->_range, NSMakeRange(start, end - start));
        } else if (ltor) {
            while (index + 1 < end && [self _glyphSequenceAtCharacterIndex: index + 1] == nil)
                index++;
            part = NSMakeRange(start, index + 1 - start);
        } else {
            while (index > start && [self _glyphSequenceAtCharacterIndex: index - 1] == nil)
                index--;
            part = NSMakeRange(index, end - index);
        }
        if (sequence == nil) {
            xOffset = [self _drawPlainGlyphsForSubGlyphRange: part forFragment: fragment atPoint: origin
                                             subRangeXOffset: xOffset inContainer: container
                                              withAttributes: attributes usedHeight: usedHeight];
        } else if (part.location == sequence->_range.location) {
            xOffset = [self _drawGlyphSequence: sequence forFragment: fragment atPoint: origin subRangeXOffset: xOffset
                                   inContainer: container withAttributes: attributes usedHeight: usedHeight];
        }
        if (ltor)
            start = NSMaxRange(part);
        else
            end = part.location;
    }
    return xOffset;
}

- (CGFloat) _drawPlainGlyphsForSubGlyphRange: (NSRange) range
                            forFragment: (NSGlyphFragment *) fragment
                                atPoint: (NSPoint) origin
                        subRangeXOffset: (CGFloat) xOffset
                            inContainer: (NSTextContainer *) container
                         withAttributes: (NSDictionary *) attributes
                             usedHeight: (CGFloat) usedHeight
{
#if DEBUG_LM_DRAWING
    NSLog(@"_drawGlyphsForSubGlyphRange: %@ forFragment: atPoint: %@ "
          @"subRangeXOffset: %f inContainer: %P withAttributes: %P usedHeight: "
          @"%f",
          NSStringFromRange(range),
          //          fragment, // Trying to log fragment results in seg-fault.
          NSStringFromPoint(origin), xOffset, container, attributes,
          usedHeight);
#define DEBUG_LM_DRAWGLYPHSFORSUBGLYPHRANGE 0
#endif

    NSTextView *textView = [self textViewForBeginningOfSelection];

    NSColor *selectedColor = [self _selectedColor];

    NSRange selectedRange =
            (textView == nil) ? NSMakeRange(0, 0) : [textView selectedRange];

    NSRange characterRange = [self characterRangeForGlyphRange: range
                                              actualGlyphRange: NULL];

    NSRange intersectRange = NSIntersectionRange(selectedRange, characterRange);

    NSColor *color = NSForegroundColorAttributeInDictionary(attributes);

    NSTextAttachment *attachment =
            [attributes objectForKey: NSAttachmentAttributeName];

    // Get the location of the fragment
    NSPoint point = fragment->location;

    BOOL isFlipped = _UIFoundationCurrentContextIsFlipped();

    // Correct its y-coord depending on the flippedness of the context
    if (!isFlipped) {
        point.y = usedHeight - point.y;
    }

    // Offset the point by the origin of the text container and the subRange
    // offset - we break fragments up because of the temp attributes...
    point.x += origin.x + xOffset;
    point.y += origin.y;

    if (attachment != nil) {
        // Draw the attachment at the calculated point
        [self _drawAttachment: attachment
                atCharacterIndex: characterRange.location
                         atPoint: point];

    } else {

        // Load the glyphs for this run
        NSGlyph glyphs[range.length];
        NSUInteger glyphsLength;

        glyphsLength = [self getOrderedGlyphs: glyphs
                                        range: range
                                    baseLevel: 0
                                        order: NULL];

        // Prepare the font - we're within an attribute run - so this font will
        // be good for this entire range
        NSFont *font = [self _layoutFontForFont: NSFontAttributeInDictionary(attributes)];
        _UIFKerning kerning = _UIFKerningForAttributes(attributes);
        // Sets the font, its size and the text matrix in the current context.
        [font set];

        // We intersect with the selection so we apparently need to tread
        // carefully...
        if (intersectRange.length > 0) {
            BOOL ltor = fragment->leftToRight;

            if (ltor == NO) {
                // Mirror the selection since the glyphs order is Right-to-Left
                NSUInteger distanceToEnd =
                        NSMaxRange(characterRange) - NSMaxRange(intersectRange);
                intersectRange.location =
                        characterRange.location + distanceToEnd;
            }

            NSGlyph previousGlyph = NSNullGlyph;
            CGFloat partWidth = 0;
            NSUInteger i = 0;
            NSUInteger location = range.location;

            // We're going to identify runs of glyphs (unselected and selected)
            for (i = 0; location <= NSMaxRange(range); i++, location++) {

                NSUInteger offset = 0;
                NSUInteger length = 0;
                BOOL showGlyphs = NO;

                NSGlyph glyph = (location < NSMaxRange(range)) ? glyphs[i]
                                                               : NSNullGlyph;

                // Glyph is invisible so just translate it to a Null glyph
                if (glyph == NSControlGlyph) {
                    glyph = NSNullGlyph;
                }

                // We've found the start of the selected range - so we need to
                // draw the glyphs we've processed so far
                if (location == intersectRange.location &&
                    location > range.location) {
                    [color setFill];

                    offset = 0;

                    // length is the difference between the two locations
                    length = intersectRange.location - range.location;

                    showGlyphs = YES;
                }

                // We're at the end of the selected range intersection so make
                // sure the glyphs are drawn against the selectedColor
                // background
                else if (location == NSMaxRange(intersectRange)) {
                    [selectedColor setFill];

                    offset = intersectRange.location - range.location;

                    // The length is simply the length of the intersecting range
                    length = intersectRange.length;

                    showGlyphs = YES;
                }

                // We're at the end of our fragment range so switch back to the
                // regular background color... and show the remaining glyphs
                else if (location == NSMaxRange(range)) {
                    [color setFill];

                    offset = NSMaxRange(intersectRange) - range.location;

                    // the length is the difference between the end of the full
                    // range and the end of the intersection range
                    length = NSMaxRange(range) - NSMaxRange(intersectRange);

                    showGlyphs = YES;
                }

                if (showGlyphs) {
                    // Show the range of glyphs specifed by offset and length
                    NSRange subRange =
                            NSMakeRange(range.location + offset, length);

                    [self _drawGlyphs: glyphs + offset
                                    length: length
                                     range: subRange
                                   atPoint: point
                               inContainer: container
                            withAttributes: attributes
                                    origin: origin];

                    // And make sure we know where we are witin the fragment.
                    point.x += partWidth;
                    partWidth = 0;
                }

                // A boundary draws the preceding run. Advance past its glyphs
                // before accounting for the glyph at this boundary.
                partWidth += _UIFGlyphAdvance(font, kerning, glyph, previousGlyph);
                previousGlyph = glyph;
            }
        } else {
            // No intersection with selection so we can just process the whole
            // thing.
            [color setFill];
            NSGlyph previousGlyph = NSNullGlyph;

            CGFloat partWidth = 0;

            for (NSUInteger i = 0; i <= range.length; i++) {
                NSGlyph glyph = i < range.length ? glyphs[i] : NSNullGlyph;

                // Glyph is invisible so just translate it to a Null glyph
                if (glyph == NSControlGlyph) {
                    glyph = NSNullGlyph;
                }
                partWidth += _UIFGlyphAdvance(font, kerning, glyph, previousGlyph);
                previousGlyph = glyph;
            }

            [self _drawGlyphs: glyphs
                            length: glyphsLength
                             range: range
                           atPoint: point
                       inContainer: container
                    withAttributes: attributes
                            origin: origin];
            point.x += partWidth;
        }
    }
    // Return the distance travelled relative to the fragment origin (we added
    // these on at the start of this method)
    CGFloat newXOffset = point.x - (origin.x + fragment->location.x);
    return newXOffset;
}

- (void) _drawEllipsisForFragment: (NSGlyphFragment *) fragment atPoint: (NSPoint) origin
                       usedHeight: (CGFloat) usedHeight {
    // The colour is that of the first hidden character, the font that of the line, which measured the ellipsis.
    NSUInteger start = fragment->truncatedRange.location;
    NSDictionary *attributes = [_textStorage attributesAtIndex: start effectiveRange: NULL];
    NSFont *font = [self _fontForGlyphRange: NSMakeRange(fragment->truncatedLine.location, 1)];
    CGContextRef context = _UIFoundationCurrentCGContext();
    CGGlyph glyph;
    CTFontRef fallback;
    if (context == NULL)
        return;
    ellipsisForFont(font, &glyph, &fallback);
    NSPoint point = fragment->location;
    if (!_UIFoundationCurrentContextIsFlipped())
        point.y = usedHeight - point.y;
    point.x += origin.x;
    point.y += origin.y;
    if (glyph != 0 && fallback == NULL) {
        [self _drawPackedGlyphs: (char *) &glyph length: sizeof(glyph) range: NSMakeRange(start, 1)
                        atPoint: point font: font attributes: attributes];
    } else if (glyph != 0) {
        CGContextSaveGState(context);
        [(NSForegroundColorAttributeInDictionary(attributes)
                  ?: _UIFoundationTextColorForRole(_UIFoundationTextColorRoleControlText)) setFill];
        CGAffineTransform matrix = CGContextGetTextMatrix(context);
        CGContextTranslateCTM(context, point.x, point.y);
        if (_UIFoundationCurrentContextIsFlipped())
            CGContextScaleCTM(context, 1, -1);
        CGContextSetTextMatrix(context, CGAffineTransformIdentity);
        CGPoint position = CGPointZero;
        [self _showCGGlyphs: &glyph positions: &position count: 1 font: (NSFont *) fallback attributes: attributes
                  inContext: context];
        CGContextSetTextMatrix(context, matrix);
        CGContextRestoreGState(context);
    }
    if (fallback != NULL)
        CFRelease(fallback);
}

- (void) drawGlyphsForGlyphRange: (NSRange) glyphRange
                         atPoint: (NSPoint) origin
{
    NSTextView *textView = [self textViewForBeginningOfSelection];
    NSRange selectedRange =
            (textView == nil) ? NSMakeRange(0, 0) : [textView selectedRange];

    glyphRange = [self validateGlyphsAndLayoutForGlyphRange: glyphRange];

    NSTextContainer *container =
            [self textContainerForGlyphAtIndex: glyphRange.location
                                effectiveRange: NULL];
    if (container == nil) {
        // Not sure if this is ever a good thing - but it's certainly a bad
        // thing and if there's no container within which to layout - we're
        // done.
        return;
    }
    CGFloat usedHeight = [self _usedHeightForContainer: container flipped: _UIFoundationCurrentContextIsFlipped()];

    // The lines of the glyph range are the ones that matter, from the one holding its first glyph.
    NSRangeEnumerator state = NSRangeEntryEnumerator(_glyphFragments);
    state.index = firstEntryEndingAfterGlyph(self, glyphRange.location);
    NSRange range;
    NSGlyphFragment *fragment;

    BOOL checkTemporaryAttributesUsage =
            [_delegate respondsToSelector: @selector
                       (layoutManager:
                               shouldUseTemporaryAttributes:forDrawingToScreen
                                                           :atCharacterIndex
                                                           :effectiveRange:)];

    // Iterate over the glyph fragments (which identify runs of common
    // attributes)
    while (NSNextRangeEnumeratorEntry(&state, &range, (void **) &fragment)) {

        if (range.location >= NSMaxRange(glyphRange) || fragment->container != container)
            break;

        if (fragment->ellipsis) {
            [self _drawEllipsisForFragment: fragment atPoint: origin usedHeight: usedHeight];
            continue;
        }

#if DEBUG_LM_DRAWGLYPHSFORGLYPHRANGE
        NSLog(@"    looking at range: %@", NSStringFromRange(range));
#endif
        // Reset the offset for this fragment
        CGFloat glyphXOffset = 0;

        // Find out if we're within the range to be drawn
        NSRange intersect = NSIntersectionRange(range, glyphRange);

        if (intersect.length > 0) {
            if (fragment->truncatedRange.length != 0 && !NSEqualRanges(intersect, range)) {
                NSUInteger leftGlyph = fragment->leftToRight ? intersect.location : NSMaxRange(intersect) - 1;
                glyphXOffset = NSMinX(fragment->rect) + [self locationForGlyphAtIndex: leftGlyph].x - fragment->location.x;
            }
            // We don't care about the actual range or effective range here
            // because we know we're within a glyph fragment which means that
            // the character range and attributes are already limited correctly.
            NSRange characterRange =
                    [self characterRangeForGlyphRange: intersect
                                     actualGlyphRange: NULL];

            NSDictionary *attributes =
                    [_textStorage attributesAtIndex: characterRange.location
                                     effectiveRange: NULL];

#if DEBUG_LM_DRAWGLYPHSFORGLYPHRANGE
            NSLog(@"    characterRange: %@", NSStringFromRange(characterRange));
            NSLog(@"    attributes: %@", attributes);
#endif

            BOOL tempAttributesInRange = NO;
            NSUInteger tempAttributesIndex = NSNotFound;

            if (NSCountRangeEntries(_rangeToTemporaryAttributes) > 0) {
                // But we do have to worry about the temporary attributes so
                // let's do a quick check with the character range and find out
                // if we have any temp attributes to be concerned about
                NSUInteger index = characterRange.location;
                NSRange tempRange = NSMakeRange(0, 0);
                while (tempAttributesInRange == NO &&
                       index < NSMaxRange(characterRange)) {
                    if (NSRangeEntryAtIndex(_rangeToTemporaryAttributes, index,
                                            &tempRange) != nil) {
                        tempAttributesInRange = YES;
                        tempAttributesIndex = index;
                    } else {
                        index++;
                    }
                }
            }

#if DEBUG_LM_DRAWGLYPHSFORGLYPHRANGE
            NSLog(@"    temporaryAttributesInRange: %@",
                  tempAttributesInRange ? @"YES" : @"NO");
            if (tempAttributesInRange) {
                NSRange tempRange;
                NSDictionary *tmpAttrs = [self
                        temporaryAttributesAtCharacterIndex: tempAttributesIndex
                                             effectiveRange: &tempRange];
                NSLog(@"     temporaryAttributes: %@", tmpAttrs);
            }
#endif

            if (tempAttributesInRange) {

                // Ok - so we've got to proceed with caution - there are temp
                // attributes
                NSUInteger length = 0;
                NSUInteger offset = characterRange.location;

                // Iterate over the characters in the range
                for (NSUInteger charIndex = characterRange.location;
                     charIndex < NSMaxRange(characterRange);
                     charIndex++, length++) {

                    // We've found some temp attributes
                    NSRange tempRange = NSMakeRange(0, 0);
                    // Make sure we don't go beyond the remaining range of the
                    // current fragment
                    NSRange remainingRange = NSMakeRange(
                            charIndex, NSMaxRange(characterRange) - charIndex);
                    if (NSRangeEntryAtIndex(_rangeToTemporaryAttributes,
                                            charIndex, &tempRange) != nil &&
                        NSIntersectionRange(remainingRange, tempRange).length >
                                0) {

                        if (length > 0) {
                            // draw the glyphs that we've encountered so far (if
                            // any)
                            NSRange subRange = NSMakeRange(offset, length);
                            subRange =
                                    [self glyphRangeForCharacterRange: subRange
                                                 actualCharacterRange: NULL];
                            glyphXOffset = [self
                                    _drawGlyphsForSubGlyphRange: subRange
                                                    forFragment: fragment
                                                        atPoint: origin
                                                subRangeXOffset: glyphXOffset
                                                    inContainer: container
                                                 withAttributes: attributes
                                                     usedHeight: usedHeight];
                        }

                        NSDictionary *tempAttrs = [self
                                temporaryAttributesAtCharacterIndex: charIndex
                                                     effectiveRange: &
                                                                     tempRange];

                        if (checkTemporaryAttributesUsage) {
                            tempAttrs = [_delegate layoutManager: self
                                    shouldUseTemporaryAttributes: tempAttrs
                                              forDrawingToScreen:
                                                      _UIFoundationCurrentContextIsDrawingToScreen()
                                                atCharacterIndex: charIndex
                                                  effectiveRange: &tempRange];
                        }

                        tempRange =
                                NSIntersectionRange(remainingRange, tempRange);

                        // Merge the temp attributes with the permanent
                        // attributes
                        NSMutableDictionary *mergedAttrs =
                                [[attributes mutableCopy] autorelease];
                        [mergedAttrs addEntriesFromDictionary: tempAttrs];

                        NSRange tempGlyphRange =
                                [self glyphRangeForCharacterRange: tempRange
                                             actualCharacterRange: NULL];

                        glyphXOffset = [self
                                _drawGlyphsForSubGlyphRange: tempGlyphRange
                                                forFragment: fragment
                                                    atPoint: origin
                                            subRangeXOffset: glyphXOffset
                                                inContainer: container
                                             withAttributes: mergedAttrs
                                                 usedHeight: usedHeight];

                        // And reset ready for the next run
                        offset = NSMaxRange(tempRange);
                        charIndex =
                                offset -
                                1; // Make sure we leap over the temp range (one
                                   // off to accommodate the auto-increment)

                        length = -1; // accommodate the auto-increment
                    }
                }
                if (offset < NSMaxRange(characterRange) && length > 0) {
                    // We've got some glyphs left over - so draw them too
                    NSRange subRange = NSMakeRange(offset, length);
                    subRange = [self glyphRangeForCharacterRange: subRange
                                            actualCharacterRange: NULL];
                    [self _drawGlyphsForSubGlyphRange: subRange
                                          forFragment: fragment
                                              atPoint: origin
                                      subRangeXOffset: glyphXOffset
                                          inContainer: container
                                       withAttributes: attributes
                                           usedHeight: usedHeight];
                }

            } else {
                // We don't have any temp attributes - so draw this sub range of
                // glyphs
                [self _drawGlyphsForSubGlyphRange: intersect
                                      forFragment: fragment
                                          atPoint: origin
                                  subRangeXOffset: 0
                                      inContainer: container
                                   withAttributes: attributes
                                       usedHeight: usedHeight];
            }
        }
    }
}

// dwy
- (NSRange) _softLineRangeForCharacterAtIndex: (NSUInteger) location {
    NSRange result;
    NSInteger i, j;
    CGFloat origin;
    NSGlyphFragment *fragment;

    NSUInteger length = [[_textStorage string] length];
    if (length == 0)
        return NSMakeRange(0, 0);
    if (location >= length)
        location = length - 1;

    // The insertion point at EOF belongs to the last glyph's line.
    result = NSMakeRange(location, 0);
    result = [self glyphRangeForCharacterRange: result
                          actualCharacterRange: NULL];

    fragment =
            NSRangeEntryAtIndex(self->_glyphFragments, result.location, NULL);
    if (fragment == NULL)
        return result;

    origin = fragment->usedRect.origin.y;

    i = result.location;
    j = result.location;
    while ((fragment =
                    NSRangeEntryAtIndex(self->_glyphFragments, i - 1, NULL))) {
        if (fragment->usedRect.origin.y != origin)
            break;
        result.location = i;
        i--;
    }

    result.location = i;
    while ((fragment = NSRangeEntryAtIndex(self->_glyphFragments, j, NULL))) {
        if (fragment->usedRect.origin.y != origin)
            break;
        j++;
    }

    result.length = j - i;

#if 0    
// broken for empty lines
    // word-break fixup; best effort; produces some strange effects when a single word is wider than the view
    if ([[NSCharacterSet whitespaceAndNewlineCharacterSet] characterIsMember:[[_textStorage string] characterAtIndex:NSMaxRange(result)-1]])
        result.length--;
#endif

    return [self characterRangeForGlyphRange: result actualGlyphRange: NULL];
}

// The height of a line of the font in this layout manager. The one that strings are drawn with in AppKit overrides it.
- (CGFloat) _lineHeightForFont: (NSFont *) font {
    return [font defaultLineHeightForFont];
}

// Whether a line of nothing but attachments is at least as high as a line of their font. As observed on macOS 26 (black-box), it is
// in strings that AppKit draws, whose layout manager overrides this, and not elsewhere.
- (BOOL) _attachmentLinesHaveFontRoom {
    return NO;
}

// Whether natural alignment is left also in a right-to-left paragraph. As observed on macOS 26.7.3 (black-box), it is in strings
// that AppKit draws, text fields included, whose layout manager overrides this, and not in a text view.
- (BOOL) _naturalAlignmentIsLeft {
    return NO;
}

// Whether the last line of a container needs room for the spacing of its paragraph. The layout manager that strings are
// drawn with overrides this.
- (BOOL) _paragraphSpacingAfterLastLineFits {
    return NO;
}

// The attributes whose font gives the line of a character its height and baseline, nil for those of the text itself.
// AppKit's string drawing answers with the ones it was given, before fonts were substituted.
- (NSDictionary *) _lineMetricsAttributesAtIndex: (NSUInteger) index {
    return nil;
}

- (CGFloat) defaultLineHeightForFont: (NSFont *) font {
    return [font defaultLineHeightForFont];
}

- (CGFloat) defaultBaselineOffsetForFont: (NSFont *) font {
    return NSLineBaselineOffsetForFont(font);
}

- (NSDictionary *)
        temporaryAttributesAtCharacterIndex: (NSUInteger) charIndex
                             effectiveRange: (NSRangePointer) effectiveCharRange
{
    NSDictionary *result;

    if (charIndex >= [_textStorage length]) {
        NSRaiseException(NSRangeException, self, _cmd,
                         @"index %d beyond length %d", charIndex,
                         [_textStorage length]);
    }

    if ((result = NSRangeEntryAtIndex(_rangeToTemporaryAttributes, charIndex,
                                      effectiveCharRange)) == nil) {
        result = [NSDictionary dictionary];
    }

    // The string could be being mutated so these attributes could disappear on
    // an unwary caller
    return [[result retain] autorelease];
}

- (void) setTemporaryAttributes: (NSDictionary *) attrs
              forCharacterRange: (NSRange) charRange
{
    if (attrs == nil) {
        attrs = [NSDictionary dictionary];
    } else {
        attrs = [[attrs copy] autorelease];
    }

    if ([attrs objectForKey: NSSpellingStateAttributeName] != nil)
        layoutState(self)->spellingStateSet = YES;

    if ([_textStorage length] == 0) {
        NSResetRangeEntries(_rangeToTemporaryAttributes);
    } else if (charRange.length > 0) {
        // Make sure we don't go beyond the actual text storage range
        NSRange intersect = NSIntersectionRange(
                NSMakeRange(0, [_textStorage length]), charRange);

        NSRangeEntriesDivideAndConquer(_rangeToTemporaryAttributes, intersect);
        NSRangeEntryInsert(_rangeToTemporaryAttributes, intersect, attrs);
    }

    NSRangeEntriesVerify(_rangeToTemporaryAttributes, [_textStorage length]);

    [self invalidateDisplayForCharacterRange: charRange];
}

- (void) addTemporaryAttributes: (NSDictionary *) attrs
              forCharacterRange: (NSRange) charRange
{
    NSUInteger location = charRange.location;
    NSUInteger limit = NSMaxRange(charRange);
    // clip the limit - Cocoa doesn't seem to complain when we exceed the text
    // storage range
    limit = MIN(limit, [_textStorage length]);

    while (location < limit) {
        NSRange effectiveRange;
        NSMutableDictionary *modify =
                [[[self temporaryAttributesAtCharacterIndex: location
                                             effectiveRange: &effectiveRange]
                        mutableCopy] autorelease];
        NSRange replace;

        [modify addEntriesFromDictionary: attrs];

        replace.location = MAX(location, effectiveRange.location);
        replace.length =
                MIN(NSMaxRange(charRange), NSMaxRange(effectiveRange)) -
                replace.location;

        [self setTemporaryAttributes: modify forCharacterRange: replace];

        location = NSMaxRange(replace);
    }
}

- (void) removeTemporaryAttribute: (NSString *) attrName
                forCharacterRange: (NSRange) charRange
{
    if ([_textStorage length] == 0) {
        // Nothing to do
        return;
    }

    NSUInteger location = charRange.location;

    if (location >= [_textStorage length]) {
        NSRaiseException(NSRangeException, self, _cmd,
                         @"index %d beyond length %d", location,
                         [_textStorage length]);
    }

    NSUInteger limit = MIN(NSMaxRange(charRange), [_textStorage length]);

    // NSTextView removes the spelling state of its whole text whenever its selection changes and spelling is not checked
    // continuously: that must not walk every run of temporary attributes of a text coloured by syntax.
    if ([attrName isEqualToString: NSSpellingStateAttributeName] && !layoutState(self)->spellingStateSet)
        return;

    while (location < limit) {
        NSRange effectiveRange;
        NSDictionary *check =
                [self temporaryAttributesAtCharacterIndex: location
                                           effectiveRange: &effectiveRange];
        NSRange replace;

        replace.location = location;
        replace.length =
                MIN(NSMaxRange(charRange), NSMaxRange(effectiveRange)) -
                location;

        if ([check objectForKey: attrName] != nil) {
            NSMutableDictionary *modify = [[check mutableCopy] autorelease];

            [modify removeObjectForKey: attrName];

            [self setTemporaryAttributes: modify forCharacterRange: replace];
        }

        location = NSMaxRange(replace);
    }
}

- (id) temporaryAttribute: (NSString *) attrName
         atCharacterIndex: (NSUInteger) location
           effectiveRange: (NSRangePointer) range
{
    return [[self temporaryAttributesAtCharacterIndex: location
                                       effectiveRange: range]
            objectForKey: attrName];
}

- (id) temporaryAttribute: (NSString *) attrName
             atCharacterIndex: (NSUInteger) location
        longestEffectiveRange: (NSRangePointer) range
                      inRange: (NSRange) rangeLimit
{
    id result = [self temporaryAttribute: attrName
                        atCharacterIndex: location
                          effectiveRange: range];
    if (range) {
        // Check if we can expand the range

        // Check if we can expand it before the found range
        NSRange effectiveRange;
        while (range->location > rangeLimit.location) {
            id attr = [self temporaryAttribute: attrName
                              atCharacterIndex: range->location - 1
                                effectiveRange: &effectiveRange];
            if (attr == result || [attr isEqual: result]) {
                // Expand the found range location
                range->length = NSMaxRange(*range) - effectiveRange.location;
                range->location = effectiveRange.location;
            } else {
                break;
            }
        }
        // Check if we can expand it after the found range
        while (NSMaxRange(*range) < NSMaxRange(rangeLimit)) {
            id attr = [self temporaryAttribute: attrName
                              atCharacterIndex: NSMaxRange(*range)
                                effectiveRange: &effectiveRange];
            if (attr == result || [attr isEqual: result]) {
                // Expand the found range length
                range->length = NSMaxRange(effectiveRange) - range->location;
            } else {
                break;
            }
        }
        // Ensure we don't go outside of the rangeLimit
        *range = NSIntersectionRange(*range, rangeLimit);
    }
    return result;
}

- (NSDictionary *) temporaryAttributesAtCharacterIndex: (NSUInteger) location
                                 longestEffectiveRange: (NSRangePointer) range
                                               inRange: (NSRange) rangeLimit
{
    id result = [self temporaryAttributesAtCharacterIndex: location
                                           effectiveRange: range];
    if (range) {
        // Check if we can expand the range

        // Check if we can expand it before the found range
        NSRange effectiveRange;
        while (range->location > rangeLimit.location) {
            id attr = [self
                    temporaryAttributesAtCharacterIndex: range->location - 1
                                         effectiveRange: &effectiveRange];
            if (attr == result || [attr isEqual: result]) {
                // Expand the found range location
                range->length = NSMaxRange(*range) - effectiveRange.location;
                range->location = effectiveRange.location;
            } else {
                break;
            }
        }
        // Check if we can expand it after the found range
        while (NSMaxRange(*range) < NSMaxRange(rangeLimit)) {
            id attr = [self
                    temporaryAttributesAtCharacterIndex: NSMaxRange(*range)
                                         effectiveRange: &effectiveRange];
            if (attr == result || [attr isEqual: result]) {
                // Expand the found range length
                range->length = NSMaxRange(effectiveRange) - range->location;
            } else {
                break;
            }
        }
        // Ensure we don't go outside of the rangeLimit
        *range = NSIntersectionRange(*range, rangeLimit);
    }
    return result;
}

- (void) addTemporaryAttribute: (NSString *) attrName
                         value: (id) value
             forCharacterRange: (NSRange) charRange
{
    [self addTemporaryAttributes: [NSDictionary dictionaryWithObject: value
                                                              forKey: attrName]
               forCharacterRange: charRange];
}

// Stored only: layout is always contiguous.
- (void) setAllowsNonContiguousLayout: (BOOL) value {
    _allowsNonContiguousLayout = value;
}
@end
