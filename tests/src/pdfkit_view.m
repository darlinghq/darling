// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Guest regression test for PDFView and PDFThumbnailView (: NSView).
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_NEAR(a, b) CHECK(fabs((double)(a) - (double)(b)) < 0.05)

@interface TestPDFViewDelegate : NSObject <PDFViewDelegate>
@end
@implementation TestPDFViewDelegate
@end

static NSData *buildPDFWithObjects(NSArray *objects)
{
    NSMutableData *data = [NSMutableData dataWithData:[@"%PDF-1.4\n" dataUsingEncoding:NSASCIIStringEncoding]];
    NSMutableArray *offsets = [NSMutableArray array];
    for (NSUInteger i = 0; i < [objects count]; i++) {
        [offsets addObject:[NSNumber numberWithUnsignedInteger:[data length]]];
        [data appendData:[[NSString stringWithFormat:@"%lu 0 obj\n%@\nendobj\n",
            (unsigned long)(i + 1), [objects objectAtIndex:i]] dataUsingEncoding:NSASCIIStringEncoding]];
    }
    NSUInteger xref = [data length];
    [data appendData:[[NSString stringWithFormat:@"xref\n0 %lu\n0000000000 65535 f \n",
        (unsigned long)([objects count] + 1)] dataUsingEncoding:NSASCIIStringEncoding]];
    for (NSNumber *off in offsets) {
        [data appendData:[[NSString stringWithFormat:@"%010lu 00000 n \n",
            (unsigned long)[off unsignedIntegerValue]] dataUsingEncoding:NSASCIIStringEncoding]];
    }
    [data appendData:[[NSString stringWithFormat:@"trailer\n<< /Size %lu /Root 1 0 R >>\nstartxref\n%lu\n%%%%EOF\n",
        (unsigned long)([objects count] + 1), (unsigned long)xref] dataUsingEncoding:NSASCIIStringEncoding]];
    return data;
}

static NSData *buildTestPDF(void)
{
    // Page 0: 100x100 with red square [10,10,40,40] (asymmetric lower-left quadrant).
    // Page 1: 200x100 Rotate 90, MediaBox [50 100 250 200] (non-zero origin).
    // Page 2: 200x100 Rotate 180.
    // Page 3: 200x100 Rotate 270.
    NSString *s0 = @"1 0 0 rg 10 10 40 40 re f\n";
    return buildPDFWithObjects([NSArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R >>",
        @"<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R 6 0 R] /Count 4 >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] /Contents 7 0 R >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [50 100 250 200] /Rotate 90 >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Rotate 180 >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Rotate 270 >>",
        [NSString stringWithFormat:@"<< /Length %lu >>\nstream\n%@endstream", (unsigned long)[s0 length], s0],
        nil]);
}

static void checkPt(NSPoint got, CGFloat ex, CGFloat ey)
{
    CHECK_NEAR(got.x, ex);
    CHECK_NEAR(got.y, ey);
}

static void checkMapping(PDFView *v, PDFPage *p, NSPoint pagePt, NSPoint viewPt)
{
    checkPt([v convertPoint:pagePt fromPage:p], viewPt.x, viewPt.y);
    checkPt([v convertPoint:viewPt toPage:p], pagePt.x, pagePt.y);
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);

    @autoreleasepool {
        [NSApplication sharedApplication];

        if (![PDFView isSubclassOfClass:[NSView class]] ||
            ![PDFThumbnailView isSubclassOfClass:[NSView class]]) {
            printf("FAIL: PDFView or PDFThumbnailView is not an NSView subclass\n");
            return 1;
        }

        // Archive/unarchive round-trip preserves non-default properties.
        PDFView *orig = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 200, 200)] autorelease];
        [orig setDisplayMode:kPDFDisplayTwoUp];
        [orig setDisplayBox:kPDFDisplayBoxMediaBox];
        [orig setMinScaleFactor:0.25];
        [orig setMaxScaleFactor:5.0];
        [orig setScaleFactor:1.75];
        [orig setDisplaysPageBreaks:NO];
        NSData *arch = [NSKeyedArchiver archivedDataWithRootObject:orig];
        PDFView *decoded = [NSKeyedUnarchiver unarchiveObjectWithData:arch];
        CHECK(decoded != nil && [decoded displayMode] == kPDFDisplayTwoUp);
        CHECK([decoded displayBox] == kPDFDisplayBoxMediaBox && ![decoded displaysPageBreaks]);
        CHECK_NEAR([decoded minScaleFactor], 0.25);
        CHECK_NEAR([decoded maxScaleFactor], 5.0);
        CHECK_NEAR([decoded scaleFactor], 1.75);

        PDFThumbnailView *tOrig = [[[PDFThumbnailView alloc] initWithFrame:NSMakeRect(0, 0, 80, 200)] autorelease];
        [tOrig setThumbnailSize:NSMakeSize(96, 72)];
        [tOrig setMaximumNumberOfColumns:3];
        [tOrig setAllowsDragging:YES];
        NSData *tArch = [NSKeyedArchiver archivedDataWithRootObject:tOrig];
        PDFThumbnailView *tDecoded = [NSKeyedUnarchiver unarchiveObjectWithData:tArch];
        CHECK(tDecoded != nil && [tDecoded maximumNumberOfColumns] == 3 && [tDecoded allowsDragging]);
        CHECK_NEAR([tDecoded thumbnailSize].width, 96.0);
        CHECK_NEAR([tDecoded thumbnailSize].height, 72.0);
        CHECK([tOrig selectedPages] == nil);

        // Reset view for behavioral tests.
        PDFView *view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 200, 200)] autorelease];
        __block int docN = 0, pageN = 0, visN = 0, selN = 0, scaleN = 0, modeN = 0, boxN = 0;
        NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
        id o1 = [nc addObserverForName:PDFViewDocumentChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; docN++; }];
        id o2 = [nc addObserverForName:PDFViewPageChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; pageN++; }];
        id o3 = [nc addObserverForName:PDFViewVisiblePagesChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; visN++; }];
        id o4 = [nc addObserverForName:PDFViewSelectionChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; selN++; }];
        id o5 = [nc addObserverForName:PDFViewScaleChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; scaleN++; }];
        id o6 = [nc addObserverForName:PDFViewDisplayModeChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; modeN++; }];
        id o7 = [nc addObserverForName:PDFViewDisplayBoxChangedNotification object:view queue:nil usingBlock:^(NSNotification *n){ (void)n; boxN++; }];

        PDFDocument *doc = [[[PDFDocument alloc] initWithData:buildTestPDF()] autorelease];
        CHECK(doc != nil && [doc pageCount] == 4);
        CHECK_NEAR([view scaleFactorForSizeToFit], 1.0);
        [view setDocument:doc];
        CHECK(docN == 1 && pageN == 1 && visN == 1);
        [view setDocument:doc];
        CHECK(docN == 1);

        // Selection notification and clear on setDocument:nil.
        [view setCurrentSelection:[[[PDFSelection alloc] init] autorelease]];
        CHECK(selN == 1);
        [view setDocument:nil];
        CHECK(docN == 2 && pageN == 2 && visN == 2 && selN == 2 && [view currentPage] == nil);
        PDFDocument *empty = [[[PDFDocument alloc] init] autorelease];
        [view setDocument:empty];
        CHECK([view currentPage] == nil && ![view canGoToFirstPage] && ![view canGoToLastPage]);
        [view setDocument:doc];

        // Navigation & foreign page rejection.
        PDFPage *p0 = [doc pageAtIndex:0], *p1 = [doc pageAtIndex:1];
        PDFPage *p2 = [doc pageAtIndex:2], *p3 = [doc pageAtIndex:3];
        CHECK(![view canGoToFirstPage] && ![view canGoToPreviousPage]);
        CHECK([view canGoToNextPage] && [view canGoToLastPage]);
        [view goToNextPage:nil]; CHECK([view currentPage] == p1);
        [view goToLastPage:nil]; CHECK([view currentPage] == p3 && ![view canGoToNextPage]);
        [view goToPreviousPage:nil]; CHECK([view currentPage] == p2);
        [view goToFirstPage:nil]; CHECK([view currentPage] == p0);
        [view goToPage:[[[PDFPage alloc] init] autorelease]]; CHECK([view currentPage] == p0);
        [view goToDestination:[[[PDFDestination alloc] initWithPage:p2 atPoint:CGPointZero] autorelease]];
        CHECK([view currentPage] == p2);
        [view goToFirstPage:nil];

        // Scale validation, clamping, crossing min/max, and autoScales re-fit on limit change.
        [view setMinScaleFactor:0.5];
        [view setMaxScaleFactor:3.0];
        [view setScaleFactor:NAN]; CHECK_NEAR([view scaleFactor], 1.0);
        [view setScaleFactor:INFINITY]; CHECK_NEAR([view scaleFactor], 1.0);
        [view setScaleFactor:-INFINITY]; CHECK_NEAR([view scaleFactor], 1.0);
        [view setScaleFactor:0.0]; CHECK_NEAR([view scaleFactor], 1.0);
        [view setScaleFactor:-2.0]; CHECK_NEAR([view scaleFactor], 1.0);
        [view setScaleFactor:10.0]; CHECK_NEAR([view scaleFactor], 3.0);
        CHECK(![view canZoomIn] && [view canZoomOut]);
        [view zoomIn:nil]; CHECK_NEAR([view scaleFactor], 3.0);
        [view zoomOut:nil]; CHECK_NEAR([view scaleFactor], 2.0);
        [view setMinScaleFactor:4.0]; CHECK_NEAR([view minScaleFactor], 4.0);
        CHECK_NEAR([view maxScaleFactor], 4.0); CHECK_NEAR([view scaleFactor], 4.0);
        [view setMinScaleFactor:0.5]; [view setMaxScaleFactor:1.5];
        // one page alone, where auto scaling fits the whole page
        [view setDisplayMode:kPDFDisplaySinglePage];
        [view setAutoScales:YES]; CHECK_NEAR([view scaleFactor], 1.5);
        [view setMaxScaleFactor:4.0]; CHECK_NEAR([view scaleFactor], 200.0 / 119.0); // the page's row is 116x119
        [view setFrameSize:NSZeroSize]; CHECK_NEAR([view scaleFactorForSizeToFit], 1.0);
        [view setFrameSize:NSMakeSize(200, 200)]; CHECK_NEAR([view scaleFactor], 200.0 / 119.0);
        CHECK(scaleN >= 5);

        // Display mode & box validation.
        [view setDisplayMode:kPDFDisplaySinglePage]; CHECK([view displayMode] == kPDFDisplaySinglePage && modeN == 1);
        [view setDisplayBox:kPDFDisplayBoxMediaBox]; CHECK([view displayBox] == kPDFDisplayBoxMediaBox && boxN == 1);
        BOOL threw = NO;
        @try { [view setDisplayBox:(PDFDisplayBox)99]; } @catch (NSException *ex) { threw = [[ex name] isEqualToString:NSRangeException]; }
        CHECK(threw);

        // Ground-truth coordinate transforms: 0, 90 (non-zero origin), 180, 270 deg at scale 2.0 & bounds origin (10,20).
        [view setAutoScales:NO];
        [view setScaleFactor:2.0];
        [view setBounds:NSMakeRect(10, 20, 400, 400)];
        // p0 (100x100, rot 0): pageRect = (110, 120, 200, 200).
        checkMapping(view, p0, NSMakePoint(0, 0), NSMakePoint(110, 120));
        checkMapping(view, p0, NSMakePoint(100, 0), NSMakePoint(310, 120));
        // The other pages are not shown: each has its lower left where p0's is (observed on macOS 26.7.3).
        // p1 (200x100, origin (50,100), rot 90 CW): display 100x200 -> pageRect = (110, 120, 200, 400).
        checkMapping(view, p1, NSMakePoint(50, 100), NSMakePoint(110, 520));
        checkMapping(view, p1, NSMakePoint(250, 100), NSMakePoint(110, 120));
        checkMapping(view, p1, NSMakePoint(50, 200), NSMakePoint(310, 520));
        // p2 (200x100, rot 180): display 200x100 -> pageRect = (110, 120, 400, 200).
        checkMapping(view, p2, NSMakePoint(0, 0), NSMakePoint(510, 320));
        checkMapping(view, p2, NSMakePoint(200, 100), NSMakePoint(110, 120));
        // p3 (200x100, rot 270 CW): display 100x200 -> pageRect = (110, 120, 200, 400).
        checkMapping(view, p3, NSMakePoint(0, 0), NSMakePoint(310, 120));
        checkMapping(view, p3, NSMakePoint(0, 100), NSMakePoint(110, 120));
        checkMapping(view, p3, NSMakePoint(200, 0), NSMakePoint(310, 520));

        CHECK([view currentPage] == p0);
        CHECK([[view visiblePages] count] == 1 && [[view visiblePages] objectAtIndex:0] == p0);
        CHECK([[view currentDestination] page] == p0);
        NSRect pr = NSMakeRect(60, 110, 40, 30);
        NSRect backR = [view convertRect:[view convertRect:pr fromPage:p1] toPage:p1];
        CHECK_NEAR(backR.origin.x, pr.origin.x); CHECK_NEAR(backR.origin.y, pr.origin.y);
        CHECK_NEAR(backR.size.width, pr.size.width); CHECK_NEAR(backR.size.height, pr.size.height);
        CHECK([view pageForPoint:NSMakePoint(210, 220) nearest:NO] == p0);
        CHECK([view pageForPoint:NSMakePoint(15, 25) nearest:NO] == nil);
        CHECK([view pageForPoint:NSMakePoint(15, 25) nearest:YES] == p0);
        NSSize rs = [view rowSizeForPage:p1];
        // one page shown alone: the default page break margins, twice each side, at scale 2
        CHECK_NEAR(rs.width, 232.0); CHECK_NEAR(rs.height, 438.0);

        // Asymmetric drawing: check blue bg outside, white page margin, red lower-left quadrant + alpha.
        [view setBounds:NSMakeRect(0, 0, 200, 200)];
        [view setFrameSize:NSMakeSize(200, 200)];
        [view setScaleFactor:1.0];
        [view setBackgroundColor:[NSColor colorWithDeviceRed:0.0 green:0.0 blue:1.0 alpha:1.0]];
        // The whole view is drawn: its document view draws the page.
        NSBitmapImageRep *bitmap = [view bitmapImageRepForCachingDisplayInRect:[view bounds]];
        [view cacheDisplayInRect:[view bounds] toBitmapImageRep:bitmap];
        CHECK([bitmap pixelsWide] == 200 && [bitmap pixelsHigh] == 200);
        // Row 0 is the top (y=199 in the view); page0 (100x100) covers x=[50..150), y=[50..150).
        // Pixel (5,5) = view (5,194) blue; (120,70) = view (120,129) white; (80,120) = view (80,79) red (in [60..100)).
        NSColor *bg = [[bitmap colorAtX:5 y:5] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
        NSColor *wh = [[bitmap colorAtX:120 y:70] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
        NSColor *rd = [[bitmap colorAtX:80 y:120] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
        CHECK([bg blueComponent] > 0.8 && [bg redComponent] < 0.2 && [bg alphaComponent] > 0.8);
        CHECK([wh redComponent] > 0.8 && [wh greenComponent] > 0.8 && [wh blueComponent] > 0.8);
        CHECK([rd redComponent] > 0.8 && [rd greenComponent] < 0.2 && [rd blueComponent] < 0.2);

        // Weak refs & PDFThumbnailView.
        @autoreleasepool {
            TestPDFViewDelegate *del = [[TestPDFViewDelegate alloc] init];
            [view setDelegate:del];
            CHECK([view delegate] == del);
            [del release];
        }
        CHECK([view delegate] == nil);

        [tOrig setPDFView:view];
        CHECK([[tOrig selectedPages] count] == 1 && [[tOrig selectedPages] objectAtIndex:0] == p0);
        [tOrig setThumbnailSize:NSMakeSize(-10, 50)];
        CHECK_NEAR([tOrig thumbnailSize].width, 96.0);
        [tOrig setMaximumNumberOfColumns:-3];
        CHECK([tOrig maximumNumberOfColumns] == 0);
        @autoreleasepool {
            PDFView *temp = [[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 50, 50)];
            [tOrig setPDFView:temp];
            [temp release];
        }
        CHECK([tOrig PDFView] == nil && [tOrig selectedPages] == nil);

        // Stub forwarding preserved on both classes.
        threw = NO;
        @try {
            [(id)view performSelector:NSSelectorFromString(@"EnableAnnotationKit")];
            [(id)tOrig performSelector:NSSelectorFromString(@"PDFKitUnusedStubSelector")];
        } @catch (NSException *ex) { (void)ex; threw = YES; }
        CHECK(!threw);

        [nc removeObserver:o1]; [nc removeObserver:o2]; [nc removeObserver:o3];
        [nc removeObserver:o4]; [nc removeObserver:o5]; [nc removeObserver:o6]; [nc removeObserver:o7];
    }

    if (g_failures > 0) {
        printf("FAILED %d\n", g_failures);
        return 1;
    }
    printf("PASS: pdfkit_view\n");
    return 0;
}
