// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Guest test for how PDFView keeps its pages in a scroll view. Darling only; what was measured on macOS is in
// pdfkit_view_mac.m.
// Needs a display server.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

@interface NSObject (LayoutSize)
- (NSSize)contentSizeWithCurrentPage:(PDFPage *)page;
@end

// Stands for the moment in which a document is unlocked: the current page is not one of its pages.
@interface ForgetfulDocument : PDFDocument
{
@public
    BOOL forgets;
}
@end
@implementation ForgetfulDocument
- (NSUInteger)indexForPage:(PDFPage *)page
{
    return forgets ? NSNotFound : [super indexForPage:page];
}
@end

@interface CountingPDFView : PDFView
{
@public
    int drawn[3];
}
@end
@implementation CountingPDFView
- (void)drawPage:(PDFPage *)page toContext:(CGContextRef)context
{
    NSUInteger index = [[self document] indexForPage:page];
    if (index < 3)
        drawn[index]++;
    [super drawPage:page toContext:context];
}
@end

// Three pages of 200x300 points.
static NSData *threePages(void)
{
    NSMutableData *data = [NSMutableData data];
    CGDataConsumerRef consumer = CGDataConsumerCreateWithCFData((CFMutableDataRef)data);
    CGRect box = CGRectMake(0, 0, 200, 300);
    CGContextRef context = CGPDFContextCreate(consumer, &box, NULL);
    for (int i = 0; i < 3; i++) {
        CGContextBeginPage(context, &box);
        CGContextFillRect(context, CGRectMake(20, 20, 50, 50));
        CGContextEndPage(context);
    }
    CGPDFContextClose(context);
    CGContextRelease(context);
    CGDataConsumerRelease(consumer);
    return data;
}

// How high in the view the top of the first page is.
static CGFloat top(PDFView *view)
{
    return [view convertPoint:NSMakePoint(0, 300) fromPage:[[view document] pageAtIndex:0]].y;
}

static void scrollDown(PDFView *view)
{
    NSScrollView *scroll = [[view documentView] enclosingScrollView];
    [[scroll contentView] scrollToPoint:NSMakePoint(0, 100)];
    [scroll reflectScrolledClipView:[scroll contentView]];
}

static void draw(CountingPDFView *view)
{
    view->drawn[0] = view->drawn[1] = view->drawn[2] = 0;
    NSBitmapImageRep *bitmap = [view bitmapImageRepForCachingDisplayInRect:[view bounds]];
    [view cacheDisplayInRect:[view bounds] toBitmapImageRep:bitmap];
}

int main(void)
{
    // a wheel event scrolls at once instead of over some frames
    setenv("DARLING_APPKIT_SMOOTH_SCROLL", "0", 1);
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSRect frame = NSMakeRect(0, 0, 400, 500);
        NSWindow *window = [[NSWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskTitled
                                                         backing:NSBackingStoreBuffered defer:YES];
        CountingPDFView *view = [[CountingPDFView alloc] initWithFrame:frame];
        [[window contentView] addSubview:view];
        ForgetfulDocument *document = [[[ForgetfulDocument alloc] initWithData:threePages()] autorelease];
        CHECK([document pageCount] == 3);
        [view setDocument:document];
        CHECK([view currentPage] != nil);

        // a change of mode while the current page is not found comes back
        document->forgets = YES;
        [view setDisplayMode:kPDFDisplayTwoUpContinuous];
        document->forgets = NO;
        [view setDisplayMode:kPDFDisplaySinglePageContinuous];

        // every page that is in sight is drawn once
        [view setScaleFactor:0.25];
        draw(view);
        CHECK(view->drawn[0] == 1 && view->drawn[1] == 1 && view->drawn[2] == 1);
        [view setDisplayMode:kPDFDisplayTwoUp];
        draw(view);
        CHECK(view->drawn[0] == 1 && view->drawn[1] == 1 && view->drawn[2] == 0);

        [view setDisplayMode:kPDFDisplaySinglePageContinuous];
        [view setScaleFactor:3.0];
        [view goToFirstPage:nil];
        CGFloat atTop = top(view);
        __block int posted = 0;
        id observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFViewPageChangedNotification object:view
                                                                          queue:nil usingBlock:^(NSNotification *n){ (void)n; posted++; }];
        // goToPage: to the current page brings it back and posts nothing
        scrollDown(view);
        CHECK(top(view) != atTop);
        [view goToFirstPage:nil];
        CHECK(fabs(top(view) - atTop) < 0.001 && posted == 0);
        // and so does a change that moves the pages
        scrollDown(view);
        [view setDisplaysPageBreaks:NO];
        CHECK(top(view) > 499 && top(view) < 501);
        [view setDisplaysPageBreaks:YES];
        [[NSNotificationCenter defaultCenter] removeObserver:observer];

        // the scroll wheel reaches the scroll view
        scrollDown(view);
        CGFloat before = top(view);
        CGEventRef wheel = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitLine, 1, -3);
        NSEvent *event = [NSEvent eventWithCGEvent:wheel];
        CHECK(event != nil);
        [view scrollWheel:event];
        CHECK(top(view) != before);
        CFRelease(wheel);

        // a page turned without a redisplay: a conversion places the views first
        [[document pageAtIndex:1] setRotation:90];
        top(view);
        CHECK([[view documentView] frame].size.width == 308);
        [[document pageAtIndex:1] setRotation:0];
        top(view);
        CHECK([[view documentView] frame].size.width == 208);

        // archived and read back with a document: no views of its own come along
        PDFView *kept = [[[PDFView alloc] initWithFrame:frame] autorelease];
        [kept setDocument:document];
        [kept setDisplayDirection:kPDFDisplayDirectionHorizontal];
        PDFView *decoded = [NSKeyedUnarchiver unarchiveObjectWithData:[NSKeyedArchiver archivedDataWithRootObject:kept]];
        CHECK([decoded isKindOfClass:[PDFView class]]);
        for (NSView *child in [decoded subviews])
            CHECK(![child isKindOfClass:[NSScrollView class]]);
        CHECK([decoded displayDirection] == kPDFDisplayDirectionHorizontal);
        [decoded setDocument:document];
        CHECK([[decoded documentView] enclosingScrollView] != nil);

        // the layout may outlive its view
        id layout;
        @autoreleasepool {
            PDFView *short_lived = [[PDFView alloc] initWithFrame:frame];
            [short_lived setDocument:document];
            layout = [[short_lived PDFLayout] retain];
            CHECK([layout contentSizeWithCurrentPage:[document pageAtIndex:0]].width > 0);
            [short_lived release];
        }
        CHECK([layout contentSizeWithCurrentPage:[document pageAtIndex:0]].width == 0);
        [layout release];
        [view release];
        [window release];
    }

    if (g_failures > 0) {
        printf("FAILED %d\n", g_failures);
        return 1;
    }
    printf("PASS: pdfkit_view_scrolling\n");
    return 0;
}
