// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Guest test for the sizes of PDFView's layout: rowSizeForPage: and the private contentSizeWithCurrentPage: of
// -PDFLayout. The numbers were observed on macOS 26.7.3 (x86_64) for these three pages. Not covered: the width of a
// book, and where on the document view the pages are. Needs a display server.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <stdio.h>

static int g_failures = 0;
static PDFView *view;
static PDFDocument *document;

@interface NSObject (LayoutSize)
- (NSSize)contentSizeWithCurrentPage:(PDFPage *)page;
@end

static void checkSize(int line, NSSize got, CGFloat width, CGFloat height)
{
    if (fabs(got.width - width) > 0.001 || fabs(got.height - height) > 0.001) {
        printf("FAIL line %d: %g x %g, not %g x %g\n", line, got.width, got.height, width, height);
        g_failures++;
    }
}
#define ROW(i, w, h) checkSize(__LINE__, [view rowSizeForPage:[document pageAtIndex:i]], w, h)
#define CONTENT(i, w, h) checkSize(__LINE__, [(id)[view PDFLayout] contentSizeWithCurrentPage:[document pageAtIndex:i]], w, h)

// Pages of 200x300, 410x250 and 120x700 points.
static PDFDocument *threePages(void)
{
    NSMutableData *data = [NSMutableData data];
    CGDataConsumerRef consumer = CGDataConsumerCreateWithCFData((CFMutableDataRef)data);
    CGRect boxes[3] = {{{0, 0}, {200, 300}}, {{0, 0}, {410, 250}}, {{0, 0}, {120, 700}}};
    CGContextRef context = CGPDFContextCreate(consumer, &boxes[0], NULL);
    for (int i = 0; i < 3; i++) {
        CGContextBeginPage(context, &boxes[i]);
        CGContextFillRect(context, CGRectMake(20, 20, 50, 50));
        CGContextEndPage(context);
    }
    CGPDFContextClose(context);
    CGContextRelease(context);
    CGDataConsumerRelease(consumer);
    return [[[PDFDocument alloc] initWithData:data] autorelease];
}

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 500, 600)] autorelease];
        document = threePages();
        if ([document pageCount] != 3) {
            printf("FAIL: the test document has not three pages\n");
            return 1;
        }
        id layout = [view PDFLayout];
        checkSize(__LINE__, [layout contentSizeWithCurrentPage:[document pageAtIndex:0]], 0, 0);
        [view setDocument:document];
        [view setAutoScales:NO];
        [view setScaleFactor:1.0];
        checkSize(__LINE__, [layout contentSizeWithCurrentPage:nil], 0, 0);

        [view setDisplayMode:kPDFDisplaySinglePage];
        ROW(0, 216, 319); CONTENT(0, 216, 319); CONTENT(1, 426, 269); CONTENT(2, 136, 719);
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        ROW(0, 418, 309.5); ROW(1, 418, 259.5); ROW(2, 418, 709.5);
        CONTENT(0, 418, 1279); CONTENT(2, 418, 1279);
        [view setDisplayMode:kPDFDisplayTwoUp];
        ROW(0, 634, 319); CONTENT(1, 634, 319); CONTENT(2, 136, 719);
        [view setDisplayMode:kPDFDisplayTwoUpContinuous];
        ROW(0, 836, 309.5); ROW(2, 836, 709.5); CONTENT(0, 836, 1029);

        // rows are scaled, the content size is not
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        [view setScaleFactor:2.0];
        ROW(0, 836, 619); CONTENT(0, 418, 1279);
        [view setScaleFactor:1.0];

        [view setDisplaysPageBreaks:NO];
        ROW(0, 410, 300); CONTENT(0, 410, 1250);
        [view setDisplayMode:kPDFDisplaySinglePage];
        ROW(0, 200, 300); CONTENT(1, 410, 250);
        [view setDisplaysPageBreaks:YES];

        [view setPageBreakMargins:NSEdgeInsetsMake(1, 20, 300, 4000)];
        ROW(0, 8240, 902); CONTENT(1, 8450, 852);
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        ROW(1, 4430, 551); CONTENT(1, 4430, 2153);

        [view setPageBreakMargins:NSEdgeInsetsMake(4, 4, 4, 4)];
        ROW(0, 418, 308); CONTENT(0, 418, 1274);
        // side by side: a page's row is as wide as all pages and as high as the page
        [view setDisplayDirection:kPDFDisplayDirectionHorizontal];
        ROW(0, 754, 308); ROW(1, 754, 258); ROW(2, 754, 708); CONTENT(1, 754, 708);
        [view setDisplayDirection:kPDFDisplayDirectionVertical];
        [view setDisplayMode:kPDFDisplayTwoUpContinuous];
        [view setDisplaysAsBook:YES];
        // only the heights of a book: its width on macOS is another one
        checkSize(__LINE__, NSMakeSize(0, [layout contentSizeWithCurrentPage:[document pageAtIndex:1]].height), 0, 1024);
        [view setDisplaysAsBook:NO];
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        [[document pageAtIndex:0] setRotation:90];
        ROW(0, 418, 208); CONTENT(0, 418, 1174);
        // auto scaling in a continuous mode: the view's width, 500, over the row's, 418
        [view setAutoScales:YES];
        if (fabs([view scaleFactor] - 500.0 / 418.0) > 0.001) {
            printf("FAIL line %d: scale %g\n", __LINE__, [view scaleFactor]);
            g_failures++;
        }
        ROW(0, 500, 208 * 500.0 / 418.0); ROW(2, 500, 708 * 500.0 / 418.0); CONTENT(0, 418, 1174);
    }

    if (g_failures > 0) {
        printf("FAILED %d\n", g_failures);
        return 1;
    }
    printf("PASS: pdfkit_view_layout\n");
    return 0;
}
