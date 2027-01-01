// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// What a PDFView finds under the pointer, the cursor it sets for it, with made-up events. At size
// 10 a glyph is 5 by 10, from 2 below the baseline. Without a window server the cursors say SKIP.
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_text_helpers.h"
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

static int gone;

@interface Counted : PDFView
@end
@implementation Counted
- (void)dealloc { gone++; [super dealloc]; }
@end

// "abc" from (10, 48) to (25, 58) on a page of 100 by 100, in the middle of a view of 300 by 200
static PDFView *makeView(void)
{
    PDFView *view = [[[Counted alloc] initWithFrame:NSMakeRect(0, 0, 300, 200)] autorelease];
    [view setDisplaysPageBreaks:NO];
    [view setDocument:documentOf([PDFDocument class],
        [NSArray arrayWithObject:@"BT /F1 10 Tf 10 50 Td (abc) Tj ET"], @"")];
    return view;
}

static NSPoint onPage(PDFView *view, CGFloat x, CGFloat y)
{
    return [view convertPoint:NSMakePoint(x, y) fromPage:[[view document] pageAtIndex:0]];
}

static void testAreas(void)
{
    PDFView *view = makeView();
    CHECK([view areaOfInterestForPoint:onPage(view, 17, 53)] == (kPDFPageArea | kPDFTextArea));
    CHECK([view areaOfInterestForPoint:onPage(view, 60, 20)] == kPDFPageArea);
    // beside the page, outside the view, and with no document
    CHECK([view areaOfInterestForPoint:NSMakePoint(5, 5)] == kPDFNoArea);
    CHECK([view areaOfInterestForPoint:NSMakePoint(-20, 100)] == kPDFNoArea);
    NSEvent *event = [NSEvent mouseEventWithType:NSMouseMoved location:onPage(view, 17, 53) modifierFlags:0
        timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:0 pressure:0];
    CHECK([view areaOfInterestForMouse:event] == (kPDFPageArea | kPDFTextArea));
    [view setDocument:nil];
    CHECK([view areaOfInterestForPoint:NSMakePoint(150, 100)] == kPDFNoArea);
}

static void move(PDFView *view, NSPoint at)
{
    [view mouseMoved:[NSEvent mouseEventWithType:NSMouseMoved location:at modifierFlags:0 timestamp:0
        windowNumber:0 context:nil eventNumber:0 clickCount:0 pressure:0]];
}

static void testCursors(void)
{
    PDFView *view = makeView();
    move(view, onPage(view, 17, 53));
    CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
    move(view, onPage(view, 60, 20));
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);
    move(view, onPage(view, 17, 53));
    move(view, NSMakePoint(5, 5));
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);
    [view setCursorForAreaOfInterest:kPDFPageArea | kPDFLinkArea];
    CHECK([NSCursor currentCursor] == [NSCursor pointingHandCursor]);

    // a view of the application's on the text keeps its cursor
    NSPoint text = onPage(view, 17, 53);
    NSView *own = [[[NSView alloc] initWithFrame:NSMakeRect(text.x - 5, text.y - 5, 10, 10)] autorelease];
    [view addSubview:own];
    [[NSCursor crosshairCursor] set];
    move(view, text);
    CHECK([NSCursor currentCursor] == [NSCursor crosshairCursor]);

    // and so does a view beside it in a window that lies over it
    [own removeFromSuperview];
    NSWindow *window = [[[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 300, 200)
        styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO] autorelease];
    [window setReleasedWhenClosed:NO];
    [[window contentView] addSubview:view];
    move(view, onPage(view, 60, 20));
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);
    [[window contentView] addSubview:own];
    [[NSCursor crosshairCursor] set];
    move(view, text);
    CHECK([NSCursor currentCursor] == [NSCursor crosshairCursor]);
    [own removeFromSuperview];
    move(view, text);
    CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
    [view removeFromSuperview];
}

static void testTracking(void)
{
    @autoreleasepool {
        PDFView *view = makeView();
        NSUInteger found = 0;
        for (NSTrackingArea *area in [view trackingAreas])
            found += ([area options] & (NSTrackingMouseMoved | NSTrackingCursorUpdate)) ==
                     (NSTrackingMouseMoved | NSTrackingCursorUpdate);
        CHECK(found == 1);
        gone = 0;
    }
    // the tracking area does not keep the view
    CHECK(gone == 1);
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);
    alarm(60);
    int skipped = 0;
    @autoreleasepool {
        testAreas();
        testTracking();
        @try {
            [NSApplication sharedApplication];
            testCursors();
        } @catch (NSException *exception) {
            if ([[NSScreen screens] count] > 0)
                @throw;
            printf("SKIP the cursors: no window server\n");
            skipped = 1;
        }
    }
    if (failures == 0)
        printf("pdfkit view cursor passed, %d skipped\n", skipped);
    return failures != 0;
}
