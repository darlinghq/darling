// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreGraphics -framework PDFKit -lobjc
// PDFSelection, and the selection and search methods of PDFPage and PDFDocument. The PDFs are built
// here; a glyph at size 10 is 5 by 10 (a space 2.5 wide), from 2 below the baseline.
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_text_helpers.h"
#import "pdfkit_encrypted_file.h"
#include <dispatch/dispatch.h>
#include <math.h>
#include <sys/resource.h>
#include <unistd.h>

// A document with a page for each content stream; entries go into every page.
static PDFDocument *documentOf(Class class, NSArray *contents, NSString *entries)
{
    NSMutableString *kids = [NSMutableString string];
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:@"<< /Type /Catalog /Pages 2 0 R >>", @"",
        font(@"/Encoding /WinAnsiEncoding"), nil];
    for (NSString *content in contents) {
        NSUInteger number = [objects count] + 1;
        [kids appendFormat:@"%lu 0 R ", (unsigned long)number];
        [objects addObject:[NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] "
            @"/Resources << /Font << /F1 3 0 R >> >> /Contents %lu 0 R %@ >>", (unsigned long)number + 1, entries]];
        [objects addObject:stream(@"", content)];
    }
    [objects replaceObjectAtIndex:1 withObject:[NSString stringWithFormat:@"<< /Type /Pages /Kids [%@] /Count %lu >>",
        kids, (unsigned long)[contents count]]];
    return [[[class alloc] initWithData:fileWithObjects(objects)] autorelease];
}

static NSString *line(NSString *text)
{
    return [NSString stringWithFormat:@"BT /F1 10 Tf 10 50 Td (%@) Tj ET", text];
}

// "Hello world\nsecond, don't"
static NSString *const twoLines = @"BT /F1 10 Tf 10 50 Td (Hello world) Tj 0 -20 Td (second, don't) Tj ET";

// "abc abc\nxyz", an empty page, "ABC end"
static NSArray *threePages(void)
{
    return [NSArray arrayWithObjects:@"BT /F1 10 Tf 10 50 Td (abc abc) Tj 0 -20 Td (xyz) Tj ET", @"",
        line(@"ABC end"), nil];
}

static void checkText(int at, NSString *got, NSString *expected)
{
    if (got != expected && ![got isEqualToString:expected]) {
        printf("FAIL line %d: \"%s\", expected \"%s\"\n", at, [got UTF8String], [expected UTF8String]);
        failures++;
    }
}
// expected nil: no selection
#define TEXT(selection, expected) checkText(__LINE__, [(selection) string], expected)

// The only range of the selection on the page.
static void checkRange(int at, PDFSelection *selection, PDFPage *page, NSUInteger location, NSUInteger length)
{
    NSUInteger count = [selection numberOfTextRangesOnPage:page];
    NSRange range = count == 1 ? [selection rangeAtIndex:0 onPage:page] : NSMakeRange(0, 0);
    if (count != 1 || range.location != location || range.length != length) {
        printf("FAIL line %d: %lu ranges, the first %lu %lu\n", at, (unsigned long)count,
            (unsigned long)range.location, (unsigned long)range.length);
        failures++;
    }
}
#define RANGE(selection, page, location, length) checkRange(__LINE__, selection, page, location, length)

static void checkBounds(int at, CGRect r, CGFloat x, CGFloat y, CGFloat w, CGFloat h)
{
    if (fabs(r.origin.x - x) > 0.5 || fabs(r.origin.y - y) > 0.5 || fabs(r.size.width - w) > 0.5 ||
            fabs(r.size.height - h) > 0.5) {
        printf("FAIL line %d: %g %g %g %g\n", at, r.origin.x, r.origin.y, r.size.width, r.size.height);
        failures++;
    }
}
#define BOUNDS(r, x, y, w, h) checkBounds(__LINE__, r, x, y, w, h)

static BOOL raises(PDFPage *page, NSRange range)
{
    @try {
        [page selectionForRange:range];
    } @catch (NSException *exception) {
        return [[exception name] isEqualToString:NSRangeException];
    }
    return NO;
}

static void testPage(void)
{
    PDFPage *page = textPage(twoLines);
    CHECK([page characterIndexAtPoint:CGPointMake(12, 50)] == 0);
    CHECK([page characterIndexAtPoint:CGPointMake(36, 50)] == 5);
    CHECK([page characterIndexAtPoint:CGPointMake(12, 30)] == 12);
    CHECK([page characterIndexAtPoint:CGPointMake(5, 50)] == -1);
    CHECK([page characterIndexAtPoint:CGPointMake(12, 40)] == -1);

    TEXT([page selectionForRange:NSMakeRange(6, 5)], @"world");
    BOUNDS([[page selectionForRange:NSMakeRange(6, 5)] boundsForPage:page], 37.5, 48, 25, 10);
    BOUNDS([[page selectionForRange:NSMakeRange(0, 25)] boundsForPage:page], 10, 28, 62.5, 30);
    RANGE([page selectionForRange:NSMakeRange(2, 23)], page, 2, 23);
    CHECK(raises(page, NSMakeRange(25, 1)));
    CHECK(raises(page, NSMakeRange(20, 6)));
    CHECK(raises(page, NSMakeRange(3, 0)));
    CHECK(raises(page, NSMakeRange(NSNotFound, 1)));
    CHECK(raises(page, NSMakeRange(2, NSUIntegerMax)));
    CHECK(raises(textPage(@""), NSMakeRange(0, 1)));
    CHECK([[page selectionForRange:NSMakeRange(0, 1)] pages].count == 1);

    TEXT([page selectionForRect:CGRectMake(14, 45, 17, 10)], @"ell");
    PDFSelection *column = [page selectionForRect:CGRectMake(10, 28, 10, 30)];
    TEXT(column, @"He\nse");
    CHECK([column numberOfTextRangesOnPage:page] == 2);
    CHECK([page selectionForRect:CGRectMake(80, 80, 10, 10)] == nil);

    TEXT([page selectionForWordAtPoint:CGPointMake(40, 50)], @"world");
    TEXT([page selectionForWordAtPoint:CGPointMake(70, 30)], @"don't");
    TEXT([page selectionForWordAtPoint:CGPointMake(42, 30)], @",");
    CHECK([page selectionForWordAtPoint:CGPointMake(36, 50)] == nil);
    CHECK([page selectionForWordAtPoint:CGPointMake(12, 40)] == nil);
    TEXT([page selectionForLineAtPoint:CGPointMake(40, 50)], @"Hello world");
    TEXT([page selectionForLineAtPoint:CGPointMake(12, 30)], @"second, don't");
    CHECK([page selectionForLineAtPoint:CGPointMake(12, 40)] == nil);

    // whole characters inside the rectangle of the two points, whichever diagonal and order
    TEXT([page selectionFromPoint:CGPointMake(14, 59) toPoint:CGPointMake(44, 27)], @"ello world\nsecond");
    TEXT([page selectionFromPoint:CGPointMake(44, 27) toPoint:CGPointMake(14, 59)], @"ello world\nsecond");
    TEXT([page selectionFromPoint:CGPointMake(14, 27) toPoint:CGPointMake(44, 59)], @"ello world\nsecond");
    TEXT([page selectionFromPoint:CGPointMake(24, 47) toPoint:CGPointMake(50, 59)], @"lo wo");
    TEXT([page selectionFromPoint:CGPointMake(0, 90) toPoint:CGPointMake(99, 0)], @"Hello world\nsecond, don't");
    CHECK([page selectionFromPoint:CGPointMake(80, 90) toPoint:CGPointMake(99, 70)] == nil);
    // no character is whole inside it
    CHECK([page selectionFromPoint:CGPointMake(41, 50) toPoint:CGPointMake(16, 30)] == nil);
    CHECK([textPage(@"") selectionFromPoint:CGPointZero toPoint:CGPointMake(9, 9)] == nil);

    // page space is that of the file, whatever the rotation and the crop box
    page = [documentOf([PDFDocument class], [NSArray arrayWithObject:twoLines],
        @"/Rotate 90 /CropBox [20 20 80 80]") pageAtIndex:0];
    CHECK(page.rotation == 90);
    CHECK([page characterIndexAtPoint:CGPointMake(12, 50)] == 0);
    BOUNDS([[page selectionForRange:NSMakeRange(0, 1)] boundsForPage:page], 10, 48, 5, 10);

    // a surrogate pair, and a letter with a combining mark, are selected whole
    page = pageWith(line(@"ABC"), @"/Font << /F1 5 0 R >>", NO,
        [NSArray arrayWithObject:font(@"/Encoding << /Differences [65 /u1F600 /e /uni0301] >>")]);
    RANGE([page selectionForRange:NSMakeRange(1, 1)], page, 0, 2);
    RANGE([page selectionForRange:NSMakeRange(2, 1)], page, 2, 2);
    RANGE([page selectionForRange:NSMakeRange(3, 1)], page, 2, 2);
    RANGE([[page document] findString:@"\u0301" withOptions:NSLiteralSearch].firstObject, page, 2, 2);
}

// At 45 degrees the boxes of neighbours overlap: the middle of each glyph gives that glyph.
static void testRotatedText(void)
{
    PDFPage *page = textPage(@"BT /F1 10 Tf 0.7071 0.7071 -0.7071 0.7071 30 30 Tm (ABCD) Tj ET");
    checkText(__LINE__, [page string], @"ABCD");
    for (int i = 0; i < 4; i++) {
        // the middle of the glyph: 5i + 2.5 along the baseline, 3 across it
        CGPoint middle = CGPointMake(30 + 0.7071 * (5 * i - 0.5), 30 + 0.7071 * (5 * i + 5.5));
        CHECK([page characterIndexAtPoint:middle] == i);
    }
}

static void testRanges(void)
{
    PDFPage *page = textPage(twoLines);
#define SELECT(location, length) [page selectionForRange:NSMakeRange(location, length)]
    PDFSelection *selection = SELECT(0, 3);
    [selection addSelection:SELECT(2, 4)];
    RANGE(selection, page, 0, 6);
    [selection addSelection:SELECT(6, 1)];
    RANGE(selection, page, 0, 7);
    PDFSelection *copy = [[selection copy] autorelease];
    [selection addSelection:SELECT(12, 3)];
    CHECK([selection numberOfTextRangesOnPage:page] == 2);
    TEXT(selection, @"Hello w\nsec");
    [selection addSelection:SELECT(7, 5)];
    RANGE(selection, page, 0, 15);
    RANGE(copy, page, 0, 7);

    selection = SELECT(10, 2);
    [selection addSelection:SELECT(8, 2)];
    RANGE(selection, page, 8, 4);

    selection = SELECT(8, 1);
    [selection addSelections:[NSArray arrayWithObjects:SELECT(0, 1), SELECT(4, 1), SELECT(2, 1), nil]];
    CHECK([selection numberOfTextRangesOnPage:page] == 4);
    CHECK([selection rangeAtIndex:1 onPage:page].location == 2);
    CHECK([selection rangeAtIndex:4 onPage:page].location == NSNotFound);
    [selection addSelection:selection];
    CHECK([selection numberOfTextRangesOnPage:page] == 4);
    [selection addSelection:SELECT(1, 7)];
    RANGE(selection, page, 0, 9);

    PDFSelection *empty = [[[PDFSelection alloc] initWithDocument:[page document]] autorelease];
    CHECK([empty pages].count == 0);
    TEXT(empty, @"");
    BOUNDS([empty boundsForPage:page], 0, 0, 0, 0);
    CHECK([empty numberOfTextRangesOnPage:page] == 0);
    CHECK([empty selectionsByLine].count == 0);
    [empty extendSelectionAtEnd:3];
    CHECK([empty pages].count == 0);
}

static void testPages(void)
{
    PDFDocument *document = documentOf([PDFDocument class], threePages(), @"");
    PDFPage *first = [document pageAtIndex:0], *last = [document pageAtIndex:2];
    checkText(__LINE__, [document string], @"abc abc\nxyz\nABC end");

    PDFSelection *all = [document selectionForEntireDocument];
    CHECK(([[all pages] isEqual:[NSArray arrayWithObjects:first, last, nil]]));
    TEXT(all, @"abc abc\nxyz\nABC end");
    PDFDocument *blank = documentOf([PDFDocument class], [NSArray arrayWithObject:@""], @"");
    checkText(__LINE__, [blank string], @"");
    CHECK([blank selectionForEntireDocument] == nil);
    NSArray *lines = [all selectionsByLine];
    CHECK(lines.count == 3);
    TEXT([lines objectAtIndex:0], @"abc abc");
    TEXT([lines objectAtIndex:1], @"xyz");
    TEXT([lines objectAtIndex:2], @"ABC end");

    // two ranges of one line are one selection of it; a line break alone is no line
    PDFSelection *selection = [first selectionForRange:NSMakeRange(0, 1)];
    [selection addSelection:[first selectionForRange:NSMakeRange(4, 1)]];
    CHECK([selection selectionsByLine].count == 1);
    TEXT([[selection selectionsByLine] lastObject], @"a\na");
    CHECK([[first selectionForRange:NSMakeRange(7, 1)] selectionsByLine].count == 0);

    // pages are kept in the order of the document; another document is left out
    selection = [last selectionForRange:NSMakeRange(0, 1)];
    [selection addSelection:[first selectionForRange:NSMakeRange(0, 1)]];
    [selection addSelection:[textPage(twoLines) selectionForRange:NSMakeRange(0, 1)]];
    CHECK(([[selection pages] isEqual:[NSArray arrayWithObjects:first, last, nil]]));

    selection = [first selectionForRange:NSMakeRange(8, 3)];
    [selection extendSelectionAtEnd:0];
    [selection extendSelectionAtStart:-1];
    TEXT(selection, @"xyz");
    [selection extendSelectionAtEnd:2];
    TEXT(selection, @"xyz\nAB");
    RANGE(selection, last, 0, 2);
    [selection extendSelectionAtEnd:NSIntegerMax];
    RANGE(selection, last, 0, 7);
    [selection extendSelectionAtStart:3];
    RANGE(selection, first, 5, 6);
    selection = [last selectionForRange:NSMakeRange(0, 1)];
    [selection extendSelectionAtStart:4];
    RANGE(selection, first, 7, 4);
    TEXT(selection, @"\nxyz\nA");

#define FROM(p, i, q, j) [document selectionFromPage:p atCharacterIndex:i toPage:q atCharacterIndex:j]
    TEXT(FROM(first, 8, last, 2), @"xyz\nABC");
    TEXT(FROM(last, 2, first, 8), @"xyz\nABC");
    TEXT(FROM(first, 4, first, 2), @"c a");
    TEXT(FROM(first, 100, last, 0), @"A");
    RANGE(FROM(last, 0, last, NSUIntegerMax), last, 0, 7);
    PDFPage *none = nil;
    CHECK(FROM(first, 0, none, 0) == nil);
    CHECK(FROM(first, 0, textPage(twoLines), 0) == nil);
#define POINTS(p, a, q, b) [document selectionFromPage:p atPoint:a toPage:q atPoint:b]
    // a point between two lines takes whole lines, a point in a line splits it
    TEXT(POINTS(first, CGPointMake(14, 39), last, CGPointMake(21, 47)), @"xyz\nABC end");
    TEXT(POINTS(last, CGPointMake(21, 47), first, CGPointMake(14, 39)), @"xyz\nABC end");
    TEXT(POINTS(first, CGPointMake(16, 30), last, CGPointMake(21, 50)), @"yz\nAB");
    TEXT(POINTS(first, CGPointMake(60, 90), last, CGPointMake(21, 50)), @"abc abc\nxyz\nAB");
    TEXT(POINTS([document pageAtIndex:1], CGPointMake(0, 90), last, CGPointMake(21, 47)), @"ABC end");
    TEXT(POINTS(first, CGPointMake(14, 39), [document pageAtIndex:1], CGPointMake(99, 0)), @"xyz");
    CHECK(POINTS(first, CGPointMake(80, 9), [document pageAtIndex:1], CGPointZero) == nil);
    TEXT(POINTS(first, CGPointMake(14, 39), first, CGPointMake(26, 27)), @"yz");
}

static void testFind(void)
{
    PDFDocument *document = documentOf([PDFDocument class], threePages(), @"");
    PDFPage *first = [document pageAtIndex:0], *last = [document pageAtIndex:2];
    NSArray *found = [document findString:@"abc" withOptions:0];
    CHECK(found.count == 2);
    RANGE([found lastObject], first, 4, 3);
    found = [document findString:@"abc" withOptions:NSCaseInsensitiveSearch | NSBackwardsSearch];
    CHECK(found.count == 3);
    RANGE([found lastObject], last, 0, 3);
    CHECK([document findString:@"ABC" withOptions:0].count == 1);
    CHECK([document findString:@"q" withOptions:0].count == 0);
    CHECK([document findString:@"" withOptions:0].count == 0);
    CHECK([document findString:@"abc\nxyz" withOptions:0].count == 1);
    // a match across a page break is not found
    CHECK([document findString:@"xyz\nABC" withOptions:0].count == 0);
    CHECK([[documentOf([PDFDocument class], [NSArray arrayWithObject:line(@"aaaa")], @"")
        findString:@"aa" withOptions:0] count] == 2);

#define NEXT(string, from, options) [document findString:string fromSelection:from withOptions:options]
    PDFSelection *selection = NEXT(@"abc", nil, 0);
    RANGE(selection, first, 0, 3);
    selection = NEXT(@"abc", selection, 0);
    RANGE(selection, first, 4, 3);
    CHECK(NEXT(@"abc", selection, 0) == nil);
    selection = NEXT(@"abc", selection, NSCaseInsensitiveSearch);
    RANGE(selection, last, 0, 3);
    CHECK(NEXT(@"abc", selection, NSCaseInsensitiveSearch) == nil);

    NSStringCompareOptions back = NSBackwardsSearch | NSCaseInsensitiveSearch;
    selection = NEXT(@"abc", nil, back);
    RANGE(selection, last, 0, 3);
    selection = NEXT(@"abc", selection, back);
    RANGE(selection, first, 4, 3);
    selection = NEXT(@"abc", selection, back);
    RANGE(selection, first, 0, 3);
    CHECK(NEXT(@"abc", selection, back) == nil);

    RANGE(NEXT(@"end", nil, 0), last, 4, 3);
    CHECK(NEXT(@"q", nil, 0) == nil);
    CHECK(NEXT(@"q", nil, NSBackwardsSearch) == nil);
    CHECK(NEXT(@"", nil, 0) == nil);
    // an empty selection, or one of another document, is no starting point
    RANGE(NEXT(@"abc", [[[PDFSelection alloc] initWithDocument:document] autorelease], 0), first, 0, 3);
    RANGE(NEXT(@"abc", [textPage(twoLines) selectionForRange:NSMakeRange(20, 1)], 0), first, 0, 3);
}

static void testOptions(void)
{
    PDFDocument *document = documentOf([PDFDocument class], [NSArray arrayWithObject:line(@"caf\\351 cafe")], @"");
    CHECK([document findString:@"cafe" withOptions:0].count == 1);
    CHECK([document findString:@"cafe" withOptions:NSDiacriticInsensitiveSearch].count == 2);

    PDFPage *wide = pageWith(line(@"AB"), @"/Font << /F1 5 0 R >>", NO,
        [NSArray arrayWithObject:font(@"/Encoding << /Differences [65 /uniFF21] >>")]);
    CHECK([[wide document] findString:@"A" withOptions:0].count == 0);
    CHECK([[wide document] findString:@"A" withOptions:NSWidthInsensitiveSearch].count == 1);

    // ours: anchored and regular expression searches are not offered, the options change nothing
    document = documentOf([PDFDocument class], threePages(), @"");
    CHECK([document findString:@"abc" withOptions:NSAnchoredSearch].count == 2);
    CHECK([document findString:@"xyz" fromSelection:nil withOptions:NSAnchoredSearch] != nil);
    CHECK([document findString:@"a.c" withOptions:NSRegularExpressionSearch].count == 0);
}

static void testOutlives(void)
{
    PDFSelection *selection;
    @autoreleasepool {
        selection = [[documentOf([PDFDocument class], threePages(), @"") selectionForEntireDocument] retain];
    }
    PDFPage *first = [[selection pages] objectAtIndex:0];
    CHECK([first document] == nil);
    TEXT(selection, @"abc abc\nxyz\nABC end");
    CHECK([selection selectionsByLine].count == 3);
    BOUNDS([selection boundsForPage:first], 10, 28, 32.5, 30);
    // without the document a selection grows on its own page only
    PDFSelection *middle = [[selection selectionsByLine] objectAtIndex:1];
    [middle extendSelectionAtStart:1];
    [middle extendSelectionAtEnd:1];
    TEXT([[middle copy] autorelease], @"\nxyz");
    [selection release];
}

// Only 200 page texts are kept: a page read again gives the same text, with and without its document.
static void testReadAgain(void)
{
    NSMutableArray *contents = [NSMutableArray array];
    NSMutableString *expected = [NSMutableString string];
    for (int i = 0; i < 250; i++) {
        NSString *text = [NSString stringWithFormat:@"the text of page number %d", i];
        [contents addObject:line(text)];
        [expected appendFormat:@"%@%@", i > 0 ? @"\n" : @"", text];
    }
    PDFSelection *selection;
    @autoreleasepool {
        PDFDocument *document = documentOf([PDFDocument class], contents, @"");
        PDFPage *first = [document pageAtIndex:0];
        NSString *before = [[first string] retain];
        CHECK([first string] == before);
        checkText(__LINE__, [document string], expected);
        // read again, so another object
        CHECK([first string] != before);
        checkText(__LINE__, [first string], before);
        [before release];
        selection = [[document selectionForEntireDocument] retain];
    }
    CHECK([[[selection pages] objectAtIndex:0] document] == nil);
    TEXT(selection, expected);
    TEXT(selection, expected);
    BOUNDS([selection boundsForPage:[[selection pages] objectAtIndex:0]], 10, 48, 112.5, 10);
    [selection release];
}

static void testLocked(void)
{
    NSData *data = [[[NSData alloc] initWithBase64EncodedString:@(file) options:0] autorelease];
    PDFDocument *document = [[[PDFDocument alloc] initWithData:data] autorelease];
    CHECK([document isLocked]);
    CHECK([document string] == nil);
    CHECK([document selectionForEntireDocument] == nil);
    CHECK([document findString:@"a" withOptions:0].count == 0);
    CHECK([document findString:@"a" fromSelection:nil withOptions:0] == nil);
}

// Notes the last page that was asked for.
@interface CountingDocument : PDFDocument
{
@public
    NSUInteger highest;
}
@end
@implementation CountingDocument
- (PDFPage *)pageAtIndex:(NSUInteger)index
{
    highest = MAX(highest, index);
    return [super pageAtIndex:index];
}
@end

// Two threads and more read different pages of one document at once.
static void testThreads(void)
{
    NSMutableArray *contents = [NSMutableArray array];
    for (int i = 0; i < 100; i++)
        [contents addObject:line([NSString stringWithFormat:@"page %d", i])];
    PDFDocument *document = documentOf([PDFDocument class], contents, @"");
    BOOL right[100], *results = right;
    dispatch_apply(100, dispatch_get_global_queue(0, 0), ^(size_t i) {
        @autoreleasepool {
            PDFPage *page = [document pageAtIndex:i];
            results[i] = [[page string] isEqualToString:[NSString stringWithFormat:@"page %d", (int)i]] &&
                [page boundsForBox:kPDFDisplayBoxMediaBox].size.width == 100;
        }
    });
    for (int i = 0; i < 100; i++)
        CHECK(right[i]);
}

static void testManyPagesAndThreads(void)
{
    NSMutableArray *contents = [NSMutableArray array];
    for (int i = 0; i < 3000; i++)
        [contents addObject:line(@"word")];
    CountingDocument *document = (CountingDocument *)documentOf([CountingDocument class], contents, @"");

    CHECK([document findString:@"word" fromSelection:nil withOptions:0] != nil);
    CHECK(document->highest == 0);

    PDFPage *pages[8], **results = pages;
    dispatch_apply(8, dispatch_get_global_queue(0, 0), ^(size_t i) {
        @autoreleasepool {
            results[i] = [document pageAtIndex:1];
            if (![[results[i] string] isEqualToString:@"word"])
                results[i] = nil;
        }
    });
    for (int i = 0; i < 8; i++)
        CHECK(pages[i] != nil && pages[i] == [document pageAtIndex:1]);

    NSArray *found = [document findString:@"word" withOptions:0];
    CHECK(found.count == 3000);
    PDFSelection *all = [[[PDFSelection alloc] initWithDocument:document] autorelease];
    [all addSelections:found];
    CHECK([all pages].count == 3000);
    CHECK([[all pages] lastObject] == [document pageAtIndex:2999]);
}

int main(void)
{
    struct rlimit core = {0, 0};
    setrlimit(RLIMIT_CORE, &core);
    setvbuf(stdout, NULL, _IONBF, 0);
    alarm(100);
    void (*tests[])(void) = { testPage, testRotatedText, testRanges, testPages, testFind, testOptions,
        testOutlives, testReadAgain, testLocked, testThreads, testManyPagesAndThreads };
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        @autoreleasepool {
            tests[i]();
        }
    }
    if (failures != 0) {
        printf("FAIL: pdfkit selection, %d failures\n", failures);
        return 1;
    }
    printf("pdfkit selection passed\n");
    return 0;
}
