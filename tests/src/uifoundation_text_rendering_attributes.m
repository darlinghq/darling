// Rendering attributes (public TextKit 2 API, macOS 12) colour text when a layout manager draws it, without touching the
// text or its layout: setRenderingAttributes:forTextRange:, addRenderingAttribute:value:forTextRange:,
// removeRenderingAttribute:forTextRange:, enumerateRenderingAttributesFromLocation:reverse:usingBlock:, the validator
// block and invalidateRenderingAttributesForTextRange:. A source editor colours its syntax with them. Before this test none
// of it existed.
#import "uifoundation_textkit2.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}
static BOOL near(double a, double b) { return fabs(a - b) < 0.05; }

static CGFloat cw, lineHeight;

@interface Highlighter : NSObject {
@public
    NSTextLayoutManager *manager;
    NSTextContentStorage *storage;
    NSColor *color;
}
@end
@implementation Highlighter
// An observer of the text storage's edit notification that was registered before the layout manager's own.
- (void)processed:(NSNotification *)note
{
    NSTextStorage *textStorage = [note object];
    NSRange editedRange = [textStorage editedRange];
    if ([textStorage editedMask] & NSTextStorageEditedCharacters)
        [manager addRenderingAttribute:NSForegroundColorAttributeName value:color forTextRange:testRange(storage, editedRange.location, NSMaxRange(editedRange))];
}
@end

static NSTextLayoutManager *setup(NSString *string, NSTextContentStorage **storageOut)
{
    NSTextContentStorage *storage = [[[NSTextContentStorage alloc] init] autorelease];
    [storage setAttributedString:[[[NSAttributedString alloc] initWithString:string
            attributes:@{ NSFontAttributeName: [NSFont userFixedPitchFontOfSize:14] }] autorelease]];
    NSTextLayoutManager *manager = [[[NSTextLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithSize:NSMakeSize(40 * cw + 10, 1e6)] autorelease];
    [container setLineFragmentPadding:5];
    [storage addTextLayoutManager:manager];
    [manager setTextContainer:container];
    *storageOut = storage;
    return manager;
}

// Runs as "from-to:key" strings, from a location.
static NSArray *runsFrom(NSTextLayoutManager *manager, NSTextContentStorage *storage, id<NSTextLocation> from, BOOL reverse)
{
    NSMutableArray *runs = [NSMutableArray array];
    [manager enumerateRenderingAttributesFromLocation:from reverse:reverse
                                           usingBlock:^BOOL(NSTextLayoutManager *m, NSDictionary *attributes, NSTextRange *range) {
        [runs addObject:[NSString stringWithFormat:@"%lu-%lu:%@", (unsigned long)testOffset(storage, [range location]),
                         (unsigned long)testOffset(storage, [range endLocation]),
                         [[[attributes allKeys] sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:@","]]];
        return YES;
    }];
    return runs;
}

// Draws the fragment into a white y-down bitmap and counts pixels near red, green and black in a band.
static void ink(NSTextLayoutFragment *fragment, CGFloat fromX, CGFloat toX, int *red, int *green, int *black, int *blue)
{
    int w = 400, h = 60;
    unsigned char *px = calloc(w * h, 4);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(px, w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, w, h));
    CGContextTranslateCTM(ctx, 0, h);
    CGContextScaleCTM(ctx, 1, -1);
    CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
    [fragment drawAtPoint:CGPointMake(0, 5) inContext:ctx];
    *red = *green = *black = *blue = 0;
    for (int row = 0; row < h; row++)
        for (int col = (int)fromX; col < (int)toX && col < w; col++) {
            unsigned char *p = px + (row * w + col) * 4;
            // Glyph edges are anti-aliased: a red pixel is red-dominant, a black one is dark, a background is solid.
            if (p[0] > 150 && p[0] - p[1] > 60 && abs(p[1] - p[2]) < 40) (*red)++;
            if (p[1] > 200 && p[0] < 60 && p[2] < 60) (*green)++;
            if (p[2] > 200 && p[0] < 60 && p[1] < 60) (*blue)++;
            if (p[0] < 100 && p[1] < 100 && p[2] < 100) (*black)++;
        }
    CGContextRelease(ctx);
    CGColorSpaceRelease(cs);
    free(px);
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
        lineHeight = CTFontGetAscent((CTFontRef)font) + CTFontGetDescent((CTFontRef)font) + CTFontGetLeading((CTFontRef)font);

        NSTextContentStorage *storage;
        NSTextLayoutManager *manager = setup(@"HHHH HHHH\nHHHH", &storage);
        NSColor *red = [NSColor colorWithCalibratedRed:1 green:0 blue:0 alpha:1];
        NSColor *green = [NSColor colorWithCalibratedRed:0 green:1 blue:0 alpha:1];
        NSColor *blue = [NSColor colorWithCalibratedRed:0 green:0 blue:1 alpha:1];
        expect([runsFrom(manager, storage, nil, NO) count] == 0, "a new layout manager has no rendering attributes");

        // Set, add, remove and enumerate.
        [manager setRenderingAttributes:@{ NSForegroundColorAttributeName: red } forTextRange:testRange(storage, 0, 4)];
        [manager addRenderingAttribute:NSBackgroundColorAttributeName value:green forTextRange:testRange(storage, 2, 4)];
        NSArray *runs = runsFrom(manager, storage, nil, NO);
        expect([runs isEqual:(@[ @"0-2:NSColor", @"2-4:NSBackgroundColor,NSColor" ])], "adding an attribute splits the run where it starts");
        [manager setRenderingAttributes:@{ NSForegroundColorAttributeName: blue } forTextRange:testRange(storage, 7, 10)];
        runs = runsFrom(manager, storage, nil, NO);
        expect([runs count] == 3 && [[runs objectAtIndex:2] isEqual:@"7-10:NSColor"], "a second run is a run of its own");
        expect([runsFrom(manager, storage, nil, YES) isEqual:(@[ @"7-10:NSColor", @"2-4:NSBackgroundColor,NSColor", @"0-2:NSColor" ])],
               "reverse enumeration runs backwards");
        expect([[runsFrom(manager, storage, testRange(storage, 3, 3).location, NO) objectAtIndex:0] isEqual:@"2-4:NSBackgroundColor,NSColor"],
               "enumeration from a location starts with the run that holds it");
        [manager removeRenderingAttribute:NSBackgroundColorAttributeName forTextRange:testRange(storage, 0, 10)];
        runs = runsFrom(manager, storage, nil, NO);
        expect([runs isEqual:(@[ @"0-4:NSColor", @"7-10:NSColor" ])], "removing an attribute merges the runs that match again");
        [manager setRenderingAttributes:@{} forTextRange:testRange(storage, 7, 10)];
        expect([runsFrom(manager, storage, nil, NO) isEqual:(@[ @"0-4:NSColor" ])], "setting no attributes clears the range");
        [manager addRenderingAttribute:NSForegroundColorAttributeName value:nil forTextRange:testRange(storage, 0, 4)];
        expect([runsFrom(manager, storage, nil, NO) count] == 0, "adding a nil value removes the attribute");
        __block int visited = 0;
        [manager setRenderingAttributes:@{ NSForegroundColorAttributeName: red } forTextRange:testRange(storage, 0, 2)];
        [manager setRenderingAttributes:@{ NSForegroundColorAttributeName: green } forTextRange:testRange(storage, 3, 5)];
        [manager enumerateRenderingAttributesFromLocation:nil reverse:NO usingBlock:^BOOL(NSTextLayoutManager *mm, NSDictionary *a, NSTextRange *r) {
            return ++visited < 1;
        }];
        expect(visited == 1, "the block stops the enumeration");

        // They follow the text through edits.
        [[storage textStorage] replaceCharactersInRange:NSMakeRange(0, 0) withString:@"abc"];
        expect([runsFrom(manager, storage, nil, NO) isEqual:(@[ @"3-5:NSColor", @"6-8:NSColor" ])], "an insertion before moves the runs");
        [[storage textStorage] replaceCharactersInRange:NSMakeRange(4, 3) withString:@""];
        runs = runsFrom(manager, storage, nil, NO);
        expect([runs count] == 2 && [[runs objectAtIndex:0] isEqual:@"3-4:NSColor"] && [[runs objectAtIndex:1] isEqual:@"4-5:NSColor"],
               "a deletion removes the characters' attributes and closes the gap");
        [manager setRenderingAttributes:@{} forTextRange:[storage documentRange]];

        // An observer of the text storage that colours the edited range while the edit is processed, before the layout manager
        // hears of it, keeps what was there: the attributes follow the edit once. With a store that exists, and with one that is
        // made by the observer's own call.
        for (int existing = 1; existing >= 0; existing--) {
            NSTextContentStorage *observedStorage = [[[NSTextContentStorage alloc] init] autorelease];
            [observedStorage setAttributedString:[[[NSAttributedString alloc] initWithString:@"abcdef"
                    attributes:@{ NSFontAttributeName: [NSFont userFixedPitchFontOfSize:14] }] autorelease]];
            Highlighter *highlighter = [[[Highlighter alloc] init] autorelease];
            highlighter->storage = observedStorage;
            highlighter->color = blue;
            [[NSNotificationCenter defaultCenter] addObserver:highlighter selector:@selector(processed:)
                                                         name:NSTextStorageDidProcessEditingNotification object:[observedStorage textStorage]];
            NSTextLayoutManager *observedManager = [[[NSTextLayoutManager alloc] init] autorelease];
            [observedStorage addTextLayoutManager:observedManager];
            [observedManager setTextContainer:[[[NSTextContainer alloc] initWithSize:NSMakeSize(40 * cw + 10, 1e6)] autorelease]];
            highlighter->manager = observedManager;
            if (existing)
                [observedManager setRenderingAttributes:@{ NSForegroundColorAttributeName: red } forTextRange:testRange(observedStorage, 4, 6)];
            [[observedStorage textStorage] replaceCharactersInRange:NSMakeRange(0, 0) withString:@"xyz"];
            NSArray *expected = existing ? @[ @"0-3:NSColor", @"7-9:NSColor" ] : @[ @"0-3:NSColor" ];
            expect([runsFrom(observedManager, observedStorage, nil, NO) isEqual:expected],
                   existing ? "an edit that an earlier observer colours is followed exactly once"
                            : "a store made while the edit is processed is not adjusted again");
            [[NSNotificationCenter defaultCenter] removeObserver:highlighter];
        }

        // Layout is untouched.
        NSTextLayoutFragment *first;
        {
            NSTextContentStorage *plainStorage;
            NSTextLayoutManager *plain = setup(@"HHHH HHHH\nHHHH", &plainStorage);
            NSTextContentStorage *colouredStorage;
            NSTextLayoutManager *coloured = setup(@"HHHH HHHH\nHHHH", &colouredStorage);
            [coloured setRenderingAttributes:@{ NSForegroundColorAttributeName: red, NSBackgroundColorAttributeName: green }
                               forTextRange:testRange(colouredStorage, 0, 6)];
            NSTextLayoutFragment *a = [plain textLayoutFragmentForLocation:testRange(plainStorage, 0, 0).location];
            NSTextLayoutFragment *b = [coloured textLayoutFragmentForLocation:testRange(colouredStorage, 0, 0).location];
            expect(CGRectEqualToRect([a layoutFragmentFrame], [b layoutFragmentFrame]) &&
                   CGRectEqualToRect([[[a textLineFragments] objectAtIndex:0] typographicBounds],
                                     [[[b textLineFragments] objectAtIndex:0] typographicBounds]),
                   "rendering attributes do not change the layout");
        }

        // Drawing: a red run among black text, and a green background.
        NSTextContentStorage *drawStorage;
        NSTextLayoutManager *drawManager = setup(@"HHHH HHHH", &drawStorage);
        [drawManager setRenderingAttributes:@{ NSForegroundColorAttributeName: red } forTextRange:testRange(drawStorage, 0, 4)];
        first = [drawManager textLayoutFragmentForLocation:testRange(drawStorage, 0, 0).location];
        int r, g, k, b;
        ink(first, 0, 5 + 4.5 * cw, &r, &g, &k, &b);
        expect(r > 30 && k == 0, "the coloured run is drawn in its colour");
        ink(first, 5 + 5 * cw, 5 + 10 * cw, &r, &g, &k, &b);
        expect(k > 30 && r == 0, "the rest of the line keeps the text's colour");
        [drawManager addRenderingAttribute:NSBackgroundColorAttributeName value:green forTextRange:testRange(drawStorage, 5, 9)];
        ink(first, 5 + 5 * cw, 5 + 9 * cw, &r, &g, &k, &b);
        expect(g > 200, "a background colour is filled under its characters");
        ink(first, 0, 5 + 4.5 * cw, &r, &g, &k, &b);
        expect(g == 0, "and only there");

        // The validator runs for each fragment when it is laid out, and again on request.
        NSTextContentStorage *validStorage;
        NSTextLayoutManager *valid = setup(@"aaa\nbbb\nccc", &validStorage);
        NSMutableArray *calls = [NSMutableArray array];
        [valid setRenderingAttributesValidator:^(NSTextLayoutManager *layoutManager, NSTextLayoutFragment *fragment) {
            [calls addObject:[NSNumber numberWithUnsignedInteger:testOffset(validStorage, [[fragment rangeInElement] location])]];
            [layoutManager setRenderingAttributes:@{ NSForegroundColorAttributeName: blue } forTextRange:[fragment rangeInElement]];
        }];
        [valid enumerateTextLayoutFragmentsFromLocation:nil options:0 usingBlock:^BOOL(NSTextLayoutFragment *f) { return YES; }];
        expect([calls isEqual:(@[ @0, @4, @8 ])], "the validator is called once per fragment, in order");
        expect([runsFrom(valid, validStorage, nil, NO) isEqual:(@[ @"0-11:NSColor" ])], "what the validator set is there");
        [calls removeAllObjects];
        [valid enumerateTextLayoutFragmentsFromLocation:nil options:0 usingBlock:^BOOL(NSTextLayoutFragment *f) { return YES; }];
        expect([calls count] == 0, "laid out fragments are not validated again by an enumeration");
        [valid invalidateRenderingAttributesForTextRange:testRange(validStorage, 5, 6)];
        expect([calls isEqual:(@[ @4 ])], "invalidating a range validates the fragments it touches");
    }
    return failures ? 1 : 0;
}
