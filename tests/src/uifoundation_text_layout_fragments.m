// NSTextLayoutManager lays a text content storage out as NSTextLayoutFragments (public TextKit 2 API, macOS 12): one per
// paragraph, in the text container's coordinate space, each made of the NSTextLineFragments of its wrapped lines, found
// again by location or by position, in order or in reverse, and made again when the text or the container changes. A
// monospaced font makes every width a multiple of one advance. Before this test the fragment class was empty and the
// layout manager could not enumerate anything.
#import "uifoundation_textkit2.h"
#include <math.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}
static BOOL near(double a, double b) { return fabs(a - b) < 0.05; }

static CGFloat cw, lineHeight;
static NSFont *font;

static NSArray *fragmentsFrom(NSTextLayoutManager *manager, id<NSTextLocation> from, NSUInteger options)
{
    NSMutableArray *fragments = [NSMutableArray array];
    [manager enumerateTextLayoutFragmentsFromLocation:from options:options usingBlock:^BOOL(NSTextLayoutFragment *fragment) {
        [fragments addObject:fragment];
        return YES;
    }];
    return fragments;
}

static NSRange characterRange(NSTextContentStorage *storage, NSTextRange *range)
{
    NSUInteger from = testOffset(storage, [range location]), to = testOffset(storage, [range endLocation]);
    return NSMakeRange(from, to - from);
}

static id<NSTextLocation> at(NSTextContentStorage *storage, NSInteger offset)
{
    return [storage locationFromLocation:[[storage documentRange] location] withOffset:offset];
}

static NSTextContentStorage *makeStorage(NSString *string, NSDictionary *extra)
{
    NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObject:font forKey:NSFontAttributeName];
    [attributes addEntriesFromDictionary:extra];
    NSTextContentStorage *storage = [[[NSTextContentStorage alloc] init] autorelease];
    [storage setAttributedString:[[[NSAttributedString alloc] initWithString:string attributes:attributes] autorelease]];
    return storage;
}

// A layout manager on the storage whose container holds `columns` characters between its padding.
static NSTextLayoutManager *makeManager(NSTextContentStorage *storage, double columns, NSTextContainer **containerOut)
{
    NSTextLayoutManager *manager = [[[NSTextLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithSize:NSMakeSize(columns * cw + 10, 1e6)] autorelease];
    [container setLineFragmentPadding:5];
    [storage addTextLayoutManager:manager];
    [manager setTextContainer:container];
    if (containerOut) *containerOut = container;
    return manager;
}

int main(void)
{
    @autoreleasepool {
        font = [NSFont userFixedPitchFontOfSize:14];
        UniChar m = 'm';
        CGGlyph glyph;
        CGSize advance;
        CTFontGetGlyphsForCharacters((CTFontRef)font, &m, &glyph, 1);
        CTFontGetAdvancesForGlyphs((CTFontRef)font, kCTFontOrientationHorizontal, &glyph, &advance, 1);
        cw = advance.width;
        CTFontRef ct = (CTFontRef)font;
        lineHeight = CTFontGetAscent(ct) + CTFontGetDescent(ct) + CTFontGetLeading(ct);

        // Paragraphs: a line, an empty line, a short line, and a last one that wraps into two lines at 20.5 columns.
        NSString *source = @"let value = 42\n\nend\naaaa bbbb cccc dddd eeee ffff";
        NSTextContentStorage *storage = makeStorage(source, nil);
        NSTextContainer *container;
        NSTextLayoutManager *manager = makeManager(storage, 20.5, &container);

        NSArray *fragments = fragmentsFrom(manager, nil, 0);
        expect([fragments count] == 4, "one fragment per paragraph");
        if ([fragments count] != 4) return 1;
        CGFloat expectedHeights[4] = { lineHeight, lineHeight, lineHeight, 2 * lineHeight };
        NSRange expectedRanges[4] = { NSMakeRange(0, 15), NSMakeRange(15, 1), NSMakeRange(16, 4), NSMakeRange(20, 29) };
        CGFloat y = 0;
        for (NSUInteger i = 0; i < 4; i++) {
            NSTextLayoutFragment *fragment = [fragments objectAtIndex:i];
            CGRect frame = [fragment layoutFragmentFrame];
            expect(NSEqualRanges(characterRange(storage, [fragment rangeInElement]), expectedRanges[i]), "the fragment covers its paragraph");
            expect([[fragment textElement] isKindOfClass:[NSTextParagraph class]], "the fragment's element is a paragraph");
            expect([fragment textLayoutManager] == manager, "the fragment knows its layout manager");
            expect(near(frame.origin.x, 0) && near(frame.origin.y, y) && near(frame.size.width, 20.5 * cw + 10) &&
                   near(frame.size.height, expectedHeights[i]),
                   "fragments stack top to bottom at the container width");
            expect([fragment state] == 3, "a fragment from the enumeration is laid out");
            expect(near([fragment leadingPadding], 5) && near([fragment trailingPadding], 5), "the padding is the container's");
            y += expectedHeights[i];
        }

        // Lines: the wrapped paragraph is two lines of whole words at the padding.
        NSArray *lines = [[fragments objectAtIndex:3] textLineFragments];
        expect([lines count] == 2, "the long paragraph wraps into two lines");
        if ([lines count] == 2) {
            NSTextLineFragment *a = [lines objectAtIndex:0], *b = [lines objectAtIndex:1];
            expect(NSEqualRanges([a characterRange], NSMakeRange(0, 20)), "the first line holds four words");
            expect(NSEqualRanges([b characterRange], NSMakeRange(20, 9)), "the second line holds the rest");
            expect(near([a typographicBounds].origin.x, 5) && near([a typographicBounds].origin.y, 0), "the first line starts at the padding");
            expect(near([b typographicBounds].origin.x, 5) && near([b typographicBounds].origin.y, lineHeight), "the second line is one line lower");
            expect(near([a typographicBounds].size.width, 20 * cw), "the first line is 20 columns wide");
            expect(near([b typographicBounds].size.width, 9 * cw), "the second line is the 9 columns of its text");
        }
        NSTextLayoutFragment *single = [fragments objectAtIndex:0];
        CGFloat singleWidth = [[[single textLineFragments] objectAtIndex:0] typographicBounds].size.width;
        expect([[single textLineFragments] count] == 1 && singleWidth > 13.9 * cw && singleWidth < 15.1 * cw,
               "a short paragraph is one line, 14 columns of text (and at most the newline)");
        expect([[[fragments objectAtIndex:1] textLineFragments] count] == 1, "an empty paragraph is one empty line");
        expect(near([[fragments objectAtIndex:1] layoutFragmentFrame].size.height, lineHeight), "an empty line has the height of its font");

        // From a location, in order and in reverse.
        NSArray *fromThird = fragmentsFrom(manager, at(storage, 17), 0);
        expect([fromThird count] == 2 && [fromThird objectAtIndex:0] == [fragments objectAtIndex:2], "enumeration starts with the fragment containing the location and reuses fragments");
        NSArray *backwards = fragmentsFrom(manager, nil, NSTextLayoutFragmentEnumerationOptionsReverse);
        expect([backwards count] == 4 && [backwards objectAtIndex:0] == [fragments objectAtIndex:3] &&
               [backwards objectAtIndex:3] == [fragments objectAtIndex:0], "reverse enumeration starts at the last fragment");
        NSArray *beforeThird = fragmentsFrom(manager, at(storage, 16), NSTextLayoutFragmentEnumerationOptionsReverse);
        expect([beforeThird count] == 2 && [beforeThird objectAtIndex:0] == [fragments objectAtIndex:1], "reverse from a fragment start begins before it");
        __block int visited = 0;
        id<NSTextLocation> stopped = [manager enumerateTextLayoutFragmentsFromLocation:nil options:0 usingBlock:^BOOL(NSTextLayoutFragment *f) {
            return ++visited < 2;
        }];
        expect(visited == 2 && testOffset(storage, stopped) == 16, "the block stops the enumeration; the result is where");

        // Lookups.
        expect([manager textLayoutFragmentForLocation:at(storage, 3)] == [fragments objectAtIndex:0], "a location finds its fragment");
        expect([manager textLayoutFragmentForLocation:at(storage, 45)] == [fragments objectAtIndex:3], "a location in the second line finds the paragraph");
        expect([manager textLayoutFragmentForLocation:at(storage, [source length])] == [fragments objectAtIndex:3], "the end of the text is in the last fragment");
        expect([manager textLayoutFragmentForPosition:CGPointMake(10, lineHeight * 2.5)] == [fragments objectAtIndex:2], "a position finds its fragment");
        expect([manager textLayoutFragmentForPosition:CGPointMake(10, lineHeight * 4.5)] == [fragments objectAtIndex:3], "a position in the second line is in the paragraph");
        expect([manager textLayoutFragmentForPosition:CGPointMake(10, -1)] == nil, "above the text is no fragment");
        expect([manager textLayoutFragmentForPosition:CGPointMake(10, 10 * lineHeight)] == nil, "below the text is no fragment");

        // The extra line fragment after a final newline, and of an empty text.
        NSTextContentStorage *endsInNewline = makeStorage(@"one\ntwo\n", nil);
        NSTextLayoutManager *other = makeManager(endsInNewline, 20.5, NULL);
        expect([fragmentsFrom(other, nil, 0) count] == 2, "without the option a final newline adds no fragment");
        NSArray *withExtra = fragmentsFrom(other, nil, NSTextLayoutFragmentEnumerationOptionsEnsuresExtraLineFragment);
        expect([withExtra count] == 3, "the extra line fragment is the third");
        if ([withExtra count] == 3) {
            NSTextLayoutFragment *extra = [withExtra objectAtIndex:2];
            expect(characterRange(endsInNewline, [extra rangeInElement]).length == 0 && characterRange(endsInNewline, [extra rangeInElement]).location == 8,
                   "the extra line fragment is empty, at the end of the text");
            expect(near([extra layoutFragmentFrame].origin.y, 2 * lineHeight) && near([extra layoutFragmentFrame].size.height, lineHeight),
                   "the extra line fragment is one line below the text");
            expect([other textLayoutFragmentForLocation:at(endsInNewline, 8)] == extra, "the end of a text ending in a newline is on the extra line");
        }
        NSTextContentStorage *emptyStorage = makeStorage(@"", nil);
        NSTextLayoutManager *emptyManager = makeManager(emptyStorage, 20.5, NULL);
        expect([fragmentsFrom(emptyManager, nil, 0) count] == 0, "an empty text has no paragraph fragments");
        expect([fragmentsFrom(emptyManager, nil, NSTextLayoutFragmentEnumerationOptionsEnsuresExtraLineFragment) count] == 1,
               "an empty text has its extra line fragment");

        // Alignment and indents come from the paragraph style.
        NSMutableParagraphStyle *right = [[[NSMutableParagraphStyle alloc] init] autorelease];
        [right setAlignment:NSTextAlignmentRight];
        NSTextContentStorage *rightStorage = makeStorage(@"abc", @{ NSParagraphStyleAttributeName: right });
        NSTextLayoutManager *rightManager = makeManager(rightStorage, 20, NULL);
        NSTextLineFragment *rightLine = [[[[fragmentsFrom(rightManager, nil, 0) objectAtIndex:0] textLineFragments] objectAtIndex:0] retain];
        expect(near([rightLine typographicBounds].origin.x, 5 + 17 * cw), "right alignment puts the line against the padding");
        [rightLine release];
        NSMutableParagraphStyle *indented = [[[NSMutableParagraphStyle alloc] init] autorelease];
        [indented setFirstLineHeadIndent:3 * cw];
        [indented setHeadIndent:1 * cw];
        NSTextContentStorage *indentStorage = makeStorage(@"aaaa bbbb cccc dddd eeee", @{ NSParagraphStyleAttributeName: indented });
        NSTextLayoutManager *indentManager = makeManager(indentStorage, 20.5, NULL);
        NSArray *indentLines = [[fragmentsFrom(indentManager, nil, 0) objectAtIndex:0] textLineFragments];
        expect([indentLines count] == 2 && near([[indentLines objectAtIndex:0] typographicBounds].origin.x, 5 + 3 * cw) &&
               near([[indentLines objectAtIndex:1] typographicBounds].origin.x, 5 + 1 * cw), "the first line and the others use their head indents");

        // An edit remakes the fragments from its paragraph; the ones before it stay the same objects.
        NSTextStorage *text = [storage textStorage];
        [text replaceCharactersInRange:NSMakeRange(20, 29) withString:@"end of file\nanother"];
        NSArray *edited = fragmentsFrom(manager, nil, 0);
        expect([edited count] == 5, "an edit that adds a paragraph adds a fragment");
        expect([edited objectAtIndex:0] == [fragments objectAtIndex:0] && [edited objectAtIndex:2] == [fragments objectAtIndex:2],
               "fragments before the edit are kept");
        expect([edited objectAtIndex:3] != [fragments objectAtIndex:3], "the edited paragraph has a new fragment");
        expect(near([[edited objectAtIndex:4] layoutFragmentFrame].origin.y, 4 * lineHeight), "the last fragment follows the others");

        // The container's width: narrower wraps more.
        [container setContainerSize:NSMakeSize(10.5 * cw + 10, 1e6)];
        NSArray *narrow = fragmentsFrom(manager, nil, 0);
        expect([[[narrow objectAtIndex:3] textLineFragments] count] == 2 && [narrow objectAtIndex:3] != [edited objectAtIndex:3] &&
               near([[narrow objectAtIndex:3] layoutFragmentFrame].size.width, 10.5 * cw + 10),
               "a narrower container makes the fragments again, with more lines");

        // invalidateLayout drops the fragment and the ones after it.
        NSTextLayoutFragment *second = [narrow objectAtIndex:3];
        [second invalidateLayout];
        expect([[second textLineFragments] count] == 0 && [second state] == 0, "an invalidated fragment has no lines");
        NSArray *again = fragmentsFrom(manager, nil, 0);
        expect([again objectAtIndex:3] != second && [[[again objectAtIndex:3] textLineFragments] count] == 2 &&
               [again objectAtIndex:2] == [narrow objectAtIndex:2], "it is made again when asked for; the ones before it stay");

        // An edit exactly at a paragraph boundary: a lone CR that gets an LF becomes a CRLF, one paragraph and no duplicate.
        NSTextContentStorage *crStorage = makeStorage(@"ab\rcd", nil);
        NSTextLayoutManager *crManager = makeManager(crStorage, 20.5, NULL);
        expect([fragmentsFrom(crManager, nil, 0) count] == 2, "a lone CR separates two paragraphs");
        [[crStorage textStorage] replaceCharactersInRange:NSMakeRange(3, 0) withString:@"\n"];
        NSArray *crlf = fragmentsFrom(crManager, nil, 0);
        expect([crlf count] == 2 && NSEqualRanges(characterRange(crStorage, [[crlf objectAtIndex:0] rangeInElement]), NSMakeRange(0, 4)) &&
               NSEqualRanges(characterRange(crStorage, [[crlf objectAtIndex:1] rangeInElement]), NSMakeRange(4, 2)),
               "an LF inserted after a lone CR makes it one CRLF paragraph, with no stale fragment left");

        // An enumeration block that edits the text does not crash it or visit stale fragments.
        NSTextContentStorage *editStorage = makeStorage(@"a\nb\nc\nd\ne", nil);
        NSTextLayoutManager *editManager = makeManager(editStorage, 20.5, NULL);
        __block int editVisits = 0;
        [editManager enumerateTextLayoutFragmentsFromLocation:at(editStorage, 2) options:0 usingBlock:^BOOL(NSTextLayoutFragment *f) {
            if (editVisits++ == 0) [[editStorage textStorage] replaceCharactersInRange:NSMakeRange(0, 1) withString:@"aaa"];
            return YES;
        }];
        expect(editVisits >= 4 && editVisits <= 5, "editing in the block neither crashes nor loops");
        // A block that inserts text before the walk's position on every visit still ends.
        NSTextContentStorage *growStorage = makeStorage(@"a\nb\nc", nil);
        NSTextLayoutManager *growManager = makeManager(growStorage, 20.5, NULL);
        __block int growVisits = 0;
        [growManager enumerateTextLayoutFragmentsFromLocation:nil options:0 usingBlock:^BOOL(NSTextLayoutFragment *f) {
            if (++growVisits > 20) return NO;
            [[growStorage textStorage] replaceCharactersInRange:NSMakeRange(0, 0) withString:@" "];
            return YES;
        }];
        expect(growVisits <= 6, "inserting before the walk on every visit does not make it loop");
        editVisits = 0;
        [editManager enumerateTextLayoutFragmentsFromLocation:nil options:NSTextLayoutFragmentEnumerationOptionsReverse usingBlock:^BOOL(NSTextLayoutFragment *f) {
            if (editVisits++ == 0) [[editStorage textStorage] replaceCharactersInRange:NSMakeRange(0, 3) withString:@""];
            return YES;
        }];
        expect(editVisits >= 1, "editing in a reverse block is survived too");

        // A block that deletes text before the walk's position does not make the walk skip a paragraph.
        NSTextContentStorage *delStorage = makeStorage(@"a\nb\nc", nil);
        NSTextLayoutManager *delManager = makeManager(delStorage, 20.5, NULL);
        NSMutableArray *seen = [NSMutableArray array];
        [delManager enumerateTextLayoutFragmentsFromLocation:nil options:0 usingBlock:^BOOL(NSTextLayoutFragment *f) {
            [seen addObject:[[[(NSTextParagraph *)[f textElement] attributedString] string] stringByReplacingOccurrencesOfString:@"\n" withString:@"|"]];
            if ([seen count] == 1) [[delStorage textStorage] replaceCharactersInRange:NSMakeRange(0, 1) withString:@""];
            return YES;
        }];
        expect([seen isEqual:(@[ @"a|", @"b|", @"c" ])], "deleting in the block, the walk goes on at the same text");

        // A fragment a client keeps outlives its layout manager without pointing at it.
        NSTextLayoutFragment *kept;
        @autoreleasepool {
            NSTextContentStorage *tempStorage = makeStorage(@"kept", nil);
            NSTextLayoutManager *temp = [[NSTextLayoutManager alloc] init];
            [tempStorage addTextLayoutManager:temp];
            [temp setTextContainer:[[[NSTextContainer alloc] initWithSize:NSMakeSize(200, 1e6)] autorelease]];
            kept = [[fragmentsFrom(temp, nil, 0) objectAtIndex:0] retain];
            [temp release];
        }
        expect([kept textLayoutManager] == nil, "a kept fragment does not point at a freed layout manager");
        [kept release];

        // Text without a font is laid out in the default font; the extra line takes the style of its paragraph.
        NSTextContentStorage *plainStorage = [[[NSTextContentStorage alloc] init] autorelease];
        [plainStorage setAttributedString:[[[NSAttributedString alloc] initWithString:@"no font here"] autorelease]];
        NSTextLayoutManager *plainManager = makeManager(plainStorage, 20.5, NULL);
        NSTextLayoutFragment *plainFragment = [fragmentsFrom(plainManager, nil, 0) objectAtIndex:0];
        expect([plainFragment layoutFragmentFrame].size.height > 5 && [[plainFragment textLineFragments] count] == 1 &&
               [[[plainFragment textLineFragments] objectAtIndex:0] typographicBounds].size.width > 10, "text without a font still has a line with width and height");
        NSMutableParagraphStyle *tall = [[[NSMutableParagraphStyle alloc] init] autorelease];
        [tall setLineHeightMultiple:2];
        NSTextContentStorage *tallStorage = makeStorage(@"tall\n", @{ NSParagraphStyleAttributeName: tall });
        NSTextLayoutManager *tallManager = makeManager(tallStorage, 20.5, NULL);
        NSArray *tallFragments = fragmentsFrom(tallManager, nil, NSTextLayoutFragmentEnumerationOptionsEnsuresExtraLineFragment);
        expect([tallFragments count] == 2 && near([[tallFragments objectAtIndex:1] layoutFragmentFrame].size.height,
                                                    [[tallFragments objectAtIndex:0] layoutFragmentFrame].size.height),
               "the extra line is as tall as the lines of its paragraph");

        // Drawing: the fragment's ink lies inside its frame, in a y-down context.
        NSTextContentStorage *inkStorage = makeStorage(@"HHHH\nHHHH", nil);
        NSTextLayoutManager *inkManager = makeManager(inkStorage, 20, NULL);
        NSArray *inkFragments = fragmentsFrom(inkManager, nil, 0);
        int w = 200, h = 80;
        unsigned char *px = calloc(w * h, 4);
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(px, w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast);
        CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
        CGContextFillRect(ctx, CGRectMake(0, 0, w, h));
        CGContextTranslateCTM(ctx, 0, h);
        CGContextScaleCTM(ctx, 1, -1);
        CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
        NSTextLayoutFragment *secondInk = [inkFragments objectAtIndex:1];
        [secondInk drawAtPoint:[secondInk layoutFragmentFrame].origin inContext:ctx];
        int above = 0, inside = 0, below = 0;
        CGFloat top = [secondInk layoutFragmentFrame].origin.y, bottom = CGRectGetMaxY([secondInk layoutFragmentFrame]);
        for (int row = 0; row < h; row++)
            for (int col = 0; col < w; col++)
                if (px[(row * w + col) * 4] < 128) {
                    if (row < top - 1) above++; else if (row > bottom + 1) below++; else inside++;
                }
        expect(inside > 20 && above == 0 && below == 0, "the second fragment draws its ink inside its frame");
        CGContextRelease(ctx);
        CGColorSpaceRelease(cs);
        free(px);
    }
    return failures ? 1 : 0;
}
