// Copyright (C) 2026 Darling developers
//
// NSTextLayoutManager as an NSTextSelectionDataSource (public API, macOS 12), tested against the public documentation: the
// content manager's document range, locations and offsets, the base writing direction, the caret offsets and the range of the
// line at a point, the container boundaries and the units of a selection granularity. What the documentation leaves open is
// marked "Darling's choice" and not probed: NSNotFound offsets without a content manager, one caret offset per character plus
// the end of the line, and the document start and end as the only container boundaries.
// No display needed. Built without ARC: clang -framework AppKit uifoundation-text-layout-manager-selection-data-source.m
#import <AppKit/AppKit.h>
#import <UIFoundation/NSTextLayoutManagerFragments.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

// The protocol is not in Darling's public headers yet; the selectors are the documented ones.
@interface NSTextLayoutManager (SelectionTest)
- (id<NSTextLocation>) locationFromLocation: (id<NSTextLocation>) location withOffset: (NSInteger) offset;
- (NSInteger) offsetFromLocation: (id<NSTextLocation>) from toLocation: (id<NSTextLocation>) to;
- (NSInteger) baseWritingDirectionAtLocation: (id<NSTextLocation>) location;
- (NSInteger) textLayoutOrientationAtLocation: (id<NSTextLocation>) location;
- (void) enumerateCaretOffsetsInLineFragmentAtLocation: (id<NSTextLocation>) location
                                            usingBlock: (void (^)(CGFloat, id<NSTextLocation>, BOOL, BOOL *)) block;
- (NSTextRange *) lineFragmentRangeForPoint: (CGPoint) point inContainerAtLocation: (id<NSTextLocation>) location;
- (void) enumerateContainerBoundariesFromLocation: (id<NSTextLocation>) location
                                          reverse: (BOOL) reverse
                                       usingBlock: (void (^)(id<NSTextLocation>, BOOL *)) block;
- (NSTextRange *) textRangeForSelectionGranularity: (NSTextSelectionGranularity) granularity
                                 enclosingLocation: (id<NSTextLocation>) location;
- (void) enumerateSubstringsFromLocation: (id<NSTextLocation>) location
                                 options: (NSStringEnumerationOptions) options
                              usingBlock: (void (^)(NSString *, NSTextRange *, NSTextRange *, BOOL *)) block;
@end

static id<NSTextLocation> at(NSTextLayoutManager *lm, NSUInteger offset) {
    return [lm locationFromLocation: [[lm documentRange] location] withOffset: (NSInteger) offset];
}

static NSString *rangeText(NSTextLayoutManager *lm, NSTextRange *range) {
    if (range == nil)
        return @"nil";
    NSInteger start = [lm offsetFromLocation: [[lm documentRange] location] toLocation: [range location]];
    NSInteger end = [lm offsetFromLocation: [[lm documentRange] location] toLocation: [range endLocation]];
    return [NSString stringWithFormat: @"{%ld,%ld}", (long) start, (long) (end - start)];
}

static NSUInteger boundaryCount(NSTextLayoutManager *lm, NSUInteger offset, BOOL reverse, NSInteger *boundaryOffset) {
    __block NSUInteger count = 0;
    __block id<NSTextLocation> boundary = nil;
    [lm enumerateContainerBoundariesFromLocation: at(lm, offset) reverse: reverse usingBlock: ^(id<NSTextLocation> location, BOOL *stop) {
        count++;
        boundary = location;
    }];
    if (boundaryOffset && boundary)
        *boundaryOffset = [lm offsetFromLocation: [[lm documentRange] location] toLocation: boundary];
    return count;
}

int main(void) {
    @autoreleasepool {
        NSTextContentStorage *cs = [[NSTextContentStorage alloc] init];
        NSTextLayoutManager *lm = [[NSTextLayoutManager alloc] init];
        [cs addTextLayoutManager: lm];
        NSTextContainer *c = [[NSTextContainer alloc] initWithSize: NSMakeSize(300, 1e7)];
        lm.textContainer = c;
        [c release];
        NSTextStorage *s = [[NSTextStorage alloc] initWithString: @"one\ntwo22\nthree"];
        cs.textStorage = s;
        [lm ensureLayoutForRange: [lm documentRange]];

        Protocol *protocol = NSProtocolFromString(@"NSTextSelectionDataSource");
        CHECK(protocol != nil && [lm conformsToProtocol: protocol], "conforms to NSTextSelectionDataSource");
        CHECK([[lm documentRange] isEqual: [cs documentRange]], "documentRange is the content manager's");

        @autoreleasepool {
            id<NSTextLocation> start = [[lm documentRange] location];
            id<NSTextLocation> end = [[lm documentRange] endLocation];
            CHECK([lm offsetFromLocation: start toLocation: end] == 15, "offset from the start to the end");
            CHECK([lm offsetFromLocation: at(lm, 3) toLocation: at(lm, 9)] == 6, "offset across a paragraph break");
            CHECK([lm offsetFromLocation: at(lm, 9) toLocation: at(lm, 3)] == -6, "negative offset");
            CHECK([lm offsetFromLocation: [lm locationFromLocation: start withOffset: 15] toLocation: end] == 0,
                  "location at the end round trips");
            CHECK([lm locationFromLocation: end withOffset: 1] == nil, "past the end: nil");
            CHECK([lm locationFromLocation: start withOffset: -1] == nil, "before the start: nil");
            CHECK([[lm locationFromLocation: at(lm, 3) withOffset: 6] compare: at(lm, 9)] == NSOrderedSame, "location across paragraphs");
        }

        @autoreleasepool {
            CHECK([lm baseWritingDirectionAtLocation: at(lm, 5)] == 0, "left to right by default");
            NSMutableParagraphStyle *rtl = [[[NSMutableParagraphStyle alloc] init] autorelease];
            rtl.baseWritingDirection = NSWritingDirectionRightToLeft;
            [s addAttribute: NSParagraphStyleAttributeName value: rtl range: NSMakeRange(4, 6)];
            CHECK([lm baseWritingDirectionAtLocation: at(lm, 5)] == 1, "right to left where the paragraph style says so");
            CHECK([lm baseWritingDirectionAtLocation: at(lm, 0)] == 0, "left to right in the paragraph before");
            CHECK([lm textLayoutOrientationAtLocation: at(lm, 0)] == 0, "horizontal layout orientation");
        }

        @autoreleasepool {
            NSTextLayoutFragment *second = [lm textLayoutFragmentForLocation: at(lm, 5)];
            CGRect frame = [second layoutFragmentFrame];
            NSTextRange *first = [lm lineFragmentRangeForPoint: CGPointMake(5, 1) inContainerAtLocation: at(lm, 0)];
            NSTextRange *line2 = [lm lineFragmentRangeForPoint: CGPointMake(5, CGRectGetMidY(frame)) inContainerAtLocation: at(lm, 0)];
            CHECK([rangeText(lm, first) isEqualToString: @"{0,4}"], "line fragment range of the first line");
            CHECK([rangeText(lm, line2) isEqualToString: @"{4,6}"], "line fragment range of the second line");
            if (![rangeText(lm, line2) isEqualToString: @"{4,6}"])
                printf("  got %s\n", [rangeText(lm, line2) UTF8String]);
            CHECK([rangeText(lm, [lm lineFragmentRangeForPoint: CGPointMake(5, -50) inContainerAtLocation: at(lm, 0)]) isEqualToString: @"{0,4}"],
                  "a point above the text is on the first line (Darling's choice)");
            CHECK([rangeText(lm, [lm lineFragmentRangeForPoint: CGPointMake(5, 5e5) inContainerAtLocation: at(lm, 0)]) isEqualToString: @"{10,5}"],
                  "a point below the text is on the last line (Darling's choice)");

            __block NSUInteger count = 0;
            __block BOOL increasing = YES;
            __block CGFloat previous = -1;
            __block NSInteger firstOffset = -1, lastOffset = -1;
            [lm enumerateCaretOffsetsInLineFragmentAtLocation: at(lm, 5)
                                                   usingBlock: ^(CGFloat caretOffset, id<NSTextLocation> location, BOOL leadingEdge, BOOL *stop) {
                if (caretOffset < previous)
                    increasing = NO;
                previous = caretOffset;
                NSInteger offset = [lm offsetFromLocation: [[lm documentRange] location] toLocation: location];
                if (count == 0)
                    firstOffset = offset;
                lastOffset = offset;
                count++;
            }];
            NSInteger lineStart = [lm offsetFromLocation: [[lm documentRange] location] toLocation: [line2 location]];
            NSInteger lineEnd = [lm offsetFromLocation: [[lm documentRange] location] toLocation: [line2 endLocation]];
            // "two22\n": the separator is not a caret position, so the carets are before 't' ... after the last '2'.
            CHECK(count == (NSUInteger) (lineEnd - lineStart), "one caret offset per character of the line without its separator, plus the end (Darling's choice)");
            CHECK(increasing, "caret offsets do not decrease");
            CHECK(firstOffset == lineStart && lastOffset == lineEnd - 1, "caret locations run from the line start to the end of its text");

            count = 0;
            [lm enumerateCaretOffsetsInLineFragmentAtLocation: at(lm, 5)
                                                   usingBlock: ^(CGFloat caretOffset, id<NSTextLocation> location, BOOL leadingEdge, BOOL *stop) {
                count++;
                *stop = YES;
            }];
            CHECK(count == 1, "the block can stop the caret enumeration");
        }

        @autoreleasepool {
            NSInteger boundary = -1;
            CHECK(boundaryCount(lm, 3, NO, &boundary) == 1 && boundary == 15, "container boundary after a location: the document end (Darling's choice)");
            CHECK(boundaryCount(lm, 3, YES, &boundary) == 1 && boundary == 0, "container boundary before a location: the document start (Darling's choice)");
            CHECK(boundaryCount(lm, 15, NO, NULL) == 0, "no boundary after the end");
            CHECK(boundaryCount(lm, 0, YES, NULL) == 0, "no boundary before the start");
        }

        @autoreleasepool {
            CHECK([rangeText(lm, [lm textRangeForSelectionGranularity: NSTextSelectionGranularityCharacter enclosingLocation: at(lm, 0)]) isEqualToString: @"{0,1}"], "character granularity");
            CHECK([rangeText(lm, [lm textRangeForSelectionGranularity: NSTextSelectionGranularityWord enclosingLocation: at(lm, 5)]) isEqualToString: @"{4,5}"], "word granularity");
            CHECK([rangeText(lm, [lm textRangeForSelectionGranularity: NSTextSelectionGranularityParagraph enclosingLocation: at(lm, 5)]) isEqualToString: @"{4,6}"], "paragraph granularity");
            CHECK([rangeText(lm, [lm textRangeForSelectionGranularity: NSTextSelectionGranularityLine enclosingLocation: at(lm, 11)]) isEqualToString: @"{10,5}"], "line granularity");
            __block NSUInteger words = 0;
            [lm enumerateSubstringsFromLocation: at(lm, 0) options: NSStringEnumerationByWords usingBlock: ^(NSString *substring, NSTextRange *substringRange, NSTextRange *enclosingRange, BOOL *stop) {
                words++;
            }];
            CHECK(words == 3, "enumerateSubstrings by words");
        }

        // Without a content manager there is no text.
        @autoreleasepool {
            NSTextLayoutManager *bare = [[NSTextLayoutManager alloc] init];
            CHECK([bare locationFromLocation: at(lm, 0) withOffset: 1] == nil, "no content manager: no location");
            CHECK([bare offsetFromLocation: at(lm, 0) toLocation: at(lm, 1)] == NSNotFound, "no content manager: NSNotFound offset (Darling's choice)");
            CHECK([bare baseWritingDirectionAtLocation: at(lm, 0)] == 0, "no content manager: left to right");
            CHECK([bare lineFragmentRangeForPoint: CGPointMake(1, 1) inContainerAtLocation: at(lm, 0)] == nil, "no content manager: no line");
            CHECK(boundaryCount(bare, 0, NO, NULL) == 0, "no content manager: no boundaries");
            [bare release];
        }

        [s release];
        [lm release];
        [cs release];

        // The empty line after a final separator, and an empty text, have one caret and an empty line range.
        @autoreleasepool {
            NSString *texts[2] = { @"a\n", @"" };
            for (int i = 0; i < 2; i++) {
                NSTextContentStorage *cs2 = [[NSTextContentStorage alloc] init];
                NSTextLayoutManager *lm2 = [[NSTextLayoutManager alloc] init];
                [cs2 addTextLayoutManager: lm2];
                NSTextContainer *c2 = [[NSTextContainer alloc] initWithSize: NSMakeSize(300, 1e7)];
                lm2.textContainer = c2;
                [c2 release];
                NSTextStorage *s2 = [[NSTextStorage alloc] initWithString: texts[i]];
                cs2.textStorage = s2;
                [lm2 ensureLayoutForRange: [lm2 documentRange]];
                NSUInteger end = [texts[i] length];
                NSString *want = [NSString stringWithFormat: @"{%lu,0}", (unsigned long) end];
                NSTextRange *line = [lm2 lineFragmentRangeForPoint: CGPointMake(5, 5e5) inContainerAtLocation: at(lm2, 0)];
                CHECK([rangeText(lm2, line) isEqualToString: want], i == 0 ? "the empty line after a final separator: empty range at the end"
                                                                           : "empty text: empty range at the document start");
                __block NSUInteger carets = 0;
                __block NSInteger caretOffset = -1;
                [lm2 enumerateCaretOffsetsInLineFragmentAtLocation: at(lm2, end)
                                                        usingBlock: ^(CGFloat x, id<NSTextLocation> caret, BOOL leadingEdge, BOOL *stop) {
                    carets++;
                    caretOffset = [lm2 offsetFromLocation: [[lm2 documentRange] location] toLocation: caret];
                }];
                CHECK(carets == 1 && caretOffset == (NSInteger) end, i == 0 ? "the empty line after a final separator has one caret"
                                                                            : "empty text has one caret");
                [s2 release];
                [lm2 release];
                [cs2 release];
            }
        }
    }
    if (failures == 0)
        printf("PASS uifoundation-text-layout-manager-selection-data-source\n");
    return failures != 0;
}
