// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework CoreGraphics -framework PDFKit -lobjc
// Saving added text markups: the opened bytes stay a prefix, the marks are read back, and every other change is refused
// with the file left as it was. The files are our own, built here.
#import <AppKit/AppKit.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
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

#define SQUARE @"<< /Type /Annot /Subtype /Square /Rect [150 10 190 40] /C [0 0 1] >>"
#define LINK @"<< /Type /Annot /Subtype /Link /Rect [150 10 190 40] /A << /S /URI /URI (http://example.invalid/) >> >>"
// a highlight with nothing but what a saved mark may have
#define HIGHLIGHT @"<< /Subtype /Highlight /Rect [10 50 70 62] /QuadPoints [10 62 70 62 10 50 70 50] /C [1 1 0] >>"

// One page with one annotation, `page` in its dictionary, `catalog` in the catalog, `trailer` in the trailer, and
// `sixth` as object 6. An /Annots in `page` takes the place of the one with the annotation.
static NSData *fixtureWith(NSString *annotation, NSString *page, NSString *catalog, NSString *trailer, NSString *sixth)
{
    NSArray *bodies = [NSArray arrayWithObjects:
        [NSString stringWithFormat: @"<< /Type /Catalog /Pages 2 0 R %@ >>", catalog],
        @"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        [NSString stringWithFormat: @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources << >> %@ %@ >>",
            [page rangeOfString: @"/Annots"].length ? @"" : @"/Annots [4 0 R]", page],
        annotation,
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
    [table appendFormat: @"trailer\n<< /Size 7 /Root 1 0 R /Info 5 0 R %@ >>\nstartxref\n%zu\n%%%%EOF\n", trailer, xref];
    [data appendData: [table dataUsingEncoding: NSASCIIStringEncoding]];
    return data;
}

static NSData *fixture(NSString *catalog, NSString *sixth)
{
    return fixtureWith(SQUARE, @"", catalog, @"", sixth);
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

// What the file itself says about the opacity of the last annotation and of its appearance.
static BOOL seeThrough(NSData *data, CGFloat alpha)
{
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) data);
    CGPDFDocumentRef document = CGPDFDocumentCreateWithProvider(provider);
    CGDataProviderRelease(provider);
    CGPDFDictionaryRef page = CGPDFPageGetDictionary(CGPDFDocumentGetPage(document, 1)), annotation, states, state;
    CGPDFDictionaryRef appearances, resources;
    CGPDFArrayRef annotations;
    CGPDFStreamRef form;
    CGPDFReal of = 0, ofShape = 0;
    BOOL ok = CGPDFDictionaryGetArray(page, "Annots", &annotations)
        && CGPDFArrayGetDictionary(annotations, CGPDFArrayGetCount(annotations) - 1, &annotation)
        && CGPDFDictionaryGetNumber(annotation, "CA", &of)
        && CGPDFDictionaryGetDictionary(annotation, "AP", &appearances)
        && CGPDFDictionaryGetStream(appearances, "N", &form)
        && CGPDFDictionaryGetDictionary(CGPDFStreamGetDictionary(form), "Resources", &resources)
        && CGPDFDictionaryGetDictionary(resources, "ExtGState", &states)
        && CGPDFDictionaryGetDictionary(states, "G", &state) && CGPDFDictionaryGetNumber(state, "ca", &ofShape)
        && fabs(of - alpha) < 0.001 && fabs(ofShape - alpha) < 0.001;
    CGPDFDocumentRelease(document);
    return ok;
}

// A mark reaching outside its bounds is written with a rectangle that holds all of it.
static void testShapes(NSData *base)
{
    PDFDocument *document = open_(base);
    PDFAnnotation *mark = addMark(document, @"Highlight", 10, 50);
    [mark setQuadrilateralPoints: [NSArray arrayWithObjects:
        [NSValue valueWithPoint: NSMakePoint(-5, 30)], [NSValue valueWithPoint: NSMakePoint(100, 30)],
        [NSValue valueWithPoint: NSMakePoint(-5, 0)], [NSValue valueWithPoint: NSMakePoint(100, 0)], nil]];
    [mark setBounds: NSMakeRect(20, 40, 8, 6)];
    PDFAnnotation *read = [[[open_([document dataRepresentation]) pageAtIndex: 0] annotations] lastObject];
    expect("the rectangle holds the shape and the bounds",
        NSEqualRects([read bounds], NSMakeRect(15, 40, 105, 30)) && [[read quadrilateralPoints] count] == 4);

    document = open_(base);
    [addMark(document, @"Highlight", 10, 50) setColor: [NSColor colorWithDeviceRed: 1 green: 1 blue: 0 alpha: 0.5]];
    NSData *data = [document dataRepresentation];
    expect("a see-through color is written", data && seeThrough(data, 0.5));

    for (NSString *key in [NSArray arrayWithObjects: @"/Contents", @"/T", @"/F", nil]) {
        document = open_(base);
        id wrong = [key isEqualToString: @"/F"] ? (id) @"x" : (id) [NSNumber numberWithInt: 5];
        PDFAnnotation *odd = [[[PDFAnnotation alloc] initWithBounds: NSMakeRect(10, 50, 60, 12) forType: @"Highlight"
            withProperties: [NSDictionary dictionaryWithObject: wrong forKey: key]] autorelease];
        [[document pageAtIndex: 0] addAnnotation: odd];
        expect("a value of a wrong type", [document dataRepresentation] == nil);
    }

    // a page that the file itself turns takes a mark
    NSData *turned = fixtureWith(SQUARE, @"/Rotate 90", @"", @"", @"null");
    document = open_(turned);
    addMark(document, @"Highlight", 10, 50);
    data = [document dataRepresentation];
    expect("a page turned in the file", data && startsWith(data, turned) && count(data, @"Highlight") == 1);

    // a mark that replaced it would take the annotations with it that another reader finds there
    document = open_(fixtureWith(SQUARE, @"/Annots 9 0 R", @"", @"", @"null"));
    addMark(document, @"Highlight", 10, 50);
    expect("an /Annots that leads nowhere", [document dataRepresentation] == nil);

    // the table gives the array, object 6, the offset of the header
    NSMutableData *broken = [NSMutableData dataWithData:
        fixtureWith(SQUARE, @"/Annots 6 0 R", @"", @"", @"[4 0 R]")];
    const char *last = "00000 n \ntrailer";
    for (NSUInteger i = 10; i + strlen(last) <= [broken length]; i++) {
        if (memcmp((char *) [broken mutableBytes] + i, last, strlen(last)) == 0)
            memcpy((char *) [broken mutableBytes] + i - 11, "0000000000", 10);
    }
    document = open_(broken);
    addMark(document, @"Highlight", 10, 50);
    expect("an /Annots behind a wrong offset", document && [document dataRepresentation] == nil);

    document = open_(fixtureWith(SQUARE, @"/Annots [4 0 R] /Annots [4 0 R]", @"", @"", @"null"));
    addMark(document, @"Highlight", 10, 50);
    char path[] = "/tmp/pdfkit_save.XXXXXX", said[4096] = {0};
    int file = mkstemp(path), saved = dup(STDERR_FILENO);
    unlink(path);
    dup2(file, STDERR_FILENO);
    data = [document dataRepresentation];
    dup2(saved, STDERR_FILENO);
    close(saved);
    pread(file, said, sizeof said - 1, 0);
    close(file);
    expect("two /Annots in a page", data == nil && strstr(said, "the document was not saved") != NULL);

    document = open_(fixtureWith(SQUARE, @"/Rotate 0 /Rotate 0", @"", @"", @"null"));
    addMark(document, @"Highlight", 10, 50);
    expect("another key twice", [document dataRepresentation] != nil);
}

// An action can be changed where it is.
static void testActions(NSData *base)
{
    NSData *linked = fixtureWith(LINK, @"", @"", @"", @"null");
    PDFDocument *document = open_(linked);
    PDFAnnotation *link = [[[document pageAtIndex: 0] annotations] objectAtIndex: 0];
    PDFAction *action = [link action];
    PDFActionURL *copy = [[action copy] autorelease];
    expect("a copy of an action leaves the file's alone", copy && [[document dataRepresentation] isEqualToData: linked]);
    [(PDFActionURL *) action setURL: [NSURL URLWithString: @"http://other.invalid/"]];
    expect("a changed link of the file", [document dataRepresentation] == nil);

    document = open_(linked);
    [[[[document pageAtIndex: 0] annotations] objectAtIndex: 0] setAction: nil];
    expect("a removed link action of the file", [document dataRepresentation] == nil);

    NSData *outlined = fixture(@"/Outlines 6 0 R", @"<< /Type /Outlines /First << /Title (one) "
        "/A << /S /URI /URI (http://example.invalid/) >> >> >>");
    document = open_(outlined);
    PDFOutline *item = [[document outlineRoot] childAtIndex: 0];
    [item setIsOpen: YES];
    expect("an outline opened is no change", [[document dataRepresentation] isEqualToData: outlined]);
    [(PDFActionURL *) [item action] setURL: [NSURL URLWithString: @"http://other.invalid/"]];
    expect("a changed link of the table of contents", [document dataRepresentation] == nil);

    NSData *marked = fixtureWith(HIGHLIGHT, @"", @"", @"", @"null");
    document = open_(base);
    PDFPage *other = [open_(marked) pageAtIndex: 0];
    [[document pageAtIndex: 0] addAnnotation: [[other annotations] objectAtIndex: 0]];
    expect("a mark taken from another document", [document dataRepresentation] == nil);
}

// A password that the empty one is not: nothing can be read, and nothing set on the document is saved.
static void testLocked(void)
{
    NSString *filler = @"<0000000000000000000000000000000000000000000000000000000000000000>";
    NSData *locked = fixtureWith(SQUARE, @"", @"", @"/Encrypt 6 0 R", [NSString stringWithFormat:
        @"<< /Filter /Standard /V 1 /R 2 /P -4 /O %@ /U %@ >>", filler, filler]);
    PDFDocument *document = open_(locked);
    expect("a locked document, unchanged", [document isLocked] && [[document dataRepresentation] isEqualToData: locked]);
    [document setDocumentAttributes: [NSDictionary dictionaryWithObject: @"after" forKey: PDFDocumentTitleAttribute]];
    expect("a title set on a locked document", [document dataRepresentation] == nil);
    document = open_(locked);
    [document setOutlineRoot: [[[PDFOutline alloc] init] autorelease]];
    expect("an outline set on a locked document", [document dataRepresentation] == nil);
    document = open_(locked);
    [[document pageAtIndex: 0] setRotation: 90];
    expect("a turned page of a locked document", [document dataRepresentation] == nil);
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

    struct stat info, was;
    expect("the file is there", stat([path fileSystemRepresentation], &was) == 0);
    expect("over the file, through a link", [document writeToURL: [NSURL fileURLWithPath: link]]
        && count([NSData dataWithContentsOfFile: path], @"Highlight") == 1);
    expect("its mode is kept", stat([path fileSystemRepresentation], &info) == 0 && (info.st_mode & 0777) == 0640);
    expect("the file is replaced, not rewritten",
        stat([path fileSystemRepresentation], &info) == 0 && info.st_ino != was.st_ino);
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

// A file of `pages` pages; `more` goes into the /Kids of the node above them and may refer to object 5.
static NSData *largeFile(int pages, int entries, NSString *more)
{
    NSMutableString *kids = [NSMutableString string], *annotations = [NSMutableString stringWithString: @"["];
    for (int i = 0; i < pages; i++)
        [kids appendFormat: @"%d 0 R ", 6 + i];
    for (int i = 0; i < entries; i++)
        [annotations appendString: @"4 0 R "];
    [annotations appendString: @"]"];
    NSMutableArray *bodies = [NSMutableArray arrayWithObjects: @"<< /Type /Catalog /Pages 2 0 R >>",
        [NSString stringWithFormat: @"<< /Type /Pages /Kids [%@ %@] /Count %d >>", kids, more, pages], annotations,
        SQUARE, @"<< /Type /Pages /Parent 2 0 R /Kids [] /Count 0 >>", nil];
    for (int i = 0; i < pages; i++)
        [bodies addObject: @"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] /Resources << >> /Annots 3 0 R >>"];
    NSMutableData *data = [NSMutableData dataWithBytes: "%PDF-1.6\n" length: 9];
    NSMutableString *table = [NSMutableString stringWithFormat: @"xref\n0 %lu\n0000000000 65535 f \n",
        (unsigned long) [bodies count] + 1];
    for (NSUInteger i = 0; i < [bodies count]; i++) {
        [table appendFormat: @"%010lu 00000 n \n", (unsigned long) [data length]];
        [data appendData: [[NSString stringWithFormat: @"%lu 0 obj\n%@\nendobj\n", (unsigned long) i + 1,
            [bodies objectAtIndex: i]] dataUsingEncoding: NSASCIIStringEncoding]];
    }
    size_t xref = [data length];
    [data appendData: [[NSString stringWithFormat: @"%@trailer\n<< /Size %lu /Root 1 0 R >>\nstartxref\n%zu\n%%%%EOF\n",
        table, (unsigned long) [bodies count] + 1, xref] dataUsingEncoding: NSASCIIStringEncoding]];
    return data;
}

// Malformed input is bounded, and a page with very many annotations is still saved.
static void testBounds(void)
{
    PDFDocument *document = open_(largeFile(1, 10000, @""));
    addMark(document, @"Highlight", 10, 50);
    NSData *saved = [document dataRepresentation];
    expect("a large page is saved with the mark", saved != nil
        && [[[open_(saved) pageAtIndex: 0] annotations] count] == 2);

    // what is added stands behind the annotations of the file: a page of which only the first ones are read would
    // lose it
    document = open_(largeFile(1, 99999, @""));
    addMark(document, @"Highlight", 10, 50);
    saved = [document dataRepresentation];
    PDFAnnotation *last = [[[open_(saved) pageAtIndex: 0] annotations] lastObject];
    expect("the last mark that a page can take is read back", saved != nil && [[last type] isEqualToString: @"Highlight"]);
    addMark(document, @"Underline", 10, 20);
    expect("one more is refused", [document dataRepresentation] == nil);
    NSData *full = largeFile(1, 100001, @"");
    document = open_(full);
    expect("such a page is saved without a mark", [[document dataRepresentation] isEqualToData: full]);
    addMark(document, @"Highlight", 10, 50);
    expect("and not with one", [document dataRepresentation] == nil);

    // three pages with more entries than are read of a whole document
    document = open_(largeFile(3, 90000, @""));
    for (int i = 0; i < 3; i++)
        [[document pageAtIndex: i] annotations];
    addMark(document, @"Highlight", 10, 50);
    expect("a document that is not read in full takes no mark", [document dataRepresentation] == nil);

    // malformed input is bounded
    document = open_(largeFile(101, 10000, @""));
    for (int i = 0; i < 101; i++) {
        PDFAnnotation *mark = addMark(document, @"Highlight", 10, 50);
        [[document pageAtIndex: 0] removeAnnotation: mark];
        [[document pageAtIndex: i] addAnnotation: mark];
    }
    expect("a save beyond the limit is refused", [document dataRepresentation] == nil);

    document = open_(largeFile(1, 1, @"5 0 R 5 0 R"));
    addMark(document, @"Highlight", 10, 50);
    expect("a page tree that is not sound is refused", [document dataRepresentation] == nil);
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSData *base = fixture(@"", @"null");
    testMarks(base);
    testRefusals(base);
    testShapes(base);
    testActions(base);
    testLocked();
    testBounds();
    testFiles(base);
    printf("%s (%d failed)\n", failures == 0 ? "PASSED" : "FAILED", failures);
    [pool drain];
    return failures != 0;
}
