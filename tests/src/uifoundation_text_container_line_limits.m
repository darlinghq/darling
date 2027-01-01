// Copyright (C) 2026 Lubos Dolezel
// CFLAGS: -framework AppKit -framework CoreGraphics
//
// The expected values were observed on macOS 26.7.3. A monospaced font and widths in character cells make the cut
// points independent of the font that stands in for it.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

@interface NSTextContainer (LineLimitsTest)
- (void) setLineBreakMode: (NSLineBreakMode) mode;
@end

@interface NSLayoutManager (LineLimitsTest)
- (NSRange) truncatedGlyphRangeInLineFragmentForGlyphAtIndex: (NSUInteger) index;
- (NSUInteger) getLineFragmentInsertionPointsForCharacterAtIndex: (NSUInteger) index alternatePositions: (BOOL) alternate
                                                  inDisplayOrder: (BOOL) displayOrder positions: (CGFloat *) positions
                                                characterIndexes: (NSUInteger *) indexes;
@end

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

@interface GeometryManager : NSLayoutManager {
@public
    NSUInteger changes;
}
@end

@implementation GeometryManager
- (void) textContainerChangedGeometry: (NSTextContainer *) container {
    changes++;
    [super textContainerChangedGeometry: container];
}
@end

static NSTextContainer *containerWithSize(CGFloat width, CGFloat height) {
    NSTextContainer *container = [[[NSTextContainer alloc] initWithSize: NSMakeSize(width, height)] autorelease];
    [container setLineFragmentPadding: 0];
    return container;
}

static GeometryManager *layout(NSString *string, NSDictionary *attributes, NSTextContainer *container) {
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: string attributes: attributes] autorelease];
    GeometryManager *manager = [[[GeometryManager alloc] init] autorelease];
    [manager setBackgroundLayoutEnabled: NO];
    [storage addLayoutManager: manager];
    [manager addTextContainer: container];
    return manager;
}

static NSRect line(NSLayoutManager *manager, NSUInteger index, NSRange *range) {
    return [manager lineFragmentRectForGlyphAtIndex: index effectiveRange: range];
}

static void checkUnlaid(NSLayoutManager *manager, NSTextContainer *container, NSRange covered) {
    NSUInteger count = [manager numberOfGlyphs], index = NSMaxRange(covered);
    NSRange overflow = NSMakeRange(index, count - index), effective;
    CHECK(overflow.length > 0);
    CHECK(NSEqualRects(line(manager, index, &effective), NSZeroRect));
    CHECK(NSEqualRanges(effective, overflow));
    CHECK(NSEqualRects([manager lineFragmentUsedRectForGlyphAtIndex: count - 1 effectiveRange: &effective], NSZeroRect));
    CHECK(NSEqualRanges(effective, overflow));
    CHECK([manager textContainerForGlyphAtIndex: index effectiveRange: &effective] == nil);
    CHECK(NSEqualRanges(effective, overflow));
    CHECK(NSEqualRanges([manager truncatedGlyphRangeInLineFragmentForGlyphAtIndex: index], NSMakeRange(NSNotFound, 0)));
    CHECK(NSEqualRects([manager boundingRectForGlyphRange: overflow inTextContainer: container], NSZeroRect));
    NSPoint location = [manager locationForGlyphAtIndex: index];
    CHECK(isfinite(location.x) && isfinite(location.y));
    CHECK([manager getLineFragmentInsertionPointsForCharacterAtIndex: index alternatePositions: NO inDisplayOrder: YES
                                                           positions: NULL characterIndexes: NULL] <= count + 1);
    CHECK([manager glyphIndexForPoint: NSMakePoint(0, NSMaxY(line(manager, index - 1, NULL)) + 1)
                       inTextContainer: container] <= count);
    CHECK(NSEqualRects(line(manager, count + 5, &effective), NSZeroRect));
    CHECK(NSEqualRanges(effective, NSMakeRange(NSNotFound, 0)));
    effective = NSMakeRange(7, 7);
    CHECK([manager textContainerForGlyphAtIndex: count effectiveRange: &effective] == nil);
    CHECK(NSEqualRanges(effective, NSMakeRange(7, 7)));
#if __BLOCKS__
    // Overflow is visited once, however little of it is asked for.
    __block NSUInteger visits = 0;
    [manager enumerateLineFragmentsForGlyphRange: NSMakeRange(count - 1, 1)
                                      usingBlock: ^(NSRect rect, NSRect used, NSTextContainer *c, NSRange range, BOOL *stop) {
        visits++;
        CHECK(NSEqualRects(rect, NSZeroRect) && NSEqualRects(used, NSZeroRect) && c == nil);
        CHECK(NSEqualRanges(range, overflow));
    }];
    CHECK(visits == 1);
#endif
    // Overflow has a range, even though no container could give it a line.
    CHECK([manager firstUnlaidGlyphIndex] == count);
}

static void checkHeightAndFlow(NSDictionary *attributes, CGFloat width) {
    NSString *text = @"one\ntwo\nthree\nfour\nfive\nsix\n";
    NSTextContainer *first = containerWithSize(width, 1e7);
    GeometryManager *manager = layout(text, attributes, first);
    NSRect firstLine = line(manager, 0, NULL), secondLine = line(manager, 4, NULL);
    CGFloat height = NSHeight(firstLine);
    CHECK(height > 0);

    // QUIRK: the first line is always admitted at its full height, including at a height smaller than one line.
    [first setSize: NSMakeSize(width, height / 3)];
    CHECK(NSEqualRects(line(manager, 0, NULL), firstLine));
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: first], NSMakeRange(0, 4)));
    checkUnlaid(manager, first, NSMakeRange(0, 4));

    [first setContainerSize: NSMakeSize(width, NSMaxY(secondLine) + NSHeight(secondLine) / 2)];
    CHECK(NSEqualRects(line(manager, 4, NULL), secondLine));
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: first], NSMakeRange(0, 8)));
    checkUnlaid(manager, first, NSMakeRange(0, 8));

    NSTextContainer *second = containerWithSize(width, 1e7);
    [second setMaximumNumberOfLines: 1];
    [manager addTextContainer: second];
    NSTextContainer *third = containerWithSize(width, 1e7);
    [manager addTextContainer: third];
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: second], NSMakeRange(8, 6)));
    CHECK(NSMinY(line(manager, 8, NULL)) == 0);
    CHECK([manager glyphRangeForTextContainer: third].length == 0);
    CHECK([manager textContainerForGlyphAtIndex: 14 effectiveRange: NULL] == nil);
    CHECK([manager firstUnlaidGlyphIndex] == [text length]);
    CHECK(NSLocationInRange([manager glyphIndexForPoint: NSMakePoint(1, height / 2) inTextContainer: second],
                            NSMakeRange(8, 6)));
    CHECK(NSEqualRects([manager boundingRectForGlyphRange: NSMakeRange(9, 1) inTextContainer: first], NSZeroRect));

    NSUInteger changes = manager->changes;
    [second setMaximumNumberOfLines: 2];
    [second setMaximumNumberOfLines: 2];
    [second setLineBreakMode: NSLineBreakByTruncatingTail];
    [second setLineBreakMode: NSLineBreakByTruncatingTail];
    [second setSize: NSMakeSize(width * 2, 1e7)];
    [second setContainerSize: NSMakeSize(width * 2, 1e7)];
    CHECK(manager->changes == changes + 3);
    CHECK(NSEqualRects(line(manager, 4, NULL), secondLine));
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: second], NSMakeRange(8, 11)));
    CHECK([manager glyphRangeForTextContainer: third].length == 0);
    CHECK(NSEqualRanges([manager truncatedGlyphRangeInLineFragmentForGlyphAtIndex: 14], NSMakeRange(NSNotFound, 0)));

    // The first container alone has a line limit: nothing goes on to the others until it is gone.
    [first setMaximumNumberOfLines: 1];
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: first], NSMakeRange(0, 4)));
    CHECK([manager glyphRangeForTextContainer: second].length == 0);
    [first setMaximumNumberOfLines: 0];
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: first], NSMakeRange(0, 8)));
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: second], NSMakeRange(8, 11)));

    NSTextContainer *hard = containerWithSize(width, NSMaxY(secondLine) + NSHeight(secondLine) / 2);
    [hard setLineBreakMode: NSLineBreakByTruncatingTail];
    NSLayoutManager *hardLayout = layout(text, attributes, hard);
    CHECK(NSEqualRanges([hardLayout glyphRangeForTextContainer: hard], NSMakeRange(0, 8)));
    CHECK(NSEqualRanges([hardLayout truncatedGlyphRangeInLineFragmentForGlyphAtIndex: 7], NSMakeRange(NSNotFound, 0)));
    [hardLayout ensureLayoutForTextContainer: hard];
    CHECK(fabs(NSHeight([hardLayout usedRectForTextContainer: hard]) - NSMaxY(secondLine)) < 0.1);
    checkUnlaid(hardLayout, hard, NSMakeRange(0, 8));

    NSTextContainer *variable = containerWithSize(width, height * 2.5);
    NSLayoutManager *variableLayout = layout(@"one\ntwo\nthree", attributes, variable);
    NSTextStorage *variableStorage = [variableLayout textStorage];
    [variableStorage addAttribute: NSFontAttributeName value: [NSFont userFixedPitchFontOfSize: 44] range: NSMakeRange(5, 2)];
    CHECK(NSEqualRanges([variableLayout glyphRangeForTextContainer: variable], NSMakeRange(0, 4)));
    CHECK(NSEqualRects(line(variableLayout, 4, NULL), NSZeroRect));
    [variableStorage addAttribute: NSFontAttributeName value: [attributes objectForKey: NSFontAttributeName]
                            range: NSMakeRange(5, 2)];
    CHECK(NSEqualRanges([variableLayout glyphRangeForTextContainer: variable], NSMakeRange(0, 8)));

    NSTextContainer *newline = containerWithSize(width, 1e7);
    [newline setMaximumNumberOfLines: 1];
    [newline setLineBreakMode: NSLineBreakByTruncatingTail];
    NSLayoutManager *newlineLayout = layout(@"\n", attributes, newline);
    [newlineLayout ensureLayoutForTextContainer: newline];
    CHECK(NSHeight([newlineLayout usedRectForTextContainer: newline]) > NSHeight(line(newlineLayout, 0, NULL)));
    CHECK(NSEqualRanges([newlineLayout truncatedGlyphRangeInLineFragmentForGlyphAtIndex: 0], NSMakeRange(NSNotFound, 0)));
}

static void checkDrawing(NSLayoutManager *manager, NSTextContainer *container, NSRange visibleLine, NSRange hidden) {
    NSTextStorage *storage = [manager textStorage];
    // Use conspicuous ink on the hidden suffix. Neither its glyphs nor its lines may reach the bitmap.
    NSUInteger start = hidden.location + hidden.length / 2;
    NSRange marked = NSMakeRange(start, NSMaxRange(hidden) - start);
    [storage addAttribute: NSForegroundColorAttributeName value: [NSColor redColor] range: marked];
    [storage addAttribute: NSUnderlineColorAttributeName value: [NSColor redColor] range: marked];
    [storage addAttribute: NSStrikethroughColorAttributeName value: [NSColor redColor] range: marked];
    NSNumber *single = [NSNumber numberWithInteger: NSUnderlineStyleSingle];
    [storage addAttribute: NSUnderlineStyleAttributeName value: single range: marked];
    [storage addAttribute: NSStrikethroughStyleAttributeName value: single range: marked];

    enum { pixelsWide = 440, pixelsHigh = 100 };
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, pixelsWide, pixelsHigh, 8, pixelsWide * 4, space,
                                                 (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    CHECK(context != NULL);
    if (context == NULL)
        return;
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithGraphicsPort: context flipped: NO]];
    CGContextSetRGBFillColor(context, 1, 1, 1, 1);
    CGContextFillRect(context, CGRectMake(0, 0, pixelsWide, pixelsHigh));
    [manager drawBackgroundForGlyphRange: visibleLine atPoint: NSMakePoint(5, 5)];
    [manager drawGlyphsForGlyphRange: visibleLine atPoint: NSMakePoint(5, 5)];
    CGContextFlush(context);

    NSRange prefix = NSMakeRange(visibleLine.location, hidden.location - visibleLine.location);
    NSRect prefixRect = [manager boundingRectForGlyphRange: prefix inTextContainer: container];
    int cutoff = (int) ceil(NSMaxX(prefixRect) + 5);
    int red = 0, ellipsisInk = 0;
    const unsigned char *pixels = CGBitmapContextGetData(context);
    for (int y = 0; y < pixelsHigh; y++) {
        for (int x = 0; x < pixelsWide; x++) {
            const unsigned char *pixel = pixels + 4 * (y * pixelsWide + x);
            red += pixel[0] > 170 && pixel[1] < 130 && pixel[2] < 130;
            ellipsisInk += x >= cutoff && pixel[0] < 170 && pixel[1] < 170 && pixel[2] < 170;
        }
    }
    CHECK(red == 0);
    CHECK(ellipsisInk > 0);
    [NSGraphicsContext restoreGraphicsState];
    CGContextRelease(context);
}

static void checkTruncation(NSString *text, NSDictionary *attributes, CGFloat width) {
    NSTextContainer *container = containerWithSize(width, 1e7);
    GeometryManager *manager = layout(text, attributes, container);
    NSRange first, second;
    line(manager, 0, &first);
    NSRect secondRect = line(manager, NSMaxRange(first), &second);
    NSUInteger count = [manager numberOfGlyphs];
    CHECK(first.length > 0 && second.length > 0 && NSMaxRange(second) < count);

    [container setMaximumNumberOfLines: 2];
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: container], NSMakeRange(0, NSMaxRange(second))));
    CHECK(fabs(NSWidth([manager usedRectForTextContainer: container]) - width) < 0.1);
    checkUnlaid(manager, container, NSMakeRange(0, NSMaxRange(second)));

    [container setLineBreakMode: NSLineBreakByTruncatingTail];
    for (int pass = 0; pass < 2; pass++) {
        [manager ensureLayoutForTextContainer: container];
        NSRange finalLine = NSMakeRange(0, 0);
        NSRect rect = line(manager, count - 1, &finalLine);
        CHECK(NSEqualRects(rect, secondRect));
        CHECK(NSEqualRanges(finalLine, NSMakeRange(second.location, count - second.location)));
        CHECK(NSEqualRanges([manager glyphRangeForTextContainer: container], NSMakeRange(0, count)));
        CHECK([manager firstUnlaidGlyphIndex] == count);
        NSRange hidden = [manager truncatedGlyphRangeInLineFragmentForGlyphAtIndex: second.location];
        CHECK(hidden.location > second.location && NSMaxRange(hidden) == count && hidden.length > 0);
        CHECK(NSEqualRanges(hidden, [manager truncatedGlyphRangeInLineFragmentForGlyphAtIndex: count - 1]));
        CHECK(NSEqualRanges([manager truncatedGlyphRangeInLineFragmentForGlyphAtIndex: 0], NSMakeRange(NSNotFound, 0)));
        NSRect used = [manager usedRectForTextContainer: container];
        CHECK(NSWidth(used) <= width + 0.1 && fabs(NSHeight(used) - NSMaxY(secondRect)) < 0.1);
        CHECK(NSLocationInRange([manager glyphIndexForPoint: NSMakePoint(1, NSMidY(rect))
                                           inTextContainer: container], finalLine));
        NSPoint caret = [manager locationForGlyphAtIndex: count - 1];
        CHECK(isfinite(caret.x) && caret.x >= 0 && caret.x <= width && isfinite(caret.y));
        NSUInteger insertionPoints = [manager getLineFragmentInsertionPointsForCharacterAtIndex: second.location
                       alternatePositions: NO inDisplayOrder: YES positions: NULL characterIndexes: NULL];
        CHECK(insertionPoints > 0 && insertionPoints <= finalLine.length + 1);
        CHECK(NSHeight([manager boundingRectForGlyphRange: finalLine inTextContainer: container]) > 0);
#if __BLOCKS__
        __block NSUInteger visits = 0;
        [manager enumerateLineFragmentsForGlyphRange: NSMakeRange(count - 1, 1)
                                          usingBlock: ^(NSRect lineRect, NSRect usedRect, NSTextContainer *c,
                                                        NSRange range, BOOL *stop) {
            visits++;
            CHECK(NSEqualRanges(range, finalLine) && c == container && NSEqualRects(lineRect, rect));
        }];
        CHECK(visits == 1);
#endif
        if (pass == 0 && hidden.location != NSNotFound && hidden.length > 0)
            checkDrawing(manager, container, finalLine, hidden);
        [container setMaximumNumberOfLines: 0];
        [container setSize: NSMakeSize(width, NSMaxY(secondRect) + NSHeight(secondRect) / 2)];
    }
}

// What is hidden from a single line of text in a container of a few character cells.
static void checkCut(NSString *text, NSDictionary *attributes, CGFloat cell, NSUInteger cells, NSLineBreakMode mode,
                     NSUInteger kept, NSUInteger suffix, int sourceLine) {
    NSTextContainer *container = containerWithSize(cell * cells + 0.01, 1e7);
    [container setMaximumNumberOfLines: 1];
    [container setLineBreakMode: mode];
    GeometryManager *manager = layout(text, attributes, container);
    [manager ensureLayoutForTextContainer: container];
    // The ellipsis stands where the first hidden glyph is, after kept characters; suffix characters follow it.
    NSUInteger count = [text length], after = count - suffix;
    BOOL ok = YES;
    for (NSUInteger index = 0; index < count; index++) {
        NSRect box = [manager boundingRectForGlyphRange: NSMakeRange(index, 1) inTextContainer: container];
        CGFloat x = index < kept ? index * cell : index < after ? kept * cell : (kept + 1 + index - after) * cell;
        ok = ok && fabs(NSMinX(box) - x) < 0.1;
    }
    NSRange expected = suffix == 0 ? NSMakeRange(kept, count - kept) : NSMakeRange(NSNotFound, 0);
    NSRange reported = [manager truncatedGlyphRangeInLineFragmentForGlyphAtIndex: 0];
    if (!ok || !NSEqualRanges(reported, expected)) {
        printf("FAIL line %d: %s, %lu cells, mode %d\n", sourceLine, [text UTF8String], (unsigned long) cells, (int) mode);
        failures++;
    }
}
#define CUT(text, cells, mode, kept, suffix) checkCut(text, attributes, cell, cells, mode, kept, suffix, __LINE__)

static void checkCutPoints(NSDictionary *attributes, CGFloat cell) {
    NSString *solid = @"abcdefghijklmnopqrstuvwxyz", *words = @"abc def ghi jkl mno pqr stu vwx yz";
    CUT(solid, 10, NSLineBreakByTruncatingHead, 0, 9);
    CUT(solid, 10, NSLineBreakByTruncatingMiddle, 4, 5);
    CUT(solid, 11, NSLineBreakByTruncatingMiddle, 5, 5);
    CUT(solid, 2, NSLineBreakByTruncatingMiddle, 1, 0);
    CUT(solid, 10, NSLineBreakByTruncatingTail, 9, 0);
    CUT(words, 4, NSLineBreakByTruncatingHead, 0, 2);
    CUT(words, 6, NSLineBreakByTruncatingMiddle, 3, 2);
    CUT(words, 7, NSLineBreakByTruncatingMiddle, 3, 2);
    CUT(words, 10, NSLineBreakByTruncatingMiddle, 3, 6);
    CUT(words, 11, NSLineBreakByTruncatingMiddle, 5, 5);
    CUT(words, 5, NSLineBreakByTruncatingTail, 3, 0);
    CUT(words, 9, NSLineBreakByTruncatingTail, 7, 0);
    CUT(words, 10, NSLineBreakByTruncatingTail, 9, 0);

    // Text past a line limit does not reach the next container, a text too high for a container does, uncut.
    NSString *text = @"abc def ghi jkl mno pqr stu vwx\nnext";
    NSTextContainer *low = containerWithSize(cell * 10 + 0.01, 1e7);
    GeometryManager *manager = layout(text, attributes, low);
    NSRect first = line(manager, 0, NULL);
    [low setContainerSize: NSMakeSize(cell * 10 + 0.01, NSHeight(first) * 2.5)];
    [low setLineBreakMode: NSLineBreakByTruncatingTail];
    NSTextContainer *next = containerWithSize(cell * 10 + 0.01, 1e7);
    [manager addTextContainer: next];
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: low], NSMakeRange(0, 16)));
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: next], NSMakeRange(16, [text length] - 16)));
    [manager removeTextContainerAtIndex: 1];
    [low setLineBreakMode: NSLineBreakByWordWrapping];
    [low setLineBreakMode: NSLineBreakByTruncatingTail];
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: low], NSMakeRange(0, 32)));
    CHECK(NSEqualRanges([manager truncatedGlyphRangeInLineFragmentForGlyphAtIndex: 8], NSMakeRange(17, 15)));
}

// Spaces that do not fit at the end of a wrapped line hang: the used rect and the carets stay within the line.
static void checkTrailingSpaces(NSDictionary *attributes, CGFloat cell) {
    NSString *text = @"abcdefghij          klm";
    const NSTextAlignment alignments[] = {NSTextAlignmentLeft, NSTextAlignmentRight, NSTextAlignmentCenter};
    for (int padded = 0; padded < 2; padded++) {
        for (int i = 0; i < 3; i++) {
            CGFloat padding = padded * 5, width = cell * 10.5 + 2 * padding;
            NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
            [style setAlignment: alignments[i]];
            NSMutableDictionary *aligned = [[attributes mutableCopy] autorelease];
            [aligned setObject: style forKey: NSParagraphStyleAttributeName];
            NSTextContainer *container = containerWithSize(width, 1e7);
            [container setLineFragmentPadding: padding];
            GeometryManager *manager = layout(text, aligned, container);
            [manager ensureLayoutForTextContainer: container];

            // The text alone is aligned; the spaces count where there is room for them after it.
            CGFloat x = i == 0 ? 0 : i == 1 ? cell * 0.5 : cell * 0.25;
            CGFloat usedWidth = i == 1 ? cell * 10 + 2 * padding : width - x;
            NSRange range = NSMakeRange(0, 0);
            NSRect used = [manager lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: &range];
            CHECK(NSEqualRanges(range, NSMakeRange(0, 20)));
            CHECK(fabs(NSMinX(used) - x) < 0.1 && fabs(NSWidth(used) - usedWidth) < 0.1);
            used = [manager usedRectForTextContainer: container];
            CHECK(fabs(NSMinX(used) - x) < 0.1 && fabs(NSWidth(used) - usedWidth) < 0.1);
            CHECK(fabs([manager locationForGlyphAtIndex: 19].x - (width - padding)) < 0.1);
            NSRect box = [manager boundingRectForGlyphRange: NSMakeRange(19, 1) inTextContainer: container];
            CHECK(fabs(NSMinX(box) - (width - padding)) < 0.1 && NSWidth(box) < 0.1);
            CGFloat positions[21];
            NSUInteger ends = [manager getLineFragmentInsertionPointsForCharacterAtIndex: 0 alternatePositions: NO
                                        inDisplayOrder: YES positions: positions characterIndexes: NULL];
            CHECK(ends > 0 && ends <= 21 && fabs(positions[ends - 1] - (width - padding)) < 0.1);
        }
    }
}

// The last line of a container fits without its line spacing, not without its paragraph spacing. A first line that only
// lacks room for spacing ends with the container. A long glyph or a clipped line has no used rect past the container.
static void checkSpacingAndOverflow(NSDictionary *attributes) {
    CGFloat h = 0;
    for (int after = 0; after < 2; after++) {
        NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
        if (after)
            [style setParagraphSpacing: 9];
        else
            [style setLineSpacing: 5];
        CGFloat spacing = after ? 9 : 5;
        NSMutableDictionary *spaced = [[attributes mutableCopy] autorelease];
        [spaced setObject: style forKey: NSParagraphStyleAttributeName];
        NSTextContainer *tall = containerWithSize(200, 1e7);
        GeometryManager *manager = layout(@"HH\nHH\nHH", spaced, tall);
        [manager ensureLayoutForTextContainer: tall];
        h = NSHeight([manager lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL]) - spacing;

        for (int room = 0; room < 2; room++) {
            NSTextContainer *container = containerWithSize(200, h + spacing + h + 2 - 3 * room);
            manager = layout(@"HH\nHH\nHH", spaced, container);
            [manager ensureLayoutForTextContainer: container];
            BOOL second = !after && !room;
            CHECK(NSMaxRange([manager glyphRangeForTextContainer: container]) == (second ? 6 : 3));
            if (second) {
                NSRect rect = [manager lineFragmentRectForGlyphAtIndex: 3 effectiveRange: NULL];
                CHECK(fabs(NSHeight(rect) - h) < 0.1);
            }
        }

        NSTextContainer *low = containerWithSize(200, h + 2);
        manager = layout(@"HH\nHH", spaced, low);
        [manager ensureLayoutForTextContainer: low];
        CHECK(fabs(NSHeight([manager lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL]) - (h + 2)) < 0.1);
        CHECK(fabs(NSHeight([manager lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: NULL]) -
                   (h + 2 - (after ? 9 : 0))) < 0.1);
    }

    NSTextContainer *narrow = containerWithSize(3, 1e7);
    GeometryManager *manager = layout(@"xxx", attributes, narrow);
    [manager ensureLayoutForTextContainer: narrow];
    CHECK(fabs(NSWidth([manager usedRectForTextContainer: narrow]) - 3) < 0.1);
}

static void checkEditing(NSDictionary *attributes, CGFloat width) {
    NSMutableString *text = [NSMutableString string];
    while ([text length] < 24000)
        [text appendString: @"one two three four\n"];
    NSTextContainer *container = containerWithSize(width, 1e7);
    [container setMaximumNumberOfLines: 600];
    GeometryManager *manager = layout(text, attributes, container);
    [manager ensureLayoutForGlyphRange: NSMakeRange(0, 1)];
    CHECK([manager firstUnlaidGlyphIndex] > 0 && [manager firstUnlaidGlyphIndex] < [text length]);
    [manager ensureLayoutForTextContainer: container];
    CHECK([manager firstUnlaidGlyphIndex] == [text length]);
    NSRange before = [manager glyphRangeForTextContainer: container];
    CHECK(before.length < [text length]);
    [[manager textStorage] replaceCharactersInRange: NSMakeRange(3, 0) withString: @"\nextra"];
    [manager ensureLayoutForGlyphRange: NSMakeRange([[manager textStorage] length] - 1, 1)];
    NSTextContainer *copy = containerWithSize(width, 1e7);
    [copy setMaximumNumberOfLines: 600];
    NSLayoutManager *fresh = layout([[manager textStorage] string], attributes, copy);
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: container], [fresh glyphRangeForTextContainer: copy]));
    CHECK(NSEqualRects([manager usedRectForTextContainer: container], [fresh usedRectForTextContainer: copy]));
    CHECK([manager firstUnlaidGlyphIndex] == [manager numberOfGlyphs]);
    [[manager textStorage] replaceCharactersInRange: NSMakeRange(0, [[manager textStorage] length]) withString: @"one"];
    [manager ensureLayoutForTextContainer: container];
    CHECK(NSEqualRanges([manager glyphRangeForTextContainer: container], NSMakeRange(0, 3)));
    CHECK([manager firstUnlaidGlyphIndex] == 3);
}

static void checkUnbounded(NSString *text, NSDictionary *attributes, CGFloat width) {
    NSTextContainer *measurement = containerWithSize(width, 1e7);
    NSLayoutManager *manager = layout(text, attributes, measurement);
    NSUInteger count = [manager numberOfGlyphs];
    CHECK([manager glyphRangeForTextContainer: measurement].length == count);
    NSRect expected = [manager usedRectForTextContainer: measurement];
    CHECK(NSHeight(expected) > NSHeight(line(manager, 0, NULL)));
    [measurement setSize: NSMakeSize(width, 2e7)];
    [manager ensureLayoutForTextContainer: measurement];
    CHECK(NSEqualRects([manager usedRectForTextContainer: measurement], expected));

    NSStringDrawingOptions options = NSStringDrawingUsesLineFragmentOrigin;
    NSRect measured = [text boundingRectWithSize: NSMakeSize(width, 1e7) options: options attributes: attributes context: nil];
    NSRect taller = [text boundingRectWithSize: NSMakeSize(width, 2e7) options: options attributes: attributes context: nil];
    CHECK(NSEqualRects(measured, taller));
    CHECK(NSHeight(measured) > NSHeight(line(manager, 0, NULL)));

    NSTextContainer *viewContainer = containerWithSize(width, 1e7);
    NSLayoutManager *viewManager = layout(text, attributes, viewContainer);
    NSTextView *view = [[[NSTextView alloc] initWithFrame: NSMakeRect(0, 0, width + 20, 1)
                                           textContainer: viewContainer] autorelease];
    [viewContainer setWidthTracksTextView: NO];
    [viewContainer setHeightTracksTextView: NO];
    [view setVerticallyResizable: YES];
    [view setMaxSize: NSMakeSize(width + 20, 1e7)];
    [viewManager ensureLayoutForTextContainer: viewContainer];
    [view sizeToFit];
    CHECK(NSHeight([view frame]) >= NSHeight(expected));
    CHECK(NSEqualRects([viewManager usedRectForTextContainer: viewContainer], expected));
    for (NSUInteger index = 0; index < count; index++)
        CHECK(NSEqualRects(line(viewManager, index, NULL), line(manager, index, NULL)));

    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setLineBreakMode: NSLineBreakByTruncatingTail];
    NSMutableDictionary *styled = [[attributes mutableCopy] autorelease];
    [styled setObject: style forKey: NSParagraphStyleAttributeName];
    NSTextContainer *shortContainer = containerWithSize(width, 1e7);
    NSLayoutManager *shortLayout = layout(@"one", styled, shortContainer);
    NSRect shortLine = line(shortLayout, 0, NULL);
    [shortContainer setMaximumNumberOfLines: 1];
    [shortContainer setLineBreakMode: NSLineBreakByTruncatingTail];
    CHECK(NSEqualRects(line(shortLayout, 0, NULL), shortLine));
    CHECK(NSEqualRanges([shortLayout truncatedGlyphRangeInLineFragmentForGlyphAtIndex: 0], NSMakeRange(NSNotFound, 0)));
}

int main(void) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    [NSApplication sharedApplication];
    NSFont *font = [NSFont userFixedPitchFontOfSize: 16];
    CHECK(font != nil);
    if (font != nil) {
        NSDictionary *attributes = [NSDictionary dictionaryWithObjectsAndKeys: font, NSFontAttributeName,
                                     [NSColor blackColor], NSForegroundColorAttributeName, nil];
        NSString *text = @"one two three four five six seven eight nine ten one two three four five six seven eight nine ten";
        CGFloat width = [@"one two three four five" sizeWithAttributes: attributes].width * 1.05;
        checkHeightAndFlow(attributes, width);
        checkTruncation(text, attributes, width);
        checkCutPoints(attributes, [@"M" sizeWithAttributes: attributes].width);
        checkSpacingAndOverflow(attributes);
        checkTrailingSpaces(attributes, [@"M" sizeWithAttributes: attributes].width);
        checkEditing(attributes, width);
        checkUnbounded(text, attributes, width);
    }
    printf(failures == 0 ? "ALL PASSED\n" : "%d failures\n", failures);
    [pool drain];
    return failures != 0;
}
