// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework PDFKit -lobjc
// Guest test for the private PDFView methods Preview calls. The values are observed on macOS 26.7.3, except the counts of the page and visible pages notifications, which follow setDocument: here. Needs a display server.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_NEAR(a, b) CHECK(fabs((double)(a) - (double)(b)) < 0.001)

@interface CountingPDFView : PDFView
{
@public
    int setCalls;
}
@end
@implementation CountingPDFView
- (void)setDocument:(PDFDocument *)document
{
    setCalls++;
    [super setDocument:document];
}
@end

// A PDF of two empty pages. The offsets of the cross reference table are those of the text before them.
static NSData *twoPagePDF(void)
{
    NSArray *objects = [NSArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R >>",
        @"<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 300] >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 300] >>",
        nil];
    NSMutableString *text = [NSMutableString stringWithString:@"%PDF-1.4\n"];
    NSMutableString *table = [NSMutableString stringWithFormat:@"xref\n0 %lu\n0000000000 65535 f \n", (unsigned long)[objects count] + 1];
    for (NSUInteger i = 0; i < [objects count]; i++) {
        [table appendFormat:@"%010lu 00000 n \n", (unsigned long)[text length]];
        [text appendFormat:@"%lu 0 obj\n%@\nendobj\n", (unsigned long)i + 1, [objects objectAtIndex:i]];
    }
    NSUInteger xref = [text length];
    [text appendString:table];
    [text appendFormat:@"trailer\n<< /Size %lu /Root 1 0 R >>\nstartxref\n%lu\n%%%%EOF\n", (unsigned long)[objects count] + 1, (unsigned long)xref];
    return [text dataUsingEncoding:NSASCIIStringEncoding];
}

static void checkFactors(PDFView *view)
{
    CHECK_NEAR([view autoScaleFactorForPageWithSize:NSMakeSize(200, 300)], 2.0);
    CHECK_NEAR([view autoScaleFactorForPageWithSize:NSMakeSize(400, 300)], 1.0);
    CHECK_NEAR([view autoScaleFactorForPageWithSize:NSMakeSize(1000, 1000)], 0.4);
}

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];

        CountingPDFView *view = [[[CountingPDFView alloc] initWithFrame:NSMakeRect(0, 0, 400, 500)] autorelease];
        __block int documentN = 0, pageN = 0, visibleN = 0;
        NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
        id o1 = [center addObserverForName:PDFViewDocumentChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; documentN++; }];
        id o2 = [center addObserverForName:PDFViewPageChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; pageN++; }];
        id o3 = [center addObserverForName:PDFViewVisiblePagesChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; visibleN++; }];

        NSEdgeInsets margins = [view documentMargins];
        CHECK(margins.top == 0 && margins.left == 0 && margins.bottom == 0 && margins.right == 0);
        [view setDocumentMargins:NSEdgeInsetsMake(1, 2, 3, 4)];
        margins = [view documentMargins];
        CHECK(margins.top == 1 && margins.left == 2 && margins.bottom == 3 && margins.right == 4);

        checkFactors(view);

        PDFDocument *document = [[[PDFDocument alloc] initWithData:twoPagePDF()] autorelease];
        CHECK([document pageCount] == 2);

        NSDate *start = [NSDate date];
        [view setDocument:document waitDuration:2.0];
        CHECK(-[start timeIntervalSinceNow] < 1.0);
        CHECK([view document] == document && [view currentPage] == [document pageAtIndex:0]);
        CHECK(view->setCalls == 0);
        CHECK(documentN == 1 && pageN == 1 && visibleN == 1);
        checkFactors(view);

        [view setDocument:nil waitDuration:0];
        CHECK([view document] == nil && [view currentPage] == nil);
        CHECK(view->setCalls == 0);
        CHECK(documentN == 2 && pageN == 2 && visibleN == 2);

        // setDocument: itself still reaches the override.
        [view setDocument:document];
        CHECK(view->setCalls == 1 && documentN == 3);

        [center removeObserver:o1]; [center removeObserver:o2]; [center removeObserver:o3];
    }

    if (g_failures > 0) {
        printf("FAILED %d\n", g_failures);
        return 1;
    }
    printf("PASS: pdfkit_view_preview\n");
    return 0;
}
