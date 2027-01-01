// A line that wraps is as wide as the text that stays on it, whatever did not fit after it: that decides where a line that is
// aligned right or centred, or is right-to-left, starts.
// Everything here holds on macOS 26.7.3 too.
// Built without ARC: clang -framework AppKit uifoundation-wrapped-line-width.m
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(cond, ...) do { if (cond) printf("PASS "); else { printf("FAIL "); ++failures; } printf(__VA_ARGS__); printf("\n"); } while (0)

// The left and the right end of the glyphs of `range`, which are on one line, in a container 100 wide. Nothing is freed.
static void ends(NSString *text, NSRange range, NSTextAlignment alignment, NSWritingDirection direction, NSLineBreakMode mode, double kerning,
                 double *left, double *right)
{
    NSMutableParagraphStyle *style = [NSMutableParagraphStyle new];
    [style setAlignment: alignment];
    [style setBaseWritingDirection: direction];
    [style setLineBreakMode: mode];
    NSTextStorage *storage = [[NSTextStorage alloc] initWithString: text attributes: [NSDictionary dictionaryWithObjectsAndKeys:
        [NSFont fontWithName: @"Helvetica" size: 20], NSFontAttributeName, style, NSParagraphStyleAttributeName, nil]];
    if (kerning != 0)
        [storage addAttribute: NSKernAttributeName value: [NSNumber numberWithDouble: kerning] range: NSMakeRange(0, [text length])];
    NSLayoutManager *manager = [NSLayoutManager new];
    [manager setUsesScreenFonts: NO];
    NSTextContainer *container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(100, 1000)];
    [container setLineFragmentPadding: 0];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager glyphRangeForTextContainer: container];
    *left = INFINITY;
    *right = -INFINITY;
    for (NSUInteger i = range.location; i < NSMaxRange(range); ++i) {
        NSUInteger count = 0;
        NSRect *rects = [manager rectArrayForGlyphRange: NSMakeRange(i, 1) withinSelectedGlyphRange: NSMakeRange(i, 1)
                                        inTextContainer: container rectCount: &count];
        if (count != 1 || NSMinY(rects[0]) != 0)
            printf("glyph %lu is not on the first line\n", (unsigned long) i), ++failures;
        *left = fmin(*left, NSMinX(rects[0]));
        *right = fmax(*right, NSMaxX(rects[0]));
    }
}

int main(void)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    // The glyph that does not fit is narrower, or wider, than the space.
    NSString *next[] = {@"abcdeiiiiiiiiii", @"mmmmm"};
    for (int i = 0; i < 2; ++i)
        for (int k = 0; k < 2; ++k) {
            const NSWritingDirection natural = NSWritingDirectionNatural;
            const NSLineBreakMode words = NSLineBreakByWordWrapping;
            double kerning = k * 2, left, right;
            printf("next: %s, kerning %.0f\n", [next[i] UTF8String], kerning);
            NSString *text = [@"ab cd " stringByAppendingString: next[i]];
            NSRange shown = NSMakeRange(0, 5);
            ends(text, shown, NSRightTextAlignment, natural, words, kerning, &left, &right);
            CHECK(fabs(right - 100) < 0.01, "aligned right, the last word ends at %.2f", right);
            ends(text, shown, NSCenterTextAlignment, natural, words, kerning, &left, &right);
            CHECK(fabs(left - (100 - right)) < 0.01, "centred, it is %.2f from the left and %.2f from the right", left, 100 - right);
            ends([@"\u05D0\u05D1 \u05D2\u05D3 " stringByAppendingString: i ? @"\u05E9\u05E9\u05E9\u05E9\u05E9\u05E9" : @"\u05E9\u05E9\u05E9\u05D5\u05D5\u05D5\u05D5\u05D5\u05D5"],
                 shown, NSNaturalTextAlignment, NSWritingDirectionRightToLeft, words, kerning, &left, &right);
            CHECK(fabs(right - 100) < 0.01, "right to left, it starts at %.2f", right);
        }
    double left, right;
    ends(@"mmmmmmmm", NSMakeRange(0, 5), NSRightTextAlignment, NSWritingDirectionNatural, NSLineBreakByCharWrapping, 0, &left, &right);
    CHECK(fabs(right + (right - left) / 5 - 100) < 0.01, "wrapped between characters, the last of 6 starts at %.2f", right);
    ends(@"mmmmmmmm", NSMakeRange(0, 5), NSRightTextAlignment, NSWritingDirectionNatural, NSLineBreakByWordWrapping, 0, &left, &right);
    CHECK(fabs(right + (right - left) / 5 - 100) < 0.01, "and so it does in a word that is too long, at %.2f", right);
    if (failures == 0) printf("PASS: uifoundation-wrapped-line-width\n");
    else printf("RESULT %d failure(s)\n", failures);
    [pool drain];
    return failures != 0;
}
