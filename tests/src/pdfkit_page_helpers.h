// Shared by the pdfkit tests of annotations: a page of a file made here, drawn into a bitmap and checked pixel by pixel.
#import <AppKit/AppKit.h>
#import "pdfkit_text_helpers.h"

// Pages are 100 by 100; a bitmap holds one with a row of pixels for each unit, the last row at y = 0.
static unsigned char pixels[100 * 100 * 4];

// Objects 1 to 4 are the catalog, the page tree, the page and its content; the others start at 5.
static inline PDFPage *annotatedPage(NSString *entries, NSString *content, NSArray *others)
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

static inline NSString *form(NSString *entries, NSString *content)
{
    return stream([@"/Type /XObject /Subtype /Form " stringByAppendingString:entries], content);
}

// A form that fills all of itself with a color.
static inline NSString *filled(NSString *color)
{
    return form(@"/BBox [0 0 1 1]", [color stringByAppendingString:@" rg 0 0 1 1 re f"]);
}

// A square with the appearance of object number.
static inline NSString *square(NSString *rect, int number, NSString *entries)
{
    return [NSString stringWithFormat:@"<< /Subtype /Square /Rect [%@] /AP << /N %d 0 R >> %@ >>",
        rect, number, entries];
}

static inline CGContextRef bitmap(void)
{
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, 100, 100, 8, 400, space,
        (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(space);
    CGContextSetRGBFillColor(context, 1, 1, 1, 1);
    CGContextFillRect(context, CGRectMake(0, 0, 100, 100));
    return context;
}

static inline void draw(PDFPage *page, PDFDisplayBox box)
{
    CGContextRef context = bitmap();
    [page drawWithBox:box toContext:context];
    CGContextRelease(context);
}

static inline BOOL is(int x, int y, int red, int green, int blue)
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
