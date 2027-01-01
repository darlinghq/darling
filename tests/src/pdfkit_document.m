// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreGraphics -framework PDFKit
// Guest regression test for PDFDocument and PDFPage backed by CoreGraphics.
// Covers missing/corrupt URLs, nil/empty data, valid %PDF-1.4 via URL and data,
// documentAttributes (strings, keyword array, dates), version, page lifecycle,
// bounds/rotation/drawWithBox:toContext:, weak document, custom pageClass,
// PDFDestination interop, and an encrypted ISO 32000-1 R2 PDF.
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

@interface TestCustomPDFPage : PDFPage
@end

@implementation TestCustomPDFPage
@end

@interface TestCustomPDFDocument : PDFDocument
@end

@implementation TestCustomPDFDocument
- (Class)pageClass
{
    return [TestCustomPDFPage class];
}
@end

static NSString *g_count = @"1";
static NSString *g_keywords = @"alpha, beta; gamma";

static NSData *buildSamplePDF(BOOL encrypted)
{
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R >>",
        [NSString stringWithFormat:@"<< /Type /Pages /Kids [3 0 R] /Count %@ >>", g_count],
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Rotate 90 >>",
        nil];
    if (encrypted) {
        // Standard security handler, revision 2 (40-bit RC4), user "secret", owner "owner", P = -4.
        [objects addObject:@"<< /Filter /Standard /V 1 /R 2 /P -4 "
            "/O <92FE0F4454AD4C9644693F33C07CB54F587DCE1E2682FE9ECEA6107A1EF630DD> "
            "/U <A2D98DD93474875EC95C60445C51FE1DF35FFAAC7DA1BACA629058B1C08A8E39> >>"];
    } else {
        [objects addObject:[NSString stringWithFormat:@"<< /Title (Sample Title) /Author (Alice) /Subject (Testing) "
            "/Creator (UnitTest) /Producer (DarlingPDFTest) /Keywords (%@) "
            "/CreationDate (D:20240315132435Z) /ModDate (D:20240316000000Z) >>", g_keywords]];
    }

    NSMutableData *data = [NSMutableData dataWithData:[@"%PDF-1.4\n" dataUsingEncoding:NSASCIIStringEncoding]];
    NSMutableArray *offsets = [NSMutableArray array];
    for (NSUInteger i = 0; i < [objects count]; i++) {
        [offsets addObject:[NSNumber numberWithUnsignedInteger:[data length]]];
        [data appendData:[[NSString stringWithFormat:@"%lu 0 obj\n%@\nendobj\n",
            (unsigned long)(i + 1), [objects objectAtIndex:i]]
            dataUsingEncoding:NSASCIIStringEncoding]];
    }
    NSUInteger xref = [data length];
    [data appendData:[[NSString stringWithFormat:@"xref\n0 %lu\n0000000000 65535 f \n",
        (unsigned long)([objects count] + 1)] dataUsingEncoding:NSASCIIStringEncoding]];
    for (NSNumber *offset in offsets) {
        [data appendData:[[NSString stringWithFormat:@"%010lu 00000 n \n",
            (unsigned long)[offset unsignedLongValue]] dataUsingEncoding:NSASCIIStringEncoding]];
    }
    NSString *trailerExtra = encrypted
        ? @"/Encrypt 4 0 R /ID [<000102030405060708090A0B0C0D0E0F> <000102030405060708090A0B0C0D0E0F>]"
        : @"/Info 4 0 R";
    [data appendData:[[NSString stringWithFormat:@"trailer\n<< /Size %lu /Root 1 0 R %@ >>\nstartxref\n%lu\n%%%%EOF\n",
        (unsigned long)([objects count] + 1), trailerExtra, (unsigned long)xref]
        dataUsingEncoding:NSASCIIStringEncoding]];
    return data;
}

// MediaBox [10 20 210 120] with a red 50x30 rectangle in its lower left corner. The
// rotations are what follows /Rotate in the page tree node and in the page, or nil.
static NSData *buildFilledPDF(NSString *treeRotate, NSString *pageRotate)
{
    NSString *content = @"1 0 0 rg 10 20 50 30 re f\n";
    NSArray *objects = [NSArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R >>",
        [NSString stringWithFormat:@"<< /Type /Pages /Kids [3 0 R] /Count 1 %@ >>",
            treeRotate ? [@"/Rotate " stringByAppendingString:treeRotate] : @""],
        [NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /MediaBox [10 20 210 120] /Contents 4 0 R %@ >>",
            pageRotate ? [@"/Rotate " stringByAppendingString:pageRotate] : @""],
        [NSString stringWithFormat:@"<< /Length %lu >>\nstream\n%@endstream", (unsigned long)[content length], content],
        nil];
    NSMutableData *data = [NSMutableData dataWithData:[@"%PDF-1.4\n" dataUsingEncoding:NSASCIIStringEncoding]];
    NSMutableString *table = [NSMutableString stringWithString:@"xref\n0 5\n0000000000 65535 f \n"];
    for (NSUInteger i = 0; i < [objects count]; i++) {
        [table appendFormat:@"%010lu 00000 n \n", (unsigned long)[data length]];
        [data appendData:[[NSString stringWithFormat:@"%lu 0 obj\n%@\nendobj\n",
            (unsigned long)(i + 1), [objects objectAtIndex:i]] dataUsingEncoding:NSASCIIStringEncoding]];
    }
    NSUInteger xref = [data length];
    [data appendData:[[NSString stringWithFormat:@"%@trailer\n<< /Size 5 /Root 1 0 R >>\nstartxref\n%lu\n%%%%EOF\n",
        table, (unsigned long)xref] dataUsingEncoding:NSASCIIStringEncoding]];
    return data;
}

static void checkRedRect(PDFPage *page, int left, int right, int bottom, int top)
{
    static unsigned char pixels[300 * 300 * 4];
    memset(pixels, 0, sizeof(pixels));
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(pixels, 300, 300, 8, 300 * 4, cs, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    [page drawWithBox:kPDFDisplayBoxMediaBox toContext:ctx];
    int x0 = 300, x1 = -1, y0 = 300, y1 = -1;
    for (int row = 0; row < 300; row++) {
        for (int x = 0; x < 300; x++) {
            const unsigned char *p = pixels + (row * 300 + x) * 4;
            int y = 299 - row;
            if (p[3] > 200 && p[0] > 200 && p[1] < 60) {
                x0 = x < x0 ? x : x0;
                x1 = x > x1 ? x : x1;
                y0 = y < y0 ? y : y0;
                y1 = y > y1 ? y : y1;
            }
        }
    }
    CGContextRelease(ctx);
    if (x0 != left || x1 != right || y0 != bottom || y1 != top) {
        printf("FAIL red rectangle at x %d..%d y %d..%d, expected %d..%d %d..%d\n", x0, x1, y0, y1, left, right, bottom, top);
        g_failures++;
    }
}

static BOOL pageDocumentIs(PDFPage *page, PDFDocument *expected)
{
    @autoreleasepool {
        return page.document == expected;
    }
}

static void verifyValidDocument(PDFDocument *doc, NSURL *expectedURL)
{
    CHECK(doc != nil);
    if (!doc)
        return;
    CHECK(expectedURL ? [doc.documentURL isEqual:expectedURL] : (doc.documentURL == nil));
    CHECK(doc.documentRef != NULL);
    CHECK(doc.majorVersion == 1);
    CHECK(doc.minorVersion == 4);
    CHECK(doc.pageCount == 1);
    CHECK(!doc.isEncrypted);
    CHECK(!doc.isLocked);
    CHECK(doc.allowsCopying);
    CHECK(doc.allowsPrinting);
    CHECK([doc unlockWithPassword:@"ignored"]);

    NSDictionary *attrs = doc.documentAttributes;
    CHECK([[attrs objectForKey:PDFDocumentTitleAttribute] isEqualToString:@"Sample Title"]);
    CHECK([[attrs objectForKey:PDFDocumentAuthorAttribute] isEqualToString:@"Alice"]);
    CHECK([[attrs objectForKey:PDFDocumentSubjectAttribute] isEqualToString:@"Testing"]);
    CHECK([[attrs objectForKey:PDFDocumentCreatorAttribute] isEqualToString:@"UnitTest"]);
    CHECK([[attrs objectForKey:PDFDocumentProducerAttribute] isEqualToString:@"DarlingPDFTest"]);
    NSArray *keywords = [attrs objectForKey:PDFDocumentKeywordsAttribute];
    NSArray *expectedKeywords = [NSArray arrayWithObjects:@"alpha", @"beta", @"gamma", nil];
    CHECK([keywords isEqualToArray:expectedKeywords]);
    CHECK([[attrs objectForKey:PDFDocumentCreationDateAttribute] isKindOfClass:[NSDate class]]);
    CHECK([[attrs objectForKey:PDFDocumentModificationDateAttribute] isKindOfClass:[NSDate class]]);

    PDFPage *page = [doc pageAtIndex:0];
    CHECK(page != nil);
    CHECK([doc pageAtIndex:0] == page);
    CHECK([doc pageAtIndex:1] == nil);
    CHECK([doc pageAtIndex:NSUIntegerMax] == nil);
    CHECK([doc indexForPage:page] == 0);
    PDFPage *nilPage = nil;
    CHECK([doc indexForPage:nilPage] == NSNotFound);
    PDFPage *orphanPage = [[PDFPage alloc] init];
    CHECK([doc indexForPage:orphanPage] == NSNotFound);
    [orphanPage release];

    CHECK(page.pageRef != NULL);
    CHECK(pageDocumentIs(page, doc));
    CHECK([page.label isEqualToString:@"1"]);

    CGRect media = [page boundsForBox:kPDFDisplayBoxMediaBox];
    CHECK(media.origin.x == 0 && media.origin.y == 0 && media.size.width == 200 && media.size.height == 100);
    CHECK(page.rotation == 90);
    page.rotation = -90;
    CHECK(page.rotation == 270);
    // QUIRK test: other angles go to the nearest multiple of 90, halfway cases upwards.
    const NSInteger angles[][2] = { { 44, 0 }, { 45, 90 }, { 135, 180 }, { -45, 0 }, { -46, 270 }, { 359, 0 }, { 450, 90 } };
    for (size_t i = 0; i < sizeof(angles) / sizeof(angles[0]); i++) {
        page.rotation = angles[i][0];
        CHECK(page.rotation == angles[i][1]);
    }

    BOOL threw = NO;
    @try {
        [page boundsForBox:(PDFDisplayBox)9];
    } @catch (NSException *ex) {
        threw = [[ex name] isEqualToString:NSRangeException];
    }
    CHECK(threw);

    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, 16, 16, 8, 64, cs, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    CHECK(ctx != NULL);
    if (ctx != NULL) {
        [page drawWithBox:kPDFDisplayBoxMediaBox toContext:ctx];
        CGContextRelease(ctx);
    }

    PDFDestination *dest = [[PDFDestination alloc] initWithPage:page atPoint:CGPointMake(10, 20)];
    CHECK(dest != nil && dest.page == page && dest.point.x == 10 && dest.point.y == 20);
    [dest release];
}

static BOOL delegateIs(PDFDocument *doc, id expected)
{
    @autoreleasepool {
        return doc.delegate == expected;
    }
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);

    @autoreleasepool {
        // 1. Empty and invalid inputs.
        PDFDocument *empty = [[PDFDocument alloc] init];
        CHECK(empty != nil && empty.pageCount == 0 && empty.documentRef == NULL);
        CHECK(empty.majorVersion == 0 && empty.minorVersion == 0);
        CHECK(!empty.isEncrypted && !empty.isLocked && !empty.allowsCopying && !empty.allowsPrinting);
        CHECK(empty.documentAttributes != nil && [empty.documentAttributes count] == 0);
        PDFPage *blank = [[PDFPage alloc] init];
        CGRect letter = [blank boundsForBox:kPDFDisplayBoxCropBox];
        CHECK(letter.size.width == 612 && letter.size.height == 792);
        CHECK(blank.label == nil);
        [blank release];
        NSObject *delegateObj = [[NSObject alloc] init];
        empty.delegate = delegateObj;
        CHECK(delegateIs(empty, delegateObj));
        [delegateObj release];
        CHECK(delegateIs(empty, nil));
        [empty release];

        NSURL *nilURL = nil;
        NSData *nilData = nil;
        CHECK([[PDFDocument alloc] initWithURL:nilURL] == nil);
        CHECK([[PDFDocument alloc] initWithData:nilData] == nil);
        CHECK([[PDFDocument alloc] initWithData:[NSData data]] == nil);

        // 2. Valid PDF via isolated temp URL, missing file, and corrupt file.
        char tmpl[] = "/tmp/pdfkit-doc-test-XXXXXX";
        char *dir = mkdtemp(tmpl);
        CHECK(dir != NULL);
        if (dir != NULL) {
            NSString *dirStr = [NSString stringWithUTF8String:dir];
            NSFileManager *fm = [NSFileManager defaultManager];
            NSString *pdfPath = [dirStr stringByAppendingPathComponent:@"sample.pdf"];
            NSString *badPath = [dirStr stringByAppendingPathComponent:@"corrupt.pdf"];
            NSString *missingPath = [dirStr stringByAppendingPathComponent:@"missing.pdf"];
            NSURL *pdfURL = [NSURL fileURLWithPath:pdfPath];
            NSURL *badURL = [NSURL fileURLWithPath:badPath];
            NSURL *missingURL = [NSURL fileURLWithPath:missingPath];
            NSData *sampleData = buildSamplePDF(NO);
            CHECK([sampleData writeToFile:pdfPath atomically:YES]);
            CHECK([[@"not a pdf at all" dataUsingEncoding:NSASCIIStringEncoding] writeToFile:badPath atomically:YES]);

            CHECK([[PDFDocument alloc] initWithURL:missingURL] == nil);
            CHECK([[PDFDocument alloc] initWithURL:badURL] == nil);

            PDFDocument *urlDoc = [[PDFDocument alloc] initWithURL:pdfURL];
            verifyValidDocument(urlDoc, pdfURL);
            NSDictionary *customAttrs = [NSDictionary dictionaryWithObject:@"Override" forKey:PDFDocumentTitleAttribute];
            urlDoc.documentAttributes = customAttrs;
            CHECK([[[urlDoc documentAttributes] objectForKey:PDFDocumentTitleAttribute] isEqualToString:@"Override"]);
            urlDoc.documentAttributes = [urlDoc documentAttributes];
            CHECK([[[urlDoc documentAttributes] objectForKey:PDFDocumentTitleAttribute] isEqualToString:@"Override"]);
            urlDoc.documentAttributes = nil;
            CHECK([[urlDoc.documentAttributes objectForKey:PDFDocumentTitleAttribute] isEqualToString:@"Sample Title"]);
            PDFPage *retainedPage = [[urlDoc pageAtIndex:0] retain];
            [urlDoc release];
            CHECK(pageDocumentIs(retainedPage, nil));
            [retainedPage release];

            NSMutableData *mutData = [sampleData mutableCopy];
            PDFDocument *dataDoc = [[PDFDocument alloc] initWithData:mutData];
            [mutData setLength:0];
            [mutData release];
            verifyValidDocument(dataDoc, nil);
            [dataDoc release];

            TestCustomPDFDocument *customDoc = [[TestCustomPDFDocument alloc] initWithData:sampleData];
            CHECK(customDoc != nil);
            CHECK([[customDoc pageAtIndex:0] isKindOfClass:[TestCustomPDFPage class]]);
            [customDoc release];

            if ([dirStr hasPrefix:@"/tmp/pdfkit-doc-test-"])
                [fm removeItemAtPath:dirStr error:NULL];
        }

        // A /Count that the page tree cannot hold: no document.
        for (NSString *count in [NSArray arrayWithObjects:@"-1", @"2000000000", nil]) {
            g_count = count;
            CHECK([[PDFDocument alloc] initWithData:buildSamplePDF(NO)] == nil);
            g_count = @"1";
        }

        // Drawing puts the box at the origin and applies the rotation (positions as on macOS 10.14.4).
        {
            NSData *filled = buildFilledPDF(nil, nil);
            PDFDocument *filledDoc = [[PDFDocument alloc] initWithData:filled];
            PDFPage *filledPage = [filledDoc pageAtIndex:0];
            checkRedRect(filledPage, 0, 49, 0, 29);
            filledPage.rotation = 90;
            checkRedRect(filledPage, 0, 29, 150, 199);
            [filledDoc release];
        }

        // QUIRK test: a page's /Rotate goes to the nearest multiple of 90 as -setRotation: does,
        // the page is drawn that way, and an entry that is not an integer is passed over
        // (values as on macOS 26.7.3).
        {
            const struct {
                NSString *tree;
                NSString *page;
                int rotation;
            } cases[] = {
                { nil, nil, 0 }, { nil, @"45", 90 }, { nil, @"-45", 0 }, { nil, @"-46", 270 },
                { nil, @"91", 90 }, { nil, @"450", 90 }, { nil, @"89.9", 0 },
#if __LP64__
                // beyond int; only the 64-bit parser keeps such a number (measured 64-bit)
                { nil, @"2147483648", 0 },
#endif
                { @"45", nil, 90 }, { @"90", @"45.5", 90 }, { @"180", @"null", 180 }, { @"90", @"0", 0 },
            };
            for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
                PDFDocument *turned = [[PDFDocument alloc] initWithData:buildFilledPDF(cases[i].tree, cases[i].page)];
                PDFPage *turnedPage = [turned pageAtIndex:0];
                if (turnedPage == nil || turnedPage.rotation != cases[i].rotation) {
                    printf("FAIL /Rotate case %d: rotation %d\n", (int)i, (int)turnedPage.rotation);
                    g_failures++;
                } else if (cases[i].rotation == 90) {
                    checkRedRect(turnedPage, 0, 29, 150, 199);
                } else if (cases[i].rotation == 0) {
                    checkRedRect(turnedPage, 0, 49, 0, 29);
                }
                [turned release];
            }
        }

        // 3. Encrypted ISO 32000-1 R2 PDF: locked until its password is given.
        NSData *encData = buildSamplePDF(YES);
        PDFDocument *encDoc = [[PDFDocument alloc] initWithData:encData];
        CHECK(encDoc != nil);
        if (encDoc != nil) {
            CHECK(encDoc.isEncrypted);
            CHECK(encDoc.isLocked);
            CHECK(!encDoc.allowsCopying);
            CHECK(!encDoc.allowsPrinting);
            CHECK(![encDoc unlockWithPassword:@"wrong"]);
            CHECK(encDoc.documentAttributes == nil);
            PDFPage *locked = [encDoc pageAtIndex:0];
            CHECK(locked.label == nil);
            CGRect lockedBounds = [locked boundsForBox:kPDFDisplayBoxMediaBox];
            CHECK(lockedBounds.size.width == 612 && lockedBounds.size.height == 792);
            CHECK([encDoc unlockWithPassword:@"secret"]);
            CHECK(!encDoc.isLocked);
            CHECK(encDoc.allowsCopying);
            CHECK(encDoc.allowsPrinting);
            CHECK([encDoc pageAtIndex:0] != nil);
            [encDoc release];
        }

        // More keywords than are read: the first ones are kept.
        g_keywords = [@"" stringByPaddingToLength:2 * 10001 withString:@"k," startingAtIndex:0];
        PDFDocument *many = [[PDFDocument alloc] initWithData:buildSamplePDF(NO)];
        CHECK([[many.documentAttributes objectForKey:PDFDocumentKeywordsAttribute] count] == 10000);
        [many release];
    }

    printf(g_failures ? "FAILED %d\n" : "PASS: pdfkit_document\n", g_failures);
    return g_failures != 0;
}
