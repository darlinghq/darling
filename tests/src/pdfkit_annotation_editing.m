// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// A program changes annotations: their values, adding them to pages and removing them, what is drawn
// after it, and a PDFView that shows the page. The view has no window.
#import <AppKit/AppKit.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_page_helpers.h"
#include <sys/resource.h>
#include <unistd.h>

static PDFAnnotation *made(PDFAnnotationSubtype type, CGFloat x, CGFloat y, CGFloat width, CGFloat height)
{
    return [[[PDFAnnotation alloc] initWithBounds:NSMakeRect(x, y, width, height) forType:type withProperties:nil]
        autorelease];
}

static PDFAnnotation *at(PDFPage *page, NSUInteger index)
{
    NSArray *all = [page annotations];
    return index < [all count] ? [all objectAtIndex:index] : nil;
}

static BOOL holds(PDFPage *page, NSArray *expected)
{
    return [[page annotations] isEqualToArray:expected];
}

static NSArray *numbers(NSString *list)
{
    NSMutableArray *result = [NSMutableArray array];
    for (NSString *number in [list componentsSeparatedByString:@" "])
        [result addObject:[NSNumber numberWithDouble:[number doubleValue]]];
    return result;
}

static NSArray *points(CGFloat width, CGFloat height)
{
    return [NSArray arrayWithObjects:[NSValue valueWithPoint:NSMakePoint(0, height)],
        [NSValue valueWithPoint:NSMakePoint(width, height)], [NSValue valueWithPoint:NSZeroPoint],
        [NSValue valueWithPoint:NSMakePoint(width, 0)], nil];
}

// How often a notification was posted for an object, and the last object.
static int g_count;
static id g_object;
static id observe(NSString *name, id object)
{
    g_count = 0;
    return [[NSNotificationCenter defaultCenter] addObserverForName:name object:object queue:nil
        usingBlock:^(NSNotification *n) { g_count++; g_object = [n object]; }];
}
static void forget(id observer)
{
    [[NSNotificationCenter defaultCenter] removeObserver:observer];
}

static void testValues(void)
{
    PDFAnnotation *a = made(PDFAnnotationSubtypeHighlight, 10, 10, 20, 10);
    id observer = observe(PDFAnnotationPropertiesChangedNotification, a);

    [a setContents:@"one"];
    CHECK([[a contents] isEqualToString:@"one"] && g_count == 1);
    CHECK([[a valueForAnnotationKey:PDFAnnotationKeyContents] isEqualToString:@"one"]);
    [a setContents:@"one"];
    CHECK(g_count == 1);
    CHECK([a setValue:@"two" forAnnotationKey:PDFAnnotationKeyContents] && g_count == 2);
    CHECK([[a contents] isEqualToString:@"two"]);
    CHECK(![a setValue:[NSNumber numberWithInt:5] forAnnotationKey:PDFAnnotationKeyContents] && g_count == 2);
    [a removeValueForAnnotationKey:PDFAnnotationKeyContents];
    CHECK([a contents] == nil && g_count == 3);
    forget(observer);

    [a setUserName:@"someone"];
    CHECK([[a userName] isEqualToString:@"someone"]);
    CHECK([[a valueForAnnotationKey:PDFAnnotationKeyTextLabel] isEqualToString:@"someone"]);
    NSDate *date = [NSDate dateWithTimeIntervalSince1970:1706698800];
    [a setModificationDate:date];
    CHECK([[a modificationDate] isEqual:date] && [[a valueForAnnotationKey:PDFAnnotationKeyDate] isEqual:date]);
    CHECK([a setValue:@"D:20240131120000+01'00'" forAnnotationKey:PDFAnnotationKeyDate]);
    CHECK([[a modificationDate] isEqual:date]);
    CHECK([a setValue:repeated(@"1", 100) forAnnotationKey:PDFAnnotationKeyDate] && [a modificationDate] == nil);

    NSColor *red = [NSColor colorWithDeviceRed:1 green:0 blue:0 alpha:1];
    [a setColor:red];
    CHECK([[a color] isEqual:red] && [[a valueForAnnotationKey:PDFAnnotationKeyColor] isEqual:red]);
    CHECK([a setValue:numbers(@"0 0 1") forAnnotationKey:PDFAnnotationKeyColor] && [[a color] blueComponent] == 1);
    CHECK(![a setValue:numbers(@"0 1") forAnnotationKey:PDFAnnotationKeyColor] && [[a color] blueComponent] == 1);
    [a setColor:nil];
    CHECK([a color] == nil && [a valueForAnnotationKey:PDFAnnotationKeyColor] == nil);

    CHECK([a quadrilateralPoints] == nil);
    [a setQuadrilateralPoints:points(20, 10)];
    CHECK([[a quadrilateralPoints] isEqualToArray:points(20, 10)]);
    CHECK([[a valueForAnnotationKey:PDFAnnotationKeyQuadPoints] isEqualToArray:numbers(@"10 20 30 20 10 10 30 10")]);
    [a setBounds:NSMakeRect(40, 50, 20, 10)];
    CHECK(NSEqualRects([a bounds], NSMakeRect(40, 50, 20, 10)));
    CHECK([[a valueForAnnotationKey:PDFAnnotationKeyRect] isEqualToArray:numbers(@"40 50 60 60")]);
    CHECK([[a quadrilateralPoints] isEqualToArray:points(20, 10)]);
    CHECK([[a valueForAnnotationKey:PDFAnnotationKeyQuadPoints] isEqualToArray:numbers(@"40 60 60 60 40 50 60 50")]);
    CHECK([a setValue:numbers(@"1 2 4 6") forAnnotationKey:PDFAnnotationKeyRect]);
    CHECK(NSEqualRects([a bounds], NSMakeRect(1, 2, 3, 4)));
    CHECK([a setValue:numbers(@"1 6 4 6 1 2 4 2") forAnnotationKey:PDFAnnotationKeyQuadPoints]);
    CHECK([[a quadrilateralPoints] isEqualToArray:points(3, 4)]);
    [a setBounds:NSMakeRect(NAN, 2, 3, 4)];
    [a setBounds:NSMakeRect(1, 2, INFINITY, 4)];
    CHECK(NSEqualRects([a bounds], NSMakeRect(1, 2, 3, 4)));
    CHECK([[a quadrilateralPoints] isEqualToArray:points(3, 4)]);

    CHECK([a shouldDisplay] && [a shouldPrint]);
    [a setShouldDisplay:NO];
    CHECK(![a shouldDisplay] && [a shouldPrint]);
    CHECK([[a valueForAnnotationKey:PDFAnnotationKeyFlags] intValue] == 36);
    [a setShouldPrint:NO];
    [a setShouldDisplay:YES];
    CHECK([a shouldDisplay] && ![a shouldPrint]);
    CHECK([a setValue:[NSNumber numberWithInt:2] forAnnotationKey:PDFAnnotationKeyFlags] && ![a shouldDisplay]);
    [a setShouldPrint:YES];
    CHECK([a shouldPrint] && ![a shouldDisplay]);

    CHECK(![a isHighlighted]);
    [a setHighlighted:YES];
    CHECK([a isHighlighted]);
    CHECK([a setBoolean:YES forAnnotationKey:PDFAnnotationKeyOpen]);
    CHECK([[a valueForAnnotationKey:PDFAnnotationKeyOpen] boolValue]);

    CHECK([a setValue:[NSDictionary dictionaryWithObject:[NSNumber numberWithInt:3] forKey:@"/W"]
        forAnnotationKey:PDFAnnotationKeyBorderStyle]);
    PDFBorder *border = [a border];
    CHECK([border lineWidth] == 3);
    PDFAnnotation *b = made(PDFAnnotationSubtypeLink, 0, 0, 10, 10);
    [b setBorder:border];
    CHECK([b border] == border && [b valueForAnnotationKey:PDFAnnotationKeyBorder] == border);
    [a setBorder:nil];
    CHECK([a border] == nil && [a valueForAnnotationKey:PDFAnnotationKeyBorderStyle] == nil);

    PDFAnnotation *popup = made(PDFAnnotationSubtypePopup, 0, 0, 5, 5);
    [a setPopup:popup];
    CHECK([a popup] == popup && [a valueForAnnotationKey:PDFAnnotationKeyPopup] == popup);
    // no circle of annotations that keep each other
    [popup setPopup:a];
    CHECK([popup popup] == nil);
    [b setPopup:b];
    CHECK([b popup] == nil);
    [a removeValueForAnnotationKey:PDFAnnotationKeyPopup];
    CHECK([a popup] == nil);
    // a page or an annotation under another key would make a circle too
    PDFPage *owner = [[[PDFPage alloc] init] autorelease];
    CHECK(![popup setValue:a forAnnotationKey:PDFAnnotationKeyParent]);
    CHECK(![popup setValue:a forAnnotationKey:@"/IRT"]);
    CHECK(![a setValue:owner forAnnotationKey:PDFAnnotationKeyPage]);
    CHECK([popup valueForAnnotationKey:PDFAnnotationKeyParent] == nil);
    CHECK([a valueForAnnotationKey:PDFAnnotationKeyPage] == nil);

    NSURL *url = [NSURL URLWithString:@"https://a.example/"];
    [b setURL:url];
    CHECK([[b URL] isEqual:url] && [[b action] isKindOfClass:[PDFActionURL class]]);
    CHECK([b valueForAnnotationKey:PDFAnnotationKeyAction] == [b action]);
    PDFPage *page = [[[PDFPage alloc] init] autorelease];
    PDFDestination *there = [[[PDFDestination alloc] initWithPage:page atPoint:CGPointMake(1, 2)] autorelease];
    [b setDestination:there];
    CHECK([b destination] == there && [b URL] == nil);
    // nil takes away only an action of its own kind
    [b setURL:nil];
    CHECK([b destination] == there);
    [b setDestination:nil];
    CHECK([b action] == nil && [b destination] == nil);
    [b setURL:url];
    [b removeValueForAnnotationKey:PDFAnnotationKeyAction];
    CHECK([b action] == nil && [b URL] == nil);
}

static void testPages(void)
{
    PDFPage *page = [[[PDFPage alloc] init] autorelease], *other = [[[PDFPage alloc] init] autorelease];
    PDFAnnotation *a = made(PDFAnnotationSubtypeSquare, 0, 0, 10, 10);
    PDFAnnotation *b = made(PDFAnnotationSubtypeSquare, 0, 0, 10, 10);
    id added = observe(PDFPageAnnotationAddedNotification, page);
    [page addAnnotation:a];
    [page addAnnotation:b];
    [page addAnnotation:a];
    CHECK(holds(page, [NSArray arrayWithObjects:a, b, nil]) && g_count == 2 && g_object == page);
    CHECK([a page] == page && [b page] == page && [page annotationAtPoint:CGPointMake(5, 5)] == b);
    forget(added);

    NSArray *before = [page annotations];
    id removed = observe(PDFPageAnnotationRemovedNotification, page);
    [page removeAnnotation:b];
    [page removeAnnotation:b];
    [other removeAnnotation:a];
    CHECK(holds(page, [NSArray arrayWithObject:a]) && g_count == 1);
    CHECK([b page] == nil && [a page] == page && [before count] == 2);
    forget(removed);

    // the page keeps what it was given
    @autoreleasepool {
        [other addAnnotation:made(PDFAnnotationSubtypeCircle, 1, 1, 2, 2)];
    }
    CHECK([[at(other, 0) type] isEqualToString:@"Circle"]);
    [other removeAnnotation:at(other, 0)];

    // from one page to another
    [other addAnnotation:a];
    CHECK(holds(page, [NSArray array]) && holds(other, [NSArray arrayWithObject:a]) && [a page] == other);

    // a pop-up comes and goes with its annotation
    PDFAnnotation *popup = made(PDFAnnotationSubtypePopup, 0, 0, 5, 5);
    [a setPopup:popup];
    CHECK(holds(other, [NSArray arrayWithObjects:a, popup, nil]) && [popup page] == other);
    [other removeAnnotation:a];
    CHECK(holds(other, [NSArray array]) && [popup page] == nil && [a popup] == popup);
    [page addAnnotation:a];
    CHECK(holds(page, [NSArray arrayWithObjects:a, popup, nil]));
    PDFAnnotation *second = made(PDFAnnotationSubtypePopup, 0, 0, 5, 5);
    [a setPopup:second];
    CHECK(holds(page, [NSArray arrayWithObjects:a, second, nil]) && [popup page] == nil);
    [a setPopup:nil];
    CHECK(holds(page, [NSArray arrayWithObject:a]));

    // an observer of the removal that adds it where it goes leaves it there once
    id again = [[NSNotificationCenter defaultCenter] addObserverForName:PDFPageAnnotationRemovedNotification
        object:page queue:nil usingBlock:^(NSNotification *n) { [other addAnnotation:a]; }];
    [other addAnnotation:a];
    CHECK(holds(page, [NSArray array]) && holds(other, [NSArray arrayWithObject:a]) && [a page] == other);
    forget(again);
}

static void testFile(void)
{
    PDFPage *page = annotatedPage(@"/Annots [5 0 R 6 0 R 7 0 R 8 0 R]", @"", [NSArray arrayWithObjects:
        @"<< /Subtype /Link /Rect [10 10 20 20] /A << /S /URI /URI (https://example.org/) >> >>",
        @"<< /Subtype /Link /Rect [30 10 40 20] /A << /S /URI /URI (https://example.org/) >> >>",
        @"<< /Subtype /Text /Rect [50 50 60 60] /Popup 8 0 R /M (D:20240131110000Z) /T (writer) >>",
        @"<< /Subtype /Popup /Rect [0 0 9 9] >>", nil]);
    PDFAnnotation *link = at(page, 0), *second = at(page, 1), *text = at(page, 2), *popup = at(page, 3);
    CHECK([text popup] == popup && popup != nil);
    CHECK([[text userName] isEqualToString:@"writer"]);
    CHECK([[text modificationDate] isEqual:[NSDate dateWithTimeIntervalSince1970:1706698800]]);
    [page removeAnnotation:text];
    CHECK(holds(page, [NSArray arrayWithObjects:link, second, nil]));

    // the target of a removed annotation was read while it could be
    [page removeAnnotation:link];
    CHECK([[[link URL] absoluteString] isEqualToString:@"https://example.org/"]);

    // one of the file whose action was not asked for yet
    [second removeValueForAnnotationKey:PDFAnnotationKeyAction];
    CHECK([second action] == nil && [second URL] == nil);
}

// Markups that a program made have no quadrilaterals: they mark their bounds. A changed annotation of a
// file is drawn from its values.
static void testDrawing(void)
{
    PDFPage *page = annotatedPage(@"", @"", [NSArray array]);
    NSColor *red = [NSColor colorWithDeviceRed:1 green:0 blue:0 alpha:1];
    PDFAnnotation *underline = made(PDFAnnotationSubtypeUnderline, 0, 10, 30, 28);
    PDFAnnotation *strike = made(PDFAnnotationSubtypeStrikeOut, 40, 10, 30, 28);
    [underline setColor:red];
    [strike setColor:red];
    [page addAnnotation:made(PDFAnnotationSubtypeHighlight, 10, 60, 20, 20)];
    [page addAnnotation:underline];
    [page addAnnotation:strike];
    draw(page, kPDFDisplayBoxMediaBox);
    YELLOW(20, 70); WHITE(35, 70);
    RED(15, 10); WHITE(15, 24);
    RED(55, 23); WHITE(55, 11);

    page = annotatedPage(@"/Annots [5 0 R 6 0 R]", @"", [NSArray arrayWithObjects:
        @"<< /Subtype /Stamp /Rect [10 10 30 30] /AP << /N 7 0 R >> >>",
        @"<< /Subtype /Highlight /Rect [50 10 70 30] /QuadPoints [50 30 70 30 50 10 70 10] /AP << /N 7 0 R >> >>",
        filled(@"1 0 0"), nil]);
    PDFAnnotation *stamp = at(page, 0), *highlight = at(page, 1);
    [stamp setBounds:NSMakeRect(10, 40, 20, 20)];
    draw(page, kPDFDisplayBoxMediaBox);
    RED(20, 50); WHITE(20, 20); RED(60, 20);
    // a stamp is drawn from its appearance only, so it keeps it; a highlight can show its new color
    [stamp setColor:red];
    [stamp setBorder:[[[PDFBorder alloc] init] autorelease]];
    [stamp setBounds:NSMakeRect(10, 40, 30, 20)];
    [highlight setColor:[NSColor colorWithDeviceRed:0 green:1 blue:0 alpha:1]];
    draw(page, kPDFDisplayBoxMediaBox);
    CHECK([stamp hasAppearanceStream] && ![highlight hasAppearanceStream]);
    RED(35, 50); WHITE(45, 50); GREEN(60, 20);
    [stamp removeValueForAnnotationKey:PDFAnnotationKeyAppearanceDictionary];
    draw(page, kPDFDisplayBoxMediaBox);
    CHECK(![stamp hasAppearanceStream]);
    WHITE(20, 50);

    // a new border of a link, a new size of a markup and a value for the appearance key drop the appearance
    page = annotatedPage(@"/Annots [5 0 R 6 0 R 8 0 R]", @"", [NSArray arrayWithObjects:
        @"<< /Subtype /Link /Rect [10 10 30 30] /AP << /N 7 0 R >> >>",
        @"<< /Subtype /Highlight /Rect [50 10 70 30] /AP << /N 7 0 R >> >>", filled(@"1 0 0"),
        @"<< /Subtype /Stamp /Rect [10 40 30 60] /AP << /N 7 0 R >> >>", nil]);
    PDFAnnotation *link = at(page, 0), *resized = at(page, 1), *replaced = at(page, 2);
    [resized setBounds:NSMakeRect(50, 40, 20, 20)];
    CHECK([link hasAppearanceStream] && [resized hasAppearanceStream] && [replaced hasAppearanceStream]);
    [link setBorder:[[[PDFBorder alloc] init] autorelease]];
    [resized setBounds:NSMakeRect(50, 40, 30, 20)];
    CHECK([replaced setValue:[NSDictionary dictionary] forAnnotationKey:PDFAnnotationKeyAppearanceDictionary]);
    CHECK(![link hasAppearanceStream] && ![resized hasAppearanceStream] && ![replaced hasAppearanceStream]);
}

// The appearance follows the state, and a state without one draws nothing. Setting a target puts the other one away.
static void testStatesAndTargets(void)
{
    PDFPage *page = annotatedPage(@"/Annots [5 0 R 8 0 R 9 0 R 10 0 R 11 0 R]", @"", [NSArray arrayWithObjects:
        @"<< /Subtype /Widget /Rect [10 10 30 30] /AP << /N << /Yes 6 0 R /Off 7 0 R >> >> /AS /Off >>",
        filled(@"1 0 0"), filled(@"0 0 1"),
        @"<< /Subtype /Link /Rect [50 10 70 30] /A << /S /URI /URI (https://example.org/) >> >>",
        // a checkbox without an appearance for /Off, and links with a destination
        @"<< /Subtype /Widget /Rect [10 40 30 60] /AP << /N << /Yes 6 0 R >> >> /AS /Yes >>",
        @"<< /Subtype /Link /Rect [50 40 70 60] /Dest [3 0 R /XYZ 1 2 0] >>",
        @"<< /Subtype /Link /Rect [50 70 70 90] /Dest [3 0 R /XYZ 1 2 0] /A << /S /URI /URI (https://example.org/) >> >>",
        nil]);
    PDFAnnotation *box = at(page, 0), *link = at(page, 1), *check = at(page, 2);
    draw(page, kPDFDisplayBoxMediaBox);
    RED(20, 50);
    CHECK([check setValue:@"/Off" forAnnotationKey:PDFAnnotationKeyAppearanceState]);
    draw(page, kPDFDisplayBoxMediaBox);
    WHITE(20, 50);
    CHECK(![check hasAppearanceStream]);
    CHECK([check setValue:@"/Yes" forAnnotationKey:PDFAnnotationKeyAppearanceState]);
    draw(page, kPDFDisplayBoxMediaBox);
    RED(20, 50);
    [check removeValueForAnnotationKey:PDFAnnotationKeyAppearanceState];
    draw(page, kPDFDisplayBoxMediaBox);
    WHITE(20, 50);
    // /Dest wins over /A: there is no action to take away
    for (NSUInteger i = 3; i < 5; i++) {
        [at(page, i) removeValueForAnnotationKey:PDFAnnotationKeyAction];
        CHECK([at(page, i) destination] != nil);
        [at(page, i) removeValueForAnnotationKey:PDFAnnotationKeyDestination];
        CHECK([at(page, i) destination] == nil && [at(page, i) URL] == nil);
    }
    draw(page, kPDFDisplayBoxMediaBox);
    BLUE(20, 20);
    CHECK([box setValue:@"/Yes" forAnnotationKey:PDFAnnotationKeyAppearanceState]);
    draw(page, kPDFDisplayBoxMediaBox);
    RED(20, 20);
    CHECK([box setValue:@"Off" forAnnotationKey:PDFAnnotationKeyAppearanceState]);
    draw(page, kPDFDisplayBoxMediaBox);
    BLUE(20, 20);
    CHECK([box setValue:@"/Other" forAnnotationKey:PDFAnnotationKeyAppearanceState]);
    draw(page, kPDFDisplayBoxMediaBox);
    WHITE(20, 20);

    // a link to a web address has no destination to remove
    [link removeValueForAnnotationKey:PDFAnnotationKeyDestination];
    CHECK([[[link URL] absoluteString] isEqualToString:@"https://example.org/"]);
    PDFDestination *there = [[[PDFDestination alloc] initWithPage:page atPoint:CGPointMake(1, 2)] autorelease];
    CHECK([link setValue:there forAnnotationKey:PDFAnnotationKeyDestination]);
    CHECK([link destination] == there && [link URL] == nil);
    PDFAction *web = [[[PDFActionURL alloc] initWithURL:[NSURL URLWithString:@"https://a.example/"]] autorelease];
    CHECK([link setValue:web forAnnotationKey:PDFAnnotationKeyAction]);
    CHECK([link action] == web && [link destination] == nil);
}

// A locked document has its pages, and they take no annotation.
static void testLocked(void)
{
    NSData *file = fileWithObjects([NSArray arrayWithObjects:@"<< /Type /Catalog /Pages 2 0 R >>",
        @"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] >>",
        // the standard security handler, revision 2, as in pdfkit_document.m
        @"<< /Filter /Standard /V 1 /R 2 /P -4 "
        @"/O <92FE0F4454AD4C9644693F33C07CB54F587DCE1E2682FE9ECEA6107A1EF630DD> "
        @"/U <A2D98DD93474875EC95C60445C51FE1DF35FFAAC7DA1BACA629058B1C08A8E39> >>", nil]);
    NSString *plain = [[[NSString alloc] initWithData:file encoding:NSASCIIStringEncoding] autorelease];
    NSString *locked = [plain stringByReplacingOccurrencesOfString:@"/Root 1 0 R" withString:@"/Root 1 0 R "
        @"/Encrypt 4 0 R /ID [<000102030405060708090A0B0C0D0E0F> <000102030405060708090A0B0C0D0E0F>]"];
    PDFDocument *document = [[[PDFDocument alloc] initWithData:[locked dataUsingEncoding:NSASCIIStringEncoding]]
        autorelease];
    PDFPage *page = [document pageAtIndex:0];
    PDFAnnotation *a = made(PDFAnnotationSubtypeSquare, 0, 0, 10, 10);
    CHECK([document isLocked] && page != nil);
    [page addAnnotation:a];
    CHECK([a page] == nil && [[page annotations] count] == 0);
}

// Counts what it is asked to draw again.
@interface Marked : PDFView
{
@public
    int _marks;
}
@end
@implementation Marked
- (void)setNeedsDisplayInRect:(NSRect)rect
{
    _marks++;
    [super setNeedsDisplayInRect:rect];
}
@end

static void testView(void)
{
    PDFDocument *document = documentOf([PDFDocument class], [NSArray arrayWithObjects:@"", @"", nil], @"");
    PDFPage *shown = [document pageAtIndex:0], *hidden = [document pageAtIndex:1];
    PDFAnnotation *a = made(PDFAnnotationSubtypeHighlight, 10, 10, 20, 10);
    // the view goes with this pool
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    Marked *view = [[[Marked alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
    [view setDisplayMode:kPDFDisplaySinglePage];
    [view setDocument:document];
    id observer = observe(PDFViewAnnotationsDidChangeNotification, view);

    view->_marks = 0;
    [shown addAnnotation:a];
    CHECK(view->_marks > 0 && g_count == 1);
    view->_marks = 0;
    [a setContents:@"changed"];
    CHECK(view->_marks > 0 && g_count == 2);
    view->_marks = 0;
    [shown removeAnnotation:a];
    CHECK(view->_marks > 0 && g_count == 3);

    // a page out of sight is not drawn again, one of no document of the view tells nothing
    view->_marks = 0;
    [hidden addAnnotation:a];
    CHECK(view->_marks == 0 && g_count == 4);
    [[[[PDFPage alloc] init] autorelease] addAnnotation:made(PDFAnnotationSubtypeSquare, 0, 0, 1, 1)];
    CHECK(g_count == 4);
    forget(observer);

    // nothing is sent to a view that is gone
    [pool drain];
    [a setContents:@"later"];
    [shown addAnnotation:a];
    CHECK([a page] == shown);
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);
    alarm(60);
    @autoreleasepool {
        [NSApplication sharedApplication];
        // what an older PDFKit forwards to nothing would crash further on
        if (![PDFAnnotation instancesRespondToSelector:@selector(setContents:)]
                || ![PDFPage instancesRespondToSelector:@selector(addAnnotation:)]) {
            printf("FAIL: PDFKit lacks the methods that change annotations\n");
            return 1;
        }
        testValues();
        testPages();
        testFile();
        testDrawing();
        testStatesAndTargets();
        testLocked();
        testView();
    }
    if (failures == 0)
        printf("pdfkit annotation editing passed\n");
    return failures != 0;
}
