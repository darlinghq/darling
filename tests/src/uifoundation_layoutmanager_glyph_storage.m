// Copyright (C) 2026 Lubos Dolezel
//
// NSLayoutManager answers the members of the public NSGlyphStorage protocol: it answers -attributedString with its text
// storage and -layoutOptions from showsControlCharacters / showsInvisibleCharacters (NSShowControlGlyphs
// 1 << 0, NSShowInvisibleGlyphs 1 << 1), and NSGlyphGenerator can generate glyphs into it.
// Pins: the layout manager has no glyph cache, so -insertGlyphs:length:forStartingGlyphAtIndex:characterIndex: and
// -setIntAttribute:value:forGlyphAtIndex: are accepted and change nothing (in-range calls; a known gap, macOS inserts the
// glyphs), and -layoutOptions never has NSWantsBidiLevels (the QUIRK documented in NSLayoutManager.m).
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { kShowControlGlyphs = 1 << 0, kShowInvisibleGlyphs = 1 << 1 };

// A glyph storage that records what NSGlyphGenerator hands it, over the text of another storage.
@interface RecordingGlyphStorage : NSObject <NSGlyphStorage> {
@public
    NSAttributedString *text;
    NSMutableArray *calls; // each: @[glyphIndex, characterIndex, length]
    NSMutableData *glyphs;
}
@end

@implementation RecordingGlyphStorage
- (instancetype) initWithText: (NSAttributedString *) t {
    if ((self = [super init])) {
        text = [t retain];
        calls = [NSMutableArray new];
        glyphs = [NSMutableData new];
    }
    return self;
}
- (void) dealloc {
    [text release]; [calls release]; [glyphs release];
    [super dealloc];
}
- (NSAttributedString *) attributedString { return text; }
- (NSUInteger) layoutOptions { return 0; }
- (void) insertGlyphs: (const NSGlyph *) g length: (NSUInteger) length
        forStartingGlyphAtIndex: (NSUInteger) glyphIndex characterIndex: (NSUInteger) characterIndex {
    [calls addObject: @[@(glyphIndex), @(characterIndex), @(length)]];
    [glyphs appendBytes: g length: length * sizeof(NSGlyph)];
}
- (void) setIntAttribute: (NSInteger) intAttribute value: (NSInteger) value forGlyphAtIndex: (NSUInteger) glyphIndex {}
@end

static NSLayoutManager *makeManager(NSTextStorage *storage, NSTextContainer **containerOut) {
    NSLayoutManager *lm = [[NSLayoutManager alloc] init];
    NSTextContainer *tc = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(300, 400)];
    [lm addTextContainer: tc];
    [storage addLayoutManager: lm];
    *containerOut = tc;
    return lm;
}

int main(void) {
    @autoreleasepool {
        NSFont *plain = [NSFont fontWithName: @"Helvetica" size: 14];
        NSFont *big = [NSFont fontWithName: @"Helvetica" size: 28];
        NSMutableAttributedString *str = [[[NSMutableAttributedString alloc] initWithString: @"Hello glyph storage, "
            attributes: @{NSFontAttributeName: plain}] autorelease];
        [str appendAttributedString: [[[NSAttributedString alloc] initWithString: @"second font run"
            attributes: @{NSFontAttributeName: big}] autorelease]];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithAttributedString: str];
        NSTextContainer *tc = nil;
        NSLayoutManager *lm = makeManager(storage, &tc);
        NSUInteger length = [str length];

        // The four documented members. At run time the class does not claim the protocol (observed on macOS 26.7.3 and
        // Mac OS X 10.14.4, although the public header lists it on a category).
        Protocol *proto = @protocol(NSGlyphStorage);
        CHECK(![NSLayoutManager conformsToProtocol: proto], "class does not report conformance to NSGlyphStorage");
        CHECK(![lm conformsToProtocol: proto], "instance does not report conformance to NSGlyphStorage");
        CHECK([lm respondsToSelector: @selector(attributedString)], "attributedString");
        CHECK([lm respondsToSelector: @selector(layoutOptions)], "layoutOptions");
        CHECK([lm respondsToSelector: @selector(insertGlyphs:length:forStartingGlyphAtIndex:characterIndex:)], "insertGlyphs");
        CHECK([lm respondsToSelector: @selector(setIntAttribute:value:forGlyphAtIndex:)], "setIntAttribute");

        // attributedString is the text storage itself, and follows it.
        id<NSGlyphStorage> asStorage = (id<NSGlyphStorage>)lm;
        CHECK([asStorage attributedString] == storage, "attributedString is the text storage object");
        NSLayoutManager *bare = [[NSLayoutManager alloc] init];
        CHECK([(id<NSGlyphStorage>)bare attributedString] == nil, "no text storage: attributedString is nil");
        [bare release];
        NSTextStorage *other = [[NSTextStorage alloc] initWithString: @"other"];
        [lm replaceTextStorage: other];
        CHECK([asStorage attributedString] == other, "attributedString follows replaceTextStorage:");
        [lm replaceTextStorage: storage];
        CHECK([asStorage attributedString] == storage, "attributedString after switching back");
        [other release];

        // layoutOptions: both display options default to NO.
        CHECK(![lm showsControlCharacters] && ![lm showsInvisibleCharacters], "display options default to NO");
        CHECK([asStorage layoutOptions] == 0, "default layoutOptions %lu", (unsigned long)[asStorage layoutOptions]);
        [lm setShowsControlCharacters: YES];
        CHECK([asStorage layoutOptions] == kShowControlGlyphs, "control only: %lu", (unsigned long)[asStorage layoutOptions]);
        [lm setShowsInvisibleCharacters: YES];
        CHECK([asStorage layoutOptions] == (kShowControlGlyphs | kShowInvisibleGlyphs), "both: %lu", (unsigned long)[asStorage layoutOptions]);
        [lm setShowsControlCharacters: NO];
        CHECK([asStorage layoutOptions] == kShowInvisibleGlyphs, "invisible only: %lu", (unsigned long)[asStorage layoutOptions]);
        [lm setShowsInvisibleCharacters: NO];
        CHECK([asStorage layoutOptions] == 0, "back to 0: %lu", (unsigned long)[asStorage layoutOptions]);

        // NSGlyphGenerator with the layout manager as the glyph storage: the generator reads the text through
        // -attributedString and advances both indexes by the number of characters it consumed.
        NSGlyphGenerator *generator = [NSGlyphGenerator sharedGlyphGenerator];
        (void)[lm glyphRangeForTextContainer: tc];
        NSUInteger glyphsBefore = [lm numberOfGlyphs];
        NSUInteger gi = 0, ci = 0;
        [generator generateGlyphsForGlyphStorage: asStorage desiredNumberOfCharacters: 10 glyphIndex: &gi characterIndex: &ci];
        CHECK(gi == 10 && ci == 10, "10 characters from 0: glyph %lu char %lu", (unsigned long)gi, (unsigned long)ci);
        gi = 3; ci = 3;
        [generator generateGlyphsForGlyphStorage: asStorage desiredNumberOfCharacters: 5 glyphIndex: &gi characterIndex: &ci];
        CHECK(gi == 8 && ci == 8, "5 characters from 3: glyph %lu char %lu", (unsigned long)gi, (unsigned long)ci);
        gi = 0; ci = 0;
        [generator generateGlyphsForGlyphStorage: asStorage desiredNumberOfCharacters: length + 50 glyphIndex: &gi characterIndex: &ci];
        CHECK(gi == length && ci == length, "more than the text: glyph %lu char %lu of %lu", (unsigned long)gi, (unsigned long)ci, (unsigned long)length);
        gi = length; ci = length;
        [generator generateGlyphsForGlyphStorage: asStorage desiredNumberOfCharacters: 4 glyphIndex: &gi characterIndex: &ci];
        CHECK(gi == length && ci == length, "start at the end generates nothing: glyph %lu char %lu", (unsigned long)gi, (unsigned long)ci);
        // QUIRK pin: the generated glyphs are dropped (no glyph cache), so the manager's own glyphs are unchanged.
        CHECK([lm numberOfGlyphs] == glyphsBefore && glyphsBefore == length, "numberOfGlyphs %lu, was %lu, text %lu",
              (unsigned long)[lm numberOfGlyphs], (unsigned long)glyphsBefore, (unsigned long)length);

        // The same generation into a recording storage over the same text: the glyphs the generator produces
        // for the first font run are the glyphs the layout manager reports, chunks follow the font runs and the
        // character index of each chunk is where the chunk starts.
        RecordingGlyphStorage *rec = [[RecordingGlyphStorage alloc] initWithText: storage];
        gi = 0; ci = 0;
        [generator generateGlyphsForGlyphStorage: rec desiredNumberOfCharacters: length glyphIndex: &gi characterIndex: &ci];
        CHECK(gi == length && ci == length, "recording storage: glyph %lu char %lu", (unsigned long)gi, (unsigned long)ci);
        CHECK([rec->glyphs length] == length * sizeof(NSGlyph), "recorded %lu glyphs", (unsigned long)([rec->glyphs length] / sizeof(NSGlyph)));
        NSUInteger firstRun = [@"Hello glyph storage, " length];
        NSUInteger expectCi = 0;
        for (NSArray *c in rec->calls) {
            NSUInteger g = [c[0] unsignedIntegerValue], cc = [c[1] unsignedIntegerValue], n = [c[2] unsignedIntegerValue];
            CHECK(g == cc && cc == expectCi, "chunk at glyph %lu char %lu, expected %lu", (unsigned long)g, (unsigned long)cc, (unsigned long)expectCi);
            CHECK(cc >= firstRun || cc + n <= firstRun, "chunk %lu+%lu crosses the font run boundary", (unsigned long)cc, (unsigned long)n);
            expectCi += n;
        }
        NSGlyph expected[64];
        NSUInteger got = [lm getGlyphs: expected range: NSMakeRange(0, firstRun)];
        CHECK(got == firstRun, "getGlyphs returned %lu", (unsigned long)got);
        CHECK(memcmp([rec->glyphs bytes], expected, firstRun * sizeof(NSGlyph)) == 0, "first run glyphs equal the layout manager's");
        [rec release];

        // QUIRK pin: insertGlyphs and setIntAttribute are accepted and change nothing.
        NSGlyph before[64], after[64];
        (void)[lm getGlyphs: before range: NSMakeRange(0, firstRun)];
        NSRange glyphRangeBefore = [lm glyphRangeForTextContainer: tc];
        NSRect frameBefore = [lm lineFragmentRectForGlyphAtIndex: 2 effectiveRange: NULL];
        NSGlyph bogus[3] = { 7, 8, 9 };
        [asStorage insertGlyphs: bogus length: 3 forStartingGlyphAtIndex: 1 characterIndex: 1];
        [asStorage insertGlyphs: bogus length: 3 forStartingGlyphAtIndex: length - 3 characterIndex: length - 3];
        [asStorage setIntAttribute: 0 value: 1 forGlyphAtIndex: 0];
        [asStorage setIntAttribute: -3 value: 5 forGlyphAtIndex: length - 1];
        (void)[lm getGlyphs: after range: NSMakeRange(0, firstRun)];
        CHECK(memcmp(before, after, firstRun * sizeof(NSGlyph)) == 0, "glyphs unchanged by the no-op members");
        CHECK([lm numberOfGlyphs] == length, "numberOfGlyphs unchanged: %lu", (unsigned long)[lm numberOfGlyphs]);
        CHECK(NSEqualRanges([lm glyphRangeForTextContainer: tc], glyphRangeBefore), "container glyph range unchanged");
        CHECK(NSEqualRects([lm lineFragmentRectForGlyphAtIndex: 2 effectiveRange: NULL], frameBefore), "layout unchanged");

        [tc release];
        [lm release];
        [storage release];
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
