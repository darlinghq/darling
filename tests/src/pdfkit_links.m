// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Annotations and links of files made here: their values, which one is at a point, and clicking them
// in a PDFView. The view has no window. What needs a window server says SKIP without one.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_text_helpers.h"
#include <math.h>
#include <sys/resource.h>
#include <unistd.h>

// Pages are objects 4, 6, 8, ..., each followed by its content; extra objects start after the last.
static PDFDocument *linkedDocument(NSString *catalog, NSArray *pageEntries, NSArray *others)
{
    NSMutableString *kids = [NSMutableString string];
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:
        [NSString stringWithFormat:@"<< /Type /Catalog /Pages 2 0 R %@ >>", catalog], @"",
        font(@"/Encoding /WinAnsiEncoding"), nil];
    for (NSString *entries in pageEntries) {
        NSUInteger number = [objects count] + 1;
        [kids appendFormat:@"%lu 0 R ", (unsigned long)number];
        [objects addObject:[NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] "
            @"/Resources << /Font << /F1 3 0 R >> >> /Contents %lu 0 R %@ >>", (unsigned long)number + 1, entries]];
        [objects addObject:stream(@"", @"BT /F1 10 Tf 10 50 Td (abc abc) Tj ET")];
    }
    [objects replaceObjectAtIndex:1 withObject:[NSString stringWithFormat:@"<< /Type /Pages /Kids [%@] /Count %lu >>",
        kids, (unsigned long)[pageEntries count]]];
    [objects addObjectsFromArray:others];
    return [[[PDFDocument alloc] initWithData:fileWithObjects(objects)] autorelease];
}

static BOOL sameRect(NSRect a, CGFloat x, CGFloat y, CGFloat width, CGFloat height)
{
    return NSEqualRects(a, NSMakeRect(x, y, width, height));
}

static void checkTarget(PDFDocument *document, PDFDestination *destination)
{
    CHECK(destination != nil);
    CHECK([document indexForPage:[destination page]] == 1);
    CHECK([destination point].x == 10 && [destination point].y == 50);
}

// Three pages; the first has one annotation of each kind.
static PDFDocument *kinds(void)
{
    // three pages: the others start at object 10
    return linkedDocument(
        @"/Names << /Dests << /Names [(target) [6 0 R /XYZ 10 50 0]] >> >> /Outlines 19 0 R",
        [NSArray arrayWithObjects:@"/Annots [10 0 R 11 0 R 12 0 R 13 0 R 14 0 R 15 0 R 16 0 R 18 0 R 21 0 R]",
            @"", @"", nil],
        [NSArray arrayWithObjects:
            @"<< /Type /Annot /Subtype /Link /Rect [10 10 30 20] /Dest (target) /Border [0 0 2 [4 2]] >>",
            @"<< /Subtype /Text /Rect [60 60 40 40] /Contents (note) /C [1 0 0] /F 4 /Popup 12 0 R /NM (n1) >>",
            @"<< /Subtype /Popup /Rect [40 40 90 90] /Parent 11 0 R >>",
            @"<< /Subtype /Highlight /Rect [10 40 40 60] /QuadPoints [10 60 40 60 10 40 40 40] "
                @"/BS << /W 3 /S /D >> >>",
            @"<< /Subtype /Underline /Rect [0 0 5 5] /F 2 >>",
            @"<< /Subtype /StrikeOut /Rect [0 0 5 5] /F 32 >>",
            @"<< /Subtype /Widget /FT /Tx /Rect [0 0 5 5] /AP << /N 17 0 R >> >>",   // 16
            stream(@"/Type /XObject /Subtype /Form /BBox [0 0 1 1]", @"q Q"),
            @"<< /Subtype /Stamp /Rect [0 0 5 5] /AS /On /AP << /N << /On 17 0 R >> >> >>",
            @"<< /First 20 0 R >>",                                                  // 19
            @"<< /Title (t) /Dest (target) >>",
            @"<< /Subtype /Link /Rect [0 90 5 95] /A << /S /URI /URI (https://example.org/) >> >>",
            nil]);
}

static void testValues(void)
{
    PDFDocument *document = kinds();
    PDFPage *page = [document pageAtIndex:0];
    NSArray *all = [page annotations];
    CHECK([all count] == 9 && [page annotations] == all);
    if ([all count] != 9)
        return;
    NSArray *types = [NSArray arrayWithObjects:@"Link", @"Text", @"Popup", @"Highlight", @"Underline", @"StrikeOut",
        @"Widget", @"Stamp", @"Link", nil];
    for (NSUInteger i = 0; i < 9; i++) {
        CHECK([[(PDFAnnotation *)[all objectAtIndex:i] type] isEqualToString:[types objectAtIndex:i]]);
        CHECK([(PDFAnnotation *)[all objectAtIndex:i] page] == page);
    }

    PDFAnnotation *link = [all objectAtIndex:0], *text = [all objectAtIndex:1], *highlight = [all objectAtIndex:3];
    CHECK(sameRect([link bounds], 10, 10, 20, 10));
    // any two opposite corners
    CHECK(sameRect([text bounds], 40, 40, 20, 20));
    CHECK([[text contents] isEqualToString:@"note"] && [link contents] == nil);
    CHECK([[text color] redComponent] == 1 && [[text color] greenComponent] == 0 && [link color] == nil);

    // one reader of targets: the link and the outline item lead to the same place through the same name
    checkTarget(document, [link destination]);
    CHECK([[link action] isKindOfClass:[PDFActionGoTo class]] && [link URL] == nil);
    checkTarget(document, [[[document outlineRoot] childAtIndex:0] destination]);
    PDFAnnotation *web = [all objectAtIndex:8];
    CHECK([[[web URL] absoluteString] isEqualToString:@"https://example.org/"] && [web destination] == nil);
    CHECK([[web action] isKindOfClass:[PDFActionURL class]] && [text action] == nil);

    CHECK([[link border] lineWidth] == 2 && [[link border] style] == kPDFBorderStyleDashed);
    CHECK([[[link border] dashPattern] count] == 2);
    CHECK([[highlight border] lineWidth] == 3 && [[highlight border] style] == kPDFBorderStyleDashed);
    CHECK([[[[highlight border] dashPattern] lastObject] intValue] == 3);
    CHECK([text border] == nil);
    NSArray *quads = [highlight quadrilateralPoints];
    CHECK([quads count] == 4 && [link quadrilateralPoints] == nil);
    if ([quads count] == 4) {
        CHECK(NSEqualPoints([[quads objectAtIndex:0] pointValue], NSMakePoint(0, 20)));
        CHECK(NSEqualPoints([[quads objectAtIndex:1] pointValue], NSMakePoint(30, 20)));
        CHECK(NSEqualPoints([[quads objectAtIndex:3] pointValue], NSMakePoint(30, 0)));
    }

    CHECK([text shouldDisplay] && [text shouldPrint]);
    CHECK([link shouldDisplay] && ![link shouldPrint]);
    for (NSUInteger i = 4; i < 6; i++)
        CHECK(![[all objectAtIndex:i] shouldDisplay] && ![[all objectAtIndex:i] shouldPrint]);
    CHECK([[all objectAtIndex:6] hasAppearanceStream] && [[all objectAtIndex:7] hasAppearanceStream]);
    CHECK(![link hasAppearanceStream]);

    NSDictionary *values = [text annotationKeyValues];
    CHECK([[values objectForKey:PDFAnnotationKeySubtype] isEqualToString:PDFAnnotationSubtypeText]);
    CHECK([[values objectForKey:PDFAnnotationKeyRect] count] == 4);
    CHECK([values objectForKey:PDFAnnotationKeyPopup] == [all objectAtIndex:2]);
    CHECK([[text valueForAnnotationKey:PDFAnnotationKeyContents] isEqualToString:@"note"]);
    CHECK([[text valueForAnnotationKey:(PDFAnnotationKey)@"NM"] isEqualToString:@"n1"]);
    CHECK([text valueForAnnotationKey:PDFAnnotationKeyDate] == nil);

    PDFAnnotation *made = [[[PDFAnnotation alloc] initWithBounds:NSMakeRect(1, 2, 3, 4)
        forType:PDFAnnotationSubtypeHighlight withProperties:[NSDictionary dictionaryWithObject:@"mine"
        forKey:PDFAnnotationKeyContents]] autorelease];
    CHECK([[made type] isEqualToString:@"Highlight"] && sameRect([made bounds], 1, 2, 3, 4));
    CHECK([[made contents] isEqualToString:@"mine"] && [made page] == nil && [made action] == nil);
    CHECK([made shouldDisplay] && [made shouldPrint] && ![made hasAppearanceStream]);
    PDFActionURL *action = [[[PDFActionURL alloc] initWithURL:[NSURL URLWithString:@"https://a.example/"]] autorelease];
    made = [[[PDFAnnotation alloc] initWithDictionary:[NSDictionary dictionaryWithObjectsAndKeys:
        PDFAnnotationSubtypeLink, PDFAnnotationKeySubtype, action, PDFAnnotationKeyAction, nil] forPage:page]
        autorelease];
    CHECK([made page] == page && [[made type] isEqualToString:@"Link"] && [made action] == action);
    CHECK([[made URL] isEqual:[action URL]]);
}

// Reads the annotations of every page; how many lines say that a limit is reached.
static NSUInteger limitsSaid(PDFDocument *document)
{
    char path[] = "/tmp/pdfkit_links.XXXXXX", said[65536] = {0};
    int file = mkstemp(path), saved = dup(STDERR_FILENO);
    unlink(path);
    dup2(file, STDERR_FILENO);
    for (NSUInteger i = 0; i < [document pageCount]; i++)
        [[document pageAtIndex:i] annotations];
    dup2(saved, STDERR_FILENO);
    close(saved);
    pread(file, said, sizeof said - 1, 0);
    close(file);
    NSUInteger lines = 0;
    for (const char *at = said; (at = strstr(at, "PDFKit: the limit for ")); at++)
        lines++;
    return lines;
}

// Each limit is said once for a document, and nothing is said of a normal one.
static void testLimits(void)
{
    CHECK(limitsSaid(kinds()) == 0);
    // two pages, each with one more entry than a page's annotations are read
    NSString *entries = [NSString stringWithFormat:@"/Annots [%@]", repeated(@"0 ", 10001)];
    CHECK(limitsSaid(linkedDocument(@"", [NSArray arrayWithObjects:entries, entries, nil], [NSArray array])) == 1);
}

static void testBroken(void)
{
    // one page: the others start at object 6
    PDFDocument *document = linkedDocument(@"", [NSArray arrayWithObject:
        @"/Annots [6 0 R 7 0 R 8 0 R 42 6 0 R 9 0 R 11 0 R 12 0 R]"], [NSArray arrayWithObjects:
        @"<< /Subtype /Square >>",                                                   // 6
        @"<< /Subtype /Square /Rect (no) /C /Red /F (x) /Contents 5 /QuadPoints [1 2 3] /Border 7 /A [1 2] >>",
        @"<< /Rect [0 0 9 9] >>",                                                    // 8, no subtype
        // with a parent, a popup and further entries
        @"<< /Subtype /Text /Rect [0 0 9 9] /Popup 11 0 R /Parent 11 0 R /Loop 9 0 R /Ring 10 0 R >>",
        @"[10 0 R 10 0 R 10 0 R 10 0 R 10 0 R 10 0 R 10 0 R 10 0 R 10 0 R 10 0 R]",
        @"<< /Subtype /Popup /Rect [0 0 9 9] /Parent 9 0 R /Popup 9 0 R >>",         // 11
        @"<< /Subtype /Text /Rect [0 0 9 9] /Contents (after) >>", nil]);
    NSArray *all = [[document pageAtIndex:0] annotations];
    CHECK([all count] == 5);
    if ([all count] != 5)
        return;
    for (NSUInteger i = 0; i < 2; i++) {
        PDFAnnotation *square = [all objectAtIndex:i];
        CHECK(NSIsEmptyRect([square bounds]) && [square shouldDisplay]);
        CHECK([square color] == nil && [square contents] == nil && [square quadrilateralPoints] == nil);
        CHECK([square border] == nil && [square action] == nil);
    }
    CHECK([[all objectAtIndex:2] annotationKeyValues] != nil);
    CHECK([[all objectAtIndex:2] valueForAnnotationKey:PDFAnnotationKeyParent] == nil);
    // the annotation after those has its contents
    CHECK([[[all objectAtIndex:4] contents] isEqualToString:@"after"]);

    document = linkedDocument(@"", [NSArray arrayWithObject:@"/Annots 5"], [NSArray array]);
    CHECK([[[document pageAtIndex:0] annotations] count] == 0);
    CHECK([[[[[PDFPage alloc] init] autorelease] annotations] count] == 0);
}

// A page with very many links is read whole.
static void testMany(void)
{
    const int count = 10000;
    NSMutableString *references = [NSMutableString string];
    NSMutableArray *others = [NSMutableArray array];
    NSString *note = repeated(@"n", 200);
    // one page: the others start at object 6
    for (int i = 0; i < count; i++) {
        [references appendFormat:@"%d 0 R ", 6 + i];
        [others addObject:[NSString stringWithFormat:@"<< /Type /Annot /Subtype /Link /Rect [10 10 30 20] "
            @"/QuadPoints [10 20 30 20 10 10 30 10] /Border [0 0 1] /C [0 0 1] /F 4 /H /I /NM (l%d) "
            @"/Contents (%@ %d) /A << /S /URI /URI (https://example.org/%d) >> >>", i, note, i, i]];
    }
    PDFDocument *document = linkedDocument(@"", [NSArray arrayWithObject:
        [NSString stringWithFormat:@"/Annots [%@]", references]], others);
    NSArray *all = [[document pageAtIndex:0] annotations];
    CHECK([all count] == (NSUInteger)count);
    PDFAnnotation *last = [all lastObject];
    CHECK([[last contents] isEqualToString:[note stringByAppendingString:@" 9999"]]);
    CHECK([[[last URL] absoluteString] isEqualToString:@"https://example.org/9999"]);
    CHECK([[last valueForAnnotationKey:@"/NM"] isEqualToString:@"l9999"]);
}

// A malformed stream. A reader may repair it, leave it out or raise for it.
static NSString *const g_broken = @"<< /Length 999999999 >>\nstream\n\nendstream";

static void testReplies(void)
{
    // one page: the others start at object 6. Thirty replies, then a link, which works.
    NSMutableString *annots = [NSMutableString stringWithString:@"/Annots ["];
    NSMutableArray *others = [NSMutableArray arrayWithObject:
        @"[6 0 R 6 0 R 6 0 R 6 0 R 6 0 R 6 0 R 6 0 R 6 0 R 6 0 R 6 0 R]"];
    for (NSUInteger i = 0; i < 30; i++) {
        [annots appendFormat:@"%lu 0 R ", (unsigned long)(7 + i)];
        [others addObject:@"<< /Subtype /Text /Rect [0 0 5 5] /P 4 0 R /IRT 7 0 R /Kids [2 0 R] /Ring 6 0 R >>"];
    }
    [annots appendString:@"37 0 R]"];
    [others addObject:@"<< /Subtype /Link /Rect [10 10 20 20] /Dest [4 0 R /Fit] >>"];
    PDFDocument *document = linkedDocument(@"", [NSArray arrayWithObject:annots], others);
    NSArray *all = [[document pageAtIndex:0] annotations];
    CHECK([all count] == 31);
    if ([all count] != 31)
        return;
    CHECK([[all objectAtIndex:0] valueForAnnotationKey:(PDFAnnotationKey)@"/IRT"] == nil);
    CHECK([[all objectAtIndex:0] valueForAnnotationKey:(PDFAnnotationKey)@"/Kids"] == nil);
    PDFAnnotation *link = [all lastObject];
    CHECK([[link type] isEqualToString:@"Link"] && sameRect([link bounds], 10, 10, 10, 10));
    CHECK([document indexForPage:[[link destination] page]] == 0);

    // a broken entry and a broken appearance: the annotation keeps the rest
    document = linkedDocument(@"", [NSArray arrayWithObject:@"/Annots [6 0 R 7 0 R]"], [NSArray arrayWithObjects:
        @"<< /Subtype /Square /Rect [0 0 9 9] /Contents (kept) /Extra 8 0 R >>",
        @"<< /Subtype /Square /Rect [0 0 9 9] /Contents (kept) /AP << /N 9 0 R >> >>", g_broken, g_broken, nil]);
    all = [[document pageAtIndex:0] annotations];
    CHECK([all count] == 2);
    for (PDFAnnotation *square in all) {
        CHECK([[square type] isEqualToString:@"Square"] && sameRect([square bounds], 0, 0, 9, 9));
        CHECK([[square contents] isEqualToString:@"kept"]);
    }

    // the names of entries count against what an annotation may copy: of two very long ones, one is kept
    NSString *longName = [@"" stringByPaddingToLength:600000 withString:@"k" startingAtIndex:0];
    document = linkedDocument(@"", [NSArray arrayWithObject:@"/Annots [6 0 R]"], [NSArray arrayWithObject:
        [NSString stringWithFormat:@"<< /Subtype /Square /Rect [0 0 9 9] /%@a 1 /%@b 2 /%@ 3 >>", longName, longName,
            [longName substringToIndex:1000]]]);
    all = [[document pageAtIndex:0] annotations];
    CHECK([all count] == 1);
    NSUInteger longNames = 0;
    for (NSString *key in [[all lastObject] annotationKeyValues])
        longNames += [key length] >= 1000;
    CHECK(longNames == 1); // the name of 1000 bytes

    // an empty dash array is a solid line (ISO 32000-1, 8.4.3.6), as is one of zeros; what is no
    // finite number of at least zero is left out
    document = linkedDocument(@"", [NSArray arrayWithObject:@"/Annots [6 0 R 7 0 R 8 0 R]"], [NSArray arrayWithObjects:
        @"<< /Subtype /Link /Border [0 0 1 []] >>",
        @"<< /Subtype /Link /BS << /S /D /D [0 0] >> >>",
        @"<< /Subtype /Link /Border [0 0 1 [4 /x null -1 2]] >>", nil]);
    all = [[document pageAtIndex:0] annotations];
    CHECK([all count] == 3);
    if ([all count] != 3)
        return;
    for (NSUInteger i = 0; i < 2; i++) {
        PDFBorder *border = [(PDFAnnotation *)[all objectAtIndex:i] border];
        CHECK([border style] == kPDFBorderStyleSolid && [border dashPattern] == nil && [border lineWidth] == 1);
    }
    PDFBorder *border = [(PDFAnnotation *)[all objectAtIndex:2] border];
    NSArray *dashes = [NSArray arrayWithObjects:[NSNumber numberWithInt:4], [NSNumber numberWithInt:2], nil];
    CHECK([border style] == kPDFBorderStyleDashed && [[border dashPattern] isEqualToArray:dashes]);
    CHECK([(PDFAnnotation *)[all objectAtIndex:2] border] == border);
}

// An annotation outlives its page and document; a target not asked for before is then gone.
static void testLifetime(void)
{
    PDFAnnotation *asked = nil, *unasked = nil;
    @autoreleasepool {
        NSArray *all = [[kinds() pageAtIndex:0] annotations];
        asked = [[all objectAtIndex:0] retain];
        unasked = [[all lastObject] retain];
        CHECK([asked destination] != nil);
    }
    CHECK([asked page] == nil && [unasked page] == nil);
    CHECK(sameRect([asked bounds], 10, 10, 20, 10) && [[asked type] isEqualToString:@"Link"]);
    CHECK([[asked border] lineWidth] == 2);
    CHECK([asked action] != nil && [[asked destination] page] == nil);
    CHECK([unasked action] == nil && [unasked URL] == nil);
    [asked release];
    [unasked release];
}

static void testPoints(void)
{
    // two annotations that overlap, under a pop-up and a hidden one
    PDFDocument *document = linkedDocument(@"",
        [NSArray arrayWithObject:@"/Annots [6 0 R 7 0 R 8 0 R 9 0 R 10 0 R]"], [NSArray arrayWithObjects:
        @"<< /Subtype /Square /Rect [10 10 50 50] /Contents (low) >>",               // 6
        @"<< /Subtype /Square /Rect [30 30 70 70] /Contents (high) >>",
        @"<< /Subtype /Popup /Rect [0 0 100 100] >>",
        @"<< /Subtype /Square /Rect [0 0 100 100] /F 2 >>",
        @"<< /Subtype /Square /Rect [0 0 100 100] /F 32 >>", nil]);
    PDFPage *page = [document pageAtIndex:0];
    CHECK([[[page annotationAtPoint:CGPointMake(40, 40)] contents] isEqualToString:@"high"]);
    CHECK([[[page annotationAtPoint:CGPointMake(15, 40)] contents] isEqualToString:@"low"]);
    CHECK([page annotationAtPoint:CGPointMake(90, 20)] == nil);
    CHECK([page displaysAnnotations]);
    [page setDisplaysAnnotations:NO];
    CHECK(![page displaysAnnotations]);
}

@interface Links : NSObject <PDFViewDelegate>
{
@public
    NSMutableArray *_urls;
}
@end
@implementation Links
- (void)PDFViewWillClickOnLink:(PDFView *)sender withURL:(NSURL *)url { [_urls addObject:url]; }
@end

// What AppKit raises without a window server.
extern NSString *NSWindowServerCommunicationException;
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
        printf("SKIP %s: no window server\n", name);
    }
}

static void startApplication(void)
{
    [NSApplication sharedApplication];
    haveServer = [[NSScreen screens] count] > 0;
}

// At a point of the view.
static void sendAt(PDFView *view, NSEventType type, NSPoint at, NSUInteger flags)
{
    NSEvent *event = [NSEvent mouseEventWithType:type location:at modifierFlags:flags timestamp:0
        windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:1];
    if (type == NSLeftMouseDown)
        [view mouseDown:event];
    else if (type == NSLeftMouseDragged)
        [view mouseDragged:event];
    else
        [view mouseUp:event];
}

// At a point of the first page.
static void send(PDFView *view, NSEventType type, CGFloat x, CGFloat y)
{
    sendAt(view, type, [view convertPoint:NSMakePoint(x, y) fromPage:[[view document] pageAtIndex:0]], 0);
}

static void click(PDFView *view, CGFloat x, CGFloat y)
{
    send(view, NSLeftMouseDown, x, y);
    send(view, NSLeftMouseUp, x, y);
}

static void drag(PDFView *view, CGFloat x, CGFloat y, CGFloat toX, CGFloat toY)
{
    send(view, NSLeftMouseDown, x, y);
    send(view, NSLeftMouseDragged, toX, toY);
    send(view, NSLeftMouseUp, toX, toY);
}

// The point of the page is at the top of the view, which is 100 high.
static BOOL shownAtTop(PDFView *view, PDFPage *page, CGFloat y)
{
    return fabs([view convertPoint:NSMakePoint(0, y) fromPage:page].y - 100) < 0.5;
}

static void testClicks(void)
{
    // three pages: the others start at object 10
    PDFDocument *document = linkedDocument(@"", [NSArray arrayWithObjects:
        @"/Annots [10 0 R 11 0 R 12 0 R 13 0 R 14 0 R]", @"", @"", nil], [NSArray arrayWithObjects:
        @"<< /Subtype /Link /Rect [10 70 30 90] /Dest [6 0 R /XYZ 0 50 0] >>",
        @"<< /Subtype /Link /Rect [40 70 60 90] /A << /S /URI /URI (https://example.org/) >> >>",
        @"<< /Subtype /Highlight /Rect [10 45 45 60] >>",
        @"<< /Subtype /Link /Rect [70 70 90 90] /Dest [8 0 R /Fit] >>",
        @"<< /Subtype /Highlight /Rect [70 70 90 90] >>", nil]);
    PDFPage *first = [document pageAtIndex:0], *second = [document pageAtIndex:1], *third = [document pageAtIndex:2];
    NSArray *all = [first annotations];
    CHECK([all count] == 5);
    if ([all count] != 5)
        return;
    PDFView *view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
    [view setDisplaysPageBreaks:NO];
    [view setDocument:document];
    Links *delegate = [[[Links alloc] init] autorelease];
    delegate->_urls = [NSMutableArray array];
    [view setDelegate:delegate];
    // "will" or "hit", then the annotation, then the page shown at that time
    NSMutableArray *log = [NSMutableArray array];
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    void (^note)(NSNotification *) = ^(NSNotification *n) {
        [log addObject:[[n name] isEqualToString:PDFViewAnnotationWillHitNotification] ? @"will" : @"hit"];
        [log addObject:[[n userInfo] objectForKey:@"PDFAnnotationHit"] ?: (id)@"none"];
        [log addObject:[view currentPage]];
    };
    id will = [center addObserverForName:PDFViewAnnotationWillHitNotification object:view queue:nil usingBlock:note];
    id hit = [center addObserverForName:PDFViewAnnotationHitNotification object:view queue:nil usingBlock:note];

    click(view, 20, 80);
    NSArray *expected = [NSArray arrayWithObjects:@"will", [all objectAtIndex:0], first,
        @"hit", [all objectAtIndex:0], first, nil];
    CHECK([log isEqualToArray:expected]);
    CHECK([view currentPage] == second && shownAtTop(view, second, 50));
    CHECK([view currentSelection] == nil);

    [view goToPage:first];
    [log removeAllObjects];
    click(view, 50, 80);
    CHECK([log count] == 6 && [view currentPage] == first);
    CHECK([delegate->_urls count] == 1 &&
        [[[delegate->_urls lastObject] absoluteString] isEqualToString:@"https://example.org/"]);

    // from a link nothing is selected or followed; neither is a link followed that was not pressed
    [log removeAllObjects];
    drag(view, 20, 80, 24, 53);
    send(view, NSLeftMouseDown, 20, 80);
    send(view, NSLeftMouseUp, 50, 50);
    send(view, NSLeftMouseDown, 50, 30);
    send(view, NSLeftMouseUp, 20, 80);
    CHECK([log count] == 0 && [view currentSelection] == nil && [view currentPage] == first);

    // text under a highlight can be selected, which is no click on it
    drag(view, 10.5, 53, 24, 53);
    CHECK([[[view currentSelection] string] isEqualToString:@"abc"] && [log count] == 0);
    click(view, 18, 53);
    CHECK([log count] == 6 && [log objectAtIndex:1] == [all objectAtIndex:2] && [view currentPage] == first);

    // extending with shift over the highlight selects, which is no click on it
    click(view, 13, 53);
    [log removeAllObjects];
    NSPoint to = [view convertPoint:NSMakePoint(34, 53) fromPage:first];
    sendAt(view, NSLeftMouseDown, to, NSShiftKeyMask);
    sendAt(view, NSLeftMouseUp, to, NSShiftKeyMask);
    CHECK([[[view currentSelection] string] length] > 0 && [log count] == 0);

    // a link under a highlight
    [log removeAllObjects];
    click(view, 80, 80);
    CHECK([log count] == 6 && [log objectAtIndex:1] == [all objectAtIndex:3] && [view currentPage] == third);

    [view goToPage:first];
    [log removeAllObjects];
    [first setDisplaysAnnotations:NO];
    click(view, 20, 80);
    click(view, 18, 53);
    CHECK([log count] == 0 && [view currentPage] == first);
    [first setDisplaysAnnotations:YES];

    PDFDocument *other = linkedDocument(@"", [NSArray arrayWithObject:@""], [NSArray array]);
    send(view, NSLeftMouseDown, 20, 80);
    [view setDocument:other];
    send(view, NSLeftMouseUp, 20, 80);
    CHECK([log count] == 0 && [view document] == other);

    // an observer that shows another document: the link of the old one is not followed
    [view setDocument:document];
    id swap = [center addObserverForName:PDFViewAnnotationWillHitNotification object:view queue:nil
        usingBlock:^(NSNotification *n) { (void)n; [view setDocument:other]; }];
    click(view, 50, 80);
    CHECK([delegate->_urls count] == 1 && [view document] == other);
    [center removeObserver:swap];
    [center removeObserver:will];
    [center removeObserver:hit];

    [view setDocument:document];
    PDFDestination *(^at)(CGFloat, CGFloat) = ^(CGFloat x, CGFloat y) {
        return [[[PDFDestination alloc] initWithPage:second atPoint:CGPointMake(x, y)] autorelease];
    };
    [view goToDestination:at(kPDFDestinationUnspecifiedValue, kPDFDestinationUnspecifiedValue)];
    CHECK([view currentPage] == second && shownAtTop(view, second, 100));
    [view goToDestination:at(kPDFDestinationUnspecifiedValue, 30)];
    CHECK(shownAtTop(view, second, 30));

    // a link with quadrilaterals is hit in them only; ones that reach outside its bounds do not count
    PDFDocument *quadded = linkedDocument(@"", [NSArray arrayWithObject:@"/Annots [6 0 R 7 0 R 8 0 R]"],
        [NSArray arrayWithObjects:
        @"<< /Subtype /Link /Rect [10 70 90 90] /QuadPoints [10 90 30 90 10 70 30 70 70 90 90 90 70 70 90 70] "
            @"/A << /S /URI /URI (https://example.org/) >> >>",
        @"<< /Subtype /Link /Rect [10 40 90 60] /QuadPoints [0 99 9 99 0 0 9 0] "
            @"/A << /S /URI /URI (https://example.org/) >> >>",
        // a quadrilateral without area is ignored like one outside the bounds
        @"<< /Subtype /Link /Rect [10 10 90 30] /QuadPoints [20 20 20 20 20 20 20 20] "
            @"/A << /S /URI /URI (https://example.org/) >> >>", nil]);
    [view setDocument:quadded];
    NSUInteger opened = [delegate->_urls count];
    click(view, 20, 80);
    click(view, 80, 80);
    CHECK([delegate->_urls count] == opened + 2);
    click(view, 50, 80);
    CHECK([delegate->_urls count] == opened + 2);
    click(view, 50, 50);
    CHECK([delegate->_urls count] == opened + 3);
    click(view, 50, 20);
    CHECK([delegate->_urls count] == opened + 4);
}

// Turned pages. /Rotate 90 turns a page clockwise when it is shown (ISO 32000-1, table 30), so on a
// page 100 wide and high the page point (x, y) is shown at (y, 100 - x), from the lower left.
static void testRotated(void)
{
    // three pages: the others start at object 10
    PDFDocument *document = linkedDocument(@"", [NSArray arrayWithObjects:
        @"/Rotate 90 /Annots [10 0 R]", @"/Rotate 90", @"", nil], [NSArray arrayWithObject:
        @"<< /Subtype /Link /Rect [10 60 30 70] /Dest [6 0 R /XYZ 20 30 0] >>"]);
    PDFPage *first = [document pageAtIndex:0], *second = [document pageAtIndex:1];
    NSRect whole = NSMakeRect(0, 0, 100, 100);
    PDFView *view = [[[PDFView alloc] initWithFrame:whole] autorelease];
    [view setDisplaysPageBreaks:NO];
    [view setDocument:document];
    CHECK(NSEqualRects([view convertRect:whole fromPage:first], whole));

    // where the link would be without the turn: (20, 65) of the view is (35, 20) of the page
    sendAt(view, NSLeftMouseDown, NSMakePoint(20, 65), 0);
    sendAt(view, NSLeftMouseUp, NSMakePoint(20, 65), 0);
    CHECK([view currentPage] == first);
    // (20, 65) of the page is shown at (65, 80)
    sendAt(view, NSLeftMouseDown, NSMakePoint(65, 80), 0);
    sendAt(view, NSLeftMouseUp, NSMakePoint(65, 80), 0);
    CHECK([view currentPage] == second);
    // the target (20, 30) is shown at (30, 80): 80 of the page comes to the top, 100 of the view
    CHECK(fabs(NSMinY([view convertRect:whole fromPage:second]) - 20) < 0.5);

    // narrower than the page, so that it scrolls across too
    view = [[[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 50, 100)] autorelease];
    [view setDisplaysPageBreaks:NO];
    [view setDocument:document];
    [view goToDestination:[[[PDFDestination alloc] initWithPage:second atPoint:CGPointMake(20, 30)] autorelease]];
    NSRect shown = [view convertRect:whole fromPage:second];
    CHECK(fabs(NSMinX(shown) + 30) < 0.5 && fabs(NSMinY(shown) - 20) < 0.5);
    // only x: the point's y stays what it is at the top left, 30, which across the turned page is
    // where the view already is. (40, 30) is shown at (30, 60).
    [view goToDestination:[[[PDFDestination alloc] initWithPage:second
        atPoint:CGPointMake(40, kPDFDestinationUnspecifiedValue)] autorelease]];
    shown = [view convertRect:whole fromPage:second];
    CHECK(fabs(NSMinX(shown) + 30) < 0.5 && fabs(NSMinY(shown) - 40) < 0.5);
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);
    alarm(60);
    @autoreleasepool {
        run("NSApplication", startApplication);
        run("values", testValues);
        run("many links", testMany);
        run("broken files", testBroken);
        run("limits", testLimits);
        run("lifetime", testLifetime);
        run("replies, errors and dashes", testReplies);
        run("points", testPoints);
        run("clicks", testClicks);
        run("turned pages", testRotated);
    }
    if (failures == 0)
        printf("pdfkit links passed\n");
    return failures != 0;
}
