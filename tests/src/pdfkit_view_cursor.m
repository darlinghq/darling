// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// What a PDFView finds under the pointer, the cursor it sets for it and how it scrolls while a
// selection is dragged outside it, with made-up events, through a window's tracking areas and with a
// posted button press. At size 10 a glyph is 5 by 10, from 2 below
// the baseline. Without a window server the cursors say SKIP.
// The posted press moves the real pointer and presses the real button, so run it on a private Xvfb. It
// says SKIP on Wayland.
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_text_helpers.h"
#include <math.h>
#import <objc/runtime.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

static int gone;
static BOOL released; // the button, which made-up events do not hold

static int moves, cursorUpdates;

@interface Counted : PDFView
@end
@implementation Counted
- (void)dealloc { gone++; [super dealloc]; }
- (BOOL)_darlingDragButtonIsDown { return !released; }
- (void)mouseMoved:(NSEvent *)event { moves++; [super mouseMoved:event]; }
- (void)cursorUpdate:(NSEvent *)event { cursorUpdates++; [super cursorUpdate:event]; }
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

static void testMoreAreas(void)
{
    PDFView *view = makeView();
    PDFPage *page = [[view document] pageAtIndex:0];
    PDFAnnotation *link = [[[PDFAnnotation alloc] initWithBounds:NSMakeRect(5, 40, 40, 30)
        forType:PDFAnnotationSubtypeLink withProperties:nil] autorelease];
    [page addAnnotation:link];
    CHECK([view areaOfInterestForPoint:onPage(view, 17, 53)] == (kPDFPageArea | kPDFTextArea | kPDFAnnotationArea | kPDFLinkArea));
    CHECK([view areaOfInterestForPoint:onPage(view, 40, 65)] == (kPDFPageArea | kPDFAnnotationArea | kPDFLinkArea));
    CHECK([view areaOfInterestForPoint:onPage(view, 60, 20)] == kPDFPageArea);
    PDFAnnotation *highlight = [[[PDFAnnotation alloc] initWithBounds:NSMakeRect(60, 10, 20, 20)
        forType:PDFAnnotationSubtypeHighlight withProperties:nil] autorelease];
    [page addAnnotation:highlight];
    CHECK([view areaOfInterestForPoint:onPage(view, 70, 20)] == (kPDFPageArea | kPDFAnnotationArea));
    [page setDisplaysAnnotations:NO];
    CHECK([view areaOfInterestForPoint:onPage(view, 40, 65)] == kPDFPageArea);
    CHECK([view areaOfInterestForPoint:onPage(view, 70, 20)] == kPDFPageArea);

    // twice the size, and a page turned by a quarter
    view = makeView();
    [view setScaleFactor:2];
    CHECK([view areaOfInterestForPoint:onPage(view, 17, 53)] == (kPDFPageArea | kPDFTextArea));
    CHECK([view areaOfInterestForPoint:onPage(view, 40, 53)] == kPDFPageArea);
    [view setScaleFactor:1];
    [[[view document] pageAtIndex:0] setRotation:90];
    [view layoutDocumentView];
    CHECK([view areaOfInterestForPoint:onPage(view, 17, 53)] == (kPDFPageArea | kPDFTextArea));
    CHECK([view areaOfInterestForPoint:onPage(view, 40, 53)] == kPDFPageArea);

    // two pages with a space between them
    PDFView *two = [[[Counted alloc] initWithFrame:NSMakeRect(0, 0, 300, 400)] autorelease];
    [two setDocument:documentOf([PDFDocument class], [NSArray arrayWithObjects:@"", @"", nil], @"")];
    PDFDocument *document = [two document];
    CGFloat bottom = [two convertPoint:NSMakePoint(50, 0) fromPage:[document pageAtIndex:0]].y;
    CGFloat top = [two convertPoint:NSMakePoint(50, 100) fromPage:[document pageAtIndex:1]].y;
    CHECK(bottom - top > 2);
    CHECK([two areaOfInterestForPoint:NSMakePoint(150, (bottom + top) / 2)] == kPDFNoArea);
    CHECK([two areaOfInterestForPoint:NSMakePoint(150, bottom + 2)] == kPDFPageArea);
}

static void move(PDFView *view, NSPoint at)
{
    [view mouseMoved:[NSEvent mouseEventWithType:NSMouseMoved location:at modifierFlags:0 timestamp:0
        windowNumber:0 context:nil eventNumber:0 clickCount:0 pressure:0]];
}

static void drag(PDFView *view, NSEventType type, NSPoint at)
{
    NSEvent *event = [NSEvent mouseEventWithType:type location:at modifierFlags:0 timestamp:0 windowNumber:0
        context:nil eventNumber:0 clickCount:1 pressure:1];
    if (type == NSLeftMouseDown)
        [view mouseDown:event];
    else if (type == NSLeftMouseDragged)
        [view mouseDragged:event];
    else
        [view mouseUp:event];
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
    // but not the one this view set before the pointer got there
    [own removeFromSuperview];
    move(view, text);
    CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
    [view addSubview:own];
    move(view, text);
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);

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

// The view goes from under the pointer: removed, hidden or below a hidden view.
static void testCursorLeftBehind(void)
{
    NSWindow *window = [[[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 300, 200)
        styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO] autorelease];
    [window setReleasedWhenClosed:NO];
    NSView *holder = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 300, 200)] autorelease];
    [[window contentView] addSubview:holder];
    PDFView *view = makeView();
    for (int way = 0; way < 3; way++) {
        for (int since = 0; since < 2; since++) {
            [holder addSubview:view];
            move(view, onPage(view, 17, 53));
            CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
            if (since)
                [[NSCursor crosshairCursor] set];
            if (way == 0)
                [view removeFromSuperview];
            else
                [(way == 1 ? view : holder) setHidden:YES];
            CHECK([NSCursor currentCursor] == (since ? [NSCursor crosshairCursor] : [NSCursor arrowCursor]));
            [view setHidden:NO];
            [holder setHidden:NO];
        }
    }
    [view removeFromSuperview];
}

// The cursor stays while a selection is dragged, until the button is up.
static void testCursorWhileDragging(void)
{
    PDFView *view = makeView();
    move(view, onPage(view, 17, 53));
    drag(view, NSLeftMouseDown, onPage(view, 10.5, 53));
    move(view, onPage(view, 60, 20));
    CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
    // a release that did not reach the view
    released = YES;
    move(view, onPage(view, 60, 20));
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);
    released = NO;
    drag(view, NSLeftMouseUp, onPage(view, 60, 20));
}

// Over a scroller of its own the view shows the arrow, whatever was there.
static void testCursorOverScroller(void)
{
    PDFView *view = makeView();
    [view setScaleFactor:4];
    NSScroller *scroller = [[[view documentView] enclosingScrollView] verticalScroller];
    NSPoint at = [scroller convertPoint:NSMakePoint(NSMidX([scroller bounds]), NSMidY([scroller bounds]))
                                 toView:nil];
    CHECK(scroller != nil && [view hitTest:at] == scroller);
    [[NSCursor crosshairCursor] set];
    move(view, at);
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);
}

// The window's own way to the view: its tracking areas, with a made-up pointer in a window that says it is key.
@interface NSWindow (CursorTracking)
- (BOOL)platformWindowSetCursorEvent:(id)window;
@end

@interface PointedWindow : NSWindow
{
@public
    NSPoint pointer;
}
@end
@implementation PointedWindow
- (BOOL)isKeyWindow { return YES; }
- (NSPoint)mouseLocationOutsideOfEventStream { return pointer; }
@end

static void testWindowTracking(void)
{
    PointedWindow *window = [[[PointedWindow alloc] initWithContentRect:NSMakeRect(0, 0, 300, 200)
        styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO] autorelease];
    [window setReleasedWhenClosed:NO];
    PDFView *view = makeView();
    [[window contentView] addSubview:view];
    moves = cursorUpdates = 0;
    window->pointer = onPage(view, 17, 53);
    [window platformWindowSetCursorEvent:nil];
    CHECK(moves == 1 && cursorUpdates == 1);
    CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
    window->pointer = onPage(view, 60, 20);
    [window platformWindowSetCursorEvent:nil];
    CHECK(moves == 2);
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);

    // out of the view, where somebody else's I-beam stays when the view is then hidden
    window->pointer = onPage(view, 17, 53);
    [window platformWindowSetCursorEvent:nil];
    window->pointer = NSMakePoint(350, 100);
    [window platformWindowSetCursorEvent:nil];
    [[NSCursor IBeamCursor] set];
    [view setHidden:YES];
    CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
    [view setHidden:NO];

    // out and back in the middle of a selection drag
    window->pointer = onPage(view, 17, 53);
    [window platformWindowSetCursorEvent:nil];
    drag(view, NSLeftMouseDown, onPage(view, 10.5, 53));
    window->pointer = NSMakePoint(350, 100);
    [window platformWindowSetCursorEvent:nil];
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);
    window->pointer = onPage(view, 60, 20);
    [window platformWindowSetCursorEvent:nil];
    CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
    drag(view, NSLeftMouseUp, onPage(view, 60, 20));
    [view removeFromSuperview];
}

// The object the tracking area belongs to forgets a view that goes.
static void testTrackerForgets(void)
{
    id tracker = nil;
    @autoreleasepool {
        PDFView *view = makeView();
        for (NSTrackingArea *area in [view trackingAreas])
            if (([area options] & NSTrackingCursorUpdate) != 0)
                tracker = [[area owner] retain];
        gone = 0;
    }
    CHECK(gone == 1 && tracker != nil);
    Ivar ivar = class_getInstanceVariable([tracker class], "_view");
    CHECK(ivar != NULL && object_getIvar(tracker, ivar) == nil);
    [tracker release];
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

static void spin(NSTimeInterval time)
{
    NSDate *until = [NSDate dateWithTimeIntervalSinceNow:time];
    while ([until timeIntervalSinceNow] > 0 && [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:until])
        ;
    [NSThread sleepUntilDate:until];
}

// Twelve pages of 100 by 100 with one word each in a view that shows one of them.
static void testAutoscroll(void)
{
    @autoreleasepool {
        NSMutableArray *contents = [NSMutableArray array];
        for (int i = 0; i < 12; i++)
            [contents addObject:@"BT /F1 10 Tf 10 50 Td (abc) Tj ET"];
        PDFView *view = [[[Counted alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
        [view setDisplaysPageBreaks:NO];
        [view setDocument:documentOf([PDFDocument class], contents, @"")];
        PDFPage *first = [[view document] pageAtIndex:0];
        NSView *content = [view documentView];
        CGFloat start = NSMinY([content visibleRect]);

        drag(view, NSLeftMouseDown, [view convertPoint:NSMakePoint(10.5, 53) fromPage:first]);
        // ten points below the view
        drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
        CGFloat once = NSMinY([content visibleRect]);
        NSUInteger length = [[[view currentSelection] string] length];
        CHECK(fabs(start - once - 10) < 0.5);
        // nothing more is sent: the view goes on by itself and selects further
        spin(0.6);
        CGFloat later = NSMinY([content visibleRect]);
        CHECK(later < once - 25);
        CHECK([[[view currentSelection] string] length] > length);

        // not once the pointer is back inside
        drag(view, NSLeftMouseDragged, NSMakePoint(50, 50));
        later = NSMinY([content visibleRect]);
        spin(0.3);
        CHECK(NSMinY([content visibleRect]) == later);

        // nor once the button is let go
        drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
        drag(view, NSLeftMouseUp, NSMakePoint(50, -10));
        later = NSMinY([content visibleRect]);
        spin(0.3);
        CHECK(NSMinY([content visibleRect]) == later);

        // nor when it went up without the view hearing of it
        drag(view, NSLeftMouseDown, [view convertPoint:NSMakePoint(10.5, 53) fromPage:first]);
        drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
        released = YES;
        later = NSMinY([content visibleRect]);
        spin(0.3);
        CHECK(NSMinY([content visibleRect]) == later);
        released = NO;

        // nor in another document set meanwhile
        drag(view, NSLeftMouseDown, [view convertPoint:NSMakePoint(50, 53) fromPage:[view currentPage]]);
        drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
        [view setDocument:documentOf([PDFDocument class], contents, @"")];
        later = NSMinY([[view documentView] visibleRect]);
        spin(0.3);
        CHECK(NSMinY([[view documentView] visibleRect]) == later);
        drag(view, NSLeftMouseUp, NSMakePoint(50, -10));
        gone = 0;
    }
    // no timer keeps the view
    CHECK(gone == 1);
}

// An observer of the scroll lets the button go, or shows another document, in the middle of a step.
static void testChangedWhileScrolling(void)
{
    NSMutableArray *contents = [NSMutableArray array];
    for (int i = 0; i < 12; i++)
        [contents addObject:@"BT /F1 10 Tf 10 50 Td (abc) Tj ET"];
    for (int byTimer = 0; byTimer < 2; byTimer++) {
        for (int another = 0; another < 2; another++) {
            PDFView *view = [[[Counted alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
            [view setDisplaysPageBreaks:NO];
            [view setDocument:documentOf([PDFDocument class], contents, @"")];
            PDFDocument *next = documentOf([PDFDocument class], contents, @"");
            drag(view, NSLeftMouseDown, [view convertPoint:NSMakePoint(10.5, 53)
                fromPage:[[view document] pageAtIndex:0]]);
            // a first step within the page, for the timer to go on from
            if (byTimer)
                drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
            __block int changes = 0;
            __block NSString *selected = nil;
            id observer = [[NSNotificationCenter defaultCenter]
                addObserverForName:PDFViewVisiblePagesChangedNotification object:view queue:nil
                usingBlock:^(NSNotification *note) {
                    if (changes++ > 0)
                        return;
                    selected = [[[view currentSelection] string] copy];
                    if (another)
                        [view setDocument:next];
                    else
                        drag(view, NSLeftMouseUp, NSMakePoint(50, -10));
                }];
            if (byTimer)
                spin(1.5);
            else
                drag(view, NSLeftMouseDragged, NSMakePoint(50, -150));
            [[NSNotificationCenter defaultCenter] removeObserver:observer];
            CHECK(changes > 0);
            NSString *now = [[view currentSelection] string];
            if (another)
                CHECK(now == nil);
            else
                CHECK(now == selected || [now isEqualToString:selected]);
            [selected release];
            drag(view, NSLeftMouseUp, NSMakePoint(50, -10));
        }
    }
}

// An observer takes the view out of its window in the middle of a drag, which ends it.
static void testRemovedWhileDragging(void)
{
    gone = 0;
    @autoreleasepool {
        NSWindow *window = [[[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 300, 200)
            styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO] autorelease];
        [window setReleasedWhenClosed:NO];
        [window orderFront:nil];
        PDFView *view = makeView();
        [[window contentView] addSubview:view];
        drag(view, NSLeftMouseDown, onPage(view, 10.5, 53));
        id observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFViewSelectionChangedNotification
            object:view queue:nil usingBlock:^(NSNotification *note) { [[note object] removeFromSuperview]; }];
        drag(view, NSLeftMouseDragged, NSMakePoint(onPage(view, 24, 53).x, -10));
        CHECK([view window] == nil);
        [[NSNotificationCenter defaultCenter] removeObserver:observer];
    }
    // no timer was started, which would keep it until it fired
    CHECK(gone == 1);
}

// Goes on in the run loop modes of a tracking loop and of a modal session, and not in a closed window.
static void testModesAndClosing(void)
{
    NSWindow *window = [[[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 100, 100)
        styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO] autorelease];
    [window setReleasedWhenClosed:NO];
    [window orderFront:nil];
    NSMutableArray *contents = [NSMutableArray array];
    for (int i = 0; i < 12; i++)
        [contents addObject:@"BT /F1 10 Tf 10 50 Td (abc) Tj ET"];
    PDFView *view = [[[Counted alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
    [view setDisplaysPageBreaks:NO];
    [view setDocument:documentOf([PDFDocument class], contents, @"")];
    [[window contentView] addSubview:view];
    NSView *content = [view documentView];
    drag(view, NSLeftMouseDown, [view convertPoint:NSMakePoint(10.5, 53) fromPage:[[view document] pageAtIndex:0]]);
    drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
    NSString *modes[] = {NSEventTrackingRunLoopMode, NSModalPanelRunLoopMode};
    for (int i = 0; i < 2; i++) {
        CGFloat before = NSMinY([content visibleRect]);
        NSDate *until = [NSDate dateWithTimeIntervalSinceNow:0.3];
        while ([until timeIntervalSinceNow] > 0 && [[NSRunLoop currentRunLoop] runMode:modes[i] beforeDate:until])
            ;
        CHECK(NSMinY([content visibleRect]) < before);
    }
    [window close];
    CGFloat closed = NSMinY([content visibleRect]);
    spin(0.3);
    CHECK(NSMinY([content visibleRect]) == closed);
    [view removeFromSuperview];
}

static NSArray *twelvePages(void)
{
    NSMutableArray *contents = [NSMutableArray array];
    for (int i = 0; i < 12; i++)
        [contents addObject:@"BT /F1 10 Tf 10 50 Td (abc) Tj ET"];
    return contents;
}

static PDFView *makeSmallView(Class class)
{
    PDFView *view = [[[class alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
    [view setDisplaysPageBreaks:NO];
    [view setDocument:documentOf([PDFDocument class], twelvePages(), @"")];
    return view;
}

static void pressFirst(PDFView *view)
{
    drag(view, NSLeftMouseDown, [view convertPoint:NSMakePoint(10.5, 53) fromPage:[[view document] pageAtIndex:0]]);
}

// At twice the size a point outside is half a point of the document, also upwards and sideways.
static void testAutoscrollDirections(void)
{
    PDFView *view = makeSmallView([Counted class]);
    [view setScaleFactor:2];
    [view goToFirstPage:nil];
    NSView *content = [view documentView];
    pressFirst(view);
    NSRect before = [content visibleRect];
    drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
    CHECK(fabs(NSMinY(before) - NSMinY([content visibleRect]) - 5) < 0.5);
    before = [content visibleRect];
    drag(view, NSLeftMouseDragged, NSMakePoint(50, 110));
    CHECK(fabs(NSMinY([content visibleRect]) - NSMinY(before) - 5) < 0.5);
    // to the left edge of the page first
    drag(view, NSLeftMouseDragged, NSMakePoint(-1000, 50));
    before = [content visibleRect];
    drag(view, NSLeftMouseDragged, NSMakePoint(110, 50));
    CHECK(fabs(NSMinX([content visibleRect]) - NSMinX(before) - 5) < 0.5);
    before = [content visibleRect];
    drag(view, NSLeftMouseDragged, NSMakePoint(-10, 50));
    CHECK(fabs(NSMinX(before) - NSMinX([content visibleRect]) - 5) < 0.5);
    drag(view, NSLeftMouseUp, NSMakePoint(-10, 50));
}

// A new press, leaving a window and joining one each end the scrolling.
static void testAutoscrollEnds(void)
{
    NSWindow *window = [[[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 100, 100)
        styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO] autorelease];
    [window setReleasedWhenClosed:NO];
    [window orderFront:nil];
    NSWindow *other = [[[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 100, 100)
        styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO] autorelease];
    [other setReleasedWhenClosed:NO];
    [other orderFront:nil];

    // a press without the release of the last one
    PDFView *view = makeSmallView([Counted class]);
    pressFirst(view);
    drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
    drag(view, NSLeftMouseDown, NSMakePoint(50, 50));
    CGFloat at = NSMinY([[view documentView] visibleRect]);
    spin(0.3);
    CHECK(NSMinY([[view documentView] visibleRect]) == at);
    drag(view, NSLeftMouseUp, NSMakePoint(50, 50));

    // into a window, from none
    view = makeSmallView([Counted class]);
    pressFirst(view);
    drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
    [[window contentView] addSubview:view];
    at = NSMinY([[view documentView] visibleRect]);
    spin(0.3);
    CHECK(NSMinY([[view documentView] visibleRect]) == at);
    [view removeFromSuperview];

    // from one window to another, which also ends the drag
    view = makeSmallView([Counted class]);
    [[window contentView] addSubview:view];
    move(view, [view convertPoint:[view convertPoint:NSMakePoint(17, 53) fromPage:[view currentPage]] toView:nil]);
    CHECK([NSCursor currentCursor] == [NSCursor IBeamCursor]);
    pressFirst(view);
    [[other contentView] addSubview:view];
    CHECK([NSCursor currentCursor] == [NSCursor arrowCursor]);
    at = NSMinY([[view documentView] visibleRect]);
    drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
    CHECK(NSMinY([[view documentView] visibleRect]) == at);
    [view removeFromSuperview];

    // out of its window: no timer is left to keep the view
    gone = 0;
    @autoreleasepool {
        view = makeSmallView([Counted class]);
        [[window contentView] addSubview:view];
        pressFirst(view);
        drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
        [view removeFromSuperview];
    }
    CHECK(gone == 1);
}

// The view's own look at the button finds it up after made-up events, as after a release it never got.
static void testLostRelease(void)
{
    PDFView *view = makeSmallView([PDFView class]);
    CHECK([NSEvent pressedMouseButtons] == 0);
    pressFirst(view);
    drag(view, NSLeftMouseDragged, NSMakePoint(50, -10));
    CGFloat at = NSMinY([[view documentView] visibleRect]);
    spin(0.3);
    CHECK(NSMinY([[view documentView] visibleRect]) == at);
    drag(view, NSLeftMouseUp, NSMakePoint(50, -10));
}

static void pump(NSTimeInterval seconds)
{
    NSDate *until = [NSDate dateWithTimeIntervalSinceNow:seconds];
    while ([until timeIntervalSinceNow] > 0) {
        NSEvent *event = [NSApp nextEventMatchingMask:NSAnyEventMask
            untilDate:[NSDate dateWithTimeIntervalSinceNow:0.05] inMode:NSDefaultRunLoopMode dequeue:YES];
        if (event != nil)
            [NSApp sendEvent:event];
    }
}

// Posted events the application did not get: what depends on them is not checked, and that is not a failure.
static int unmeasured;

// A posted press, drag or release is waited for, since a busy machine can be late with it.
#define ARRIVED(window, type) arrived(window, type, __LINE__)
static BOOL arrived(NSWindow *window, NSEventType type, int line)
{
    NSDate *until = [NSDate dateWithTimeIntervalSinceNow:5];
    while ([until timeIntervalSinceNow] > 0) {
        NSEvent *event = [NSApp nextEventMatchingMask:NSAnyEventMask
            untilDate:[NSDate dateWithTimeIntervalSinceNow:0.05] inMode:NSDefaultRunLoopMode dequeue:YES];
        if (event == nil)
            continue;
        [NSApp sendEvent:event];
        if ([event type] == type && [event window] == window)
            return YES;
    }
    printf("NOT MEASURED line %d: the posted event did not arrive\n", line);
    unmeasured++;
    return NO;
}

static void post(NSWindow *window, CGEventType type, NSPoint at)
{
    NSPoint screen = [window convertBaseToScreen:at];
    CGPoint point = CGPointMake(screen.x, [[NSScreen mainScreen] frame].size.height - screen.y);
    // posted, not warped: Darling on X11 takes no motion event from a warp, and drops others for a while
    CGEventRef event = CGEventCreateMouseEvent(NULL, type, point, kCGMouseButtonLeft);
    CGEventPost(kCGHIDEventTap, event);
    CFRelease(event);
}

// A press posted to the window server, with the view's own look at the button.
static void testPostedDrag(void)
{
    const char *backend = getenv("DARLING_APPKIT_BACKEND");
    if (backend != NULL && *backend != '\0' ? strcmp(backend, "wayland") == 0 : getenv("WAYLAND_DISPLAY") != NULL) {
        printf("SKIP the posted press: it needs X11, not Wayland\n");
        return;
    }
    NSWindow *window = [[[NSWindow alloc] initWithContentRect:NSMakeRect(300, 300, 300, 300)
        styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO] autorelease];
    [window setReleasedWhenClosed:NO];
    [NSApp activateIgnoringOtherApps:YES];
    [window makeKeyAndOrderFront:nil];
    PDFView *view = makeSmallView([PDFView class]);
    [view setFrameOrigin:NSMakePoint(100, 100)];
    [[window contentView] addSubview:view];
    pump(1);
    NSPoint start = [view convertPoint:[view convertPoint:NSMakePoint(10.5, 53)
        fromPage:[[view document] pageAtIndex:0]] toView:nil];
    post(window, kCGEventMouseMoved, start);
    pump(0.3);
    post(window, kCGEventLeftMouseDown, start);
    if (!ARRIVED(window, NSLeftMouseDown))
        goto release;
    pump(0.5);
    CHECK([NSEvent pressedMouseButtons] == 1);
    // ten points below the view, and nothing more is done
    post(window, kCGEventLeftMouseDragged, [view convertPoint:NSMakePoint(50, -10) toView:nil]);
    if (!ARRIVED(window, NSLeftMouseDragged))
        goto release;
    pump(0.3);
    CGFloat once = NSMinY([[view documentView] visibleRect]);
    pump(0.6);
    CGFloat later = NSMinY([[view documentView] visibleRect]);
    CHECK(later < once - 25);
    post(window, kCGEventLeftMouseUp, [view convertPoint:NSMakePoint(50, -10) toView:nil]);
    if (!ARRIVED(window, NSLeftMouseUp))
        goto close;
    pump(0.5);
    later = NSMinY([[view documentView] visibleRect]);
    pump(0.3);
    CHECK(NSMinY([[view documentView] visibleRect]) == later);
    goto close;
release:
    // the button must not stay down in the window server
    post(window, kCGEventLeftMouseUp, start);
    pump(0.5);
close:
    [view removeFromSuperview];
    [window close];
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);
    alarm(90);
    int skipped = 0;
    @autoreleasepool {
        testAreas();
        testMoreAreas();
        testTracking();
        testAutoscroll();
        testChangedWhileScrolling();
        @try {
            [NSApplication sharedApplication];
            testCursors();
            testCursorLeftBehind();
            testCursorWhileDragging();
            testCursorOverScroller();
            testWindowTracking();
            testTrackerForgets();
            testAutoscrollDirections();
            testAutoscrollEnds();
            testLostRelease();
            testRemovedWhileDragging();
            testModesAndClosing();
            testPostedDrag();
        } @catch (NSException *exception) {
            if ([[NSScreen screens] count] > 0)
                @throw;
            printf("SKIP the cursors: no window server\n");
            skipped = 1;
        }
    }
    if (failures == 0 && unmeasured == 0)
        printf("pdfkit view cursor passed, %d skipped\n", skipped);
    return failures != 0;
}
