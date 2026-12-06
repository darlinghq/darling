// What a TextKit 2 client asks the layout manager about the whole container (public API, macOS 12):
// ensureLayoutForRange: lays the layout fragments out through the end of a range, usageBoundsForTextContainer is the area the
// laid out text occupies, rangeForTextContainerAtIndex: is the text the container holds, and invalidateLayoutForRange: makes
// the layout of the fragments from that range on again. These used to run the TextKit 1 layout manager inside the
// TextKit 2 one over the whole document; they now answer from the layout fragments, so a long text is laid out only as far
// as asked.
#import "uifoundation_textkit2.h"
#include <math.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}
static BOOL near(double a, double b) { return fabs(a - b) < 0.05; }

@interface NSTextLayoutManager (TestUsage)
- (NSRect)usageBoundsForTextContainer;
- (void)ensureLayoutForRange:(NSTextRange *)range;
- (void)invalidateLayoutForRange:(NSTextRange *)range;
- (NSTextRange *)rangeForTextContainerAtIndex:(NSUInteger)index;
@end

int main(void)
{
    @autoreleasepool {
        NSFont *font = [NSFont userFixedPitchFontOfSize:14];
        UniChar m = 'm';
        CGGlyph glyph;
        CGSize advance;
        CTFontGetGlyphsForCharacters((CTFontRef)font, &m, &glyph, 1);
        CTFontGetAdvancesForGlyphs((CTFontRef)font, kCTFontOrientationHorizontal, &glyph, &advance, 1);
        CGFloat cw = advance.width;
        CGFloat lh = CTFontGetAscent((CTFontRef)font) + CTFontGetDescent((CTFontRef)font) + CTFontGetLeading((CTFontRef)font);

        NSTextContentStorage *storage = [[[NSTextContentStorage alloc] init] autorelease];
        [storage setAttributedString:[[[NSAttributedString alloc] initWithString:@"ab\nabcd\nabcdef\nab"
                attributes:@{ NSFontAttributeName: font }] autorelease]];
        NSTextLayoutManager *manager = [[[NSTextLayoutManager alloc] init] autorelease];
        NSTextContainer *container = [[[NSTextContainer alloc] initWithSize:NSMakeSize(40 * cw + 10, 1e6)] autorelease];
        [container setLineFragmentPadding:5];
        [storage addTextLayoutManager:manager];
        [manager setTextContainer:container];
        __block int laidOut = 0;
        [manager setRenderingAttributesValidator:^(NSTextLayoutManager *mm, NSTextLayoutFragment *f) { laidOut++; }];

        expect(NSEqualRects([manager usageBoundsForTextContainer], NSZeroRect) && laidOut == 0, "before any layout nothing is used, and asking lays nothing out");
        [manager ensureLayoutForRange:testRange(storage, 0, 2)];
        expect(laidOut == 1, "ensuring the first line lays out the first paragraph only");
        NSRect used = [manager usageBoundsForTextContainer];
        expect(near(used.origin.x, 5) && near(used.origin.y, 0) && near(used.size.width, 2 * cw) && near(used.size.height, lh),
               "the usage bounds are the first line");
        [manager ensureLayoutForRange:testRange(storage, 0, 10)];
        expect(laidOut == 2, "ensuring through the second paragraph makes two");
        [manager ensureLayoutForRange:nil];
        expect(laidOut == 4, "a nil range ensures the whole text");
        used = [manager usageBoundsForTextContainer];
        expect(near(used.origin.x, 5) && near(used.size.width, 6 * cw) && near(used.size.height, 4 * lh), "the usage bounds are all four lines");

        expect([[manager rangeForTextContainerAtIndex:0] isEqualToTextRange:[storage documentRange]], "the container holds the whole text");
        expect([manager rangeForTextContainerAtIndex:1] == nil, "there is no second container");

        // Invalidating from a range makes the fragments from there on again.
        [manager invalidateLayoutForRange:testRange(storage, 3, 4)];
        expect(laidOut == 4, "invalidation lays nothing out by itself");
        used = [manager usageBoundsForTextContainer];
        expect(near(used.size.height, lh), "after invalidating from the second paragraph one line is laid out");
        [manager ensureLayoutForRange:nil];
        expect(laidOut == 7, "the three invalidated paragraphs are made again");

        // Edits move the usage bounds.
        [[storage textStorage] replaceCharactersInRange:NSMakeRange(0, 0) withString:@"abcdefgh\n"];
        [manager ensureLayoutForRange:nil];
        used = [manager usageBoundsForTextContainer];
        expect(near(used.size.width, 8 * cw) && near(used.size.height, 5 * lh), "an inserted line widens and lengthens the usage bounds");

        // An empty text and a layout manager without a container.
        NSTextContentStorage *emptyStorage = [[[NSTextContentStorage alloc] init] autorelease];
        NSTextLayoutManager *emptyManager = [[[NSTextLayoutManager alloc] init] autorelease];
        [emptyStorage addTextLayoutManager:emptyManager];
        expect([emptyManager rangeForTextContainerAtIndex:0] == nil && NSEqualRects([emptyManager usageBoundsForTextContainer], NSZeroRect),
               "without a container there is nothing");
        [emptyManager setTextContainer:container];
        [emptyManager ensureLayoutForRange:nil];
        used = [emptyManager usageBoundsForTextContainer];
        expect(near(used.size.height, 12) || used.size.height > 5, "an empty text uses the room of its one empty line");
        // The empty last line after a final newline counts once everything is laid out.
        NSTextContentStorage *endStorage = [[[NSTextContentStorage alloc] init] autorelease];
        [endStorage setAttributedString:[[[NSAttributedString alloc] initWithString:@"ab\n" attributes:@{ NSFontAttributeName: font }] autorelease]];
        NSTextLayoutManager *endManager = [[[NSTextLayoutManager alloc] init] autorelease];
        [endStorage addTextLayoutManager:endManager];
        [endManager setTextContainer:container];
        [endManager ensureLayoutForRange:nil];
        expect(near([endManager usageBoundsForTextContainer].size.height, 2 * lh), "a final newline adds its empty line to the usage bounds");
    }
    return failures ? 1 : 0;
}
