// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework PDFKit -lobjc
// Saving added text markups: the opened bytes stay a prefix, the marks are read back, and every other change is refused
// with the file left as it was. The files are our own, built here.
#import <AppKit/AppKit.h>
#import <PDFKit/PDFKit.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

static void expect(const char *what, BOOL ok)
{
    if (!ok) {
        printf("FAIL %s\n", what);
        failures++;
    }
}

// One page with a square annotation, and `catalog` in the catalog, where object 6 is `sixth`.
static NSData *fixture(NSString *catalog, NSString *sixth)
{
    NSArray *bodies = [NSArray arrayWithObjects:
        [NSString stringWithFormat: @"<< /Type /Catalog /Pages 2 0 R %@ >>", catalog],
        @"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Annots [4 0 R] >>",
        @"<< /Type /Annot /Subtype /Square /Rect [150 10 190 40] /C [0 0 1] >>",
        @"<< /Title (before) >>", sixth, nil];
    NSMutableData *data = [NSMutableData dataWithBytes: "%PDF-1.6\n" length: 9];
    size_t offsets[6];
    for (NSUInteger i = 0; i < [bodies count]; i++) {
        offsets[i] = [data length];
        NSString *object = [NSString stringWithFormat: @"%lu 0 obj\n%@\nendobj\n", (unsigned long) i + 1,
            [bodies objectAtIndex: i]];
        [data appendData: [object dataUsingEncoding: NSASCIIStringEncoding]];
    }
    size_t xref = [data length];
    NSMutableString *table = [NSMutableString stringWithString: @"xref\n0 7\n0000000000 65535 f \n"];
    for (int i = 0; i < 6; i++)
        [table appendFormat: @"%010zu 00000 n \n", offsets[i]];
    [table appendFormat: @"trailer\n<< /Size 7 /Root 1 0 R /Info 5 0 R >>\nstartxref\n%zu\n%%%%EOF\n", xref];
    [data appendData: [table dataUsingEncoding: NSASCIIStringEncoding]];
    return data;
}

static PDFDocument *open_(NSData *data)
{
    return [[[PDFDocument alloc] initWithData: data] autorelease];
}

// As the markup control of PDFView makes one: points relative to the bounds, a color, a date.
static PDFAnnotation *addMark(PDFDocument *document, NSString *type, CGFloat x, CGFloat y)
{
    PDFAnnotation *mark = [[[PDFAnnotation alloc] initWithBounds: NSMakeRect(x, y, 60, 12) forType: type
        withProperties: nil] autorelease];
    [mark setQuadrilateralPoints: [NSArray arrayWithObjects:
        [NSValue valueWithPoint: NSMakePoint(0, 12)], [NSValue valueWithPoint: NSMakePoint(60, 12)],
        [NSValue valueWithPoint: NSMakePoint(0, 0)], [NSValue valueWithPoint: NSMakePoint(60, 0)], nil]];
    [mark setColor: [NSColor yellowColor]];
    [mark setModificationDate: [NSDate date]];
    [[document pageAtIndex: 0] addAnnotation: mark];
    return mark;
}

static BOOL startsWith(NSData *data, NSData *prefix)
{
    return [data length] >= [prefix length] && memcmp([data bytes], [prefix bytes], [prefix length]) == 0;
}

static NSUInteger count(NSData *data, NSString *type)
{
    NSUInteger found = 0;
    for (PDFAnnotation *annotation in [[open_(data) pageAtIndex: 0] annotations])
        found += [[annotation type] isEqualToString: type];
    return found;
}

static void testMarks(NSData *base)
{
    PDFDocument *document = open_(base);
    expect("unchanged gives the opened bytes", [[document dataRepresentation] isEqualToData: base]);

    PDFAnnotation *mark = addMark(document, @"Highlight", 10, 50);
    NSData *first = [document dataRepresentation];
    expect("a mark is saved behind the opened bytes", first && startsWith(first, base) && [first length] > [base length]);
    expect("the mark is read back", count(first, @"Highlight") == 1 && count(first, @"Square") == 1);
    PDFAnnotation *read = [[[open_(first) pageAtIndex: 0] annotations] lastObject];
    expect("with its place and color", NSEqualRects([read bounds], [mark bounds])
        && [[read quadrilateralPoints] count] == 4 && [[read color] isEqual: [mark color]] && [read modificationDate]);

    addMark(document, @"Underline", 10, 20);
    addMark(document, @"StrikeOut", 80, 20);
    NSData *second = [document dataRepresentation];
    expect("the second save has every mark once", second && startsWith(second, base) && count(second, @"Highlight") == 1
        && count(second, @"Underline") == 1 && count(second, @"StrikeOut") == 1);

    PDFPage *page = [document pageAtIndex: 0];
    for (PDFAnnotation *annotation in [NSArray arrayWithArray: [page annotations]]) {
        if (![[annotation type] isEqualToString: @"Square"])
            [page removeAnnotation: annotation];
    }
    expect("marks added and removed leave the opened bytes", [[document dataRepresentation] isEqualToData: base]);
}

static void testRefusals(NSData *base)
{
    PDFDocument *document = open_(base);
    PDFAnnotation *square = [[[document pageAtIndex: 0] annotations] objectAtIndex: 0];
    NSColor *blue = [square color];
    [square setColor: [NSColor redColor]];
    expect("a recolored annotation of the file", [document dataRepresentation] == nil);
    [square setColor: blue];
    expect("the color set back is no change", [[document dataRepresentation] isEqualToData: base]);
    [square setContents: @"note"];
    expect("a note on an annotation of the file", [document dataRepresentation] == nil);

    document = open_(base);
    [[document pageAtIndex: 0] removeAnnotation: [[[document pageAtIndex: 0] annotations] objectAtIndex: 0]];
    expect("a removed annotation of the file", [document dataRepresentation] == nil);

    document = open_(base);
    [[document pageAtIndex: 0] setRotation: 90];
    expect("a turned page", [document dataRepresentation] == nil);

    document = open_(base);
    [document setDocumentAttributes: [NSDictionary dictionaryWithObject: @"after" forKey: PDFDocumentTitleAttribute]];
    expect("another title", [document dataRepresentation] == nil);

    document = open_(base);
    [document setOutlineRoot: [[[PDFOutline alloc] init] autorelease]];
    expect("another outline", [document dataRepresentation] == nil);

    document = open_(base);
    addMark(document, @"Square", 10, 50);
    expect("an added square", [document dataRepresentation] == nil);

    document = open_(base);
    [addMark(document, @"Highlight", 10, 50) setValue: @"x" forAnnotationKey: @"/NM"];
    expect("a mark with a further key", [document dataRepresentation] == nil);

    document = open_(base);
    addMark(document, @"Highlight", 10, 50);
    expect("a password", [document dataRepresentationWithOptions:
        [NSDictionary dictionaryWithObject: @"secret" forKey: PDFDocumentOwnerPasswordOption]] == nil);

    for (int level = 2; level <= 3; level++) {
        document = open_(fixture(@"/Perms << /DocMDP 6 0 R >>", [NSString stringWithFormat:
            @"<< /Type /Sig /Reference [<< /TransformMethod /DocMDP /TransformParams << /P %d >> >>] >>", level]));
        addMark(document, @"Highlight", 10, 50);
        expect("a certification signature", ([document dataRepresentation] != nil) == (level == 3));
    }

    document = [[[PDFDocument alloc] init] autorelease];
    expect("a document made empty", [document dataRepresentation] == nil);
}

static void testFiles(NSData *base)
{
    NSString *folder = [NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSString stringWithFormat: @"pdfkit_save.%d", getpid()]];
    NSString *path = [folder stringByAppendingPathComponent: @"mine.pdf"];
    NSString *copy = [folder stringByAppendingPathComponent: @"copy.pdf"];
    NSString *link = [folder stringByAppendingPathComponent: @"link.pdf"];
    NSFileManager *files = [NSFileManager defaultManager];
    expect("set up", [files createDirectoryAtPath: folder withIntermediateDirectories: NO attributes: nil error: NULL]
        && [base writeToFile: path atomically: NO] && chmod([path fileSystemRepresentation], 0640) == 0
        && symlink("mine.pdf", [link fileSystemRepresentation]) == 0);

    PDFDocument *document = [[[PDFDocument alloc] initWithURL: [NSURL fileURLWithPath: path]] autorelease];
    addMark(document, @"Highlight", 10, 50);
    expect("a new file", [document writeToFile: copy] && count([NSData dataWithContentsOfFile: copy], @"Highlight") == 1);

    struct stat info;
    expect("over the file, through a link", [document writeToURL: [NSURL fileURLWithPath: link]]
        && count([NSData dataWithContentsOfFile: path], @"Highlight") == 1);
    expect("its mode is kept", stat([path fileSystemRepresentation], &info) == 0 && (info.st_mode & 0777) == 0640);
    expect("the link is kept", lstat([link fileSystemRepresentation], &info) == 0 && S_ISLNK(info.st_mode));

    addMark(document, @"Underline", 10, 20);
    expect("saved again", [document writeToURL: [NSURL fileURLWithPath: path]]
        && count([NSData dataWithContentsOfFile: path], @"Highlight") == 1
        && count([NSData dataWithContentsOfFile: path], @"Underline") == 1);

    NSData *saved = [NSData dataWithContentsOfFile: path];
    chmod([path fileSystemRepresentation], 0440);
    addMark(document, @"StrikeOut", 80, 20);
    expect("a protected file is left alone", ![document writeToURL: [NSURL fileURLWithPath: path]]
        && [[NSData dataWithContentsOfFile: path] isEqualToData: saved]);
    chmod([path fileSystemRepresentation], 0640);

    [[[[document pageAtIndex: 0] annotations] objectAtIndex: 0] setContents: @"note"];
    expect("a refused change leaves the file", ![document writeToURL: [NSURL fileURLWithPath: path]]
        && [[NSData dataWithContentsOfFile: path] isEqualToData: saved]);
    expect("no temporary file stays", [[files contentsOfDirectoryAtPath: folder error: NULL] count] == 3);
    [files removeItemAtPath: folder error: NULL];
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSData *base = fixture(@"", @"null");
    testMarks(base);
    testRefusals(base);
    testFiles(base);
    printf("%s (%d failed)\n", failures == 0 ? "PASSED" : "FAILED", failures);
    [pool drain];
    return failures != 0;
}
