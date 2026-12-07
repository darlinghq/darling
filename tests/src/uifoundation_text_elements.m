// NSTextContentStorage divides its text into one NSTextParagraph element per paragraph (public TextKit 2 API, macOS 12):
// enumerateTextElementsFromLocation:options:usingBlock: and textElementsForRange: visit them in order or in reverse, and an
// element knows its range, its text, and where its content ends and its separator begins. Before this test the
// enumeration and the element classes did not exist.
#import "uifoundation_textkit2.h"
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); failures++; }
}

static NSTextContentStorage *storageWith(NSString *string)
{
    NSTextContentStorage *storage = [[[NSTextContentStorage alloc] init] autorelease];
    [storage setAttributedString:[[[NSAttributedString alloc] initWithString:string] autorelease]];
    return storage;
}

static NSArray *elementsFrom(NSTextContentStorage *storage, id<NSTextLocation> from, NSUInteger options)
{
    NSMutableArray *elements = [NSMutableArray array];
    [storage enumerateTextElementsFromLocation:from options:options usingBlock:^BOOL(NSTextElement *element) {
        [elements addObject:element];
        return YES;
    }];
    return elements;
}

static NSString *rangeString(NSTextContentStorage *storage, NSTextRange *range)
{
    return range == nil ? @"nil" : [NSString stringWithFormat:@"%lu-%lu", (unsigned long)testOffset(storage, [range location]),
                                                               (unsigned long)testOffset(storage, [range endLocation])];
}

int main(void)
{
    @autoreleasepool {
        NSString *source = @"let a = 1\nlet b = 2\n\nend";
        NSTextContentStorage *storage = storageWith(source);
        NSArray *all = elementsFrom(storage, nil, 0);
        expect([all count] == 4, "four paragraphs make four elements");
        if ([all count] != 4) return 1;
        NSArray *expectedRanges = @[ @"0-10", @"10-20", @"20-21", @"21-24" ];
        NSArray *expectedContent = @[ @"0-9", @"10-19", @"20-20", @"21-24" ];
        for (NSUInteger i = 0; i < 4; i++) {
            NSTextParagraph *paragraph = [all objectAtIndex:i];
            expect([paragraph isKindOfClass:[NSTextParagraph class]], "elements are paragraphs");
            expect([rangeString(storage, [paragraph elementRange]) isEqual:[expectedRanges objectAtIndex:i]], "the element range is the paragraph");
            expect([rangeString(storage, [paragraph paragraphContentRange]) isEqual:[expectedContent objectAtIndex:i]],
                   "the content range leaves out the separator");
            expect([paragraph textContentManager] == storage, "the element knows its content manager");
        }
        NSTextParagraph *first = [all objectAtIndex:0];
        expect([[[first attributedString] string] isEqual:@"let a = 1\n"], "the paragraph text keeps its separator");
        expect([rangeString(storage, [first paragraphSeparatorRange]) isEqual:@"9-10"], "the separator range is the newline");
        expect([(NSTextParagraph *)[all objectAtIndex:3] paragraphSeparatorRange] == nil, "a last paragraph without a newline has no separator");
        expect([[[(NSTextParagraph *)[all objectAtIndex:2] attributedString] string] isEqual:@"\n"], "an empty line is a paragraph of its separator");
        expect(![first isRepresentedElement], "paragraphs are not represented elements");

        // From a location: the element that contains it first.
        id<NSTextLocation> middle = [storage locationFromLocation:[[storage documentRange] location] withOffset:13];
        NSArray *fromMiddle = elementsFrom(storage, middle, 0);
        expect([fromMiddle count] == 3 && [rangeString(storage, [[fromMiddle objectAtIndex:0] elementRange]) isEqual:@"10-20"],
               "enumeration starts with the element containing the location");

        // Reverse: from the end, and from a paragraph start, the paragraph before it comes first.
        NSArray *backwards = elementsFrom(storage, nil, NSTextContentManagerEnumerationOptionsReverse);
        expect([backwards count] == 4 && [rangeString(storage, [[backwards objectAtIndex:0] elementRange]) isEqual:@"21-24"] &&
               [rangeString(storage, [[backwards objectAtIndex:3] elementRange]) isEqual:@"0-10"],
               "reverse enumeration runs from the last paragraph to the first");
        id<NSTextLocation> secondStart = [storage locationFromLocation:[[storage documentRange] location] withOffset:10];
        NSArray *before = elementsFrom(storage, secondStart, NSTextContentManagerEnumerationOptionsReverse);
        expect([before count] == 1 && [rangeString(storage, [[before objectAtIndex:0] elementRange]) isEqual:@"0-10"],
               "reverse from a paragraph start begins with the paragraph before");
        id<NSTextLocation> inSecond = [storage locationFromLocation:[[storage documentRange] location] withOffset:15];
        NSArray *fromInside = elementsFrom(storage, inSecond, NSTextContentManagerEnumerationOptionsReverse);
        expect([fromInside count] == 2 && [rangeString(storage, [[fromInside objectAtIndex:0] elementRange]) isEqual:@"10-20"],
               "reverse from inside a paragraph begins with it");

        // The block stops the enumeration, and the result says where.
        __block int visited = 0;
        id<NSTextLocation> stopped = [storage enumerateTextElementsFromLocation:nil options:0 usingBlock:^BOOL(NSTextElement *e) {
            return ++visited < 2;
        }];
        expect(visited == 2 && testOffset(storage, stopped) == 20, "stopping after two elements ends the enumeration at offset 20");
        id<NSTextLocation> done = [storage enumerateTextElementsFromLocation:nil options:0 usingBlock:^BOOL(NSTextElement *e) { return YES; }];
        expect(testOffset(storage, done) == 24, "a full enumeration ends at the end of the text");

        // textElementsForRange: the elements that intersect the range.
        NSArray *forRange = [storage textElementsForRange:testRange(storage, 5, 12)];
        expect([forRange count] == 2, "a range across a paragraph boundary has two elements");
        forRange = [storage textElementsForRange:testRange(storage, 10, 20)];
        expect([forRange count] == 1, "a range of exactly one paragraph has one element");

        // CRLF is one separator.
        NSTextContentStorage *crlf = storageWith(@"a\r\nb");
        NSArray *lines = elementsFrom(crlf, nil, 0);
        expect([lines count] == 2 && [rangeString(crlf, [[lines objectAtIndex:0] paragraphSeparatorRange]) isEqual:@"1-3"],
               "a CRLF is one separator of two characters");

        // No text, no elements; no content manager of its own for a bare paragraph.
        NSTextContentStorage *empty = storageWith(@"");
        expect([elementsFrom(empty, nil, 0) count] == 0, "an empty text has no elements");
        NSTextParagraph *bare = [[[NSTextParagraph alloc] initWithAttributedString:[[[NSAttributedString alloc] initWithString:@"x\n"] autorelease]] autorelease];
        expect([[[bare attributedString] string] isEqual:@"x\n"] && [bare elementRange] == nil && [bare paragraphContentRange] == nil,
               "a paragraph made from a string has no range until a content manager places it");
    }
    return failures ? 1 : 0;
}
