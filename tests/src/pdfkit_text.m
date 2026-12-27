// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreGraphics -framework PDFKit -lobjc
// The text of a PDF page (ISO 32000-1 9.3, 9.4, 9.6, 9.7 and 9.10): PDFPage string,
// numberOfCharacters and characterBoundsAtIndex:. The PDFs are built here.
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

static int failures;
#define CHECK(condition) \
    do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

// Objects 1 to 4 are the catalog, the page tree, the page and its content; extra starts at 5.
static PDFPage *pageWith(NSString *content, NSString *resources, BOOL inherited, NSArray *extra)
{
    NSString *entry = [NSString stringWithFormat:@"/Resources << %@ >>", resources];
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R >>",
        [NSString stringWithFormat:@"<< /Type /Pages /Kids [3 0 R] /Count 1 %@ >>", inherited ? entry : @""],
        [NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] /Contents 4 0 R %@ >>",
            inherited ? @"" : entry],
        [NSString stringWithFormat:@"<< /Length %lu >>\nstream\n%@\nendstream",
            (unsigned long)[content length], content], nil];
    [objects addObjectsFromArray:extra];
    NSMutableData *data = [NSMutableData dataWithData:[@"%PDF-1.4\n" dataUsingEncoding:NSASCIIStringEncoding]];
    NSMutableString *table = [NSMutableString stringWithFormat:@"xref\n0 %lu\n0000000000 65535 f \n",
        (unsigned long)[objects count] + 1];
    for (NSUInteger i = 0; i < [objects count]; i++) {
        [table appendFormat:@"%010lu 00000 n \n", (unsigned long)[data length]];
        [data appendData:[[NSString stringWithFormat:@"%lu 0 obj\n%@\nendobj\n", (unsigned long)i + 1,
            [objects objectAtIndex:i]] dataUsingEncoding:NSASCIIStringEncoding]];
    }
    NSUInteger xref = [data length];
    [data appendData:[[NSString stringWithFormat:@"%@trailer\n<< /Size %lu /Root 1 0 R >>\nstartxref\n%lu\n%%%%EOF\n",
        table, (unsigned long)[objects count] + 1, (unsigned long)xref] dataUsingEncoding:NSASCIIStringEncoding]];
    PDFDocument *document = [[[PDFDocument alloc] initWithData:data] autorelease];
    // the page holds its document weakly: the pool of the caller keeps it
    return [document pageAtIndex:0];
}

static NSString *stream(NSString *entries, NSString *data)
{
    return [NSString stringWithFormat:@"<< %@ /Length %lu >>\nstream\n%@\nendstream", entries,
        (unsigned long)[data length], data];
}

static NSString *repeated(NSString *part, NSUInteger times)
{
    return [@"" stringByPaddingToLength:times * [part length] withString:part startingAtIndex:0];
}

// A font with widths of 500 (space 250), ascent 800 and descent -200: at size 10 a glyph is 5 by 10.
static NSString *font(NSString *entries)
{
    NSMutableString *widths = [NSMutableString string];
    for (int code = 0; code < 256; code++)
        [widths appendString:code == 32 ? @"250 " : @"500 "];
    return [NSString stringWithFormat:@"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /FirstChar 0 "
        @"/LastChar 255 /Widths [%@] /FontDescriptor << /Ascent 800 /Descent -200 >> %@ >>", widths, entries];
}

static PDFPage *textPage(NSString *content)
{
    return pageWith(content, @"/Font << /F1 5 0 R >>", NO,
        [NSArray arrayWithObject:font(@"/Encoding /WinAnsiEncoding")]);
}

static void checkString(int line, PDFPage *page, NSString *expected)
{
    NSString *got = [page string];
    if (![got isEqualToString:expected] || [page numberOfCharacters] != [expected length]) {
        printf("FAIL line %d: %lu characters \"%s\", expected \"%s\"\n", line, (unsigned long)[got length],
            [[got substringToIndex:MIN([got length], 80)] UTF8String],
            [[expected substringToIndex:MIN([expected length], 80)] UTF8String]);
        failures++;
    }
}
#define STRING(page, expected) checkString(__LINE__, page, expected)

static void checkRect(int line, PDFPage *page, NSInteger index, CGFloat x, CGFloat y, CGFloat w, CGFloat h)
{
    CGRect r = [page characterBoundsAtIndex:index];
    if (fabs(r.origin.x - x) > 0.5 || fabs(r.origin.y - y) > 0.5 || fabs(r.size.width - w) > 0.5 ||
            fabs(r.size.height - h) > 0.5) {
        printf("FAIL line %d: character %ld is %g %g %g %g\n", line, (long)index, r.origin.x, r.origin.y,
            r.size.width, r.size.height);
        failures++;
    }
}
#define RECT(page, index, x, y, w, h) checkRect(__LINE__, page, index, x, y, w, h)

static void testEncodings(void)
{
    PDFPage *page = textPage(@"BT /F1 10 Tf 10 20 Td (Hi \\223q\\224) Tj ET");
    STRING(page, @"Hi \u201Cq\u201D");
    RECT(page, 0, 10, 18, 5, 10);
    RECT(page, 2, 20, 18, 2.5, 10);
    RECT(page, 5, 32.5, 18, 5, 10);
    RECT(page, 6, 0, 0, 0, 0);
    RECT(page, -1, 0, 0, 0, 0);

    page = pageWith(@"BT /F1 10 Tf 10 20 Td (ABCDE) Tj ET", @"/Font << /F1 5 0 R >>", NO, [NSArray arrayWithObject:
        font(@"/Encoding << /BaseEncoding /WinAnsiEncoding /Differences [65 /alpha /uni00E9 /u1F600 /f_i /nosuch] >>")]);
    STRING(page, @"\u03B1\u00E9\U0001F600fi\uFFFD");
    RECT(page, 2, 20, 18, 5, 10);
    RECT(page, 3, 20, 18, 5, 10);
    RECT(page, 6, 30, 18, 5, 10);

    NSString *cmap = @"1 begincodespacerange <00> <FF> endcodespacerange\n"
        @"2 beginbfchar <01> <00660069> <02> <0041> endbfchar\n"
        @"2 beginbfrange <03> <05> <0061> <06> <07> [<0058> <00590059>] endbfrange";
    page = pageWith(@"BT /F1 10 Tf 10 20 Td <01020304050607> Tj ET", @"/Font << /F1 5 0 R >>", NO,
        [NSArray arrayWithObjects:font(@"/ToUnicode 6 0 R"), stream(@"", cmap), nil]);
    STRING(page, @"fiAabcXYY");
    RECT(page, 1, 10, 18, 5, 10);
    RECT(page, 2, 15, 18, 5, 10);
    RECT(page, 8, 40, 18, 5, 10);

    // without /Widths the advances are those of the system font
    page = pageWith(@"BT /F1 10 Tf 10 20 Td (iW) Tj ET", @"/Font << /F1 5 0 R >>", NO,
        [NSArray arrayWithObject:@"<< /Type /Font /Subtype /Type1 /BaseFont /Courier >>"]);
    STRING(page, @"iW");
    RECT(page, 1, 16, 17.5, 6, 10);
}

// A Type0 font: objects 5 to 7, and 8 for a list that /W can share.
static PDFPage *type0Page(NSString *content, NSString *widths, NSString *cmap, NSString *list)
{
    NSString *type0 = @"<< /Type /Font /Subtype /Type0 /BaseFont /X /Encoding /Identity-H "
        @"/DescendantFonts [6 0 R] /ToUnicode 7 0 R >>";
    NSString *cidFont = [NSString stringWithFormat:@"<< /Type /Font /Subtype /CIDFontType2 /BaseFont /X /DW 800 "
        @"/W %@ /FontDescriptor << /Ascent 800 /Descent -200 >> >>", widths];
    return pageWith(content, @"/Font << /F1 5 0 R >>", NO,
        [NSArray arrayWithObjects:type0, cidFont, stream(@"", cmap), list, nil]);
}

static void testType0(void)
{
    NSString *content = @"BT /F1 10 Tf 10 20 Td <00010002000300040005> Tj ET";
    PDFPage *page = type0Page(content, @"[1 [500 600] 3 4 700]", @"1 beginbfrange <0001> <0005> <0041> endbfrange", nil);
    STRING(page, @"ABCDE");
    RECT(page, 1, 15, 18, 6, 10);
    RECT(page, 3, 28, 18, 7, 10);
    RECT(page, 4, 35, 18, 8, 10);

    page = type0Page(@"BT /F1 10 Tf 10 20 Td <00010002> Tj ET", @"[]", @"1 beginbfchar <0001> <0041", nil);
    STRING(page, @"\uFFFD\uFFFD");
    RECT(page, 1, 18, 18, 8, 10);
}

static void testCMapValues(void)
{
    // offsets that leave half a surrogate pair
    PDFPage *page = type0Page(@"BT /F1 10 Tf <0001000200030004> Tj ET", @"[]",
        @"2 beginbfrange <0001> <0002> <D7FF> <0003> <0004> <D83DDFFF> endbfrange", nil);
    STRING(page, @"\uD7FF\uFFFD\U0001F7FF\uFFFD");

    // half a pair as a direct target, and a whole one
    page = type0Page(@"BT /F1 10 Tf <00010002> Tj ET", @"[]",
        @"2 beginbfchar <0001> <D83D> <0002> <D83DDE00> endbfchar", nil);
    STRING(page, @"\uFFFD\U0001F600");

    // a target has at most 512 bytes
    NSString *longest = repeated(@"0041", 256), *tooLong = repeated(@"0041", 257);
    page = type0Page(@"BT /F1 10 Tf <000100020003> Tj ET", @"[]", [NSString stringWithFormat:
        @"2 beginbfchar <0001> <%@> <0002> <%@> endbfchar 1 beginbfrange <0003> <0003> <%@> endbfrange",
        longest, tooLong, tooLong], nil);
    STRING(page, [repeated(@"A", 256) stringByAppendingString:@"\uFFFD\uFFFD"]);

    // two fonts with one ToUnicode stream
    NSString *show = @"BT /F1 10 Tf (a) Tj /F2 10 Tf (a) Tj ET";
    page = pageWith(show, @"/Font << /F1 5 0 R /F2 6 0 R >>", NO, [NSArray arrayWithObjects:
        font(@"/ToUnicode 7 0 R"), font(@"/ToUnicode 7 0 R"), stream(@"", @"1 beginbfchar <61> <0042> endbfchar"), nil]);
    STRING(page, @"BB");

    page = pageWith(@"BT /F1 10 Tf (a) Tj ET", @"/Font << /F1 5 0 R >>", NO, [NSArray arrayWithObject:
        @"<< /Type /Font /Subtype /Type1 /BaseFont /ABCDEF+Symbol /FirstChar 97 /Widths [500] >>"]);
    STRING(page, @"\uFFFD");
}

// The second glyph shows which width the first one got: that of /W (5) or of /DW (8).
static void checkWidths(int line, NSString *widths, NSString *list, BOOL used)
{
    PDFPage *page = type0Page(@"BT /F1 10 Tf 10 20 Td <00010001> Tj ET", widths,
        @"1 beginbfchar <0001> <0041> endbfchar", list);
    checkRect(line, page, 1, used ? 15 : 18, 18, used ? 5 : 8, 10);
}

// The widths that the /W arrays of a page set are limited to 1048576.
static void testWidthLimit(void)
{
    NSString *list = [NSString stringWithFormat:@"[%@]", repeated(@"500 ", 1000)];
    checkWidths(__LINE__, [NSString stringWithFormat:@"[%@]", repeated(@"1 8 0 R ", 1000)], list, YES);
    checkWidths(__LINE__, [NSString stringWithFormat:@"[%@]", repeated(@"1 8 0 R ", 8192)], list, NO);
    checkWidths(__LINE__, [NSString stringWithFormat:@"[%@]", repeated(@"0 65535 500 ", 16)], nil, YES);
    checkWidths(__LINE__, [NSString stringWithFormat:@"[%@]", repeated(@"0 65535 500 ", 17)], nil, NO);
    checkWidths(__LINE__, [NSString stringWithFormat:@"[%@]", repeated(@"0 65535 500 ", 5461)], nil, NO);

    // the sum is over all fonts of the page
    NSMutableArray *extra = [NSMutableArray array];
    for (int i = 0; i < 2; i++) {
        [extra addObject:[NSString stringWithFormat:@"<< /Type /Font /Subtype /Type0 /BaseFont /X /Encoding /Identity-H "
            @"/DescendantFonts [%d 0 R] /ToUnicode 9 0 R >>", 7 + i]];
    }
    for (int i = 0; i < 2; i++) {
        [extra addObject:[NSString stringWithFormat:@"<< /Type /Font /Subtype /CIDFontType2 /DW 800 /W [%@] >>",
            repeated(@"0 65535 500 ", 10)]];
    }
    [extra addObject:stream(@"", @"1 beginbfchar <0001> <0041> endbfchar")];
    PDFPage *page = pageWith(@"BT /F1 10 Tf 10 20 Td <0001> Tj /F2 10 Tf <00010001> Tj ET",
        @"/Font << /F1 5 0 R /F2 6 0 R >>", NO, extra);
    STRING(page, @"AAA");
    RECT(page, 1, 15, 17.5, 8, 10);
    RECT(page, 2, 23, 17.5, 8, 10);
}

static void testLayout(void)
{
    PDFPage *page = textPage(@"BT /F1 10 Tf 10 20 Td [(AB) -500 (C) -100 (D)] TJ ET");
    STRING(page, @"AB CD");
    RECT(page, 2, 20, 18, 5, 10);
    RECT(page, 4, 31, 18, 5, 10);

    // character and word spacing are no gaps between words
    page = textPage(@"BT /F1 10 Tf 10 20 Td 2 Tc (HEADING) Tj ET");
    STRING(page, @"HEADING");
    RECT(page, 1, 17, 18, 5, 10);

    page = pageWith(@"BT /F1 10 Tf 5 Tw (a b) Tj ET", @"/Font << /F1 5 0 R >>", NO,
        [NSArray arrayWithObject:font(@"/Encoding << /Differences [32 /x] >>")]);
    STRING(page, @"axb");

    // a gap is measured by the size along the writing direction
    page = textPage(@"BT /F1 10 Tf 50 Tz [(AB) -250 (CD)] TJ ET");
    STRING(page, @"AB CD");

    page = textPage(@"BT /F1 10 Tf 12 TL 10 40 Td (ab) Tj T* (cd) Tj (ef) ' 0 0 (gh) \" ET");
    STRING(page, @"ab\ncd\nef\ngh");
    RECT(page, 2, 20, 38, 0, 10);
    RECT(page, 3, 10, 26, 5, 10);
    RECT(page, 10, 15, 2, 5, 10);

    page = textPage(@"BT /F1 10 Tf 200 Tz 1 Tc 3 Tw 2 Ts 10 20 Td (A B) Tj ET");
    STRING(page, @"A B");
    RECT(page, 0, 10, 20, 10, 10);
    RECT(page, 1, 22, 20, 5, 10);
    RECT(page, 2, 35, 20, 10, 10);

    page = textPage(@"BT /F1 10 Tf 0 1 -1 0 50 10 Tm (AB) Tj ET");
    STRING(page, @"AB");
    RECT(page, 0, 42, 10, 10, 5);
    RECT(page, 1, 42, 15, 10, 5);

    page = textPage(@"BI /W 1 /H 1 /CS /G /BPC 8 ID ( EI BT /F1 10 Tf 10 20 Td (a(b)c) Tj ET");
    STRING(page, @"a(b)c");

    page = pageWith(@"BT /F1 10 Tf 10 20 Td (up) Tj ET", @"/Font << /F1 5 0 R >>", YES,
        [NSArray arrayWithObject:font(@"")]);
    STRING(page, @"up");

    page = textPage(@"10 10 5 5 re f");
    STRING(page, @"");
    RECT(page, 0, 0, 0, 0, 0);

    page = textPage(@"BT /F1 10 Tf 10 20 Td (drawn) Tj ET");
    unsigned char pixels[100 * 100 * 4];
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, 100, 100, 8, 400, space,
        (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    [page drawWithBox:kPDFDisplayBoxMediaBox toContext:context];
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    STRING(page, @"drawn");
}

// count forms from object 6 on, each drawing the next one as /N draws times.
static PDFPage *formChain(int count, int draws)
{
    NSMutableArray *extra = [NSMutableArray arrayWithObject:font(@"")];
    for (int i = 0; i < count; i++) {
        NSString *next = i + 1 < count ? [NSString stringWithFormat:@"/XObject << /N %d 0 R >>", 7 + i] : @"";
        NSString *entries = [NSString stringWithFormat:
            @"/Type /XObject /Subtype /Form /BBox [0 0 100 100] /Resources << /Font << /F1 5 0 R >> %@ >>", next];
        NSString *content = [NSString stringWithFormat:@"BT /F1 10 Tf (%c) Tj ET %@", 'A' + (draws > 1 ? 0 : i),
            repeated(@"/N Do ", draws)];
        [extra addObject:stream(entries, content)];
    }
    return pageWith(@"/N Do", @"/XObject << /N 6 0 R >>", NO, extra);
}

static void testForms(void)
{
    NSString *form = stream(@"/Type /XObject /Subtype /Form /BBox [0 0 100 100] /Matrix [1 0 0 1 5 0]",
        @"BT /F1 10 Tf (x) Tj ET");
    PDFPage *page = pageWith(@"q 1 0 0 1 10 20 cm /Fm Do Q q 1 0 0 1 10 40 cm /Fm Do Q",
        @"/Font << /F1 5 0 R >> /XObject << /Fm 6 0 R >>", NO, [NSArray arrayWithObjects:font(@""), form, nil]);
    STRING(page, @"x\nx");
    RECT(page, 0, 15, 18, 5, 10);
    RECT(page, 2, 15, 38, 5, 10);

    STRING(formChain(1, 1), @"A");
    NSString *self_ = stream(@"/Type /XObject /Subtype /Form /BBox [0 0 100 100]", @"BT /F1 10 Tf (s) Tj ET /Me Do");
    page = pageWith(@"/Me Do", @"/Font << /F1 5 0 R >> /XObject << /Me 6 0 R >>", NO,
        [NSArray arrayWithObjects:font(@""), self_, nil]);
    STRING(page, @"s");

    // 64 MB of forms: the 65th draw of a form of 1 MB is one too many
    NSString *large = stream(@"/Type /XObject /Subtype /Form /BBox [0 0 100 100]",
        [@"BT /F1 10 Tf (a) Tj ET" stringByPaddingToLength:1 << 20 withString:@" " startingAtIndex:0]);
    page = pageWith(repeated(@"/Fm Do ", 100), @"/Font << /F1 5 0 R >> /XObject << /Fm 6 0 R >>", NO,
        [NSArray arrayWithObjects:font(@""), large, nil]);
    STRING(page, repeated(@"a", 64));

    // the depth limit of 16, then the limit of 4096 forms
    STRING(formChain(20, 1), @"ABCDEFGHIJKLMNOP");
    STRING(formChain(30, 2), repeated(@"A", 4096));
}

static void testLimits(void)
{
    // 250000 operators
    PDFPage *page = textPage([NSString stringWithFormat:@"BT /F1 10 Tf (a) Tj ET %@ BT (b) Tj ET",
        repeated(@"q Q ", 125000)]);
    STRING(page, @"a");

    // 200000 characters
    page = textPage([NSString stringWithFormat:@"BT /F1 10 Tf (%@) Tj ET", repeated(@"a", 200010)]);
    STRING(page, repeated(@"a", 200000));

    // 256 fonts
    NSMutableString *names = [NSMutableString stringWithString:@"/Font << "];
    NSMutableString *content = [NSMutableString stringWithString:@"BT "];
    NSMutableArray *fonts = [NSMutableArray array];
    for (int i = 0; i < 257; i++) {
        [names appendFormat:@"/F%d %d 0 R ", i, 5 + i];
        [content appendFormat:@"/F%d 10 Tf (a) Tj ", i];
        [fonts addObject:font(@"")];
    }
    [names appendString:@">>"];
    [content appendString:@"ET"];
    STRING(pageWith(content, names, NO, fonts), [repeated(@"a", 256) stringByAppendingString:@"\uFFFD"]);

    // 8192 ranges in a CMap. The entries of a block are read from the last one, so of the block
    // from <1FA5> (8101) to <2001> (8193) the first 92 fit and <1FA5> is left out.
    NSMutableString *cmap = [NSMutableString string];
    for (int code = 1; code <= 8193; code++) {
        if (code % 100 == 1)
            [cmap appendString:@"beginbfrange\n"];
        [cmap appendFormat:@"<%04X> <%04X> <0041>\n", code, code];
        if (code % 100 == 0 || code == 8193)
            [cmap appendString:@"endbfrange\n"];
    }
    STRING(type0Page(@"BT /F1 10 Tf <20011FA5> Tj ET", @"[]", cmap, nil), @"A\uFFFD");

    // 65536 bfchar entries: after 65535 of other codes, <0001> fits and <0002> does not
    cmap = [NSMutableString string];
    for (int i = 0; i < 65535; i++) {
        if (i % 100 == 0)
            [cmap appendString:@"beginbfchar\n"];
        [cmap appendFormat:@"<%06X> <0041>\n", 0x10000 + i];
        if (i % 100 == 99 || i == 65534)
            [cmap appendString:@"endbfchar\n"];
    }
    [cmap appendString:@"1 beginbfchar <0001> <0041> endbfchar 1 beginbfchar <0002> <0042> endbfchar"];
    STRING(type0Page(@"BT /F1 10 Tf <00010002> Tj ET", @"[]", cmap, nil), @"A\uFFFD");
}

int main(void)
{
    struct rlimit core = {0, 0};
    setrlimit(RLIMIT_CORE, &core);
    setvbuf(stdout, NULL, _IONBF, 0);
    alarm(50);
    void (*tests[])(void) = { testEncodings, testType0, testCMapValues, testWidthLimit, testLayout, testForms, testLimits };
    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        @autoreleasepool {
            tests[i]();
        }
    }
    if (failures != 0) {
        printf("FAIL: pdfkit text, %d failures\n", failures);
        return 1;
    }
    printf("pdfkit text passed\n");
    return 0;
}
