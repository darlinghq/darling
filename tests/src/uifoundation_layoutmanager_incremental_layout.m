// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// NSLayoutManager lays text out as far as a query needs and keeps that layout through an edit. Public documentation of
// NSLayoutManager: layout is done when needed (-ensureLayoutForCharacterRange:, the geometry queries,
// -glyphRangeForBoundingRect:inTextContainer:), -firstUnlaidGlyphIndex says how far it has gone, and the layout after an
// edit is the layout of the edited text. So:
//  - a query about the first screen of a long text does not lay out the text (firstUnlaidGlyphIndex stays far from the end),
//    and a query about a line far down lays out the lines down to it;
//  - with allowsNonContiguousLayout the used rect of the container estimates the lines not laid out, and is exact otherwise;
//  - after an edit the line fragments are those of a layout manager that laid the edited text out from scratch, for every
//    kind of edit (a character, a line break added and removed, a paragraph that wraps further, attributes that change the
//    line height, the end and the start of the text, an edit across paragraphs, text emptied and filled);
//  - an edit that only touches paragraphs leaves the layout laid out where it was (firstUnlaidGlyphIndex does not move
//    back to the paragraph), which is what lets typing in a large text cost the paragraph and not the text; with
//    right-to-left text too, whose direction levels move with the text.
// Expected values are what a from-scratch layout of the same text gives, so no number here depends on a font.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
    else printf("PASS %s\n", what);
}

// Variants of the document: lines with a tab and a bold word at their start (several line fragments per line), a container of
// limited height, and lines with right-to-left text.
static BOOL gMixed;
static CGFloat gHeight = 1e7;
static BOOL gRightToLeft;
// Lines whose second word is split over two fonts, so that a wrap inside it takes back a line fragment already set.
static BOOL gRollback;

static NSString *lineText(int n)
{
    if (gRollback)
        return @"aaaa bbbbCCCC dddd\n";
    if (gMixed)
        return [NSString stringWithFormat: @"bold%d:\t%@ the quick brown fox%@\n", n, gRightToLeft && n % 5 == 0 ? @"\u05D0\u05D1\u05D2 \u05D3\u05D4" : @"", n % 3 ? @" jumps over the lazy dog and then" : @""];
    // Lines of varying length, so that some wrap in a narrow container.
    NSMutableString *line = [NSMutableString stringWithFormat: @"line %d:", n];
    for (int i = 0; i < n % 7; i++)
        [line appendString: @" the quick brown fox"];
    [line appendString: @"\n"];
    return line;
}

static NSString *documentText(int lines)
{
    NSMutableString *text = [NSMutableString string];
    for (int i = 0; i < lines; i++)
        [text appendString: lineText(i)];
    return text;
}

static NSDictionary *plainAttributes(void)
{
    return @{ NSFontAttributeName : [NSFont fontWithName: @"Helvetica" size: 12] };
}

@interface Layout : NSObject {
@public
    NSTextStorage *storage;
    NSLayoutManager *manager;
    NSTextContainer *container;
}
- (instancetype) initWithText: (NSString *) text width: (CGFloat) width;
@end

@implementation Layout
- (instancetype) initWithText: (NSString *) text width: (CGFloat) width
{
    self = [super init];
    storage = [[NSTextStorage alloc] initWithString: text attributes: plainAttributes()];
    if (gRollback) {
        NSFont *bold = [NSFont fontWithName: @"Helvetica-Bold" size: 12];
        NSString *string = [storage string];
        // The text of an edited copy is not a multiple of the line length: it gets no attributes, setAttributedString: does.
        for (NSUInteger index = 0; index + 13 <= [string length]; index += 19)
            [storage addAttribute: NSFontAttributeName value: bold range: NSMakeRange(index + 9, 4)];
    }
    if (gMixed) {
        NSFont *bold = [NSFont fontWithName: @"Helvetica-Bold" size: 12];
        NSString *string = [storage string];
        NSUInteger index = 0;
        while (index < [string length]) {
            NSRange paragraph = [string paragraphRangeForRange: NSMakeRange(index, 0)];
            [storage addAttribute: NSFontAttributeName value: bold range: NSMakeRange(paragraph.location, MIN((NSUInteger) 4, paragraph.length))];
            index = NSMaxRange(paragraph);
        }
    }
    manager = [[NSLayoutManager alloc] init];
    container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(width, gHeight)];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    return self;
}
- (void) dealloc
{
    [storage release];
    [manager release];
    [container release];
    [super dealloc];
}
@end

// Every line fragment of the fully laid out text, and the extra line fragment, as text.
static NSString *snapshot(NSLayoutManager *manager, NSTextContainer *container)
{
    [manager ensureLayoutForTextContainer: container];
    NSMutableString *result = [NSMutableString string];
    NSUInteger length = [[manager textStorage] length];
    [manager enumerateLineFragmentsForGlyphRange: NSMakeRange(0, length)
                                      usingBlock: ^(NSRect rect, NSRect used, NSTextContainer *c, NSRange range, BOOL *stop) {
        [result appendFormat: @"%lu+%lu %@ %@ %g\n", (unsigned long) range.location, (unsigned long) range.length,
                              NSStringFromRect(rect), NSStringFromRect(used),
                              [manager locationForGlyphAtIndex: range.location].x];
    }];
    // The levels of the direction of every glyph, which drawing orders them by.
    NSUInteger glyphs = [manager numberOfGlyphs];
    unsigned char *levels = calloc(glyphs + 1, 1);
    [manager getGlyphsInRange: NSMakeRange(0, glyphs) glyphs: NULL properties: NULL characterIndexes: NULL bidiLevels: levels];
    for (NSUInteger i = 0; i < glyphs; i++) {
        if (levels[i] != 0)
            [result appendFormat: @"level %u at %lu\n", levels[i], (unsigned long) i];
    }
    free(levels);
    [result appendFormat: @"extra %@ %@\n", NSStringFromRect([manager extraLineFragmentRect]),
                          NSStringFromRect([manager extraLineFragmentUsedRect])];
    return result;
}

// The first line that differs, to say where a layout went wrong.
static NSString *firstDifference(NSString *a, NSString *b)
{
    NSArray *left = [a componentsSeparatedByString: @"\n"], *right = [b componentsSeparatedByString: @"\n"];
    for (NSUInteger i = 0; i < MAX([left count], [right count]); i++) {
        NSString *l = i < [left count] ? left[i] : @"(none)", *r = i < [right count] ? right[i] : @"(none)";
        if (![l isEqualToString: r])
            return [NSString stringWithFormat: @"line %lu: edited %@ / from scratch %@", (unsigned long) i, l, r];
    }
    return @"";
}

typedef void (^Edit)(NSTextStorage *storage);

// Lays the text out, edits it, and compares with a layout manager that lays the edited text out from scratch. Reports
// whether the layout survived the edit (nothing before the end of the text needed laying out again).
static BOOL editMatchesScratch(const char *name, int lines, CGFloat width, BOOL fullyLaidFirst, Edit edit, BOOL expectKept)
{
    Layout *layout = [[Layout alloc] initWithText: documentText(lines) width: width];
    if (fullyLaidFirst)
        [layout->manager ensureLayoutForTextContainer: layout->container];
    else
        [layout->manager glyphRangeForBoundingRect: NSMakeRect(0, 0, width, 100) inTextContainer: layout->container];

    edit(layout->storage);
    NSUInteger length = [layout->storage length];
    NSUInteger unlaid = [layout->manager firstUnlaidGlyphIndex];
    NSString *edited = snapshot(layout->manager, layout->container);

    Layout *scratch = [[Layout alloc] initWithText: [layout->storage string] width: width];
    [scratch->storage setAttributedString: layout->storage];
    NSString *expected = snapshot(scratch->manager, scratch->container);

    BOOL same = [edited isEqualToString: expected];
    char message[200];
    snprintf(message, sizeof message, "after %s the layout is the layout of the edited text", name);
    expect(same, message);
    if (!same)
        fprintf(stderr, "    %s\n", [firstDifference(edited, expected) UTF8String]);
    if (expectKept) {
        snprintf(message, sizeof message, "after %s the layout was kept, not laid out again from the paragraphs", name);
        expect(unlaid == length, message);
        if (unlaid != length)
            fprintf(stderr, "    laid out up to %lu of %lu\n", (unsigned long) unlaid, (unsigned long) length);
    }
    [layout release];
    [scratch release];
    return same;
}

static NSUInteger offsetOfLine(NSString *text, int line)
{
    NSUInteger index = 0;
    for (int i = 0; i < line; i++)
        index = NSMaxRange([text paragraphRangeForRange: NSMakeRange(index, 0)]);
    return index;
}

@interface Completion : NSObject <NSLayoutManagerDelegate> {
@public
    int calls;
    BOOL lastAtEnd;
}
@end
@implementation Completion
- (void) layoutManager: (NSLayoutManager *) manager didCompleteLayoutForTextContainer: (NSTextContainer *) container atEnd: (BOOL) atEnd
{
    calls++;
    lastAtEnd = atEnd;
}
@end

// A delegate that colours the paragraph that was edited when the layout is complete again, as an editor colours the line
// it has just changed from this callback.
@interface Colorer : NSObject <NSLayoutManagerDelegate> {
@public
    NSRange paragraph;
    int calls;
}
@end
@implementation Colorer
- (void) layoutManager: (NSLayoutManager *) manager didCompleteLayoutForTextContainer: (NSTextContainer *) container atEnd: (BOOL) atEnd
{
    calls++;
    if (paragraph.length > 0)
        [manager addTemporaryAttribute: NSForegroundColorAttributeName value: [NSColor redColor] forCharacterRange: paragraph];
}
@end

int main(void)
{
    @autoreleasepool {
        // Lazy layout of a long text.
        {
            int lines = 6000;
            Layout *layout = [[Layout alloc] initWithText: documentText(lines) width: 300];
            NSUInteger length = [layout->storage length];
            expect([layout->manager firstUnlaidGlyphIndex] == 0, "nothing is laid out before the first query");
            NSRange visible = [layout->manager glyphRangeForBoundingRect: NSMakeRect(0, 0, 300, 400) inTextContainer: layout->container];
            expect(visible.location == 0 && visible.length > 100, "the glyphs of the first screen are found");
            NSUInteger laid = [layout->manager firstUnlaidGlyphIndex];
            expect(laid >= NSMaxRange(visible) && laid < length / 10, "only the lines down to the first screen were laid out");
            expect([layout->manager firstUnlaidCharacterIndex] == laid, "firstUnlaidCharacterIndex agrees");

            // A line far down: the lines above it are laid out, the ones below are not.
            NSUInteger far = offsetOfLine([layout->storage string], lines / 2);
            NSRect rect = [layout->manager lineFragmentRectForGlyphAtIndex: far effectiveRange: NULL];
            expect(rect.origin.y > 1000 && NSMaxY(rect) < 1e6, "a line far down has its place");
            laid = [layout->manager firstUnlaidGlyphIndex];
            expect(laid > far && laid < length * 6 / 10, "layout reached the line asked for and stopped near it");
            NSPoint point = NSMakePoint(10, rect.origin.y + 2);
            NSUInteger hit = [layout->manager glyphIndexForPoint: point inTextContainer: layout->container];
            expect(hit >= far && hit < NSMaxRange([[layout->storage string] paragraphRangeForRange: NSMakeRange(far, 0)]),
                   "the glyph under a point on that line is on that line");

            // Used rect: estimated while the layout is partial and non contiguous layout is allowed, exact otherwise.
            Layout *estimating = [[Layout alloc] initWithText: documentText(lines) width: 300];
            [estimating->manager setAllowsNonContiguousLayout: YES];
            NSRect estimate = [estimating->manager usedRectForTextContainer: estimating->container];
            expect([estimating->manager firstUnlaidGlyphIndex] < length / 2, "the used rect estimate did not lay the text out");
            NSRect exact = [layout->manager usedRectForTextContainer: layout->container];
            expect([layout->manager firstUnlaidGlyphIndex] == length, "the used rect of a contiguous layout lays the text out");
            expect(estimate.size.height > exact.size.height * 0.5 && estimate.size.height < exact.size.height * 2,
                   "the estimate of the height is about the height");
            [estimating->manager ensureLayoutForTextContainer: estimating->container];
            NSRect after = [estimating->manager usedRectForTextContainer: estimating->container];
            expect(NSEqualRects(after, exact), "once laid out the used rect is exact in both");
            [estimating release];

            // The delegate hears of the end of the layout once it is there.
            Completion *completion = [[Completion alloc] init];
            Layout *delegated = [[Layout alloc] initWithText: documentText(500) width: 300];
            [delegated->manager setDelegate: completion];
            [delegated->manager glyphRangeForBoundingRect: NSMakeRect(0, 0, 300, 100) inTextContainer: delegated->container];
            expect(completion->calls == 0, "the delegate hears nothing while only the start is laid out");
            [delegated->manager ensureLayoutForTextContainer: delegated->container];
            expect(completion->calls == 1 && completion->lastAtEnd, "the delegate hears of the end of the layout");
            [delegated release];
            [completion release];
            [layout release];
        }

        // Edits, laid out first fully ...
        int lines = 400;
        NSString *text = documentText(lines);
        NSUInteger mid = offsetOfLine(text, 150);
        NSUInteger startOfLast = offsetOfLine(text, lines - 1);
        NSUInteger length = [text length];
        for (int pass = 0; pass < 2; pass++) {
            BOOL full = pass == 0;
            printf("-- layout %s before the edit\n", full ? "complete" : "partial");
            BOOL keep = full;
            editMatchesScratch("a character typed in a line", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(mid + 3, 0) withString: @"x"];
            }, keep);
            editMatchesScratch("a character typed that wraps the line further", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(mid + 3, 0) withString: @" the quick brown fox jumps over the lazy dog and then some more"];
            }, keep);
            editMatchesScratch("a line break typed", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(mid + 5, 0) withString: @"\n"];
            }, keep);
            editMatchesScratch("a line break deleted", lines, 300, full, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange(mid - 1, 1)];
            }, keep);
            editMatchesScratch("three lines replaced by five", lines, 300, full, ^(NSTextStorage *s) {
                NSRange old = NSMakeRange(mid, offsetOfLine([s string], 153) - mid);
                [s replaceCharactersInRange: old withString: @"a\nb\nc\nd\ne\n"];
            }, keep);
            editMatchesScratch("a line replaced by nothing", lines, 300, full, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange(mid, offsetOfLine([s string], 151) - mid)];
            }, keep);
            editMatchesScratch("a font that makes the lines taller", lines, 300, full, ^(NSTextStorage *s) {
                NSRange range = NSMakeRange(mid, offsetOfLine([s string], 154) - mid);
                [s addAttribute: NSFontAttributeName value: [NSFont fontWithName: @"Helvetica" size: 30] range: range];
            }, keep);
            editMatchesScratch("a font that makes the lines smaller again", lines, 300, full, ^(NSTextStorage *s) {
                NSRange range = NSMakeRange(mid, offsetOfLine([s string], 152) - mid);
                [s addAttribute: NSFontAttributeName value: [NSFont fontWithName: @"Helvetica" size: 8] range: range];
            }, keep);
            editMatchesScratch("an edit at the start of the text", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(0, 0) withString: @"first\n"];
            }, keep);
            editMatchesScratch("an edit in the second to last line", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(offsetOfLine([s string], lines - 2) + 2, 0) withString: @"yy"];
            }, keep);
            // At the end of the text the lines after the edit are none: the layout is laid out again when it is asked for.
            editMatchesScratch("an edit in the last line", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(startOfLast + 2, 0) withString: @"zz"];
            }, NO);
            editMatchesScratch("text appended after the last line break", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange([s length], 0) withString: @"tail"];
            }, NO);
            editMatchesScratch("a line break appended", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange([s length], 0) withString: @"\n"];
            }, NO);
            editMatchesScratch("the last line break deleted", lines, 300, full, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange([s length] - 1, 1)];
            }, NO);
            editMatchesScratch("a large edit, laid out when asked for", lines, 300, full, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(mid, offsetOfLine([s string], 350) - mid) withString: documentText(250)];
            }, NO);
            editMatchesScratch("two edits in one editing block", lines, 300, full, ^(NSTextStorage *s) {
                [s beginEditing];
                [s replaceCharactersInRange: NSMakeRange(mid + 2, 0) withString: @"\n\n"];
                [s replaceCharactersInRange: NSMakeRange(mid + 100, 0) withString: @"q"];
                [s endEditing];
            }, keep);
            editMatchesScratch("all the text emptied and filled again", lines, 300, full, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange(0, [s length])];
                [s replaceCharactersInRange: NSMakeRange(0, 0) withString: @"new text\nin two lines"];
            }, NO);
            editMatchesScratch("all the text emptied", lines, 300, full, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange(0, [s length])];
            }, NO);
            (void) length;
        }

        // Lines of several fragments (a bold start, a tab), narrow and wide, with and without right-to-left text, and a
        // container that cannot hold the whole text.
        for (int variant = 0; variant < 4; variant++) {
            gMixed = YES;
            gRightToLeft = variant == 1;
            gHeight = variant == 2 ? 600 : 1e7;
            CGFloat width = variant == 3 ? 140 : 300;
            printf("-- variant %d: several fragments per line%s%s width %g\n", variant, gRightToLeft ? ", right to left text" : "",
                   gHeight < 1e6 ? ", limited container height" : "", width);
            BOOL kept = variant != 2;
            NSString *mixedText = documentText(300);
            NSUInteger at = offsetOfLine(mixedText, 100);
            NSUInteger tab = at + [@"bold100:" length];
            editMatchesScratch("the last character deleted", 300, width, YES, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange([s length] - 2, 1)];
            }, NO);
            editMatchesScratch("the text ended after a deletion at the end", 300, width, YES, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange([s length] - 1, 1)];
                [s deleteCharactersInRange: NSMakeRange([s length] - 1, 1)];
            }, NO);
            editMatchesScratch("a line break typed after a tab", 300, width, YES, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(tab + 1, 0) withString: @"\n"];
            }, kept);
            editMatchesScratch("a line break typed between two fragments", 300, width, YES, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(at + 4, 0) withString: @"\n"];
            }, kept);
            editMatchesScratch("a line break typed in the middle of a line", 300, width, YES, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(tab + 12, 0) withString: @"\n"];
            }, kept);
            editMatchesScratch("a word typed that wraps across the fragments", 300, width, YES, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(at + 2, 0) withString: @"wordwithoutspaces"];
            }, kept);
            editMatchesScratch("a character deleted in a paragraph with several fragments", 300, width, YES, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange(at + 1, 1)];
            }, kept);
            editMatchesScratch("several lines deleted", 300, width, YES, ^(NSTextStorage *s) {
                [s deleteCharactersInRange: NSMakeRange(at, offsetOfLine([s string], 104) - at)];
            }, kept);
            editMatchesScratch("a line break typed at the top of a limited container", 300, width, YES, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(0, 0) withString: @"top\ntop\ntop\n"];
            }, NO);
            editMatchesScratch("editing that changes nothing", 300, width, YES, ^(NSTextStorage *s) {
                [s beginEditing];
                [s endEditing];
            }, variant != 2);
        }
        gMixed = NO;
        gRightToLeft = NO;
        gHeight = 1e7;

        // A word split over two fonts that is wrapped inside: the fragments of the line set so far are taken back, while
        // lines after the paragraph are in the layout. Widths from narrow to wide put the wrap at every place of the line.
        gRollback = YES;
        for (int w = 20; w <= 140; w += 8) {
            char name[100];
            snprintf(name, sizeof name, "a character typed before a wrapped split word (width %d)", w);
            editMatchesScratch(name, 300, w, YES, ^(NSTextStorage *s) {
                [s replaceCharactersInRange: NSMakeRange(19 * 100, 0) withString: @"x"];
            }, YES);
        }
        gRollback = NO;

        // A typesetter of the system's kind lays out in parts too, an application's own typesetter lays out the whole text.
        {
            Layout *layout = [[Layout alloc] initWithText: documentText(3000) width: 300];
            [layout->manager setTypesetter: [NSATSTypesetter sharedSystemTypesetter]];
            [layout->manager glyphRangeForBoundingRect: NSMakeRect(0, 0, 300, 200) inTextContainer: layout->container];
            expect([layout->manager firstUnlaidGlyphIndex] < [layout->storage length] / 4, "a system typesetter set on the layout manager lays out in parts");
            [layout release];
        }

        // The line fragment of a glyph after the edit moves by the lines the edit added.
        {
            Layout *layout = [[Layout alloc] initWithText: documentText(400) width: 300];
            [layout->manager ensureLayoutForTextContainer: layout->container];
            NSUInteger later = offsetOfLine([layout->storage string], 300);
            CGFloat before = [layout->manager lineFragmentRectForGlyphAtIndex: later effectiveRange: NULL].origin.y;
            CGFloat height = [layout->manager lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL].size.height;
            NSUInteger at = offsetOfLine([layout->storage string], 20);
            [layout->storage replaceCharactersInRange: NSMakeRange(at, 0) withString: @"added\n"];
            CGFloat after = [layout->manager lineFragmentRectForGlyphAtIndex: later + 6 effectiveRange: NULL].origin.y;
            expect(fabs(after - before - height) < 0.01, "a line break moves the lines below it down by a line height");
            [layout release];
        }

        // The delegate hears of the completed layout after the edit has moved the temporary attributes.
        {
            Layout *layout = [[Layout alloc] initWithText: documentText(300) width: 300];
            [layout->manager ensureLayoutForTextContainer: layout->container];
            Colorer *colorer = [[Colorer alloc] init];
            [layout->manager setDelegate: colorer];
            NSUInteger at = offsetOfLine([layout->storage string], 100);
            NSUInteger end = NSMaxRange([[layout->storage string] paragraphRangeForRange: NSMakeRange(at, 0)]);
            colorer->paragraph = NSMakeRange(at, end + 1 - at);
            [layout->storage replaceCharactersInRange: NSMakeRange(at + 3, 0) withString: @"x"];
            expect(colorer->calls == 1, "the delegate hears of the layout once after an edit that leaves it complete");
            expect([[layout->manager temporaryAttribute: NSForegroundColorAttributeName atCharacterIndex: at + 3 effectiveRange: NULL] isEqual: [NSColor redColor]],
                   "what the delegate colours is coloured, the typed character too");
            expect([[layout->manager temporaryAttribute: NSForegroundColorAttributeName atCharacterIndex: end effectiveRange: NULL] isEqual: [NSColor redColor]],
                   "up to the end of the paragraph it was given");
            expect([layout->manager temporaryAttribute: NSForegroundColorAttributeName atCharacterIndex: end + 2 effectiveRange: NULL] == nil,
                   "and no further");
            [layout->manager setDelegate: nil];
            [colorer release];
            [layout release];
        }

        // Temporary attributes colour text without touching the layout.
        {
            Layout *layout = [[Layout alloc] initWithText: documentText(300) width: 300];
            [layout->manager ensureLayoutForTextContainer: layout->container];
            NSString *before = snapshot(layout->manager, layout->container);
            [layout->manager addTemporaryAttribute: NSForegroundColorAttributeName value: [NSColor redColor]
                                 forCharacterRange: NSMakeRange(100, 500)];
            expect([layout->manager firstUnlaidGlyphIndex] == [layout->storage length], "temporary attributes keep the layout");
            expect([snapshot(layout->manager, layout->container) isEqualToString: before], "temporary attributes change no line");

            // Removing the spelling state of the whole text, which a text view does whenever its selection changes while
            // spelling is not checked, removes it where it is and costs nothing where it is not.
            NSString *spelling = NSSpellingStateAttributeName;
            NSUInteger length = [layout->storage length];
            for (NSUInteger i = 0; i + 4 < length; i += 8)
                [layout->manager addTemporaryAttribute: NSBackgroundColorAttributeName value: [NSColor yellowColor] forCharacterRange: NSMakeRange(i, 4)];
            [layout->manager removeTemporaryAttribute: spelling forCharacterRange: NSMakeRange(0, length)];
            expect([layout->manager temporaryAttribute: NSBackgroundColorAttributeName atCharacterIndex: 8 effectiveRange: NULL] != nil,
                   "removing the spelling state keeps the other temporary attributes");
            [layout->manager addTemporaryAttribute: spelling value: @2 forCharacterRange: NSMakeRange(10, 5)];
            expect([[layout->manager temporaryAttribute: spelling atCharacterIndex: 12 effectiveRange: NULL] isEqual: @2], "the spelling state is set");
            [layout->manager removeTemporaryAttribute: spelling forCharacterRange: NSMakeRange(0, length)];
            expect([layout->manager temporaryAttribute: spelling atCharacterIndex: 12 effectiveRange: NULL] == nil, "and removed with the whole text");
            [layout release];
        }
    }
    printf("%s\n", failures == 0 ? "ALL PASSED" : "FAILED");
    return failures ? 1 : 0;
}
