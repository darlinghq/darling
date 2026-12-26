// Copyright (C) 2026 Darling developers
//
// NSTextContainer -lineFragmentRectForProposedRect:atIndex:writingDirection:remainingRect:
// dispatch, legacy sweepDirection delegation, isSimpleRectangularTextContainer,
// direct calls with NULL/edge rects, and NSATSTypesetter + NSTextContainer interaction.
// Provenance: macOS 26.1.0 (arm64) black-box probe P50 (C1-C5).
// Built without ARC:
//   clang -fno-objc-arc -framework AppKit -framework UIFoundation uifoundation-textcontainer-linefragment.m
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

@interface NSTextContainer (UIFoundationLineFragmentTest)
- (NSRect) lineFragmentRectForProposedRect: (NSRect) proposedRect
                                   atIndex: (NSUInteger) characterIndex
                          writingDirection: (NSWritingDirection) baseWritingDirection
                             remainingRect: (NSRect *) remainingRect;
@end

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

static BOOL near(CGFloat a, CGFloat b) {
    return fabs((double) (a - b)) < 0.5;
}

@interface ModernTC : NSTextContainer {
@public
    int calls;
    NSUInteger chars[8];
    NSWritingDirection dirs[8];
    NSUInteger shiftIndex;
    CGFloat shiftY;
}
@end

@implementation ModernTC
- (NSRect) lineFragmentRectForProposedRect: (NSRect) proposedRect
                                   atIndex: (NSUInteger) characterIndex
                          writingDirection: (NSWritingDirection) baseWritingDirection
                             remainingRect: (NSRect *) remainingRect
{
    int idx = calls++;
    if (idx < 8) {
        chars[idx] = characterIndex;
        dirs[idx] = baseWritingDirection;
    }
    if (shiftIndex != NSNotFound && characterIndex >= shiftIndex && proposedRect.origin.y < shiftY)
        proposedRect.origin.y = shiftY;
    return [super lineFragmentRectForProposedRect: proposedRect
                                          atIndex: characterIndex
                                 writingDirection: baseWritingDirection
                                    remainingRect: remainingRect];
}
@end

@interface LegacyTC : NSTextContainer {
@public
    int legacyCalls;
    CGFloat bumpY;
}
@end

@implementation LegacyTC
- (NSRect) lineFragmentRectForProposedRect: (NSRect) proposedRect
                            sweepDirection: (NSLineSweepDirection) sweepDirection
                         movementDirection: (NSLineMovementDirection) movementDirection
                             remainingRect: (NSRectPointer) remainingRect
{
    legacyCalls++;
    if (proposedRect.origin.y > 0.1 && proposedRect.origin.y < bumpY)
        proposedRect.origin.y = bumpY;
    return [super lineFragmentRectForProposedRect: proposedRect
                                   sweepDirection: sweepDirection
                                movementDirection: movementDirection
                                    remainingRect: remainingRect];
}
@end

@interface OrderATS : NSATSTypesetter {
@public
    int atsCalls;
}
@end

@implementation OrderATS
- (void) getLineFragmentRect: (NSRectPointer) lineFragmentRect
                       usedRect: (NSRectPointer) lineFragmentUsedRect
                  remainingRect: (NSRectPointer) remainingRect
        forStartingGlyphAtIndex: (NSUInteger) startingGlyphIndex
                   proposedRect: (NSRect) proposedRect
                    lineSpacing: (CGFloat) lineSpacing
         paragraphSpacingBefore: (CGFloat) paragraphSpacingBefore
          paragraphSpacingAfter: (CGFloat) paragraphSpacingAfter
{
    atsCalls++;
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

static NSFont *tcTestFont(void) {
    NSFont *font = [NSFont fontWithName: @"Helvetica" size: 12.0];
    return font != nil ? font : [NSFont systemFontOfSize: 12.0];
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSDictionary *attrs = [NSDictionary dictionaryWithObject: tcTestFont() forKey: NSFontAttributeName];

    // P50 C1: modern atIndex:writingDirection: override invoked and shifts subsequent lines
    {
        NSTextStorage *ts = [[NSTextStorage alloc] initWithString: @"Para 0\nPara 1\nPara 2" attributes: attrs];
        NSLayoutManager *lm = [[NSLayoutManager alloc] init];
        ModernTC *tc = [[ModernTC alloc] initWithContainerSize: NSMakeSize(180.0, 1000.0)];
        tc->shiftIndex = 7;
        tc->shiftY = 40.0;
        [lm addTextContainer: tc];
        [ts addLayoutManager: lm];
        CHECK(![tc isSimpleRectangularTextContainer],
              "P50 C1 isSimpleRectangularTextContainer returns NO for atIndex subclass");
        [lm ensureLayoutForTextContainer: tc];
        NSRect lf0 = [lm lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL];
        NSRect lf1 = [lm lineFragmentRectForGlyphAtIndex: 7 effectiveRange: NULL];
        NSRect lf2 = [lm lineFragmentRectForGlyphAtIndex: 14 effectiveRange: NULL];
        CHECK(tc->calls >= 3 && tc->chars[0] == 0 && near(lf0.origin.y, 0.0) &&
              near(lf1.origin.y, 40.0) && near(lf2.origin.y, 40.0 + lf1.size.height),
              "P50 C1 atIndex:writingDirection: shifts Para 1 to y=40 and Para 2 below it");
        [ts release];
        [lm release];
        [tc release];
    }

    // P50 C2: legacy sweepDirection:movementDirection: override still reached via default atIndex:.
    // Apple's public docs for isSimpleRectangularTextContainer cover only the modern
    // atIndex:writingDirection:remainingRect: override, and macOS 26.1 returns YES for a
    // legacy-only subclass (while still delegating layout through it); Darling conservatively
    // returns NO, so isSimpleRectangularTextContainer is not asserted on LegacyTC here.
    {
        NSTextStorage *ts = [[NSTextStorage alloc] initWithString: @"Row 0\nRow 1" attributes: attrs];
        NSLayoutManager *lm = [[NSLayoutManager alloc] init];
        LegacyTC *tc = [[LegacyTC alloc] initWithContainerSize: NSMakeSize(180.0, 1000.0)];
        tc->bumpY = 36.0;
        [lm addTextContainer: tc];
        [ts addLayoutManager: lm];
        [lm ensureLayoutForTextContainer: tc];
        NSRect lf1 = [lm lineFragmentRectForGlyphAtIndex: 6 effectiveRange: NULL];
        CHECK(tc->legacyCalls >= 2 && near(lf1.origin.y, 36.0),
              "P50 C2 legacy sweepDirection override delegated cleanly and shifts Row 1");
        [ts release];
        [lm release];
        [tc release];
    }

    // P50 C3 & C4: base NSTextContainer direct calls (NULL remainingRect, out-of-bounds, negative/zero height)
    {
        NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(180.0, 1000.0)];
        CHECK([tc isSimpleRectangularTextContainer],
              "P50 C3 base NSTextContainer isSimpleRectangularTextContainer returns YES");
        NSRect rem = NSMakeRect(1, 2, 3, 4);
        NSRect r0 = [tc lineFragmentRectForProposedRect: NSMakeRect(0, 0, 1e7, 15.0)
                                                atIndex: 0
                                       writingDirection: NSWritingDirectionLeftToRight
                                          remainingRect: &rem];
        NSRect rNull = [tc lineFragmentRectForProposedRect: NSMakeRect(0, 0, 1e7, 15.0)
                                                   atIndex: 0
                                          writingDirection: NSWritingDirectionLeftToRight
                                             remainingRect: NULL];
        NSRect rOutY = [tc lineFragmentRectForProposedRect: NSMakeRect(0, 1005.0, 180.0, 15.0)
                                                   atIndex: 0
                                          writingDirection: NSWritingDirectionLeftToRight
                                             remainingRect: &rem];
        NSRect rNegH = [tc lineFragmentRectForProposedRect: NSMakeRect(0, 0, 180.0, -5.0)
                                                   atIndex: 0
                                          writingDirection: NSWritingDirectionLeftToRight
                                             remainingRect: &rem];
        NSRect rZeroH = [tc lineFragmentRectForProposedRect: NSMakeRect(0, 0, 180.0, 0.0)
                                                    atIndex: 0
                                           writingDirection: NSWritingDirectionLeftToRight
                                              remainingRect: &rem];
        CHECK(near(r0.size.width, 180.0) && near(r0.size.height, 15.0) &&
              NSEqualRects(rem, NSZeroRect) && NSEqualRects(rNull, r0),
              "P50 C3 direct atIndex: clips width, zeros remainingRect, and accepts NULL");
        CHECK(NSIsEmptyRect(rOutY) && NSIsEmptyRect(rNegH) && NSIsEmptyRect(rZeroH),
              "P50 C4 out-of-bounds and non-positive height return empty rects");
        [tc release];
    }

    // P50 C5: NSATSTypesetter subclass + ModernTC compose and forward writingDirection
    // (3 Pass-1 calls on macOS 26.1 with zero spacing, 6 Pass-1/2 calls on Darling;
    // Pass 1+2 with non-zero spacing is pinned by P48 C1 in uifoundation-atstypesetter-subclass.m).
    {
        NSMutableParagraphStyle *rtlPS = [[NSMutableParagraphStyle alloc] init];
        [rtlPS setBaseWritingDirection: NSWritingDirectionRightToLeft];
        NSMutableDictionary *rtlAttrs = [NSMutableDictionary dictionaryWithDictionary: attrs];
        [rtlAttrs setObject: rtlPS forKey: NSParagraphStyleAttributeName];
        NSTextStorage *ts = [[NSTextStorage alloc] initWithString: @"Para 0\nPara 1\nPara 2" attributes: rtlAttrs];
        NSLayoutManager *lm = [[NSLayoutManager alloc] init];
        OrderATS *ats = [[OrderATS alloc] init];
        [lm setTypesetter: ats];
        ModernTC *tc = [[ModernTC alloc] initWithContainerSize: NSMakeSize(180.0, 1000.0)];
        tc->shiftIndex = 7;
        tc->shiftY = 40.0;
        [lm addTextContainer: tc];
        [ts addLayoutManager: lm];
        [lm ensureLayoutForTextContainer: tc];
        NSRect lf1 = [lm lineFragmentRectForGlyphAtIndex: 7 effectiveRange: NULL];
        NSRect lf2 = [lm lineFragmentRectForGlyphAtIndex: 14 effectiveRange: NULL];
        CHECK(ats->atsCalls >= 3 && tc->calls >= 3 && tc->dirs[0] == NSWritingDirectionRightToLeft &&
              near(lf1.origin.y, 40.0) && near(lf2.origin.y, 40.0 + lf1.size.height),
              "P50 C5 NSATSTypesetter + ModernTC compose and forward writingDirection");
        [ts release];
        [lm release];
        [ats release];
        [tc release];
        [rtlPS release];
    }

    [pool release];
    printf("uifoundation-textcontainer-linefragment: %s (%d failures)\n",
           failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
