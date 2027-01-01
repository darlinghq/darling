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

// An item without a page has no destination.
static PDFOutline *node(NSString *label, PDFPage *page, NSArray *children)
{
    PDFOutline *item = [[[PDFOutline alloc] init] autorelease];
    [item setLabel:label];
    if (page != nil)
        [item setDestination:[[[PDFDestination alloc] initWithPage:page atPoint:CGPointMake(0, 270)] autorelease]];
    for (PDFOutline *child in children)
        [item insertChild:child atIndex:[item numberOfChildren]];
    return item;
}

static PDFOutline *leaf(NSString *label, PDFPage *page)
{
    return node(label, page, nil);
}

#define LIST(...) [NSArray arrayWithObjects:__VA_ARGS__, nil]

// The label of the item for the word, in an outline of these items under a root labelled "root".
static NSString *under(PDFDocument *document, NSArray *items, NSString *string)
{
    [document setOutlineRoot:node(@"root", nil, items)];
    return itemOf(document, string);
}

#define ITEM(items, string, label) CHECK([under(document, items, string) isEqualToString:label])

// The expected items are what macOS 26 answers. "Preface", "carried" and "last" are on pages 1 to 3.
static void testItems(void)
{
    PDFDocument *document = chapters(), *other = chapters();
    CHECK([document pageCount] == 3 && [[document outlineRoot] numberOfChildren] == 4);
    // an outline read from the file
    CHECK([itemOf(document, @"Preface") isEqualToString:@"Beta"]);
    CHECK([itemOf(document, @"carried") isEqualToString:@"Beta"]);
    CHECK([itemOf(document, @"last") isEqualToString:@"Last"]);

    PDFSelection *none = nil;
    CHECK([document outlineItemForSelection:none] == nil);
    none = [[[PDFSelection alloc] initWithDocument:document] autorelease];
    CHECK([document outlineItemForSelection:none] == nil);

    PDFPage *one = [document pageAtIndex:0], *two = [document pageAtIndex:1], *three = [document pageAtIndex:2];
    // the order of the outline counts, not the place on the page
    NSArray *places = LIST(leaf(@"Lower", one), leaf(@"Higher", one));
    [[places objectAtIndex:0] setDestination:
        [[[PDFDestination alloc] initWithPage:one atPoint:CGPointMake(0, 10)] autorelease]];
    ITEM(places, @"Preface", @"Higher");

    // the first item on a later page ends the search
    NSArray *unsorted = LIST(leaf(@"X", one), leaf(@"Y", three), leaf(@"Z", two));
    ITEM(unsorted, @"carried", @"X");
    ITEM(unsorted, @"last", @"Z");
    // before the first item the answer is the root itself
    ITEM(LIST(leaf(@"X", two), leaf(@"Y", one)), @"Preface", @"root");
    CHECK([document outlineItemForSelection:word(document, @"Preface")] == [document outlineRoot]);
    ITEM(LIST(leaf(@"X", two), leaf(@"Y", one)), @"carried", @"Y");

    // the chosen item's children are looked at, and no others
    NSArray *nested = LIST(node(@"A", one, LIST(leaf(@"A1", two))), leaf(@"B", one));
    ITEM(nested, @"Preface", @"B");
    ITEM(nested, @"last", @"B");
    ITEM(LIST(node(@"A", one, LIST(leaf(@"A1", two)))), @"Preface", @"A");
    NSArray *deep = LIST(node(@"A", one, LIST(node(@"A1", one, LIST(leaf(@"A11", one))), leaf(@"A2", two))));
    ITEM(deep, @"Preface", @"A11");
    ITEM(deep, @"carried", @"A2");
    ITEM(LIST(node(@"A", two, LIST(leaf(@"A1", one))), leaf(@"B", one)), @"Preface", @"root");

    // an item without a destination is passed over, with its children
    ITEM(LIST(leaf(@"A", one), leaf(@"N", nil), leaf(@"B", three)), @"carried", @"A");
    ITEM(LIST(leaf(@"A", one), node(@"N", nil, LIST(leaf(@"A1", three))), leaf(@"B", one)), @"carried", @"B");
    ITEM(LIST(leaf(@"A", one), node(@"N", nil, LIST(leaf(@"A1", two))), leaf(@"B", three)), @"carried", @"A");
    ITEM(LIST(node(@"N", nil, LIST(leaf(@"A1", one)))), @"carried", @"root");

    // pages count by their number, in whichever document they are
    ITEM(LIST(leaf(@"A", one), leaf(@"F", [other pageAtIndex:0])), @"carried", @"F");
    ITEM(LIST(leaf(@"A", one), leaf(@"F", [other pageAtIndex:2]), leaf(@"C", one)), @"carried", @"A");
    NSArray *perPage = LIST(leaf(@"A", one), leaf(@"B", two), leaf(@"C", three));
    [document setOutlineRoot:node(@"root", nil, perPage)];
    CHECK([[[document outlineItemForSelection:word(other, @"carried")] label] isEqualToString:@"B"]);
    // of several pages the first counts
    PDFSelection *both = [[word(document, @"last") copy] autorelease];
    [both addSelection:word(document, @"carried")];
    CHECK([[both pages] count] == 2);
    CHECK([[[document outlineItemForSelection:both] label] isEqualToString:@"B"]);

    [document setOutlineRoot:node(@"root", nil, nil)];
    CHECK([itemOf(document, @"carried") isEqualToString:@"root"]);

    PDFDocument *bare = documentOf([PDFDocument class], [NSArray arrayWithObject:@"BT /F1 10 Tf 20 50 Td (bare) Tj ET"], @"");
    CHECK([bare outlineRoot] == nil && [bare outlineItemForSelection:word(bare, @"bare")] == nil);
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
    // macOS 26 does not start at the top of the page
    [view goToRect:high onPage:first];
    CHECK(inSight(view, high, first) && !inSight(view, low, first));
    NSPoint before = scrolled(view);
    [view goToRect:high onPage:first];
    CHECK(NSEqualPoints(scrolled(view), before) && posted == 0);
    [view goToRect:low onPage:first];
    CHECK(inSight(view, low, first) && !NSEqualPoints(scrolled(view), before));
    CHECK([view currentPage] == first && posted == 0);
    [view goToRect:low onPage:third];
    CHECK([view currentPage] == third && posted == 1 && inSight(view, low, third));

    // nothing happens for these; macOS 26 moves the view for the foreign page, the null and the NaN rectangle,
    // and for the infinite ones it was not conclusive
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
