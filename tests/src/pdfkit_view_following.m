// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Guest test for how PDFView follows scrolling: the visible pages, the current page, pages at points and the
// notifications. The places and pages of the "measured" part are macOS's (run 52037926606), in document coordinates
// where its narrower scroll view makes view coordinates differ, and what turns the current page is that of run
// 52038278335. The rest is Darling's own. visiblePages is the pages in sight; macOS also lists pages up to about half the
// view's height below it, so the measured part checks visible pages only where both agree.
// Needs a display server.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <spawn.h>
#include <sys/wait.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

extern char **environ;

// Darling's NSScrollView, through which the user's scrolls go: a rename there has to fail here.
@interface NSScrollView (DarlingUserScrolls)
- (void)_motionMoveTo:(NSPoint)origin;
- (void)_verticalScroll:(NSScroller *)scroller;
- (void)_horizontalScroll:(NSScroller *)scroller;
@end

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static PDFView *view;
static PDFDocument *document;
static int pageNotes, visibleNotes;

static int deallocated;
@interface CountedPDFView : PDFView
@end
@implementation CountedPDFView
- (void)dealloc
{
    deallocated++;
    [super dealloc];
}
@end

static PDFDocument *fivePagesOf(const CGRect *boxes)
{
    NSMutableData *data = [NSMutableData data];
    CGDataConsumerRef consumer = CGDataConsumerCreateWithCFData((CFMutableDataRef)data);
    CGRect box = boxes[0];
    CGContextRef context = CGPDFContextCreate(consumer, &box, NULL);
    for (int i = 0; i < 5; i++) {
        CGContextBeginPage(context, &boxes[i]);
        CGContextFillRect(context, CGRectMake(20, 20, 50, 50));
        CGContextEndPage(context);
    }
    CGPDFContextClose(context);
    CGContextRelease(context);
    CGDataConsumerRelease(consumer);
    return [[[PDFDocument alloc] initWithData:data] autorelease];
}

// Five pages of 200x300 points: rows of 309.5 from y 1547.5 down, in a document view 208 wide and 1548 high.
static PDFDocument *fivePages(void)
{
    CGRect box = CGRectMake(0, 0, 200, 300);
    CGRect boxes[5] = {box, box, box, box, box};
    return fivePagesOf(boxes);
}

static void scrollTo(CGFloat y)
{
    NSClipView *clip = [[[view documentView] enclosingScrollView] contentView];
    [clip scrollToPoint:NSMakePoint([clip bounds].origin.x, y)];
}

// A mouse wheel step over the document, up for a positive number of points.
static void wheel(int32_t points)
{
    CGEventRef event = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 1, points);
    [[[view documentView] enclosingScrollView] scrollWheel:[NSEvent eventWithCGEvent:event]];
    CFRelease(event);
}

static NSScrollView *scroller(void)
{
    return [[view documentView] enclosingScrollView];
}

// The numbers here are for scrollers that take room.
static void legacyScrollers(void)
{
    [scroller() setScrollerStyle:NSScrollerStyleLegacy];
    [view goToPage:[view currentPage]];
}

static NSUInteger current(void)
{
    return [document indexForPage:[view currentPage]];
}

// The visible pages as a bit per page.
static unsigned visible(void)
{
    unsigned bits = 0;
    for (PDFPage *page in [view visiblePages])
        bits |= 1u << [document indexForPage:page];
    return bits;
}

// The index of the page nearest to a point of the document view, or -1; with nearest NO, of the page it is on.
static long pageAt(CGFloat x, CGFloat y, BOOL nearest)
{
    PDFPage *page = [view pageForPoint:[view convertPoint:NSMakePoint(x, y) fromView:[view documentView]]
                               nearest:nearest];
    return page != nil ? (long)[document indexForPage:page] : -1;
}

static void destinationIs(NSUInteger index, CGFloat x, CGFloat y)
{
    PDFDestination *destination = [view currentDestination];
    NSPoint point = [destination point];
    CHECK([destination page] == [document pageAtIndex:index]);
    // macOS's scrollers are 17 points wide and it rounds to whole points
    CHECK(fabs(point.x - x) < 2.5 && fabs(point.y - y) < 2.5);
}

// The pages and view of the probe run on macOS.
static void measured(void)
{
    CGRect boxes[5] = {{{0, 0}, {200, 300}}, {{0, 0}, {410, 250}}, {{0, 0}, {120, 700}}, {{0, 0}, {300, 100}},
                       {{0, 0}, {250, 150}}};
    document = fivePagesOf(boxes);
    view = [[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 500, 600)];
    [view setDocument:document];
    legacyScrollers();
    __block int turned = 0;
    id observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFViewPageChangedNotification object:view
                                                                     queue:nil usingBlock:^(NSNotification *note) { turned++; }];

    // scrolls by code turn nothing
    CGFloat start = [[[[view documentView] enclosingScrollView] contentView] bounds].origin.y;
    for (int i = 1; i <= 10; i++) {
        scrollTo(start - 94.8 * i);
        CHECK(current() == 0);
    }
    CHECK(turned == 0);
    scrollTo(start);

    // wheel steps of 90 points do
    for (int step = 1; step <= 12; step++) {
        turned = 0;
        wheel(-90);
        CHECK(current() == (step < 3 ? 1 : 2));
        CHECK(turned == (step == 1 || step == 3 ? 1 : 0));
        if (step == 1) {
            CHECK(visible() == 0x07);
            destinationIs(0, -141, 214.2);
        } else if (step == 4) {
            CHECK(visible() == 0x06);
            destinationIs(1, -36, 203.8);
        }
    }

    // the corner is on another page than the current one
    [view goToPage:[document pageAtIndex:4]];
    CHECK(current() == 4 && visible() == 0x1c);
    destinationIs(2, -181, 326.2);
    [view goToPage:[document pageAtIndex:2]];
    destinationIs(2, -181, 704.2);

    // the row first, then the page in it
    CHECK(pageAt(209, 1241.8, YES) == 0 && pageAt(209, 1235.8, YES) == 1);
    CHECK(pageAt(209, 982.2, YES) == 1 && pageAt(209, 976.2, YES) == 2);
    CHECK(pageAt(209, 266.8, YES) == 3);
    CHECK(pageAt(-82, 897, YES) == 2 && pageAt(4968, 1247, YES) == 0);
    CHECK(pageAt(218, -4053, YES) == 4 && pageAt(218, 5947, YES) == 0);
    CHECK(pageAt(209, 1235.8, NO) == -1 && pageAt(4968, 1247, NO) == -1);

    [view setDisplayMode:kPDFDisplayTwoUpContinuous];
    CHECK(pageAt(209, 877.5, YES) == 0 && pageAt(209, 871.5, YES) == 2);
    CHECK(pageAt(627, 871.5, YES) == 3 && pageAt(209, 162, YES) == 4);
    CHECK(pageAt(-50, 533, YES) == 2 && pageAt(5000, 883, YES) == 1);
    [view goToPage:[document pageAtIndex:0]];
    turned = 0;
    for (int step = 1; step <= 10; step++) {
        wheel(-90);
        CHECK(current() == 2);
    }
    CHECK(turned == 1);
    [view goToPage:[document pageAtIndex:4]];
    // holds only with scrollers that take room: 416 here with Darling's 15 points, 431 with overlay scrollers
    destinationIs(2, -149, 414);

    [[NSNotificationCenter defaultCenter] removeObserver:observer];
    [view release];
}

// An observer may let go of the last reference to a view from within one of its calls.
static void released(void)
{
    document = fivePages();
    @autoreleasepool {
        PDFView *doomed = [[CountedPDFView alloc] initWithFrame:NSMakeRect(0, 0, 500, 600)];
        [doomed setDocument:document];
        id observer = [[NSNotificationCenter defaultCenter]
            addObserverForName:PDFViewPageChangedNotification object:doomed queue:nil
                    usingBlock:^(NSNotification *note) { [[note object] release]; }];
        [doomed goToPage:[document pageAtIndex:2]];
        [[NSNotificationCenter defaultCenter] removeObserver:observer];
        CHECK(deallocated == 0);
    }
    CHECK(deallocated == 1);

    // the same from within a wheel step
    @autoreleasepool {
        view = [[CountedPDFView alloc] initWithFrame:NSMakeRect(0, 0, 500, 600)];
        [view setDocument:document];
        id observer = [[NSNotificationCenter defaultCenter]
            addObserverForName:PDFViewPageChangedNotification object:view queue:nil
                    usingBlock:^(NSNotification *note) { [[note object] release]; }];
        wheel(-90);
        [[NSNotificationCenter defaultCenter] removeObserver:observer];
        CHECK(deallocated == 1);
    }
    CHECK(deallocated == 2);
}

// The other ways of the user's scrolls, called as the scroll view's own code calls them.
static void hooks(void)
{
    document = fivePages();
    view = [[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 500, 900)];
    [view setDocument:document];
    legacyScrollers();
    [scroller() _motionMoveTo:NSMakePoint(0, 300)];
    CHECK(current() == 2);
    [view goToPage:[document pageAtIndex:0]];
    // half way down: what is visible starts 324 points above the end
    [[scroller() verticalScroller] setDoubleValue:0.5];
    [scroller() _verticalScroll:[scroller() verticalScroller]];
    CHECK(current() == 2);
    // across only, after a scroll by code that left another page under the centre
    [view goToPage:[document pageAtIndex:0]];
    [view setScaleFactor:4.0];
    scrollTo(1000);
    CHECK(current() == 0);
    [[scroller() horizontalScroller] setDoubleValue:1.0];
    [scroller() _horizontalScroll:[scroller() horizontalScroller]];
    CHECK(current() == 1);
    [view release];
}

static void spin(void)
{
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1.0]];
}

// With smooth scrolling, which a process reads once: run by the test as a second process.
static void smooth(void)
{
    document = fivePages();
    NSRect frame = NSMakeRect(0, 0, 500, 600);
    NSWindow *window = [[NSWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskTitled
                                                     backing:NSBackingStoreBuffered defer:YES];
    view = [[PDFView alloc] initWithFrame:frame];
    [[window contentView] addSubview:view];
    [view setDocument:document];
    legacyScrollers();
    id observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFViewPageChangedNotification object:view
                                                                     queue:nil usingBlock:^(NSNotification *note) { pageNotes++; }];
    // a wheel notch eases: nothing turns until something has moved
    [scroller() setVerticalLineScroll:10];
    CGEventRef notch = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitLine, 1, -1);
    [scroller() scrollWheel:[NSEvent eventWithCGEvent:notch]];
    CFRelease(notch);
    CHECK(current() == 0 && pageNotes == 0);
    spin();
    CHECK(current() == 1 && pageNotes == 1);
    // a touchpad step moves at once, and tells once
    [view goToPage:[document pageAtIndex:0]];
    pageNotes = 0;
    wheel(-20);
    CHECK(current() == 1 && pageNotes == 1);
    // a finger that rests moves nothing, so it turns nothing
    scrollTo(300);
    pageNotes = 0;
    wheel(0);
    spin();
    CHECK(current() == 1 && pageNotes == 0);
    [[NSNotificationCenter defaultCenter] removeObserver:observer];
    [view release];
    [window release];
}

#define NOTES(pages, visibles) do { CHECK(pageNotes == (pages)); CHECK(visibleNotes == (visibles)); \
    pageNotes = visibleNotes = 0; } while (0)

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "smooth") == 0) {
        @autoreleasepool {
            [NSApplication sharedApplication];
            smooth();
        }
        return g_failures > 0 ? 1 : 0;
    }
    // a wheel event scrolls at once instead of over some frames
    setenv("DARLING_APPKIT_SMOOTH_SCROLL", "0", 1);
    @autoreleasepool {
        [NSApplication sharedApplication];
        document = fivePages();
        view = [[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 500, 900)];
        NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
        id pageObserver = [center addObserverForName:PDFViewPageChangedNotification object:view queue:nil
                                          usingBlock:^(NSNotification *note) { pageNotes++; }];
        id visibleObserver = [center addObserverForName:PDFViewVisiblePagesChangedNotification object:view queue:nil
                                             usingBlock:^(NSNotification *note) { visibleNotes++; }];

        [view setDocument:document];
        NOTES(1, 1);
        CHECK(current() == 0 && visible() == 0x07);
        legacyScrollers();
        NOTES(0, 0);

        // a scroll by code changes the visible pages, told of once, and keeps the current page
        scrollTo(300);
        CHECK(current() == 0 && visible() == 0x1e);
        NOTES(0, 1);
        scrollTo(300);
        scrollTo(301);
        NOTES(0, 0);
        scrollTo(310);
        CHECK(current() == 0 && visible() == 0x0e);
        NOTES(0, 1);
        // a step that moves nothing changes nothing
        wheel(0);
        CHECK(current() == 0);
        NOTES(0, 0);
        // the next step of the user that moves turns to the page under the centre
        wheel(-1);
        CHECK(current() == 2);
        NOTES(1, 0);

        // the last page cannot reach the top; going there holds although another page is under the centre
        [view goToPage:[document pageAtIndex:4]];
        CHECK(current() == 4 && visible() == 0x1c);
        NOTES(1, 1);
        // the top left of the view is on the third page
        NSPoint destination = [[view currentDestination] point];
        CHECK([[view currentDestination] page] == [document pageAtIndex:2]);
        CHECK(fabs(destination.y - 276.25) < 1 && destination.x < 0);
        [view goToPage:[document pageAtIndex:4]];
        NOTES(0, 0);
        // nor does one at the end of the document
        wheel(-90);
        CHECK(current() == 4);
        NOTES(0, 0);

        // neither a new size nor auto scaling turns the page
        [view goToPage:[document pageAtIndex:4]];
        [view setAutoScales:YES];
        [view setFrameSize:NSMakeSize(400, 300)];
        [view setAutoScales:NO];
        [view setScaleFactor:1.0];
        [view setFrameSize:NSMakeSize(500, 900)];
        CHECK(current() == 4);
        pageNotes = visibleNotes = 0;

        // points: on a page, in the gap between two, beside one, far below all
        [view goToPage:[document pageAtIndex:0]];
        PDFPage *second = [document pageAtIndex:1];
        NSPoint middle = [view convertPoint:NSMakePoint(100, 150) fromPage:second];
        CHECK([view pageForPoint:middle nearest:NO] == second);
        NSPoint gap = NSMakePoint(middle.x, [view convertPoint:NSMakePoint(0, 300) fromPage:second].y + 2);
        CHECK([view pageForPoint:gap nearest:NO] == nil);
        CHECK([view pageForPoint:gap nearest:YES] == second);
        NSPoint beside = NSMakePoint(5, middle.y);
        CHECK([view pageForPoint:beside nearest:NO] == nil);
        CHECK([view pageForPoint:beside nearest:YES] == second);
        CHECK([view pageForPoint:NSMakePoint(middle.x, -5000) nearest:YES] == [document pageAtIndex:4]);

        // two up and continuous: both pages of a row are in sight
        [view setDisplayMode:kPDFDisplayTwoUpContinuous];
        CHECK(current() == 0 && (visible() & 0x03) == 0x03);

        // edges that two pages share belong to one of them
        [view setDisplaysPageBreaks:NO];
        [view goToPage:[document pageAtIndex:0]];
        NSRect first = [view convertRect:CGRectMake(0, 0, 200, 300) fromPage:[document pageAtIndex:0]];
        CHECK([view pageForPoint:NSMakePoint(NSMaxX(first), NSMidY(first)) nearest:NO] == [document pageAtIndex:1]);
        [view setDisplaysPageBreaks:YES];

        // one page alone: scrolling it turns nothing
        [view setDisplayMode:kPDFDisplaySinglePage];
        [view setScaleFactor:4.0];
        pageNotes = visibleNotes = 0;
        scrollTo(0);
        wheel(-90);
        CHECK(current() == 0 && visible() == 0x01);
        NOTES(0, 0);
        [view goToNextPage:nil];
        CHECK(current() == 1 && visible() == 0x02);
        NOTES(1, 1);
        [view setScaleFactor:1.0];
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        [view goToPage:[document pageAtIndex:0]];
        pageNotes = visibleNotes = 0;

        // observers that act on a scroll of the user: each ends, and each change is told of once
        __block int calls = 0;
        id again = [center addObserverForName:PDFViewPageChangedNotification object:view queue:nil
                                   usingBlock:^(NSNotification *note) {
                                       if (++calls < 10)
                                           [view goToPage:[document pageAtIndex:0]];
                                   }];
        wheel(-300);
        CHECK(calls == 2 && current() == 0);
        NOTES(2, 2);
        [center removeObserver:again];
        calls = 0;
        id mode = [center addObserverForName:PDFViewPageChangedNotification object:view queue:nil
                                  usingBlock:^(NSNotification *note) {
                                      if (++calls < 10)
                                          [view setDisplayMode:kPDFDisplayTwoUpContinuous];
                                  }];
        wheel(-300);
        CHECK(calls == 1 && current() == 2);
        [center removeObserver:mode];
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        [view goToPage:[document pageAtIndex:0]];
        calls = 0;
        id away = [center addObserverForName:PDFViewPageChangedNotification object:view queue:nil
                                  usingBlock:^(NSNotification *note) {
                                      if (++calls < 10)
                                          [view setDocument:nil];
                                  }];
        pageNotes = visibleNotes = 0;
        wheel(-300);
        CHECK(calls == 2 && [view currentPage] == nil && [[view visiblePages] count] == 0);
        NOTES(2, 2);
        [center removeObserver:away];

        // a page turned without a redisplay: the pages are placed before they are looked at
        [view setDocument:document];
        CHECK([[view documentView] frame].size.height == 1548);
        [[document pageAtIndex:1] setRotation:90];
        [view visiblePages];
        CHECK([[view documentView] frame].size.height == 1448);
        [[document pageAtIndex:1] setRotation:0];
        [view pageForPoint:NSMakePoint(1, 1) nearest:YES];
        CHECK([[view documentView] frame].size.height == 1548);
        [[document pageAtIndex:1] setRotation:90];
        scrollTo(200);
        CHECK([[view documentView] frame].size.height == 1448);
        [[document pageAtIndex:1] setRotation:0];
        [view setDocument:nil];
        pageNotes = visibleNotes = 0;

        // an empty document
        [view setDocument:[[[PDFDocument alloc] init] autorelease]];
        CHECK([view currentPage] == nil && [[view visiblePages] count] == 0 && [view currentDestination] == nil);
        CHECK([view pageForPoint:NSMakePoint(1, 1) nearest:YES] == nil);
        NOTES(0, 0);

        [center removeObserver:pageObserver];
        [center removeObserver:visibleObserver];
        [view release];
        measured();
        hooks();
        released();

        setenv("DARLING_APPKIT_SMOOTH_SCROLL", "1", 1);
        char *arguments[] = {argv[0], "smooth", NULL};
        pid_t child = 0;
        int status = 0;
        CHECK(posix_spawn(&child, argv[0], NULL, NULL, arguments, environ) == 0 && waitpid(child, &status, 0) == child &&
              WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }

    if (g_failures > 0) {
        printf("FAILED %d\n", g_failures);
        return 1;
    }
    printf("PASS: pdfkit_view_following\n");
    return 0;
}
