// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// How a page draws its annotations: files made here, drawn into bitmaps, checked pixel by pixel.
#import <AppKit/AppKit.h>
#import <PDFKit/PDFKit.h>
#import <objc/runtime.h>
#import "pdfkit_text_helpers.h"
#include <sys/resource.h>
#include <unistd.h>

// Pages are 100 by 100; a bitmap holds one with a row of pixels for each unit, the last row at y = 0.
static unsigned char pixels[100 * 100 * 4];

// Objects 1 to 4 are the catalog, the page tree, the page and its content; the others start at 5.
static PDFPage *annotatedPage(NSString *entries, NSString *content, NSArray *others)
{
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:@"<< /Type /Catalog /Pages 2 0 R >>",
        @"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        [NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /Contents 4 0 R %@ %@ >>",
            [entries rangeOfString:@"/MediaBox"].length ? @"" : @"/MediaBox [0 0 100 100]", entries],
        stream(@"", content), nil];
    [objects addObjectsFromArray:others];
    PDFDocument *document = [[[PDFDocument alloc] initWithData:fileWithObjects(objects)] autorelease];
    return [document pageAtIndex:0];
}

static NSString *form(NSString *entries, NSString *content)
{
    return stream([@"/Type /XObject /Subtype /Form " stringByAppendingString:entries], content);
}

// A form that fills all of itself with a color.
static NSString *filled(NSString *color)
{
    return form(@"/BBox [0 0 1 1]", [color stringByAppendingString:@" rg 0 0 1 1 re f"]);
}

// A square with the appearance of object number.
static NSString *square(NSString *rect, int number, NSString *entries)
{
    return [NSString stringWithFormat:@"<< /Subtype /Square /Rect [%@] /AP << /N %d 0 R >> %@ >>",
        rect, number, entries];
}

static CGContextRef bitmap(void)
{
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, 100, 100, 8, 400, space,
        (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    CGContextSetRGBFillColor(context, 1, 1, 1, 1);
    CGContextFillRect(context, CGRectMake(0, 0, 100, 100));
    return context;
}

static void draw(PDFPage *page, PDFDisplayBox box)
{
    CGContextRef context = bitmap();
    [page drawWithBox:box toContext:context];
    CGContextRelease(context);
}

static BOOL is(int x, int y, int red, int green, int blue)
{
    const unsigned char *p = pixels + ((99 - y) * 100 + x) * 4;
    return abs(p[0] - red) <= 2 && abs(p[1] - green) <= 2 && abs(p[2] - blue) <= 2;
}

#define RED(x, y) CHECK(is(x, y, 255, 0, 0))
#define GREEN(x, y) CHECK(is(x, y, 0, 255, 0))
#define BLUE(x, y) CHECK(is(x, y, 0, 0, 255))
#define BLACK(x, y) CHECK(is(x, y, 0, 0, 0))
#define YELLOW(x, y) CHECK(is(x, y, 255, 255, 0))
#define WHITE(x, y) CHECK(is(x, y, 255, 255, 255))

static void testAppearances(void)
{
    // The matrix turns the form by a quarter: its left half, red, becomes the lower one.
    PDFPage *page = annotatedPage(@"/Annots [5 0 R]", @"", [NSArray arrayWithObjects:
        square(@"10 10 50 30", 6, @""),
        form(@"/BBox [10 20 30 40] /Matrix [0 1 -1 0 0 0]",
            @"1 0 0 rg 10 20 10 20 re f 0 0 1 rg 20 20 10 20 re f"), nil]);
    draw(page, kPDFDisplayBoxMediaBox);
    RED(12, 12); RED(48, 18); BLUE(12, 22); BLUE(48, 28);
    WHITE(8, 15); WHITE(52, 15); WHITE(30, 8); WHITE(30, 32);
    [page setDisplaysAnnotations:NO];
    draw(page, kPDFDisplayBoxMediaBox);
    WHITE(30, 15); WHITE(30, 25);

    // states: the one /AS names, none without it
    page = annotatedPage(@"/Annots [5 0 R 6 0 R]", @"", [NSArray arrayWithObjects:
        @"<< /Subtype /Widget /Rect [10 10 30 30] /AS /Off /AP << /N << /On 7 0 R /Off 8 0 R >> >> >>",
        @"<< /Subtype /Widget /Rect [50 10 70 30] /AP << /N << /On 7 0 R >> >> >>",
        filled(@"1 0 0"), filled(@"0 0 1"), nil]);
    draw(page, kPDFDisplayBoxMediaBox);
    BLUE(20, 20); WHITE(60, 20);

    // the later one lies on top; a pop-up is never drawn
    page = annotatedPage(@"/Annots [5 0 R 6 0 R 7 0 R]", @"", [NSArray arrayWithObjects:
        square(@"10 10 50 50", 8, @""), square(@"30 30 70 70", 9, @""),
        @"<< /Subtype /Popup /Rect [60 0 90 20] /AP << /N 8 0 R >> >>",
        filled(@"1 0 0"), filled(@"0 0 1"), nil]);
    draw(page, kPDFDisplayBoxMediaBox);
    RED(20, 20); BLUE(40, 40); BLUE(60, 60); WHITE(75, 10);

    // what cannot be placed draws nothing, and the next one is still drawn
    page = annotatedPage(@"/Annots [5 0 R 6 0 R 7 0 R 8 0 R 9 0 R]", @"", [NSArray arrayWithObjects:
        square(@"0 0 20 20", 10, @""), square(@"20 0 40 20", 11, @""), square(@"40 0 60 20", 12, @""),
        square(@"60 0 60 20", 13, @""), square(@"80 0 100 20", 13, @""),
        form(@"/BBox [0 0 0 1]", @"0 0 1 1 re f"),
        form(@"/BBox [0 0 1 1] /Matrix [0 0 0 0 0 0]", @"0 0 1 1 re f"),
        form(@"", @"0 0 1 1 re f"), filled(@"1 0 0"), nil]);
    draw(page, kPDFDisplayBoxMediaBox);
    WHITE(10, 10); WHITE(30, 10); WHITE(50, 10); WHITE(61, 10); RED(90, 10);

    // the crop box is at the origin of the bitmap and nothing is drawn beyond it
    page = annotatedPage(@"/CropBox [20 20 80 80] /Annots [5 0 R]", @"", [NSArray arrayWithObjects:
        square(@"30 30 90 40", 6, @""), filled(@"1 0 0"), nil]);
    draw(page, kPDFDisplayBoxCropBox);
    RED(12, 15); RED(58, 15); WHITE(8, 15); WHITE(62, 15);
}

static void testFlags(void)
{
    // no flag, Print, NoView with Print, Hidden with Print, NoView
    PDFPage *page = annotatedPage(@"/Annots [5 0 R 6 0 R 7 0 R 8 0 R 9 0 R]", @"", [NSArray arrayWithObjects:
        square(@"0 0 20 20", 10, @""), square(@"20 0 40 20", 10, @"/F 4"), square(@"40 0 60 20", 10, @"/F 36"),
        square(@"60 0 80 20", 10, @"/F 6"), square(@"80 0 100 20", 10, @"/F 32"), filled(@"1 0 0"), nil]);
    draw(page, kPDFDisplayBoxMediaBox);
    RED(10, 10); RED(30, 10); WHITE(50, 10); WHITE(70, 10); WHITE(90, 10);
    // PDFKit asks only whether there is an operation
    [NSPrintOperation setCurrentOperation:(NSPrintOperation *)@"printing"];
    draw(page, kPDFDisplayBoxMediaBox);
    [NSPrintOperation setCurrentOperation:nil];
    WHITE(10, 10); RED(30, 10); RED(50, 10); WHITE(70, 10); WHITE(90, 10);
}

// Given to annotations read from a file, which the application cannot choose a class for.
@interface Drawn : PDFAnnotation
@end
static int g_calls;
static PDFDisplayBox g_box;
static long g_waited;
@implementation Drawn
- (void)drawWithBox:(PDFDisplayBox)box inContext:(CGContextRef)context
{
    g_calls++;
    g_box = box;
    PDFPage *page = [self page];
    // another thread reads the document meanwhile
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    dispatch_async(dispatch_get_global_queue(0, 0), ^{
        [page string];
        dispatch_semaphore_signal(done);
    });
    g_waited = dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    if (g_waited == 0)
        dispatch_release(done);
    [super drawWithBox:box inContext:context];
    // the origin of the context is the box's
    CGContextSetRGBFillColor(context, 0, 1, 0, 1);
    CGContextFillRect(context, CGRectMake(0, 0, 5, 5));
}
@end

@interface Raising : PDFAnnotation
@end
@implementation Raising
- (void)drawWithBox:(PDFDisplayBox)box inContext:(CGContextRef)context
{
    CGContextSaveGState(context);
    CGContextRestoreGState(context);
    // changes that only the page's own save undoes, and a path left behind
    CGContextTranslateCTM(context, 30, 30);
    CGContextClipToRect(context, CGRectMake(0, 0, 20, 20));
    CGContextSetRGBFillColor(context, 1, 0, 0, 1);
    CGContextAddRect(context, CGRectMake(0, 0, 10, 10));
    [NSException raise:NSGenericException format:@"raised for the test"];
}
@end

static void testOverrides(void)
{
    // a media box away from the origin
    PDFPage *page = annotatedPage(@"/MediaBox [20 30 120 130] /Annots [5 0 R]", @"", [NSArray arrayWithObjects:
        square(@"30 50 50 60", 6, @""), filled(@"1 0 0"), nil]);
    object_setClass([[page annotations] objectAtIndex:0], [Drawn class]);
    draw(page, kPDFDisplayBoxMediaBox);
    CHECK(g_calls == 1 && g_box == kPDFDisplayBoxMediaBox && g_waited == 0);
    RED(20, 25); WHITE(35, 55); GREEN(2, 2); WHITE(8, 8);

    // turned by 90 degrees: (x, y) of the page is shown at (y, 100 - x)
    page = annotatedPage(@"/Rotate 90 /Annots [5 0 R]", @"", [NSArray arrayWithObjects:
        square(@"10 60 30 70", 6, @""), filled(@"1 0 0"), nil]);
    object_setClass([[page annotations] objectAtIndex:0], [Drawn class]);
    draw(page, kPDFDisplayBoxMediaBox);
    RED(65, 80); WHITE(20, 65); GREEN(2, 97); WHITE(2, 2);

    // one that raises leaves the next one and the caller's state as they were; the last one raises too,
    // so that nothing drawn after it uses up its path
    page = annotatedPage(@"/Annots [5 0 R 6 0 R 7 0 R]", @"", [NSArray arrayWithObjects:
        square(@"0 0 5 5", 8, @""), square(@"10 10 20 20", 8, @""), square(@"0 0 5 5", 8, @""),
        filled(@"0 0 1"), nil]);
    object_setClass([[page annotations] objectAtIndex:0], [Raising class]);
    object_setClass([[page annotations] objectAtIndex:2], [Raising class]);
    CGContextRef context = bitmap();
    CGContextSetRGBFillColor(context, 0, 1, 0, 1);
    [page drawWithBox:kPDFDisplayBoxMediaBox toContext:context];
    CGContextFillPath(context);
    CGContextFillRect(context, CGRectMake(90, 0, 10, 10));
    CGContextRelease(context);
    BLUE(15, 15); GREEN(95, 5); WHITE(35, 35);
}

// Half and three quarters of a turn, on a page that is not square: (x, y) is shown at (100 - x, 60 - y)
// and at (60 - y, x).
static void testRotations(void)
{
    for (int rotation = 180; rotation <= 270; rotation += 90) {
        PDFPage *page = annotatedPage([NSString stringWithFormat:
            @"/MediaBox [0 0 100 60] /Rotate %d /Annots [5 0 R]", rotation], @"", [NSArray arrayWithObjects:
            square(@"10 40 30 50", 6, @""), filled(@"1 0 0"), nil]);
        object_setClass([[page annotations] objectAtIndex:0], [Drawn class]);
        draw(page, kPDFDisplayBoxMediaBox);
        if (rotation == 180) {
            RED(80, 15); WHITE(20, 45); GREEN(97, 57);
        } else {
            RED(15, 20); WHITE(20, 45); GREEN(57, 2);
        }
    }
}

static void testMarkups(void)
{
    // black and blue ink under a highlight of two parts
    PDFPage *page = annotatedPage(@"/Annots [5 0 R]", @"0 g 10 10 10 10 re f 0 0 1 rg 25 10 10 10 re f",
        [NSArray arrayWithObject:@"<< /Subtype /Highlight /Rect [0 0 40 60] /C [1 1 0] "
            @"/QuadPoints [0 30 40 30 0 0 40 0 0 60 40 60 0 40 40 40] >>"]);
    draw(page, kPDFDisplayBoxMediaBox);
    BLACK(15, 15); BLACK(30, 15); YELLOW(5, 5); YELLOW(20, 50); WHITE(20, 35); WHITE(50, 15);

    // the height 28 makes lines of 2; an empty color is transparent; a highlight without one is yellow
    // the last goes around the outline, as ISO 32000-1 has it
    page = annotatedPage(@"/Annots [5 0 R 6 0 R 7 0 R 8 0 R 9 0 R]", @"", [NSArray arrayWithObjects:
        @"<< /Subtype /Underline /Rect [0 10 30 38] /C [1 0 0] /QuadPoints [0 38 30 38 0 10 30 10] >>",
        @"<< /Subtype /StrikeOut /Rect [40 10 70 38] /C [1 0 0] /QuadPoints [40 38 70 38 40 10 70 10] >>",
        @"<< /Subtype /Highlight /Rect [0 60 30 80] /C [] /QuadPoints [0 80 30 80 0 60 30 60] >>",
        @"<< /Subtype /Highlight /Rect [40 60 70 80] /QuadPoints [40 80 70 80 40 60 70 60] >>",
        @"<< /Subtype /Underline /Rect [75 10 95 38] /C [1 0 0] /QuadPoints [75 10 95 10 95 38 75 38] >>", nil]);
    draw(page, kPDFDisplayBoxMediaBox);
    RED(15, 10); RED(15, 11); WHITE(15, 13); WHITE(15, 24);
    RED(55, 23); RED(55, 24); WHITE(55, 11); WHITE(55, 30);
    WHITE(15, 70); YELLOW(55, 70);
    RED(77, 10); RED(93, 11); WHITE(85, 13); WHITE(77, 36);

    // text that reads upwards has its bottom at the right; quadrilaterals of one highlight that overlap
    // multiply once; the caller's alpha does not fade either
    page = annotatedPage(@"/Annots [5 0 R 6 0 R]", @"", [NSArray arrayWithObjects:
        @"<< /Subtype /Underline /Rect [40 40 68 90] /C [1 0 0] /QuadPoints [40 40 40 90 68 40 68 90] >>",
        @"<< /Subtype /Highlight /Rect [0 0 30 20] /C [.5 .5 .5] "
            @"/QuadPoints [0 20 20 20 0 0 20 0 10 20 30 20 10 0 30 0] >>", nil]);
    CGContextRef context = bitmap();
    CGContextSetAlpha(context, 0.25);
    [page drawWithBox:kPDFDisplayBoxMediaBox toContext:context];
    CGContextRelease(context);
    RED(66, 60); RED(67, 60); WHITE(64, 60); WHITE(50, 41);
    CHECK(is(5, 10, 128, 128, 128)); CHECK(is(15, 10, 128, 128, 128));
}

static void testLinks(void)
{
    // no border asked for, one of no width, then 4 wide ones: all round, underlined and dashed
    PDFPage *page = annotatedPage(@"/Annots [5 0 R 6 0 R 7 0 R 8 0 R 9 0 R]", @"", [NSArray arrayWithObjects:
        @"<< /Subtype /Link /Rect [0 0 30 30] /C [1 0 0] >>",
        @"<< /Subtype /Link /Rect [35 0 65 30] /C [1 0 0] /Border [0 0 0] >>",
        @"<< /Subtype /Link /Rect [0 40 30 70] /C [1 0 0] /Border [0 0 4] >>",
        @"<< /Subtype /Link /Rect [35 40 65 70] /BS << /W 4 /S /U >> >>",
        @"<< /Subtype /Link /Rect [0 80 100 100] /C [1 0 0] /Border [0 0 4 [10 10]] >>", nil]);
    draw(page, kPDFDisplayBoxMediaBox);
    WHITE(1, 15); WHITE(15, 1); WHITE(36, 15);
    RED(1, 55); RED(28, 55); RED(15, 41); RED(15, 68); WHITE(15, 55);
    BLACK(50, 41); WHITE(50, 68); WHITE(36, 55);
    int red = 0, white = 0;
    for (int x = 5; x < 95; x++) {
        red += is(x, 81, 255, 0, 0);
        white += is(x, 81, 255, 255, 255);
    }
    CHECK(red > 20 && white > 20);
}

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);
    alarm(60);
    @autoreleasepool {
        testAppearances();
        testFlags();
        testOverrides();
        testRotations();
        testMarkups();
        testLinks();
    }
    if (failures == 0)
        printf("pdfkit appearances passed\n");
    return failures != 0;
}
