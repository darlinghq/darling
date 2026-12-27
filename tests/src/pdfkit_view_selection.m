// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Selecting text in a PDFView with made-up mouse events. The view has no window. At size 10 a glyph is 5 by 10 (a space 2.5 wide), from 2 below the baseline.
// What needs a window server says SKIP without one; the last line counts those.
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_text_helpers.h"
#include <math.h>
#include <sys/resource.h>
#include <unistd.h>

// A subclass that takes the mouse events and hands them on.
@interface Counting : PDFView
{
@public
    int _downs, _drags, _ups;
}
@end
@implementation Counting
- (void)mouseDown:(NSEvent *)event { _downs++; [super mouseDown:event]; }
- (void)mouseDragged:(NSEvent *)event { _drags++; [super mouseDragged:event]; }
- (void)mouseUp:(NSEvent *)event { _ups++; [super mouseUp:event]; }
@end

// "abc abc\nxyz", an empty page, "ABC end"
static PDFDocument *threePages(Class class)
{
    return documentOf(class, [NSArray arrayWithObjects:
        @"BT /F1 10 Tf 10 50 Td (abc abc) Tj 0 -20 Td (xyz) Tj ET", @"",
        @"BT /F1 10 Tf 10 50 Td (ABC end) Tj ET", nil], @"");
}

// What AppKit raises without a window server.
extern NSString *NSWindowServerCommunicationException;
static int skipped;

static void skip(const char *what)
{
    printf("SKIP %s: no window server\n", what);
    skipped++;
}

// Runs a part of the test, which ends with SKIP where it asks for the window server and there is none.
static void run(const char *name, void (*part)(void))
{
    @try {
        @autoreleasepool {
            part();
        }
    } @catch (NSException *exception) {
        if (![[exception name] isEqualToString:NSWindowServerCommunicationException])
            @throw;
        skip(name);
    }
}

static BOOL haveServer;

static void startApplication(void)
{
    [NSApplication sharedApplication];
    haveServer = [[NSScreen screens] count] > 0;
    if (!haveServer)
        skip("NSApplication");
}

// A view of the given size on the document, at scale 1 and without space between the pages.
static Counting *viewOf(PDFDocument *document, CGFloat width, CGFloat height)
{
    Counting *view = [[[Counting alloc] initWithFrame:NSMakeRect(0, 0, width, height)] autorelease];
    [view setDisplaysPageBreaks:NO];
    [view setDocument:document];
    return view;
}

static void send(PDFView *view, NSEventType type, int pageIndex, CGFloat x, CGFloat y, NSUInteger flags,
    NSInteger clicks)
{
    NSPoint at = [view convertPoint:NSMakePoint(x, y) fromPage:[[view document] pageAtIndex:pageIndex]];
    NSEvent *event = [NSEvent mouseEventWithType:type location:at modifierFlags:flags timestamp:0
        windowNumber:0 context:nil eventNumber:0 clickCount:clicks pressure:1];
    if (type == NSLeftMouseDown)
        [view mouseDown:event];
    else if (type == NSLeftMouseDragged)
        [view mouseDragged:event];
    else
        [view mouseUp:event];
}

static void click(PDFView *view, int page, CGFloat x, CGFloat y, NSUInteger flags, NSInteger clicks)
{
    send(view, NSLeftMouseDown, page, x, y, flags, clicks);
    send(view, NSLeftMouseUp, page, x, y, flags, clicks);
}

static void drag(PDFView *view, int page, CGFloat x, CGFloat y, int toPage, CGFloat toX, CGFloat toY)
{
    send(view, NSLeftMouseDown, page, x, y, 0, 1);
    send(view, NSLeftMouseDragged, toPage, toX, toY, 0, 1);
    send(view, NSLeftMouseUp, toPage, toX, toY, 0, 1);
}

static void checkSelected(int at, PDFView *view, NSString *expected)
{
    NSString *got = [[view currentSelection] string];
    if (got != expected && ![got isEqualToString:expected]) {
        printf("FAIL line %d: \"%s\", expected \"%s\"\n", at, [got UTF8String], [expected UTF8String]);
        failures++;
    }
}
// expected nil: no selection
#define SELECTED(view, expected) checkSelected(__LINE__, view, expected)

static void testMouse(void)
{
    // all three pages in sight, the first at the top
    Counting *view = viewOf(threePages([PDFDocument class]), 100, 300);
    __block int changes = 0;
    id observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFViewSelectionChangedNotification
        object:view queue:nil usingBlock:^(NSNotification *n) { (void)n; changes++; }];

    send(view, NSLeftMouseDown, 0, 10.5, 53, 0, 1);
    send(view, NSLeftMouseDragged, 0, 24, 53, 0, 1);
    send(view, NSLeftMouseDragged, 0, 24.5, 53, 0, 1);
    send(view, NSLeftMouseUp, 0, 24.5, 53, 0, 1);
    // a straight drag over the middles of a, b and c; the second event selects the same
    SELECTED(view, @"abc");
    CHECK(changes == 1 && view->_downs == 1 && view->_drags == 2 && view->_ups == 1);
    // a drag without a press selects nothing more
    send(view, NSLeftMouseDragged, 0, 40, 53, 0, 1);
    SELECTED(view, @"abc");
    // a click, also on empty space, clears
    click(view, 0, 80, 80, 0, 1);
    SELECTED(view, nil);

    drag(view, 0, 24, 53, 0, 10.5, 53);
    SELECTED(view, @"abc");
    drag(view, 0, 13, 53, 0, 18, 33);
    SELECTED(view, @"bc abc\nxy");
    drag(view, 0, 13, 53, 2, 23, 53);
    SELECTED(view, @"bc abc\nxyz\nABC");
    // upwards, from the second line to the first
    drag(view, 0, 23, 33, 0, 13, 53);
    SELECTED(view, @"bc abc\nxyz");
    // no line feed at an edge: from the left edge of a line, from past the end of one, and up to the next
    drag(view, 0, 10.5, 33, 0, 24, 33);
    SELECTED(view, @"xyz");
    drag(view, 0, 45, 53, 0, 24, 33);
    SELECTED(view, @"xyz");
    drag(view, 0, 13, 53, 0, 10.5, 33);
    SELECTED(view, @"bc abc");
    // before the first character of a page: up to the end of the one before
    drag(view, 0, 13, 53, 2, 10.5, 53);
    SELECTED(view, @"bc abc\nxyz");

    click(view, 0, 18, 53, 0, 2);
    SELECTED(view, @"abc");
    click(view, 0, 18, 53, 0, 3);
    SELECTED(view, @"abc abc");
    // dragging after a double click keeps the whole word
    send(view, NSLeftMouseDown, 0, 18, 53, 0, 2);
    send(view, NSLeftMouseDragged, 0, 11, 53, 0, 2);
    SELECTED(view, @"abc");
    send(view, NSLeftMouseDragged, 0, 41, 53, 0, 2);
    send(view, NSLeftMouseUp, 0, 41, 53, 0, 2);
    SELECTED(view, @"abc abc");

    // shift extends from where the click was, to either side
    click(view, 0, 13, 53, 0, 1);
    click(view, 0, 34, 53, NSShiftKeyMask, 1);
    SELECTED(view, @"bc a");
    click(view, 0, 23, 53, NSShiftKeyMask, 1);
    SELECTED(view, @"bc");
    // and from a selection made by code
    [view setCurrentSelection:[[[view document] pageAtIndex:0] selectionForRange:NSMakeRange(4, 3)]];
    click(view, 0, 13, 53, NSShiftKeyMask, 1);
    SELECTED(view, @"bc abc");
    [[NSNotificationCenter defaultCenter] removeObserver:observer];

    // at twice the size the same points of the page are meant
    Counting *large = viewOf(threePages([PDFDocument class]), 200, 600);
    [large setScaleFactor:2];
    drag(large, 0, 10.5, 53, 0, 24, 53);
    SELECTED(large, @"abc");

    // dragging 30 points below a view that shows one page scrolls by as much
    Counting *small = viewOf(threePages([PDFDocument class]), 100, 100);
    PDFPage *first = [[small document] pageAtIndex:0];
    send(small, NSLeftMouseDown, 0, 13, 53, 0, 1);
    CGFloat before = [small convertPoint:NSZeroPoint fromPage:first].y;
    NSEvent *below = [NSEvent mouseEventWithType:NSLeftMouseDragged location:NSMakePoint(50, -30)
        modifierFlags:0 timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:1];
    [small mouseDragged:below];
    CHECK(fabs([small convertPoint:NSZeroPoint fromPage:first].y - before - 30) < 0.5);
    // from there to the end of the first page; the point is on the empty second one
    SELECTED(small, @"bc abc\nxyz");
}

// Two columns, the left one first in the content, and a line that runs up the page.
static void testDirections(void)
{
    Counting *view = viewOf(documentOf([PDFDocument class], [NSArray arrayWithObject:
        @"BT /F1 10 Tf 10 50 Td (abc) Tj 0 -20 Td (def) Tj 50 20 Td (ghi) Tj 0 -20 Td (jkl) Tj ET"], @""),
        100, 100);
    drag(view, 0, 10.5, 33, 0, 24, 33);
    SELECTED(view, @"def");
    drag(view, 0, 24, 33, 0, 10.5, 33);
    SELECTED(view, @"def");
    drag(view, 0, 60.5, 53, 0, 74, 53);
    SELECTED(view, @"ghi");

    // glyphs from y 10 up, x 42 to 52
    view = viewOf(documentOf([PDFDocument class], [NSArray arrayWithObject:
        @"BT /F1 10 Tf 0 1 -1 0 50 10 Tm (abc) Tj ET"], @""), 100, 100);
    drag(view, 0, 47, 10.5, 0, 47, 24);
    SELECTED(view, @"abc");
    drag(view, 0, 47, 24, 0, 47, 10.5);
    SELECTED(view, @"abc");
    // beside the line the height still counts
    drag(view, 0, 30, 10.5, 0, 30, 19);
    SELECTED(view, @"ab");
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);
    alarm(60);
    @autoreleasepool {
        run("NSApplication", startApplication);
        run("the mouse", testMouse);
        run("drag directions", testDirections);
    }
    if (failures == 0)
        printf("pdfkit view selection passed, %d skipped\n", skipped);
    return failures != 0;
}
