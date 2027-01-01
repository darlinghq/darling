// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Guest regression test for -[PDFDocument outlineItemForSelection:] and -[PDFView goToRect:onPage:].
// Needs a display server.
#import <AppKit/AppKit.h>
#include <math.h>
#import "pdfkit_text_helpers.h"

// Three pages of 200x300 points; a word at size 10 has a box from 2 below its baseline to 8 above.
static PDFDocument *chapters(void)
{
    NSArray *contents = [NSArray arrayWithObjects:
        @"BT /F1 10 Tf 20 250 Td (Preface) Tj 0 -50 Td (Alpha) Tj 0 -20 Td (body) Tj "
        @"0 -80 Td (Beta) Tj 0 -20 Td (more) Tj ET",
        @"BT /F1 10 Tf 20 250 Td (carried) Tj 0 -100 Td (Gamma) Tj ET",
        @"BT /F1 10 Tf 20 250 Td (last) Tj ET", nil];
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R /Outlines 10 0 R >>",
        @"<< /Type /Pages /Kids [4 0 R 6 0 R 8 0 R] /Count 3 >>", font(@"/Encoding /WinAnsiEncoding"), nil];
    for (NSUInteger i = 0; i < 3; i++) {
        [objects addObject:[NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 300] "
            @"/Resources << /Font << /F1 3 0 R >> >> /Contents %lu 0 R >>", (unsigned long)(5 + 2 * i)]];
        [objects addObject:stream(@"", [contents objectAtIndex:i])];
    }
    [objects addObjectsFromArray:[NSArray arrayWithObjects:
        @"<< /Type /Outlines /First 11 0 R >>",                                                 // 10
        @"<< /Title (Alpha) /Next 13 0 R /First 12 0 R /Count 1 /Dest [4 0 R /XYZ 20 208 0] >>",
        @"<< /Title (Alpha inner) /Dest [4 0 R /XYZ 20 208 0] >>",                              // 12
        @"<< /Title (Beta) /Next 14 0 R /Dest [4 0 R /XYZ 20 100 0] >>",
        @"<< /Title (No destination) /Next 16 0 R /First 15 0 R /Count 1 >>",                   // 14
        @"<< /Title (Gamma) /Dest [6 0 R /FitH 158] >>",
        @"<< /Title (Last) /Dest [8 0 R /Fit] >>",                                              // 16
        nil]];
    return [[[PDFDocument alloc] initWithData:fileWithObjects(objects)] autorelease];
}

static PDFSelection *word(PDFDocument *document, NSString *string)
{
    NSArray *found = [document findString:string withOptions:NSLiteralSearch];
    CHECK([found count] == 1);
    return [found count] == 1 ? [found objectAtIndex:0] : nil;
}

static NSString *itemOf(PDFDocument *document, NSString *string)
{
    return [[document outlineItemForSelection:word(document, string)] label];
}

static PDFOutline *itemAt(NSString *label, PDFPage *page, CGFloat y)
{
    PDFOutline *item = [[[PDFOutline alloc] init] autorelease];
    [item setLabel:label];
    [item setDestination:[[[PDFDestination alloc] initWithPage:page atPoint:CGPointMake(0, y)] autorelease]];
    return item;
}

static PDFOutline *outlineOf(PDFOutline *first, PDFOutline *second)
{
    PDFOutline *root = [[[PDFOutline alloc] init] autorelease];
    [root insertChild:first atIndex:0];
    [root insertChild:second atIndex:1];
    return root;
}

static void testItems(void)
{
    PDFDocument *document = chapters();
    CHECK([document pageCount] == 3 && [[document outlineRoot] numberOfChildren] == 4);
    // before the first item
    CHECK([document outlineItemForSelection:word(document, @"Preface")] == nil);
    // two chapters on one page, nested items at the same place
    CHECK([itemOf(document, @"Alpha") isEqualToString:@"Alpha inner"]);
    CHECK([itemOf(document, @"body") isEqualToString:@"Alpha inner"]);
    // a destination on the baseline of the heading
    CHECK([itemOf(document, @"Beta") isEqualToString:@"Beta"]);
    CHECK([itemOf(document, @"more") isEqualToString:@"Beta"]);
    // a chapter that starts on an earlier page
    CHECK([itemOf(document, @"carried") isEqualToString:@"Beta"]);
    // the child of an item without a destination
    CHECK([itemOf(document, @"Gamma") isEqualToString:@"Gamma"]);
    // a destination without a vertical point
    CHECK([itemOf(document, @"last") isEqualToString:@"Last"]);

    PDFSelection *both = [[word(document, @"last") copy] autorelease];
    [both addSelection:word(document, @"carried")];
    CHECK([[both pages] count] == 2);
    CHECK([[[document outlineItemForSelection:both] label] isEqualToString:@"Beta"]);

    PDFSelection *none = nil;
    CHECK([document outlineItemForSelection:none] == nil);
    none = [[[PDFSelection alloc] initWithDocument:document] autorelease];
    CHECK([document outlineItemForSelection:none] == nil);
    PDFDocument *other = chapters();
    CHECK([document outlineItemForSelection:word(other, @"body")] == nil);

    // an outline made by the program
    PDFOutline *root = [[[PDFOutline alloc] init] autorelease];
    PDFOutline *item = [[[PDFOutline alloc] init] autorelease];
    [item setLabel:@"Edited"];
    [item setDestination:[[[PDFDestination alloc] initWithPage:[document pageAtIndex:0]
                                                       atPoint:CGPointMake(0, 270)] autorelease]];
    [root insertChild:item atIndex:0];
    [document setOutlineRoot:root];
    CHECK([itemOf(document, @"Preface") isEqualToString:@"Edited"]);
    CHECK([itemOf(document, @"last") isEqualToString:@"Edited"]);
    [document setOutlineRoot:nil];
    CHECK([document outlineItemForSelection:word(document, @"body")] == nil);

    // the place on the page counts, not the order in the outline; macOS 26 differs and takes 270 here
    PDFPage *page = [document pageAtIndex:0];
    [document setOutlineRoot:outlineOf(itemAt(@"Nearer", page, 260), itemAt(@"Higher", page, 270))];
    CHECK([itemOf(document, @"Preface") isEqualToString:@"Nearer"]);
    // no vertical point is the top of the page, not above it
    [document setOutlineRoot:outlineOf(itemAt(@"At the top", page, 300),
                                       itemAt(@"No point", page, kPDFDestinationUnspecifiedValue))];
    CHECK([itemOf(document, @"Preface") isEqualToString:@"No point"]);
    [document setOutlineRoot:outlineOf(itemAt(@"Here", page, 270), itemAt(@"Elsewhere", [other pageAtIndex:0], 260))];
    CHECK([itemOf(document, @"Preface") isEqualToString:@"Here"]);
}

static BOOL inSight(PDFView *view, NSRect rect, PDFPage *page)
{
    return NSContainsRect(NSInsetRect([view bounds], -1, -1), [view convertRect:rect fromPage:page]);
}

static NSPoint scrolled(PDFView *view)
{
    return [[[[view documentView] enclosingScrollView] contentView] bounds].origin;
}

static void testGoToRect(void)
{
    // wide enough for the page at the scale below
    NSRect frame = NSMakeRect(0, 0, 700, 500);
    NSWindow *window = [[NSWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskTitled
                                                     backing:NSBackingStoreBuffered defer:YES];
    PDFView *view = [[PDFView alloc] initWithFrame:frame];
    [[window contentView] addSubview:view];
    PDFDocument *document = chapters();
    [view setDocument:document];
    [view setScaleFactor:3.0];
    [view goToFirstPage:nil];
    PDFPage *first = [document pageAtIndex:0], *second = [document pageAtIndex:1], *third = [document pageAtIndex:2];
    __block int posted = 0;
    id observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFViewPageChangedNotification object:view
                                                                     queue:nil usingBlock:^(NSNotification *n){ (void)n; posted++; }];

    NSRect high = NSMakeRect(20, 250, 20, 20), low = NSMakeRect(20, 10, 20, 20);
    CHECK(inSight(view, high, first) && !inSight(view, low, first));
    NSPoint before = scrolled(view);
    [view goToRect:high onPage:first];
    CHECK(NSEqualPoints(scrolled(view), before) && posted == 0);
    [view goToRect:low onPage:first];
    CHECK(inSight(view, low, first) && !NSEqualPoints(scrolled(view), before));
    CHECK([view currentPage] == first && posted == 0);
    [view goToRect:low onPage:third];
    CHECK([view currentPage] == third && posted == 1 && inSight(view, low, third));

    // nothing happens for these
    before = scrolled(view);
    PDFPage *foreign = [chapters() pageAtIndex:0], *nothing = nil;
    [view goToRect:high onPage:nothing];
    [view goToRect:high onPage:foreign];
    [view goToRect:NSRectFromCGRect(CGRectNull) onPage:first];
    [view goToRect:NSRectFromCGRect(CGRectInfinite) onPage:first];
    [view goToRect:NSMakeRect(NAN, 0, 10, 10) onPage:first];
    [view goToRect:NSMakeRect(0, 0, INFINITY, 10) onPage:first];
    CHECK([view currentPage] == third && posted == 1 && NSEqualPoints(scrolled(view), before));

    // a page that is in sight and not current
    [view setScaleFactor:0.4];
    [view goToFirstPage:nil];
    posted = 0;
    CHECK([view currentPage] == first && inSight(view, high, second));
    before = scrolled(view);
    [view goToRect:high onPage:second];
    CHECK([view currentPage] == first && posted == 0 && NSEqualPoints(scrolled(view), before));

    // a page that is not laid out is turned to
    [view setDisplayMode:kPDFDisplaySinglePage];
    [view goToFirstPage:nil];
    posted = 0;
    [view goToRect:high onPage:second];
    CHECK([view currentPage] == second && posted == 1 && inSight(view, high, second));

    [[NSNotificationCenter defaultCenter] removeObserver:observer];

    // an observer of the page turn replaces the document, which only the view held
    [view setDisplayMode:kPDFDisplaySinglePageContinuous];
    [view setScaleFactor:3.0];
    PDFPage *unheld = nil;
    @autoreleasepool {
        [view setDocument:chapters()];
        [view goToFirstPage:nil];
        unheld = [[view document] pageAtIndex:2];
    }
    PDFDocument *next = chapters();
    __block BOOL replaced = NO;
    __block NSPoint start = NSZeroPoint;
    observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFViewPageChangedNotification object:view
                                                                  queue:nil usingBlock:^(NSNotification *n){
        (void)n;
        if (replaced)
            return;
        replaced = YES;
        @autoreleasepool {
            [view setDocument:next];
            [view goToFirstPage:nil];
            // places the pages, so that the position is the new document's
            [view convertPoint:NSZeroPoint fromPage:[next pageAtIndex:0]];
            start = scrolled(view);
        }
    }];
    [view goToRect:low onPage:unheld];
    CHECK(replaced && [view document] == next && NSEqualPoints(scrolled(view), start));
    [[NSNotificationCenter defaultCenter] removeObserver:observer];
    [view release];
    [window release];
}

int main(void)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        BOOL items = [PDFDocument instancesRespondToSelector:@selector(outlineItemForSelection:)];
        BOOL rects = [PDFView instancesRespondToSelector:@selector(goToRect:onPage:)];
        CHECK(items);
        CHECK(rects);
        if (items)
            testItems();
        if (rects)
            testGoToRect();
    }
    if (failures > 0) {
        printf("FAILED %d\n", failures);
        return 1;
    }
    printf("PASS: pdfkit_outline_item\n");
    return 0;
}
