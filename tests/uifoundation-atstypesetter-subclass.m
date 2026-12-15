// Copyright (C) 2026 Darling developers
//
// NSATSTypesetter subclassing: getLineFragmentRect:usedRect:remainingRect:...,
// state accessors (layoutManager, attributedString, currentTextContainer,
// currentParagraphStyle, paragraphGlyphRange), paragraphSpacingBefore/After hooks,
// NULL out-pointers, and incremental layout invalidation.
// Provenance: macOS 26.1.0 (arm64) black-box probe P48 (C1-C5).
// Built without ARC:
//   clang -fno-objc-arc -framework AppKit -framework UIFoundation uifoundation-atstypesetter-subclass.m
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

static BOOL near(CGFloat a, CGFloat b) {
    return fabs((double) (a - b)) < 0.5;
}

@interface LogATS : NSATSTypesetter {
@public
    NSLayoutManager *expectedLM;
    NSTextStorage *expectedTS;
    NSTextContainer *expectedTC;
    NSParagraphStyle *expectedPS;
    int calls;
    int nullUsedCalls;
    BOOL stateOK;
    CGFloat lsSeen[6], psbSeen[6], psaSeen[6];
    NSRange prSeen[6];
    NSRange pCharSeen[6];
    NSRange pSepGlyphSeen[6];
    NSRange pSepCharSeen[6];
}
@end

@implementation LogATS
- (void) getLineFragmentRect: (NSRectPointer) lineFragmentRect
                       usedRect: (NSRectPointer) lineFragmentUsedRect
                  remainingRect: (NSRectPointer) remainingRect
        forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                   proposedRect: (NSRect) proposedRect
                    lineSpacing: (CGFloat) lineSpacing
         paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
          paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    int idx = calls++;
    if (lineFragmentUsedRect == NULL)
        nullUsedCalls++;
    if ([self layoutManager] != expectedLM ||
        [self attributedString] != expectedTS ||
        [self currentTextContainer] != expectedTC ||
        [self currentParagraphStyle] != expectedPS) {
        stateOK = NO;
    }
    if (idx < 6) {
        lsSeen[idx] = lineSpacing;
        psbSeen[idx] = paragraphSpacingBefore;
        psaSeen[idx] = paragraphSpacingAfter;
        prSeen[idx] = [self paragraphGlyphRange];
        pCharSeen[idx] = [self paragraphCharacterRange];
        pSepGlyphSeen[idx] = [self paragraphSeparatorGlyphRange];
        pSepCharSeen[idx] = [self paragraphSeparatorCharacterRange];
    }
    [super getLineFragmentRect: lineFragmentRect
                      usedRect: lineFragmentUsedRect
                 remainingRect: remainingRect
       forStartingGlyphAtIndex: startingGlyphIndex
                  proposedRect: proposedRect
                   lineSpacing: lineSpacing
        paragraphSpacingBefore: paragraphSpacingBefore
         paragraphSpacingAfter: paragraphSpacingAfter];
}
@end

@interface ShiftProposedATS : NSATSTypesetter {
@public
    NSUInteger triggerGlyph;
    CGFloat targetY;
}
@end

@implementation ShiftProposedATS
- (void) getLineFragmentRect: (NSRectPointer) lineFragmentRect
                       usedRect: (NSRectPointer) lineFragmentUsedRect
                  remainingRect: (NSRectPointer) remainingRect
        forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                   proposedRect: (NSRect) proposedRect
                    lineSpacing: (CGFloat) lineSpacing
         paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
          paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    if (startingGlyphIndex == triggerGlyph)
        proposedRect.origin.y = targetY;
    [super getLineFragmentRect: lineFragmentRect
                      usedRect: lineFragmentUsedRect
                 remainingRect: remainingRect
       forStartingGlyphAtIndex: startingGlyphIndex
                  proposedRect: proposedRect
                   lineSpacing: lineSpacing
        paragraphSpacingBefore: paragraphSpacingBefore
         paragraphSpacingAfter: paragraphSpacingAfter];
}
@end

@interface ShiftOutATS : NSATSTypesetter
@end

@implementation ShiftOutATS
- (void) getLineFragmentRect: (NSRectPointer) lineFragmentRect
                       usedRect: (NSRectPointer) lineFragmentUsedRect
                  remainingRect: (NSRectPointer) remainingRect
        forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                   proposedRect: (NSRect) proposedRect
                    lineSpacing: (CGFloat) lineSpacing
         paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
          paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    [super getLineFragmentRect: lineFragmentRect
                      usedRect: lineFragmentUsedRect
                 remainingRect: remainingRect
       forStartingGlyphAtIndex: startingGlyphIndex
                  proposedRect: proposedRect
                   lineSpacing: lineSpacing
        paragraphSpacingBefore: paragraphSpacingBefore
         paragraphSpacingAfter: paragraphSpacingAfter];
    if (startingGlyphIndex == 7) {
        if (lineFragmentRect != NULL) {
            lineFragmentRect->origin.y = 60.0;
            lineFragmentRect->size.height += 8.0;
        }
        if (lineFragmentUsedRect != NULL)
            lineFragmentUsedRect->origin.y = 60.0;
    }
}
@end

@interface SpacingArgATS : NSATSTypesetter
@end

@implementation SpacingArgATS
- (void) getLineFragmentRect: (NSRectPointer) lineFragmentRect
                       usedRect: (NSRectPointer) lineFragmentUsedRect
                  remainingRect: (NSRectPointer) remainingRect
        forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                   proposedRect: (NSRect) proposedRect
                    lineSpacing: (CGFloat) lineSpacing
         paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
          paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    if (startingGlyphIndex == 0)
        paragraphSpacingAfter = 8.0;
    if (startingGlyphIndex == 5)
        paragraphSpacingBefore = 12.0;
    [super getLineFragmentRect: lineFragmentRect
                      usedRect: lineFragmentUsedRect
                 remainingRect: remainingRect
       forStartingGlyphAtIndex: startingGlyphIndex
                  proposedRect: proposedRect
                   lineSpacing: lineSpacing
        paragraphSpacingBefore: paragraphSpacingBefore
         paragraphSpacingAfter: paragraphSpacingAfter];
}
@end

@interface HookATS : NSATSTypesetter {
@public
    int beforeCount;
    int afterCount;
    BOOL hookStyleNonNil;
    NSUInteger beforeGlyphs[4];
    NSUInteger afterGlyphs[4];
}
@end

@implementation HookATS
- (CGFloat) paragraphSpacingAfterGlyphAtIndex: (NSUInteger) glyphIndex
                 withProposedLineFragmentRect: (NSRect) rect
{
    if ([self currentParagraphStyle] != nil)
        hookStyleNonNil = YES;
    if (afterCount < 4)
        afterGlyphs[afterCount] = glyphIndex;
    afterCount++;
    return 14.0;
}

- (CGFloat) paragraphSpacingBeforeGlyphAtIndex: (NSUInteger) glyphIndex
                  withProposedLineFragmentRect: (NSRect) rect
{
    if ([self currentParagraphStyle] != nil)
        hookStyleNonNil = YES;
    if (beforeCount < 4)
        beforeGlyphs[beforeCount] = glyphIndex;
    beforeCount++;
    return 6.0;
}
@end

static NSFont *testFont(void) {
    NSFont *font = [NSFont fontWithName: @"Helvetica" size: 12.0];
    if (font == nil)
        font = [NSFont systemFontOfSize: 12.0];
    return font;
}

static void layoutCase(NSString *text, NSParagraphStyle *ps, NSTypesetter *ts,
                       NSTextStorage **tsOut, NSLayoutManager **lmOut, NSTextContainer **tcOut) {
    NSMutableDictionary *attrs = [NSMutableDictionary dictionaryWithObject: testFont() forKey: NSFontAttributeName];
    if (ps != nil)
        [attrs setObject: ps forKey: NSParagraphStyleAttributeName];
    NSTextStorage *storage = [[NSTextStorage alloc] initWithString: text attributes: attrs];
    NSLayoutManager *lm = [[NSLayoutManager alloc] init];
    NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(300.0, 1000.0)];
    [lm addTextContainer: tc];
    [storage addLayoutManager: lm];
    if ([ts isKindOfClass: [LogATS class]]) {
        LogATS *logTS = (LogATS *) ts;
        logTS->expectedLM = lm;
        logTS->expectedTS = storage;
        logTS->expectedTC = tc;
        logTS->expectedPS = ps;
        logTS->stateOK = YES;
    }
    [lm setTypesetter: ts];
    [lm ensureLayoutForTextContainer: tc];
    *tsOut = storage;
    *lmOut = lm;
    *tcOut = tc;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    NSFont *font = testFont();
    CGFloat baseH = ceilf([font defaultLineHeightForFont]);
    CGFloat asc = ceilf([font ascender]);

    // P48 C1: two calls per line, NULL usedRect on first, state accessors, paragraph spacing rects
    {
        NSMutableParagraphStyle *ps = [[NSMutableParagraphStyle alloc] init];
        [ps setParagraphSpacing: 10.0];
        [ps setParagraphSpacingBefore: 6.0];
        [ps setLineSpacing: 4.0];

        LogATS *ts = [[LogATS alloc] init];
        NSTextStorage *storage = nil;
        NSLayoutManager *lm = nil;
        NSTextContainer *tc = nil;
        layoutCase(@"Line 0\nLine 1\nLine 2", ps, ts, &storage, &lm, &tc);

        CHECK(ts->calls == 6 && ts->nullUsedCalls == 3, "P48 C1 calls getLineFragmentRect twice per line with NULL usedRect on pass 1");
        CHECK(ts->stateOK, "P48 C1 layoutManager/attributedString/currentTextContainer/currentParagraphStyle match during layout");
        CHECK([ts layoutManager] == nil && [ts attributedString] == nil, "P48 C1 state cleared after layout finishes");
        CHECK(NSEqualRanges(ts->prSeen[0], NSMakeRange(0, 6)) &&
              NSEqualRanges(ts->pCharSeen[0], NSMakeRange(0, 6)) &&
              NSEqualRanges(ts->pSepGlyphSeen[0], NSMakeRange(6, 1)) &&
              NSEqualRanges(ts->pSepCharSeen[0], NSMakeRange(6, 1)) &&
              NSEqualRanges(ts->prSeen[2], NSMakeRange(7, 6)) &&
              NSEqualRanges(ts->pSepGlyphSeen[2], NSMakeRange(13, 1)) &&
              NSEqualRanges(ts->prSeen[4], NSMakeRange(14, 6)) &&
              NSEqualRanges(ts->pSepGlyphSeen[4], NSMakeRange(20, 0)),
              "P48 C1 paragraph char/glyph and separator ranges accurate during layout");
        CHECK(near(ts->lsSeen[0], 0.0) && near(ts->psbSeen[0], 0.0) && near(ts->psaSeen[0], 0.0) &&
              near(ts->lsSeen[1], 4.0) && near(ts->psbSeen[1], 0.0) && near(ts->psaSeen[1], 10.0) &&
              near(ts->lsSeen[3], 4.0) && near(ts->psbSeen[3], 6.0) && near(ts->psaSeen[3], 10.0) &&
              near(ts->lsSeen[5], 0.0) && near(ts->psbSeen[5], 6.0) && near(ts->psaSeen[5], 0.0),
              "P48 C1 pass 1 zero spacing and pass 2 spacing args match macOS");

        NSRect lf0 = [lm lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL];
        NSRect u0 = [lm lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: NULL];
        NSRect lf1 = [lm lineFragmentRectForGlyphAtIndex: 7 effectiveRange: NULL];
        NSRect u1 = [lm lineFragmentUsedRectForGlyphAtIndex: 7 effectiveRange: NULL];
        NSRect lf2 = [lm lineFragmentRectForGlyphAtIndex: 14 effectiveRange: NULL];
        NSRect u2 = [lm lineFragmentUsedRectForGlyphAtIndex: 14 effectiveRange: NULL];
        CHECK(near(lf0.origin.y, 0.0) && near(lf0.size.height, baseH + 14.0) &&
              near(u0.origin.y, 0.0) && near(u0.size.height, baseH + 4.0) &&
              near(lf1.origin.y, baseH + 14.0) && near(lf1.size.height, baseH + 20.0) &&
              near(u1.origin.y, baseH + 20.0) && near(u1.size.height, baseH + 4.0) &&
              near(lf2.origin.y, 2.0 * baseH + 34.0) && near(lf2.size.height, baseH + 6.0) &&
              near(u2.origin.y, 2.0 * baseH + 40.0) && near(u2.size.height, baseH),
              "P48 C1 lineFragmentRect and usedRect heights/origins include spacing");

        NSPoint loc0 = [lm locationForGlyphAtIndex: 0];
        NSPoint loc1 = [lm locationForGlyphAtIndex: 7];
        CHECK(near(loc0.y, u0.origin.y + asc) && near(loc1.y, u1.origin.y + asc),
              "P48 C1 baseline location aligns with usedRect plus ascender");

        [storage release];
        [lm release];
        [tc release];
        [ts release];
        [ps release];
    }

    // P48 C2: modifying proposedRect.origin.y before super moves that line and subsequent lines
    {
        ShiftProposedATS *ts = [[ShiftProposedATS alloc] init];
        ts->triggerGlyph = 7;
        ts->targetY = 40.0;
        NSTextStorage *storage = nil;
        NSLayoutManager *lm = nil;
        NSTextContainer *tc = nil;
        layoutCase(@"Line 0\nLine 1\nLine 2", nil, ts, &storage, &lm, &tc);

        NSRect lf0 = [lm lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL];
        NSRect lf1 = [lm lineFragmentRectForGlyphAtIndex: 7 effectiveRange: NULL];
        NSRect lf2 = [lm lineFragmentRectForGlyphAtIndex: 14 effectiveRange: NULL];
        CHECK(near(lf0.origin.y, 0.0) && near(lf1.origin.y, 40.0) && near(lf2.origin.y, 40.0 + baseH),
              "P48 C2 proposedRect origin.y override shifts line1 and line2");

        // Incremental edit before shifted line re-invokes subclass override cleanly
        [storage replaceCharactersInRange: NSMakeRange(0, 0) withString: @"X"];
        ts->triggerGlyph = 8;
        ts->targetY = 52.0;
        [lm ensureLayoutForTextContainer: tc];
        NSRect lf1After = [lm lineFragmentRectForGlyphAtIndex: 8 effectiveRange: NULL];
        NSRect lf2After = [lm lineFragmentRectForGlyphAtIndex: 15 effectiveRange: NULL];
        CHECK(near(lf1After.origin.y, 52.0) && near(lf2After.origin.y, 52.0 + baseH),
              "Edit before custom NSATSTypesetter paragraph invalidates and re-invokes override");

        [storage release];
        [lm release];
        [tc release];
        [ts release];
    }

    // P48 C3: setting *lineFragmentRect origin.y after super moves line1 and line2, ignores height+=8
    {
        ShiftOutATS *ts = [[ShiftOutATS alloc] init];
        NSTextStorage *storage = nil;
        NSLayoutManager *lm = nil;
        NSTextContainer *tc = nil;
        layoutCase(@"Line 0\nLine 1\nLine 2", nil, ts, &storage, &lm, &tc);

        NSRect lf0 = [lm lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL];
        NSRect lf1 = [lm lineFragmentRectForGlyphAtIndex: 7 effectiveRange: NULL];
        NSRect lf2 = [lm lineFragmentRectForGlyphAtIndex: 14 effectiveRange: NULL];
        CHECK(near(lf0.origin.y, 0.0) && near(lf1.origin.y, 60.0) &&
              near(lf1.size.height, baseH) && near(lf2.origin.y, 60.0 + baseH),
              "P48 C3 lineFragmentRect origin.y out-param moves line1 and line2 without height inflation");

        [storage release];
        [lm release];
        [tc release];
        [ts release];
    }

    // P48 C4: modifying spacing args passed to super has no effect on stored fragment heights
    {
        SpacingArgATS *ts = [[SpacingArgATS alloc] init];
        NSTextStorage *storage = nil;
        NSLayoutManager *lm = nil;
        NSTextContainer *tc = nil;
        layoutCase(@"Row0\nRow1\nRow2", nil, ts, &storage, &lm, &tc);

        NSRect lf0 = [lm lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL];
        NSRect lf1 = [lm lineFragmentRectForGlyphAtIndex: 5 effectiveRange: NULL];
        NSRect lf2 = [lm lineFragmentRectForGlyphAtIndex: 10 effectiveRange: NULL];
        CHECK(near(lf0.size.height, baseH) && near(lf1.origin.y, baseH) && near(lf2.origin.y, 2.0 * baseH),
              "P48 C4 modified spacing args in super call leave layout heights unchanged");

        [storage release];
        [lm release];
        [tc release];
        [ts release];
    }

    // P48 C5: paragraphSpacingBefore/AfterGlyphAtIndex overrides run and apply spacing (even at glyph 0)
    {
        HookATS *ts = [[HookATS alloc] init];
        NSTextStorage *storage = nil;
        NSLayoutManager *lm = nil;
        NSTextContainer *tc = nil;
        layoutCase(@"Row0\nRow1", nil, ts, &storage, &lm, &tc);

        CHECK(ts->beforeCount == 2 && ts->beforeGlyphs[0] == 0 && ts->beforeGlyphs[1] == 5 &&
              ts->afterCount == 1 && ts->afterGlyphs[0] == 4 && ts->hookStyleNonNil,
              "P48 C5 paragraphSpacingBefore/After hooks invoked at glyph 0, 4, 5 with style");

        NSRect lf0 = [lm lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL];
        NSRect u0 = [lm lineFragmentUsedRectForGlyphAtIndex: 0 effectiveRange: NULL];
        NSRect lf1 = [lm lineFragmentRectForGlyphAtIndex: 5 effectiveRange: NULL];
        NSRect u1 = [lm lineFragmentUsedRectForGlyphAtIndex: 5 effectiveRange: NULL];
        CHECK(near(lf0.origin.y, 0.0) && near(lf0.size.height, baseH + 20.0) &&
              near(u0.origin.y, 6.0) && near(u0.size.height, baseH) &&
              near(lf1.origin.y, baseH + 20.0) && near(lf1.size.height, baseH + 6.0) &&
              near(u1.origin.y, baseH + 26.0) && near(u1.size.height, baseH),
              "P48 C5 hook values control line heights and usedRect y origins");

        // Direct calls: NULL out-pointers and nil container non-NULL remainingRect
        [ts getLineFragmentRect: NULL
                       usedRect: NULL
                  remainingRect: NULL
        forStartingGlyphAtIndex: 0
                   proposedRect: NSMakeRect(0, 0, 100, 20)
                    lineSpacing: 0.0
         paragraphSpacingBefore: 0.0
          paragraphSpacingAfter: 0.0];
        NSRect dirLF = NSMakeRect(1, 2, 3, 4);
        NSRect dirUsed = NSMakeRect(5, 6, 7, 8);
        NSRect dirRem = NSMakeRect(9, 10, 11, 12);
        [ts getLineFragmentRect: &dirLF
                       usedRect: &dirUsed
                  remainingRect: &dirRem
        forStartingGlyphAtIndex: 0
                   proposedRect: NSMakeRect(0, 0, 100, 20)
                    lineSpacing: 0.0
         paragraphSpacingBefore: 0.0
          paragraphSpacingAfter: 0.0];
        CHECK(NSEqualRects(dirLF, NSZeroRect) && NSEqualRects(dirUsed, NSZeroRect) &&
              NSEqualRects(dirRem, NSZeroRect),
              "Direct NSATSTypesetter getLineFragmentRect with NULL/nil container zeros outputs");

        [storage release];
        [lm release];
        [tc release];
        [ts release];
    }

    [pool release];
    printf("uifoundation-atstypesetter-subclass: %s (%d failures)\n",
           failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
