// NSTextLayoutManager gives the rectangles of a range of text, one per line (public TextKit 2 API, macOS 12):
// enumerateTextSegmentsInRange:type:options:usingBlock:. A source editor draws its selection, its caret and its
// highlights from them. A monospaced font makes every rectangle a multiple of one advance. Before this test the method
// did not exist.
#import "uifoundation_textkit2.h"
#include <math.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}
static BOOL near(double a, double b) { return fabs(a - b) < 0.05; }

static CGFloat cw, lineHeight, ascent;

typedef struct { CGRect frame; CGFloat baseline; NSRange range; BOOL hasRange; } Segment;

static NSUInteger segmentsOf(NSTextLayoutManager *manager, NSTextContentStorage *storage, NSUInteger from, NSUInteger to,
                             NSUInteger options, Segment *out, NSUInteger capacity)
{
    __block NSUInteger count = 0;
    NSTextRange *range = testRange(storage, from, to);
    [manager enumerateTextSegmentsInRange:range type:NSTextLayoutManagerSegmentTypeStandard options:options
                               usingBlock:^BOOL(NSTextRange *segmentRange, CGRect frame, CGFloat baseline, NSTextContainer *container) {
        if (count < capacity) {
            out[count].frame = frame;
            out[count].baseline = baseline;
            out[count].hasRange = segmentRange != nil;
            if (segmentRange) {
                NSUInteger a = testOffset(storage, [segmentRange location]), b = testOffset(storage, [segmentRange endLocation]);
                out[count].range = NSMakeRange(a, b - a);
            }
        }
        count++;
        return YES;
    }];
    return count;
}

static NSTextLayoutManager *setup(NSString *string, NSTextContentStorage **storageOut, NSTextContainer **containerOut)
{
    NSTextContentStorage *storage = [[[NSTextContentStorage alloc] init] autorelease];
    [storage setAttributedString:[[[NSAttributedString alloc] initWithString:string
            attributes:@{ NSFontAttributeName: [NSFont userFixedPitchFontOfSize:14] }] autorelease]];
    NSTextLayoutManager *manager = [[[NSTextLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithSize:NSMakeSize(20.5 * cw + 10, 1e6)] autorelease];
    [container setLineFragmentPadding:5];
    [storage addTextLayoutManager:manager];
    [manager setTextContainer:container];
    *storageOut = storage;
    if (containerOut) *containerOut = container;
    return manager;
}

int main(void)
{
    @autoreleasepool {
        NSFont *font = [NSFont userFixedPitchFontOfSize:14];
        UniChar m = 'm';
        CGGlyph glyph;
        CGSize advance;
        CTFontGetGlyphsForCharacters((CTFontRef)font, &m, &glyph, 1);
        CTFontGetAdvancesForGlyphs((CTFontRef)font, kCTFontOrientationHorizontal, &glyph, &advance, 1);
        cw = advance.width;
        ascent = CTFontGetAscent((CTFontRef)font);
        lineHeight = ascent + CTFontGetDescent((CTFontRef)font) + CTFontGetLeading((CTFontRef)font);

        NSTextContentStorage *storage;
        NSTextContainer *container;
        NSTextLayoutManager *manager = setup(@"let value = 42\naaaa bbbb cccc dddd eeee ffff", &storage, &container);
        Segment s[8];

        // A range inside one line.
        expect(segmentsOf(manager, storage, 4, 9, 0, s, 8) == 1, "a range inside a line is one segment");
        expect(near(s[0].frame.origin.x, 5 + 4 * cw) && near(s[0].frame.size.width, 5 * cw) && near(s[0].frame.origin.y, 0) &&
               near(s[0].frame.size.height, lineHeight), "the segment is the five characters of the range on the first line");
        expect(near(s[0].baseline, ascent), "the baseline is one ascent below the top of the segment");
        expect(s[0].hasRange && NSEqualRanges(s[0].range, NSMakeRange(4, 5)), "the segment carries its range");

        // The caret.
        expect(segmentsOf(manager, storage, 3, 3, 0, s, 8) == 1, "an empty range is one segment");
        expect(near(s[0].frame.origin.x, 5 + 3 * cw) && near(s[0].frame.size.width, 0) && near(s[0].frame.size.height, lineHeight),
               "the caret has no width, at its character");

        // Across paragraphs: one segment per line, in the container's coordinates.
        expect(segmentsOf(manager, storage, 10, 25, 0, s, 8) == 2, "a range over two paragraphs is two segments");
        expect(near(s[0].frame.origin.x, 5 + 10 * cw) && near(s[0].frame.origin.y, 0), "the first segment starts at its character on the first line");
        expect(near(s[1].frame.origin.x, 5) && near(s[1].frame.origin.y, lineHeight) && near(s[1].frame.size.width, 10 * cw),
               "the second starts the second paragraph, one line down");

        // Across a wrap.
        expect(segmentsOf(manager, storage, 30, 40, 0, s, 8) == 2, "a range over a wrap is two segments");
        expect(near(s[0].frame.origin.x, 5 + 15 * cw) && near(s[0].frame.origin.y, lineHeight) && near(s[0].frame.size.width, 5 * cw),
               "the first runs to the end of the first wrapped line");
        expect(near(s[1].frame.origin.x, 5) && near(s[1].frame.origin.y, 2 * lineHeight) && near(s[1].frame.size.width, 5 * cw),
               "the second starts the second wrapped line");

        // The caret at a wrap point: the start of the next line, or the end of the line before with upstream affinity.
        segmentsOf(manager, storage, 35, 35, 0, s, 8);
        expect(near(s[0].frame.origin.x, 5) && near(s[0].frame.origin.y, 2 * lineHeight), "downstream, the caret starts the next line");
        segmentsOf(manager, storage, 35, 35, NSTextLayoutManagerSegmentOptionsUpstreamAffinity, s, 8);
        expect(near(s[0].frame.origin.x, 5 + 20 * cw) && near(s[0].frame.origin.y, lineHeight), "upstream, the caret ends the line before");
        segmentsOf(manager, storage, 15, 15, NSTextLayoutManagerSegmentOptionsUpstreamAffinity, s, 8);
        expect(near(s[0].frame.origin.y, lineHeight) && near(s[0].frame.origin.x, 5), "a paragraph start has no line before it in its paragraph");

        // Options.
        segmentsOf(manager, storage, 4, 9, NSTextLayoutManagerSegmentOptionsHeadSegmentExtended, s, 8);
        expect(near(s[0].frame.origin.x, 0) && near(CGRectGetMaxX(s[0].frame), 5 + 9 * cw), "head extension reaches the container's leading edge");
        segmentsOf(manager, storage, 4, 9, NSTextLayoutManagerSegmentOptionsTailSegmentExtended, s, 8);
        expect(near(s[0].frame.origin.x, 5 + 4 * cw) && near(CGRectGetMaxX(s[0].frame), 20.5 * cw + 10), "tail extension reaches the trailing edge");
        segmentsOf(manager, storage, 4, 9, NSTextLayoutManagerSegmentOptionsRangeNotRequired, s, 8);
        expect(!s[0].hasRange, "RangeNotRequired gives no range");
        __block int stopAfterOne = 0;
        [manager enumerateTextSegmentsInRange:testRange(storage, 10, 25) type:0 options:0
                                   usingBlock:^BOOL(NSTextRange *r, CGRect f, CGFloat b, NSTextContainer *c) { stopAfterOne++; return NO; }];
        expect(stopAfterOne == 1, "the block can stop the enumeration");
        [manager enumerateTextSegmentsInRange:testRange(storage, 4, 9) type:0 options:0
                                   usingBlock:^BOOL(NSTextRange *r, CGRect f, CGFloat b, NSTextContainer *c) {
            expect(c == container, "the container is the layout manager's"); return YES; }];

        NSTextContentStorage *three;
        NSTextLayoutManager *threeManager = setup(@"aaa\nbbb\nccc", &three, NULL);
        expect(segmentsOf(threeManager, three, 0, 11, 0, s, 8) == 3, "three paragraphs are three segments");
        expect(segmentsOf(threeManager, three, 0, 11, NSTextLayoutManagerSegmentOptionsMiddleFragmentsExcluded, s, 8) == 2,
               "the middle fragment is left out on request");

        // The end of a text that ends in a newline is on the empty last line; an empty text has one line.
        NSTextContentStorage *newline;
        NSTextLayoutManager *newlineManager = setup(@"ab\n", &newline, NULL);
        segmentsOf(newlineManager, newline, 3, 3, 0, s, 8);
        expect(near(s[0].frame.origin.x, 5) && near(s[0].frame.origin.y, lineHeight), "the caret after a final newline is on the next line");
        NSTextContentStorage *empty;
        NSTextLayoutManager *emptyManager = setup(@"", &empty, NULL);
        expect(segmentsOf(emptyManager, empty, 0, 0, 0, s, 8) == 1 && near(s[0].frame.origin.y, 0), "the caret of an empty text is on the first line");
        segmentsOf(manager, storage, 44, 44, 0, s, 8);
        expect(near(s[0].frame.origin.y, 2 * lineHeight) && near(s[0].frame.origin.x, 5 + 9 * cw), "the caret at the end of the text is after its last character");
    }
    return failures ? 1 : 0;
}
