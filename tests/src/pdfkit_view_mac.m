// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Guest test for where a PDFView has its pages and how it scrolls them. The numbers are Mac numbers: observed on macOS
// 26.7.3 (x86_64) with public calls, a PDF view of 500 x 600. Places are compared in the document view's coordinates,
// which do not depend on the width of a scroller. What is marked "calculated" or "Darling's own" was not observed.
// Needs a display server.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <stdio.h>

static int g_failures = 0;
static PDFView *view;

static void checkNear(int line, const char *what, CGFloat got, CGFloat want, CGFloat within)
{
    if (!(fabs(got - want) <= within)) {
        printf("FAIL line %d: %s is %g, not %g\n", line, what, got, want);
        g_failures++;
    }
}
#define NEAR(got, want, within) checkNear(__LINE__, #got, got, want, within)
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static PDFDocument *makeDocument(int count)
{
    NSMutableData *data = [NSMutableData data];
    CGDataConsumerRef consumer = CGDataConsumerCreateWithCFData((CFMutableDataRef)data);
    CGRect boxes[3] = {{{0, 0}, {200, 300}}, {{0, 0}, {410, 250}}, {{0, 0}, {120, 700}}};
    if (count == 1)
        boxes[0] = CGRectMake(0, 0, 612, 792);
    CGContextRef context = CGPDFContextCreate(consumer, &boxes[0], NULL);
    for (int i = 0; i < count; i++) {
        CGContextBeginPage(context, &boxes[i]);
        CGContextFillRect(context, CGRectMake(20, 20, 50, 50));
        CGContextEndPage(context);
    }
    CGPDFContextClose(context);
    CGContextRelease(context);
    CGDataConsumerRelease(consumer);
    return [[[PDFDocument alloc] initWithData:data] autorelease];
}

static NSScrollView *scrollView(void)
{
    return [[view documentView] enclosingScrollView];
}

// The box of a page in the document view.
static NSRect placeOf(NSUInteger index)
{
    PDFPage *page = [[view document] pageAtIndex:index];
    NSRect box = [view convertRect:NSRectFromCGRect([page boundsForBox:kPDFDisplayBoxCropBox]) fromPage:page];
    return [[view documentView] convertRect:box fromView:view];
}

#define PLACE(i, px, py) do { NSRect r = placeOf(i); NEAR(r.origin.x, px, 0.01); NEAR(r.origin.y, py, 0.01); } while (0)

static void checkScrollers(int line, BOOL horizontal, BOOL vertical)
{
    NSScrollView *scroll = scrollView();
    if ([scroll hasHorizontalScroller] != horizontal || [scroll hasVerticalScroller] != vertical) {
        printf("FAIL line %d: scrollers %d %d, not %d %d\n", line, [scroll hasHorizontalScroller],
               [scroll hasVerticalScroller], horizontal, vertical);
        g_failures++;
    }
}
#define SCROLLERS(h, v) checkScrollers(__LINE__, h, v)

static NSPoint centre(void)
{
    NSRect visible = [[scrollView() contentView] bounds];
    return NSMakePoint(NSMidX(visible), NSMidY(visible));
}

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 500, 600)] autorelease];
        PDFDocument *three = makeDocument(3);
        CHECK([three pageCount] == 3);
        PDFPage *first = [three pageAtIndex:0];

        // without a document a page stands at the view's origin
        NSRect alone = [view convertRect:NSMakeRect(0, 0, 200, 300) fromPage:first];
        NEAR(alone.origin.x, 0, 0.01);
        NEAR(alone.origin.y, 0, 0.01);

        [view setDocument:three];
        NSScrollView *scroll = scrollView();
        CHECK([scroll superview] == view && NSEqualRects([scroll frame], [view bounds]));
        CHECK([scroll documentView] == [view documentView] && ![[view documentView] isFlipped]);
        CHECK([scroll allowsMagnification] && ![scroll autohidesScrollers]);
        CHECK([scroll scrollerStyle] == [NSScroller preferredScrollerStyle]); // Darling's own: macOS's was not printed
        NEAR([scroll magnification], 1.0, 0.0001);
        NEAR([[view documentView] frame].size.width, 418, 0.01);
        NEAR([[view documentView] frame].size.height, 1279, 0.01);
        SCROLLERS(NO, YES);
        // smaller than what is visible across: centred
        NEAR(centre().x, 209, 1); // calculated: half of 418
        // rows stand on each other from the bottom at their own heights
        PLACE(0, 109, 973.75);
        PLACE(1, 4, 714.25);
        NEAR([view scaleFactorForSizeToFit], 500.0 / 418.0, 0.0001);

        NSPoint before = centre();
        [view setScaleFactor:2.0];
        NEAR([scroll magnification], 2.0, 0.0001);
        NEAR([[view documentView] frame].size.width, 418, 0.01);
        SCROLLERS(YES, YES);
        NEAR(centre().x, before.x, 1);
        NEAR(centre().y, before.y, 1);
        [view setScaleFactor:0.25];
        SCROLLERS(NO, NO);
        [view setScaleFactor:1.0];

        // the top of the page's row comes to the top; calculated: 709.5 + 259.5
        [view goToPage:[three pageAtIndex:1]];
        NEAR(NSMaxY([[scroll contentView] bounds]), 969, 1);
        [view goToPage:first];

        [view setDisplayMode:kPDFDisplaySinglePage];
        SCROLLERS(NO, NO);
        PLACE(0, 8, 9.5);
        NEAR([view scaleFactorForSizeToFit], 600.0 / 319.0, 0.0001);
        // a page that is not shown has its lower left where the shown one's is
        NSRect other = placeOf(1);
        NEAR(other.origin.x, 8, 0.01);
        NEAR(other.origin.y, 9.5, 0.01);
        NEAR(other.size.width, 410, 0.01);
        NEAR(other.size.height, 250, 0.01);

        [view setDisplayMode:kPDFDisplayTwoUp];
        SCROLLERS(YES, NO);
        PLACE(0, 8, 9.5);
        PLACE(1, 216, 34.5); // calculated; macOS: 215.5
        NEAR([view scaleFactorForSizeToFit], 500.0 / 634.0, 0.0001);

        // two up continuous, both pages of a row stand on one line
        [view setDisplayMode:kPDFDisplayTwoUpContinuous];
        SCROLLERS(YES, YES);
        PLACE(0, 109, 719);
        PLACE(1, 422, 719);
        NEAR([view scaleFactorForSizeToFit], 500.0 / 836.0, 0.0001);

        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        [view setAutoScales:YES];
        NEAR([view scaleFactor], 500.0 / 418.0, 0.0001);
        SCROLLERS(NO, YES);

        // one page of 612 x 792: auto scaled to the width there is no horizontal scroller, though the other one takes
        // room from the width
        [view setDocument:makeDocument(1)];
        NEAR([view scaleFactor], 500.0 / 620.0, 0.0001);
        SCROLLERS(NO, YES);
        [view setDisplayMode:kPDFDisplaySinglePage];
        NEAR([view scaleFactor], 600.0 / 811.0, 0.0001); // calculated: auto scaling was observed in one mode only

        // two up continuous, one page: one column
        [view setDisplayMode:kPDFDisplayTwoUpContinuous];
        NEAR([[view documentView] frame].size.width, 620, 0.01);
        NEAR([[view documentView] frame].size.height, 802, 0.01);
        PLACE(0, 4, 4.75);
        NEAR([view scaleFactorForSizeToFit], 500.0 / 620.0, 0.0001);

        // outside the continuous modes a page taller than the view starts at the page's top: 9.5 + 792
        [view setAutoScales:NO];
        [view setScaleFactor:1.0];
        [view setDisplayMode:kPDFDisplaySinglePage];
        NEAR(NSMaxY([[scrollView() contentView] bounds]), 801.5, 1); // calculated; macOS: 801 in two up, 785 for this single page
        // the numbers that hold only with scrollers that take room, as macOS's did
        BOOL legacy = [NSScroller preferredScrollerStyle] == NSScrollerStyleLegacy;
        [view setScaleFactor:2.0];
        if (legacy) NEAR([[scrollView() contentView] bounds].origin.y, 364, 1.5); // Darling's scroller is 2 points thinner
        [view setScaleFactor:1.0];

        // a view that is resized keeps the origin of what is visible, although auto scaling changes the scale with it
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        [view setAutoScales:YES];
        [view setDocument:makeDocument(1)];
        [view setFrameSize:NSMakeSize(300, 200)];
        NEAR([view scaleFactor], 300.0 / 620.0, 0.0001);
        NEAR([[scrollView() contentView] bounds].origin.y, 57.867, 1);
        [view setFrameSize:NSMakeSize(500, 600)];
        [view setAutoScales:NO];
        [view setScaleFactor:1.0];
        [view setDocument:three];
        [view setDisplayMode:kPDFDisplaySinglePage];
        [view goToPage:[three pageAtIndex:2]];
        [view setScaleFactor:2.0];
        NEAR([[scrollView() contentView] bounds].origin.y, 259, 1);
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        [view setAutoScales:YES];
        if (legacy) NEAR([[scrollView() contentView] bounds].origin.y, 312.664, 1.2); // not with overlay scrollers
        [view setFrameSize:NSMakeSize(300, 200)];
        if (legacy) NEAR([[scrollView() contentView] bounds].origin.y, 313.5, 1.2);

        // Darling only: collapsed to nothing and opened again, the view keeps the origin, with and without auto scaling
        for (int i = 0; i < 2; i++) {
            [view setAutoScales:i == 0];
            CGFloat keptY = [[scrollView() contentView] bounds].origin.y;
            [view setFrameSize:NSZeroSize];
            [view setNeedsDisplay:YES]; // a second layout at no size
            [view setFrameSize:NSMakeSize(300, 200)];
            NEAR([[scrollView() contentView] bounds].origin.y, keptY, 1);
        }
        [view setAutoScales:YES];

        [view setDocument:nil];
        NEAR([view scaleFactor], 1.0, 0.0001);
        [view setAutoScales:NO];
        [view setScaleFactor:2.0];
        [view setDocument:[[[PDFDocument alloc] init] autorelease]];
        NEAR([view scaleFactor], 2.0, 0.0001); // Darling's own
    }

    if (g_failures > 0) {
        printf("FAILED %d\n", g_failures);
        return 1;
    }
    printf("PASS: pdfkit_view_mac\n");
    return 0;
}
