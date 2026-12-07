// CFLAGS: -framework AppKit
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The horizontal alignment of a paragraph style, and the line limit and truncation that string drawing
 * offers: NSStringDrawingContext's maximumNumberOfLines and wrapsForTruncationMode, and the truncating
 * line break modes (tail, head, middle) on a single line and on the last line that is kept.
 *
 * The expectations are relations that hold for any font: alignments are checked by where the ink of each
 * line lies in the rect, line counts by the number of ink bands and by the context's
 * numberOfLineFragments, truncation by the context's hasTruncatedRanges and by how far the last line
 * reaches. They were taken from black-box runs of the same program on macOS 26.7.3 and 10.14.4, where it
 * passes too (the horizontal alignment and hasTruncatedRanges do not exist on 10.14.4, and the checks of
 * them are skipped there).
 */
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>

#pragma clang diagnostic ignored "-Wmethod-signatures"
#pragma clang diagnostic ignored "-Wincompatible-pointer-types"
#pragma clang diagnostic ignored "-Wobjc-method-access"
#pragma clang diagnostic ignored "-Wundeclared-selector"

// Not in the public headers; the program checks that they are there before it uses them.
@interface NSStringDrawingContext (TestSPI)
@property NSInteger maximumNumberOfLines;
@property BOOL wrapsForTruncationMode;
@property BOOL wantsNumberOfLineFragments;
@property(readonly) NSInteger numberOfLineFragments;
@property(readonly) BOOL hasTruncatedRanges;
@end
@interface NSMutableParagraphStyle (TestSPI)
- (NSInteger) horizontalAlignment;
- (void) setHorizontalAlignment: (NSInteger) alignment;
@end

static int failures;
#define CHECK(cond, ...) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL line %d: ", __LINE__); \
            fprintf(stderr, __VA_ARGS__); \
            fputc('\n', stderr); \
            failures++; \
        } \
    } while (0)

enum { W = 400, H = 300, MaxBands = 16 };
static const NSStringDrawingOptions LFO = NSStringDrawingUsesLineFragmentOrigin;
static const CGFloat RectWidth = 200;
// How far short of the edge the ink of a line that is aligned to it may fall. The ink of a line is
// slightly narrower than the width its glyph advances add up to (up to 3% on the lines used here).
static const CGFloat EdgeSlack = 8;

typedef struct { int y0, y1, minx, maxx; } Band;   // pixel rows and columns relative to the rect's top left
typedef struct { Band band[MaxBands]; int count; int overflowRight; } Ink;

static BOOL near(CGFloat a, CGFloat b, CGFloat tol) { return fabs(a - b) <= tol; }

// Draws into a flipped bitmap context. The rect passed to draw has its origin at (20, 20); the ink of
// the bitmap is returned as bands of rows with ink, with x relative to the rect and counted from its
// left edge, and the amount of ink to the right of the rect's right edge.
static Ink drawInk(NSRect rect, void (^draw)(NSRect)) {
    unsigned char *pixels = calloc(W * H, 4);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef cg = CGBitmapContextCreate(pixels, W, H, 8, W * 4, cs, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    CGContextTranslateCTM(cg, 0, H);
    CGContextScaleCTM(cg, 1, -1);
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithGraphicsPort: cg flipped: YES]];
    draw(rect);
    [NSGraphicsContext restoreGraphicsState];
    CGContextFlush(cg);

    Ink ink;
    memset(&ink, 0, sizeof ink);
    int originX = (int) rect.origin.x, originY = (int) rect.origin.y;
    BOOL inBand = NO;
    int minx = 0, maxx = 0, start = 0;
    for (int y = 0; y <= H; y++) {
        int rowMin = W, rowMax = -1;
        if (y < H)
            for (int x = 0; x < W; x++)
                if (pixels[(y * W + x) * 4 + 3] > 96) {
                    if (x < rowMin) rowMin = x;
                    if (x > rowMax) rowMax = x;
                    if (x >= originX + (int) rect.size.width + 1) ink.overflowRight++;
                }
        BOOL row = rowMax >= 0;
        if (row) {
            if (!inBand) { inBand = YES; start = y; minx = rowMin; maxx = rowMax; }
            if (rowMin < minx) minx = rowMin;
            if (rowMax > maxx) maxx = rowMax;
        } else if (inBand) {
            inBand = NO;
            if (ink.count < MaxBands) {
                Band b = { start - originY, y - 1 - originY, minx - originX, maxx - originX };
                ink.band[ink.count++] = b;
            }
        }
    }
    CGContextRelease(cg);
    free(pixels);
    return ink;
}

static NSDictionary *attributesFor(NSTextAlignment alignment, NSLineBreakMode mode, NSInteger horizontalAlignment, NSWritingDirection direction) {
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    style.alignment = alignment;
    style.lineBreakMode = mode;
    style.baseWritingDirection = direction;
    if (horizontalAlignment >= 0)
        [style setHorizontalAlignment: horizontalAlignment];
    return @{NSFontAttributeName: [NSFont systemFontOfSize: 13],
             NSParagraphStyleAttributeName: style,
             NSForegroundColorAttributeName: [NSColor blackColor]};
}

static NSAttributedString *make(NSString *string, NSTextAlignment alignment, NSLineBreakMode mode) {
    return [[[NSAttributedString alloc] initWithString: string
                                            attributes: attributesFor(alignment, mode, -1, NSWritingDirectionNatural)] autorelease];
}

static Ink inkOf(NSAttributedString *s, NSSize size, NSStringDrawingOptions options, NSStringDrawingContext *context) {
    NSRect rect = NSMakeRect(20, 20, size.width, size.height);
    return drawInk(rect, ^(NSRect r) { [s drawWithRect: r options: options context: context]; });
}

static NSStringDrawingContext *contextWith(NSInteger maximumLines, BOOL wraps) {
    NSStringDrawingContext *c = [[[NSStringDrawingContext alloc] init] autorelease];
    c.maximumNumberOfLines = maximumLines;
    c.wrapsForTruncationMode = wraps;
    c.wantsNumberOfLineFragments = YES;
    return c;
}

static const char *modeName(NSLineBreakMode m) {
    switch (m) {
    case NSLineBreakByWordWrapping: return "wrap";
    case NSLineBreakByCharWrapping: return "char";
    case NSLineBreakByClipping: return "clip";
    case NSLineBreakByTruncatingHead: return "head";
    case NSLineBreakByTruncatingTail: return "tail";
    case NSLineBreakByTruncatingMiddle: return "middle";
    }
    return "?";
}

static BOOL hasTruncationResult;

// --- alignment -----------------------------------------------------------------------------------

static void checkAlignmentOf(Ink ink, int line, NSTextAlignment alignment, const char *what) {
    Band b = ink.band[line];
    switch (alignment) {
    case NSTextAlignmentRight:
        CHECK(b.maxx >= RectWidth - EdgeSlack && b.maxx <= RectWidth, "%s: line %d ends at %d, not at the right edge %g", what, line, b.maxx, RectWidth);
        break;
    case NSTextAlignmentCenter:
        CHECK(near((b.minx + b.maxx) / 2.0, RectWidth / 2, 4), "%s: line %d is centred at %g, not %g", what, line,
              (b.minx + b.maxx) / 2.0, RectWidth / 2);
        break;
    default:
        CHECK(b.minx >= -2 && b.minx <= 3, "%s: line %d starts at %d, not at the left edge", what, line, b.minx);
        break;
    }
}

static void testAlignments(void) {
    NSString *shortText = @"Hello";
    NSString *longText = @"The quick brown fox jumps over the lazy dog and keeps on running far away";
    struct { NSTextAlignment a; const char *name; } cases[] = {
        {NSTextAlignmentLeft, "left"}, {NSTextAlignmentRight, "right"}, {NSTextAlignmentCenter, "center"},
        {NSTextAlignmentJustified, "justified"}, {NSTextAlignmentNatural, "natural"}};
    for (int i = 0; i < 5; i++) {
        NSTextAlignment a = cases[i].a;
        NSTextAlignment expected = (a == NSTextAlignmentJustified || a == NSTextAlignmentNatural) ? NSTextAlignmentLeft : a;
        Ink one = inkOf(make(shortText, a, NSLineBreakByWordWrapping), NSMakeSize(RectWidth, 100), LFO, nil);
        CHECK(one.count == 1, "%s short: %d lines", cases[i].name, one.count);
        if (one.count == 1)
            checkAlignmentOf(one, 0, expected, cases[i].name);

        Ink many = inkOf(make(longText, a, NSLineBreakByWordWrapping), NSMakeSize(RectWidth, 100), LFO, nil);
        CHECK(many.count == 3, "%s long: %d lines, expected 3", cases[i].name, many.count);
        for (int line = 0; line < many.count; line++) {
            if (a == NSTextAlignmentJustified) {
                // The lines that end in a wrap fill the width; the last line of the paragraph does not.
                if (line + 1 < many.count)
                    CHECK(many.band[line].minx <= 3 && many.band[line].maxx >= RectWidth - EdgeSlack,
                          "justified long: line %d spans %d..%d of %g", line, many.band[line].minx, many.band[line].maxx, RectWidth);
                else
                    checkAlignmentOf(many, line, NSTextAlignmentLeft, "justified long last line");
            } else {
                checkAlignmentOf(many, line, expected, cases[i].name);
            }
        }
    }
}

// The private horizontal alignment: 0 natural, 1 trailing, 2 left, 3 right, 4 center.
static void testHorizontalAlignment(void) {
    NSMutableParagraphStyle *probe = [[[NSMutableParagraphStyle alloc] init] autorelease];
    if (![probe respondsToSelector: @selector(setHorizontalAlignment:)]) {
        printf("no horizontalAlignment on this system, skipped\n");
        return;
    }
    CHECK([probe horizontalAlignment] == 0 && probe.alignment == NSTextAlignmentNatural,
          "default horizontalAlignment %ld alignment %ld", (long) [probe horizontalAlignment], (long) probe.alignment);

    // The two are kept in step.
    struct { NSInteger h; NSInteger alignment; } fromH[] = {
        {0, NSTextAlignmentNatural}, {1, NSTextAlignmentNatural}, {2, NSTextAlignmentLeft}, {3, NSTextAlignmentRight},
        {4, NSTextAlignmentCenter}, {5, NSTextAlignmentNatural}};
    for (int i = 0; i < 6; i++) {
        NSMutableParagraphStyle *s = [[[NSMutableParagraphStyle alloc] init] autorelease];
        [s setHorizontalAlignment: fromH[i].h];
        CHECK([s horizontalAlignment] == fromH[i].h, "horizontalAlignment %ld reads back as %ld", (long) fromH[i].h, (long) [s horizontalAlignment]);
        CHECK(s.alignment == fromH[i].alignment, "horizontalAlignment %ld gives alignment %ld, expected %ld", (long) fromH[i].h,
              (long) s.alignment, (long) fromH[i].alignment);
    }
    struct { NSTextAlignment alignment; NSInteger h; } fromAlignment[] = {
        {NSTextAlignmentLeft, 2}, {NSTextAlignmentRight, 3}, {NSTextAlignmentCenter, 4}, {NSTextAlignmentJustified, 0}, {NSTextAlignmentNatural, 0}};
    for (int i = 0; i < 5; i++) {
        NSMutableParagraphStyle *s = [[[NSMutableParagraphStyle alloc] init] autorelease];
        s.alignment = fromAlignment[i].alignment;
        CHECK([s horizontalAlignment] == fromAlignment[i].h, "alignment %ld gives horizontalAlignment %ld, expected %ld",
              (long) fromAlignment[i].alignment, (long) [s horizontalAlignment], (long) fromAlignment[i].h);
    }
    NSMutableParagraphStyle *a = [[[NSMutableParagraphStyle alloc] init] autorelease];
    NSMutableParagraphStyle *b = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [b setHorizontalAlignment: 1];
    CHECK(![a isEqual: b], "styles that differ in the horizontal alignment compare equal");
    CHECK([[b copy] horizontalAlignment] == 1 && [[b mutableCopy] horizontalAlignment] == 1, "copies lose the horizontal alignment");

    // Where the lines are drawn, with the alignment itself left at its default or at left.
    NSString *text = @"Hello";
    for (NSInteger h = 0; h <= 5; h++) {
        for (int startNatural = 0; startNatural < 2; startNatural++) {
            NSTextAlignment start = startNatural ? NSTextAlignmentNatural : NSTextAlignmentLeft;
            NSAttributedString *s = [[[NSAttributedString alloc] initWithString: text
                    attributes: attributesFor(start, NSLineBreakByWordWrapping, h, NSWritingDirectionLeftToRight)] autorelease];
            Ink ink = inkOf(s, NSMakeSize(RectWidth, 40), LFO, nil);
            CHECK(ink.count == 1, "horizontalAlignment %ld: %d lines", (long) h, ink.count);
            if (ink.count != 1)
                continue;
            char what[48];
            snprintf(what, sizeof what, "horizontalAlignment %ld", (long) h);
            // 1 is trailing, which is right in a left-to-right paragraph.
            NSTextAlignment expected = (h == 1 || h == 3) ? NSTextAlignmentRight : (h == 4 ? NSTextAlignmentCenter : NSTextAlignmentLeft);
            checkAlignmentOf(ink, 0, expected, what);
        }
    }
    // Trailing follows the direction of the paragraph.
    NSAttributedString *rtl = [[[NSAttributedString alloc] initWithString: text
            attributes: attributesFor(NSTextAlignmentNatural, NSLineBreakByWordWrapping, 1, NSWritingDirectionRightToLeft)] autorelease];
    Ink ink = inkOf(rtl, NSMakeSize(RectWidth, 40), LFO, nil);
    CHECK(ink.count == 1, "trailing right-to-left: %d lines", ink.count);
    if (ink.count == 1)
        checkAlignmentOf(ink, 0, NSTextAlignmentLeft, "trailing in a right-to-left paragraph");
}

// --- line limit and truncation --------------------------------------------------------------------

static NSString *const kLong = @"The quick brown fox jumps over the lazy dog and keeps on running far away";

static CGFloat lineHeight(void) {
    NSRect r = [make(@"Hxg", NSTextAlignmentLeft, NSLineBreakByWordWrapping) boundingRectWithSize: NSMakeSize(1000, 1000) options: LFO context: nil];
    return r.size.height;
}

static void testContextAccessors(void) {
    NSStringDrawingContext *c = [[[NSStringDrawingContext alloc] init] autorelease];
    CHECK([c respondsToSelector: @selector(maximumNumberOfLines)] && [c respondsToSelector: @selector(setMaximumNumberOfLines:)],
          "maximumNumberOfLines is missing");
    CHECK([c respondsToSelector: @selector(wrapsForTruncationMode)] && [c respondsToSelector: @selector(setWrapsForTruncationMode:)],
          "wrapsForTruncationMode is missing");
    CHECK([c respondsToSelector: @selector(numberOfLineFragments)] && [c respondsToSelector: @selector(setWantsNumberOfLineFragments:)],
          "numberOfLineFragments is missing");
    hasTruncationResult = [c respondsToSelector: @selector(hasTruncatedRanges)];
    CHECK(c.maximumNumberOfLines == 0 && !c.wrapsForTruncationMode && !c.wantsNumberOfLineFragments,
          "defaults %ld %d %d", (long) c.maximumNumberOfLines, c.wrapsForTruncationMode, c.wantsNumberOfLineFragments);
    c.maximumNumberOfLines = 3;
    c.wrapsForTruncationMode = YES;
    c.wantsNumberOfLineFragments = YES;
    CHECK(c.maximumNumberOfLines == 3 && c.wrapsForTruncationMode && c.wantsNumberOfLineFragments, "the properties do not read back");
}

// A line limit in the wrapping mode: that many lines, and an ellipsis on the last one only when asked for.
static void testLineLimit(CGFloat lh) {
    NSAttributedString *s = make(kLong, NSTextAlignmentLeft, NSLineBreakByWordWrapping);
    NSSize size = NSMakeSize(150, 200);
    Ink all = inkOf(s, size, LFO, nil);
    CHECK(all.count == 4, "unlimited: %d lines", all.count);

    for (NSInteger limit = 1; limit <= 3; limit++) {
        NSStringDrawingContext *c = contextWith(limit, NO);
        NSRect b = [s boundingRectWithSize: size options: LFO context: c];
        CHECK(near(b.size.height, limit * lh, 1), "limit %ld: height %g, expected %g", (long) limit, b.size.height, limit * lh);
        CHECK(c.numberOfLineFragments == limit, "limit %ld: %ld line fragments", (long) limit, (long) c.numberOfLineFragments);
        if (hasTruncationResult)
            CHECK(!c.hasTruncatedRanges, "limit %ld: truncated without being asked to", (long) limit);
        Ink ink = inkOf(s, size, LFO, contextWith(limit, NO));
        CHECK(ink.count == limit, "limit %ld: drawn %d lines", (long) limit, ink.count);
        for (int i = 0; i < ink.count && i < all.count; i++)
            CHECK(ink.band[i].minx == all.band[i].minx && ink.band[i].maxx == all.band[i].maxx,
                  "limit %ld: line %d spans %d..%d, unlimited %d..%d", (long) limit, i, ink.band[i].minx, ink.band[i].maxx,
                  all.band[i].minx, all.band[i].maxx);

        // With NSStringDrawingTruncatesLastVisibleLine the last of the lines ends in an ellipsis.
        NSStringDrawingContext *t = contextWith(limit, NO);
        NSRect tb = [s boundingRectWithSize: size options: LFO | NSStringDrawingTruncatesLastVisibleLine context: t];
        CHECK(near(tb.size.height, limit * lh, 1), "limit %ld truncating: height %g", (long) limit, tb.size.height);
        if (hasTruncationResult)
            CHECK(t.hasTruncatedRanges, "limit %ld truncating: no truncated range", (long) limit);
        Ink tink = inkOf(s, size, LFO | NSStringDrawingTruncatesLastVisibleLine, contextWith(limit, NO));
        CHECK(tink.count == limit, "limit %ld truncating: drawn %d lines", (long) limit, tink.count);
        if (tink.count == limit) {
            CHECK(tink.band[limit - 1].maxx >= 150 * 0.85, "limit %ld truncating: last line ends at %d", (long) limit, tink.band[limit - 1].maxx);
            for (int i = 0; i + 1 < limit; i++)
                CHECK(tink.band[i].maxx == all.band[i].maxx, "limit %ld truncating: line %d changed", (long) limit, i);
        }
    }

    // Everything fits: nothing is left out, whatever is asked for.
    NSStringDrawingContext *fit = contextWith(10, NO);
    NSRect fb = [s boundingRectWithSize: size options: LFO | NSStringDrawingTruncatesLastVisibleLine context: fit];
    CHECK(near(fb.size.height, 4 * lh, 1), "limit above the text: height %g", fb.size.height);
    if (hasTruncationResult)
        CHECK(!fit.hasTruncatedRanges, "limit above the text: truncated");

    // The height limits the lines too; a limit and a height together keep the smaller number.
    NSStringDrawingContext *h = contextWith(3, NO);
    NSRect hb = [s boundingRectWithSize: NSMakeSize(150, lh * 2.5) options: LFO context: h];
    CHECK(h.numberOfLineFragments == 2 && near(hb.size.height, 2 * lh, 1), "height 2.5 lines, limit 3: %ld lines, height %g",
          (long) h.numberOfLineFragments, hb.size.height);
}

// A truncating mode without wrapsForTruncationMode: a line per paragraph, that ends in an ellipsis.
static void testSingleLineTruncation(CGFloat lh) {
    NSLineBreakMode modes[] = {NSLineBreakByTruncatingTail, NSLineBreakByTruncatingHead, NSLineBreakByTruncatingMiddle};
    for (int i = 0; i < 3; i++) {
        NSAttributedString *s = make(kLong, NSTextAlignmentLeft, modes[i]);
        NSStringDrawingContext *c = contextWith(0, NO);
        NSRect b = [s boundingRectWithSize: NSMakeSize(150, 200) options: LFO context: c];
        CHECK(near(b.size.height, lh, 1), "%s: height %g, line height %g", modeName(modes[i]), b.size.height, lh);
        CHECK(b.size.width <= 150.01 && b.size.width >= 150 * 0.85, "%s: width %g", modeName(modes[i]), b.size.width);
        CHECK(c.numberOfLineFragments == 1, "%s: %ld lines", modeName(modes[i]), (long) c.numberOfLineFragments);
        if (hasTruncationResult)
            CHECK(c.hasTruncatedRanges, "%s: no truncated range", modeName(modes[i]));
        Ink ink = inkOf(s, NSMakeSize(150, 200), LFO, nil);
        CHECK(ink.count == 1, "%s: drawn %d lines", modeName(modes[i]), ink.count);
        if (ink.count == 1)
            CHECK(ink.band[0].maxx <= 150 && ink.band[0].maxx >= 150 * 0.85, "%s: line ends at %d", modeName(modes[i]), ink.band[0].maxx);
        CHECK(ink.overflowRight == 0, "%s: ink beyond the rect", modeName(modes[i]));

        // The line limit does not apply here, and neither does wrapping the height; only one line is made.
        NSStringDrawingContext *limited = contextWith(2, NO);
        NSRect lb = [s boundingRectWithSize: NSMakeSize(150, 200) options: LFO context: limited];
        CHECK(near(lb.size.height, lh, 1) && limited.numberOfLineFragments == 1, "%s with limit 2: height %g", modeName(modes[i]), lb.size.height);

        // Without LFO it is the single line of the rect's width as well.
        NSRect single = [s boundingRectWithSize: NSMakeSize(150, 200) options: 0 context: nil];
        CHECK(single.size.width <= 150.01 && single.size.width >= 150 * 0.85, "%s without LFO: width %g", modeName(modes[i]), single.size.width);

        // A string that fits is left alone.
        NSAttributedString *fits = make(@"Short", NSTextAlignmentLeft, modes[i]);
        NSStringDrawingContext *f = contextWith(0, NO);
        NSRect fb = [fits boundingRectWithSize: NSMakeSize(150, 200) options: LFO context: f];
        NSRect natural = [make(@"Short", NSTextAlignmentLeft, NSLineBreakByWordWrapping) boundingRectWithSize: NSMakeSize(1000, 1000) options: LFO context: nil];
        CHECK(near(fb.size.width, natural.size.width, 0.5), "%s fitting: width %g, natural %g", modeName(modes[i]), fb.size.width, natural.size.width);
        if (hasTruncationResult)
            CHECK(!f.hasTruncatedRanges, "%s fitting: truncated", modeName(modes[i]));

        // Each paragraph is a line of its own, and each is truncated by itself.
        NSAttributedString *paras = make(@"short one\nthe second paragraph is quite long and has to be cut somewhere here\nthird", NSTextAlignmentLeft, modes[i]);
        NSStringDrawingContext *pc = contextWith(0, NO);
        NSRect pb = [paras boundingRectWithSize: NSMakeSize(150, 400) options: LFO context: pc];
        CHECK(pc.numberOfLineFragments == 3 && near(pb.size.height, 3 * lh, 1), "%s paragraphs: %ld lines, height %g",
              modeName(modes[i]), (long) pc.numberOfLineFragments, pb.size.height);
        Ink pink = inkOf(paras, NSMakeSize(150, 400), LFO, nil);
        CHECK(pink.count == 3, "%s paragraphs: drawn %d lines", modeName(modes[i]), pink.count);
        if (pink.count == 3)
            CHECK(pink.band[0].maxx < 100 && pink.band[1].maxx >= 150 * 0.85 && pink.band[1].maxx <= 150 && pink.band[2].maxx < 100,
                  "%s paragraphs: lines end at %d, %d, %d", modeName(modes[i]), pink.band[0].maxx, pink.band[1].maxx, pink.band[2].maxx);
    }

    // Clipping: one line per paragraph, cut off at the rect when drawn, without an ellipsis.
    NSAttributedString *clip = make(kLong, NSTextAlignmentLeft, NSLineBreakByClipping);
    NSStringDrawingContext *cc = contextWith(0, NO);
    NSRect cb = [clip boundingRectWithSize: NSMakeSize(150, 200) options: LFO context: cc];
    // macOS 26 reports the rect's width, 10.14 the width of the whole line.
    CHECK(cb.size.width >= 150 - 0.01 && near(cb.size.height, lh, 1) && cc.numberOfLineFragments == 1,
          "clip: %gx%g, %ld lines", cb.size.width, cb.size.height, (long) cc.numberOfLineFragments);
    if (hasTruncationResult)
        CHECK(!cc.hasTruncatedRanges, "clip: truncated range");
    Ink cink = inkOf(clip, NSMakeSize(150, 200), LFO, nil);
    CHECK(cink.count == 1 && cink.overflowRight == 0, "clip: %d lines, %d pixels beyond the rect", cink.count, cink.overflowRight);
}

// A truncating mode with wrapsForTruncationMode: lines wrap, and the last one that is kept is truncated.
static void testWrappedTruncation(CGFloat lh) {
    NSLineBreakMode modes[] = {NSLineBreakByTruncatingTail, NSLineBreakByTruncatingHead, NSLineBreakByTruncatingMiddle};
    Ink reference = inkOf(make(kLong, NSTextAlignmentLeft, NSLineBreakByWordWrapping), NSMakeSize(150, 200), LFO, nil);
    for (int i = 0; i < 3; i++) {
        NSAttributedString *s = make(kLong, NSTextAlignmentLeft, modes[i]);
        // Nothing is left out: the same lines as with word wrapping, and no truncation.
        NSStringDrawingContext *c = contextWith(0, YES);
        NSRect b = [s boundingRectWithSize: NSMakeSize(150, 200) options: LFO context: c];
        CHECK(c.numberOfLineFragments == reference.count && near(b.size.height, reference.count * lh, 1),
              "%s wrapping: %ld lines, height %g, word wrapping has %d", modeName(modes[i]), (long) c.numberOfLineFragments, b.size.height, reference.count);
        if (hasTruncationResult)
            CHECK(!c.hasTruncatedRanges, "%s wrapping: truncated though everything fits", modeName(modes[i]));
        Ink full = inkOf(s, NSMakeSize(150, 200), LFO, contextWith(0, YES));
        CHECK(full.count == reference.count, "%s wrapping: drawn %d lines", modeName(modes[i]), full.count);

        for (NSInteger limit = 1; limit <= 3; limit++) {
            NSStringDrawingContext *l = contextWith(limit, YES);
            NSRect lb = [s boundingRectWithSize: NSMakeSize(150, 200) options: LFO context: l];
            CHECK(l.numberOfLineFragments == limit && near(lb.size.height, limit * lh, 1), "%s limit %ld: %ld lines, height %g",
                  modeName(modes[i]), (long) limit, (long) l.numberOfLineFragments, lb.size.height);
            if (hasTruncationResult)
                CHECK(l.hasTruncatedRanges, "%s limit %ld: no truncated range", modeName(modes[i]), (long) limit);
            Ink ink = inkOf(s, NSMakeSize(150, 200), LFO, contextWith(limit, YES));
            CHECK(ink.count == limit, "%s limit %ld: drawn %d lines", modeName(modes[i]), (long) limit, ink.count);
            if (ink.count != limit)
                continue;
            for (int line = 0; line + 1 < limit; line++)
                CHECK(ink.band[line].minx == reference.band[line].minx && ink.band[line].maxx == reference.band[line].maxx,
                      "%s limit %ld: line %d spans %d..%d, word wrapping %d..%d", modeName(modes[i]), (long) limit, line,
                      ink.band[line].minx, ink.band[line].maxx, reference.band[line].minx, reference.band[line].maxx);
            Band last = ink.band[limit - 1];
            CHECK(last.maxx <= 150 && last.maxx >= 150 * 0.85, "%s limit %ld: the last line ends at %d", modeName(modes[i]), (long) limit, last.maxx);
            // The ellipsis of head truncation is at the start of the line, the one of tail truncation at its end.
            CHECK(last.minx <= 3, "%s limit %ld: the last line starts at %d", modeName(modes[i]), (long) limit, last.minx);
        }

        // The height does the same as a limit.
        NSStringDrawingContext *h = contextWith(0, YES);
        NSRect hb = [s boundingRectWithSize: NSMakeSize(150, lh * 2.5) options: LFO context: h];
        CHECK(h.numberOfLineFragments == 2 && near(hb.size.height, 2 * lh, 1), "%s height of 2.5 lines: %ld lines, height %g",
              modeName(modes[i]), (long) h.numberOfLineFragments, hb.size.height);
        if (hasTruncationResult)
            CHECK(h.hasTruncatedRanges, "%s height of 2.5 lines: no truncated range", modeName(modes[i]));
        Ink hink = inkOf(s, NSMakeSize(150, lh * 2.5), LFO, contextWith(0, YES));
        CHECK(hink.count >= 2 && hink.band[1].maxx >= 150 * 0.85, "%s height of 2.5 lines: drawn %d lines, second ends at %d",
              modeName(modes[i]), hink.count, hink.count > 1 ? hink.band[1].maxx : -1);
    }

    // The wrapping modes show an ellipsis of their own on the last line only when asked for; the tail's.
    NSAttributedString *wrap = make(kLong, NSTextAlignmentLeft, NSLineBreakByWordWrapping);
    Ink plain = inkOf(wrap, NSMakeSize(150, 200), LFO, contextWith(2, NO));
    CHECK(plain.count == 2 && plain.band[1].maxx == reference.band[1].maxx, "wrapping, limit 2: %d lines", plain.count);
}

// The same through NSString's methods, which take the attributes.
static void testNSString(CGFloat lh) {
    NSDictionary *attributes = attributesFor(NSTextAlignmentLeft, NSLineBreakByTruncatingTail, -1, NSWritingDirectionNatural);
    NSStringDrawingContext *c = contextWith(2, YES);
    NSRect b = [kLong boundingRectWithSize: NSMakeSize(150, 200) options: LFO attributes: attributes context: c];
    CHECK(c.numberOfLineFragments == 2 && near(b.size.height, 2 * lh, 1), "NSString: %ld lines, height %g", (long) c.numberOfLineFragments, b.size.height);
    NSStringDrawingContext *d = contextWith(2, YES);
    Ink ink = drawInk(NSMakeRect(20, 20, 150, 200), ^(NSRect r) { [kLong drawWithRect: r options: LFO attributes: attributes context: d]; });
    CHECK(ink.count == 2 && ink.band[1].maxx >= 150 * 0.85, "NSString: drawn %d lines", ink.count);
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        testContextAccessors();
        CGFloat lh = lineHeight();
        testAlignments();
        testHorizontalAlignment();
        testLineLimit(lh);
        testSingleLineTruncation(lh);
        testWrappedTruncation(lh);
        testNSString(lh);
    }
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("ALL PASSED\n");
    return 0;
}
