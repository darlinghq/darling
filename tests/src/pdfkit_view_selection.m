// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Selecting text in a PDFView: by code, with made-up mouse events, and as drawn into a bitmap. The
// view has no window. At size 10 a glyph is 5 by 10 (a space 2.5 wide), from 2 below the baseline.
// What needs a window server or a pasteboard says SKIP without one; the last line counts those.
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_encrypted_file.h"
#import "pdfkit_text_helpers.h"
#include <math.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

@interface Uncopyable : PDFDocument
@end
@implementation Uncopyable
- (BOOL)allowsCopying { return NO; }
@end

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

static BOOL haveServer;

// Runs a part of the test, which ends with SKIP where it asks for the window server and there is none.
static void run(const char *name, void (*part)(void))
{
    @try {
        @autoreleasepool {
            part();
        }
    } @catch (NSException *exception) {
        if (haveServer || ![[exception name] isEqualToString:NSWindowServerCommunicationException])
            @throw;
        skip(name);
    }
}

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

// Two columns, the left one first in the content; lines of different length; a ligature.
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

    // right of a short line, nearer to the longer one above: the line level with the pointer counts
    view = viewOf(documentOf([PDFDocument class], [NSArray arrayWithObject:
        @"BT /F1 10 Tf 10 50 Td (abc abc abc) Tj 0 -20 Td (xyz) Tj ET"], @""), 100, 100);
    drag(view, 0, 10.5, 33, 0, 52, 33);
    SELECTED(view, @"xyz");

    // x from 10 to 15, a ligature of two characters from there to 20
    view = viewOf([[[PDFDocument alloc] initWithData:fileWithObjects([NSArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R >>", @"<< /Type /Pages /Kids [4 0 R] /Count 1 >>",
        font(@"/Encoding << /BaseEncoding /WinAnsiEncoding /Differences [65 /f_i] >>"),
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] /Resources << /Font << /F1 3 0 R >> >> "
        @"/Contents 5 0 R >>", stream(@"", @"BT /F1 10 Tf 10 50 Td (xA) Tj ET"), nil])] autorelease], 100, 100);
    drag(view, 0, 10.5, 53, 0, 19, 53);
    SELECTED(view, @"xfi");
    drag(view, 0, 10.5, 53, 0, 16, 53);
    SELECTED(view, @"x");
}

// A line that runs up the page.
static void testUpwards(void)
{
    // glyphs from y 10 up, x 42 to 52
    Counting *view = viewOf(documentOf([PDFDocument class], [NSArray arrayWithObject:
        @"BT /F1 10 Tf 0 1 -1 0 50 10 Tm (abc) Tj ET"], @""), 100, 100);
    drag(view, 0, 47, 10.5, 0, 47, 24);
    SELECTED(view, @"abc");
    drag(view, 0, 47, 24, 0, 47, 10.5);
    SELECTED(view, @"abc");
    // beside the line the height still counts
    drag(view, 0, 30, 10.5, 0, 30, 19);
    SELECTED(view, @"ab");
}

static void testActions(void)
{
    PDFDocument *document = threePages([PDFDocument class]);
    Counting *view = viewOf(document, 100, 100);
    PDFPage *first = [document pageAtIndex:0], *last = [document pageAtIndex:2];
    CHECK([view acceptsFirstResponder]);
    [view selectAll:nil];
    SELECTED(view, @"abc abc\nxyz\nABC end");
    [view clearSelection];
    SELECTED(view, nil);
    [view setCurrentSelection:[first selectionForRange:NSMakeRange(0, 3)] animate:YES];
    SELECTED(view, @"abc");

    NSPasteboard *board = haveServer ? [NSPasteboard generalPasteboard] : nil;
    NSMenuItem *item = [[[NSMenuItem alloc] initWithTitle:@"Copy" action:@selector(copy:)
        keyEquivalent:@""] autorelease];
    CHECK([view validateMenuItem:item]);
    [view copy:nil];
    if (board == nil)
        skip("the pasteboard after a copy");
    else
        CHECK([[board stringForType:NSStringPboardType] isEqualToString:@"abc"]);

    // a document that does not allow copying: told of, and the pasteboard stays
    PDFDocument *closed = threePages([Uncopyable class]);
    Counting *other = viewOf(closed, 100, 100);
    __block int refused = 0;
    id observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFViewCopyPermissionNotification
        object:other queue:nil usingBlock:^(NSNotification *n) { (void)n; refused++; }];
    CHECK(![other validateMenuItem:item]);
    [other selectAll:nil];
    // the item stays, so that trying is what tells
    CHECK([other validateMenuItem:item]);
    [other copy:nil];
    CHECK(refused == 1);
    if (board == nil)
        skip("the pasteboard after a refused copy");
    else
        CHECK([[board stringForType:NSStringPboardType] isEqualToString:@"abc"]);
    [[NSNotificationCenter defaultCenter] removeObserver:observer];

    PDFSelection *end = [last selectionForRange:NSMakeRange(4, 3)];
    [view goToSelection:end];
    CHECK([view currentPage] == last);
    CHECK(NSContainsRect([view bounds], [view convertRect:NSRectFromCGRect([end boundsForPage:last]) fromPage:last]));
    // scrolling to the selection brings it into sight and turns no page
    [view goToPage:first];
    [view setCurrentSelection:end];
    CGRect bounds = [end boundsForPage:last];
    CHECK(!NSContainsRect([view bounds], [view convertRect:NSRectFromCGRect(bounds) fromPage:last]));
    [view scrollSelectionToVisible:nil];
    CHECK(NSContainsRect([view bounds], [view convertRect:NSRectFromCGRect(bounds) fromPage:last]));
    CHECK([view currentPage] == first);

    CHECK([view highlightedSelections] == nil);
    NSArray *highlighted = [NSArray arrayWithObject:end];
    [view setHighlightedSelections:highlighted];
    CHECK([[view highlightedSelections] isEqualToArray:highlighted]);
    PDFSelection *coloured = [[end copy] autorelease];
    [coloured setColor:[NSColor redColor]];
    CHECK([end color] == nil && [[[[coloured copy] autorelease] color] isEqual:[NSColor redColor]]);
    // another document takes the highlights with it
    [view setDocument:threePages([PDFDocument class])];
    CHECK([view highlightedSelections] == nil);
    // and so does unlocking
    NSData *data = [[[NSData alloc] initWithBase64EncodedString:[NSString stringWithUTF8String:file]
        options:0] autorelease];
    PDFDocument *locked = [[[PDFDocument alloc] initWithData:data] autorelease];
    [view setDocument:locked];
    [view setHighlightedSelections:highlighted];
    CHECK([view highlightedSelections] != nil && [locked unlockWithPassword:@"user"]);
    CHECK([view highlightedSelections] == nil);
}

// What the document view draws, four bytes a pixel, the top row first.
static NSData *picture(PDFView *view)
{
    NSView *content = [view documentView];
    size_t width = [content frame].size.width, height = [content frame].size.height;
    NSMutableData *data = [NSMutableData dataWithLength:width * height * 4];
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate([data mutableBytes], width, height, 8, width * 4, space,
        (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithGraphicsPort:context flipped:NO]];
    [content drawRect:[content bounds]];
    [NSGraphicsContext restoreGraphicsState];
    CGContextRelease(context);
    return data;
}

// The colour at a point of a page; the document fills the view, so view and picture coordinates agree.
static void checkPixel(int at, PDFView *view, NSData *data, int pageIndex, CGFloat x, CGFloat y, int red,
    int green, int blue)
{
    NSPoint point = [view convertPoint:NSMakePoint(x, y) fromPage:[[view document] pageAtIndex:pageIndex]];
    size_t width = [[view documentView] frame].size.width, height = [[view documentView] frame].size.height;
    const unsigned char *pixel = (const unsigned char *)[data bytes] +
        ((height - 1 - (size_t)point.y) * width + (size_t)point.x) * 4;
    if (abs(pixel[0] - red) > 3 || abs(pixel[1] - green) > 3 || abs(pixel[2] - blue) > 3) {
        printf("FAIL line %d: %d %d %d, expected %d %d %d\n", at, pixel[0], pixel[1], pixel[2], red, green, blue);
        failures++;
    }
}
#define PIXEL(page, x, y, r, g, b) checkPixel(__LINE__, view, data, page, x, y, r, g, b)

// Below the baseline at 50 the box of a letter without a descender holds no ink, so (12.5, 48.5) shows
// what is behind the text of "abc" and (50, 48.5) is paper.
static void testDrawing(void)
{
    NSColor *red = [NSColor colorWithDeviceRed:1 green:0 blue:0 alpha:1];
    Counting *view = viewOf(threePages([PDFDocument class]), 100, 300);
    PDFPage *first = [[view document] pageAtIndex:0];
    NSData *data = picture(view);
    PIXEL(0, 12.5, 48.5, 255, 255, 255);

    PDFSelection *selection = [first selectionForRange:NSMakeRange(0, 3)];
    [selection setColor:red];
    [view setCurrentSelection:selection];
    PDFSelection *end = [[[view document] pageAtIndex:2] selectionForRange:NSMakeRange(0, 3)];
    [end setColor:[NSColor colorWithDeviceRed:0 green:1 blue:0 alpha:1]];
    [view setHighlightedSelections:[NSArray arrayWithObject:end]];
    data = picture(view);
    PIXEL(0, 12.5, 48.5, 255, 0, 0);
    PIXEL(2, 12.5, 48.5, 0, 255, 0);

    [view setDisplayMode:kPDFDisplaySinglePage];
    [view setFrameSize:NSMakeSize(100, 100)];
    data = picture(view);
    PIXEL(0, 12.5, 48.5, 255, 0, 0);

    // turned pages and a crop box that does not start at the origin
    for (int rotation = 0; rotation < 360; rotation += 90) {
        PDFDocument *turned = documentOf([PDFDocument class],
            [NSArray arrayWithObject:@"BT /F1 10 Tf 10 50 Td (abc) Tj ET"],
            [NSString stringWithFormat:@"/CropBox [5 10 95 90] /Rotate %d", rotation]);
        BOOL sideways = rotation % 180 != 0;
        view = viewOf(turned, sideways ? 80 : 90, sideways ? 90 : 80);
        PDFSelection *word = [[turned pageAtIndex:0] selectionForRange:NSMakeRange(0, 3)];
        [word setColor:red];
        [view setCurrentSelection:word];
        data = picture(view);
        PIXEL(0, 12.5, 48.5, 255, 0, 0);
        PIXEL(0, 50, 48.5, 255, 255, 255);
    }
}

// A selection without a color has the system's, which comes from the window server.
static void testSystemColour(void)
{
    Counting *view = viewOf(threePages([PDFDocument class]), 100, 300);
    [view setCurrentSelection:[[[view document] pageAtIndex:0] selectionForRange:NSMakeRange(0, 3)]];
    NSData *data = picture(view);
    NSColor *system = [[NSColor selectedTextBackgroundColor] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
    int r = lround([system redComponent] * 255), g = lround([system greenComponent] * 255),
        b = lround([system blueComponent] * 255);
    CHECK(r < 250 || g < 250 || b < 250);
    PIXEL(0, 12.5, 48.5, r, g, b);
    PIXEL(0, 50, 48.5, 255, 255, 255);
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
        run("a line up the page", testUpwards);
        run("copying and scrolling", testActions);
        run("drawing", testDrawing);
        run("the system colour", testSystemColour);
    }
    if (failures == 0)
        printf("pdfkit view selection passed, %d skipped\n", skipped);
    return failures != 0;
}
