// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework PDFKit -lobjc
// Guest test for the private PDFView methods Preview calls. The values are observed on macOS 26.7.3, except the counts of the page and visible pages notifications, which follow setDocument: here, and except the block marked "Darling only": Darling shows one page, macOS lays out all of them. Needs a display server.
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
    int drawCalls;
}
@end
@implementation CountingPDFView
- (void)drawPage:(PDFPage *)page toContext:(CGContextRef)context
{
    drawCalls++;
    [super drawPage:page toContext:context];
}
- (void)setDocument:(PDFDocument *)document
{
    setCalls++;
    [super setDocument:document];
}
@end

// A PDF of two pages, each with a red lower left quarter. The offsets of the cross reference table are those of the text before them.
static NSData *twoPagePDF(void)
{
    NSArray *objects = [NSArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R >>",
        @"<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 300] /Contents 5 0 R >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 300] /Contents 5 0 R >>",
        @"<< /Length 25 >>\nstream\n1 0 0 rg 0 0 100 150 re f\nendstream",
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

// An opaque subclass is asked to repaint what is behind its document view.
@interface OpaquePDFView : PDFView
@end
@implementation OpaquePDFView
- (BOOL)isOpaque
{
    return YES;
}
@end

// Displays the view once: drawPage:toContext: runs once, red and white are pixels of the page, the corner is background.
static void checkPixels(CountingPDFView *view, NSInteger redX, NSInteger redY, NSInteger whiteX, NSInteger whiteY)
{
    NSBitmapImageRep *bitmap = [view bitmapImageRepForCachingDisplayInRect:[view bounds]];
    view->drawCalls = 0;
    [view cacheDisplayInRect:[view bounds] toBitmapImageRep:bitmap];
    CHECK(view->drawCalls == 1);
    CHECK([bitmap pixelsWide] == 400 && [bitmap pixelsHigh] == 500);
    NSColor *red = [[bitmap colorAtX:redX y:redY] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
    NSColor *white = [[bitmap colorAtX:whiteX y:whiteY] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
    NSColor *corner = [[bitmap colorAtX:2 y:2] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
    CHECK([red redComponent] > 0.9 && [red greenComponent] < 0.1);
    CHECK([white redComponent] > 0.9 && [white greenComponent] > 0.9);
    CHECK([corner redComponent] < 0.1);
    if (!([red redComponent] > 0.9 && [red greenComponent] < 0.1 && [white redComponent] > 0.9 &&
          [white greenComponent] > 0.9 && [corner redComponent] < 0.1))
        // Which call it was, and the red and green components it read.
        fprintf(stderr, "checkPixels scale %g bounds origin %g,%g: red %ld,%ld is %g/%g, white %ld,%ld is %g/%g, corner %g/%g\n",
                (double)[view scaleFactor], (double)[view bounds].origin.x, (double)[view bounds].origin.y,
                (long)redX, (long)redY, (double)[red redComponent], (double)[red greenComponent],
                (long)whiteX, (long)whiteY, (double)[white redComponent], (double)[white greenComponent],
                (double)[corner redComponent], (double)[corner greenComponent]);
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

        // documentView: none without a document, then the same PDFDocumentView inside the view. With the default page breaks
        // it is 208 points wide for two 200 point pages. Darling only: its height of 619 for them, and the scroll view
        // that holds it.
        CountingPDFView *fresh = [[[CountingPDFView alloc] initWithFrame:NSMakeRect(0, 0, 400, 500)] autorelease];
        CHECK([fresh documentView] == nil);
        [fresh setDocument:document];
        NSView *pageView = [fresh documentView];
        CHECK([pageView isKindOfClass:NSClassFromString(@"PDFDocumentView")]);
        CHECK(pageView == [fresh documentView] && [pageView isDescendantOf:fresh]);
        CHECK_NEAR([pageView frame].size.width, 208);
        CHECK_NEAR([pageView frame].size.height, 619);
        NSScrollView *scroll = [pageView enclosingScrollView];
        CHECK(scroll != nil && [scroll documentView] == pageView && [scroll isDescendantOf:fresh]);
        CHECK([fresh enclosingScrollView] == nil);
        // Darling only, from here down to the point in the page (inPage): a single page, centred in the view.
        [fresh setDisplayMode:kPDFDisplaySinglePage];
        PDFPage *first = [fresh currentPage];
        CHECK_NEAR([fresh convertPoint:NSZeroPoint fromPage:first].x, 100);
        CHECK_NEAR([fresh convertPoint:NSZeroPoint fromPage:first].y, 100);

        // The page is drawn once per display, by drawPage:toContext:, on the background.
        [fresh setBackgroundColor:[NSColor blackColor]];
        checkPixels(fresh, 150, 325, 250, 175);

        // At scale 1.5 the page reaches pixels that were background at scale 1, also with a moved bounds origin.
        [fresh setScaleFactor:1.5];
        checkPixels(fresh, 60, 465, 340, 40);
        CHECK_NEAR([pageView frame].size.width, 216);
        CHECK_NEAR([scroll magnification], 1.5);
        [fresh setBoundsOrigin:NSMakePoint(10, 20)];
        checkPixels(fresh, 60, 465, 340, 40);
        [fresh setBoundsOrigin:NSZeroPoint];
        [fresh setScaleFactor:1.0];

        // An area of the view that needs display is one of the document view too.
        [pageView setNeedsDisplay:NO];
        [fresh setNeedsDisplayInRect:[fresh bounds]];
        CHECK([pageView needsDisplay]);
        OpaquePDFView *opaque = [[[OpaquePDFView alloc] initWithFrame:NSMakeRect(0, 0, 400, 500)] autorelease];
        [opaque setDocument:document];
        [opaque setNeedsDisplayInRect:NSMakeRect(100, 100, 10, 10)];
        [[opaque documentView] setNeedsDisplayInRect:NSMakeRect(0, 0, 10, 10)];
        [opaque setNeedsDisplay:YES];

        // The page follows the bounds.
        [fresh setBoundsOrigin:NSMakePoint(10, 20)];
        CHECK_NEAR([fresh convertPoint:NSZeroPoint fromPage:first].x, 110);
        [fresh setBoundsOrigin:NSZeroPoint];
        [fresh setBounds:NSMakeRect(0, 0, 600, 500)];
        CHECK_NEAR([fresh convertPoint:NSZeroPoint fromPage:first].x, 200);
        [fresh setBounds:NSMakeRect(0, 0, 400, 500)];
        // A change of scale keeps the centre of what is visible; goToPage: brings the top of a page's row to the top.
        [fresh setDisplayMode:kPDFDisplaySinglePageContinuous];
        [fresh setScaleFactor:3.0];
        [fresh goToPage:first];
        NSPoint top = [fresh convertPoint:NSMakePoint(0, 300) fromPage:first];
        CHECK(top.y > 400 && top.y <= 500);
        [fresh goToPage:[document pageAtIndex:1]];
        CHECK_NEAR([fresh convertPoint:NSMakePoint(0, 300) fromPage:[document pageAtIndex:1]].y, top.y);
        [fresh goToPage:first];
        [fresh setScaleFactor:1.0];
        [fresh setDisplayMode:kPDFDisplaySinglePage];

        // A click on the page is the PDFView's; views of an application get their own.
        CHECK([fresh hitTest:NSMakePoint(200, 250)] == fresh);
        NSView *overlay = [[[NSView alloc] initWithFrame:NSMakeRect(150, 150, 20, 20)] autorelease];
        [fresh addSubview:overlay];
        CHECK([fresh hitTest:NSMakePoint(160, 160)] == overlay);
        NSView *onPage = [[[NSView alloc] initWithFrame:NSMakeRect(100, 100, 20, 20)] autorelease];
        [pageView addSubview:onPage];
        NSPoint overOnPage = [onPage convertPoint:NSMakePoint(10, 10) toView:fresh];
        CHECK([fresh hitTest:overOnPage] == onPage);

        NSPoint inPage = [fresh convertPoint:NSMakePoint(200, 250) toPage:[fresh currentPage]];
        CHECK_NEAR(inPage.x, 100);
        CHECK_NEAR(inPage.y, 150);

        // Private: one layout object per view, the bookmarked pages of a document, and switches that are accepted.
        id layout = [fresh PDFLayout];
        CHECK([layout isKindOfClass:NSClassFromString(@"PDFViewLayout")] && layout == [fresh PDFLayout]);
        NSIndexSet *bookmarks = [document bookmarkedPages];
        CHECK([bookmarks isKindOfClass:[NSIndexSet class]] && bookmarks == [document bookmarkedPages]);
        [fresh setEnableTileUpdates:NO];
        [fresh enableSwipeGestures:YES];
        [fresh setAllowsDarkAppearanceContent:NO];
        [fresh setFormDetectionEnabled:YES];

        [center removeObserver:o1]; [center removeObserver:o2]; [center removeObserver:o3];
    }

    if (g_failures > 0) {
        printf("FAILED %d\n", g_failures);
        return 1;
    }
    printf("PASS: pdfkit_view_preview\n");
    return 0;
}
