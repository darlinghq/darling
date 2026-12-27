// Shared by the pdfkit tests of text, selections and searching: checks and PDF files built from their objects.
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <stdio.h>

static int failures;
#define CHECK(condition) \
    do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

// A file of the objects, numbered from 1; the first is the catalog.
static inline NSData *fileWithObjects(NSArray *objects)
{
    NSMutableData *data = [NSMutableData dataWithData:[@"%PDF-1.4\n" dataUsingEncoding:NSASCIIStringEncoding]];
    NSMutableString *table = [NSMutableString stringWithFormat:@"xref\n0 %lu\n0000000000 65535 f \n",
        (unsigned long)[objects count] + 1];
    for (NSUInteger i = 0; i < [objects count]; i++) {
        [table appendFormat:@"%010lu 00000 n \n", (unsigned long)[data length]];
        [data appendData:[[NSString stringWithFormat:@"%lu 0 obj\n%@\nendobj\n", (unsigned long)i + 1,
            [objects objectAtIndex:i]] dataUsingEncoding:NSASCIIStringEncoding]];
    }
    NSUInteger xref = [data length];
    [data appendData:[[NSString stringWithFormat:@"%@trailer\n<< /Size %lu /Root 1 0 R >>\nstartxref\n%lu\n%%%%EOF\n",
        table, (unsigned long)[objects count] + 1, (unsigned long)xref] dataUsingEncoding:NSASCIIStringEncoding]];
    return data;
}

// Objects 1 to 4 are the catalog, the page tree, the page and its content; extra starts at 5.
static inline PDFPage *pageWith(NSString *content, NSString *resources, BOOL inherited, NSArray *extra)
{
    NSString *entry = [NSString stringWithFormat:@"/Resources << %@ >>", resources];
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:
        @"<< /Type /Catalog /Pages 2 0 R >>",
        [NSString stringWithFormat:@"<< /Type /Pages /Kids [3 0 R] /Count 1 %@ >>", inherited ? entry : @""],
        [NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] /Contents 4 0 R %@ >>",
            inherited ? @"" : entry],
        [NSString stringWithFormat:@"<< /Length %lu >>\nstream\n%@\nendstream",
            (unsigned long)[content length], content], nil];
    [objects addObjectsFromArray:extra];
    PDFDocument *document = [[[PDFDocument alloc] initWithData:fileWithObjects(objects)] autorelease];
    // the page holds its document weakly: the pool of the caller keeps it
    return [document pageAtIndex:0];
}

static inline NSString *stream(NSString *entries, NSString *data)
{
    return [NSString stringWithFormat:@"<< %@ /Length %lu >>\nstream\n%@\nendstream", entries,
        (unsigned long)[data length], data];
}

static inline NSString *repeated(NSString *part, NSUInteger times)
{
    return [@"" stringByPaddingToLength:times * [part length] withString:part startingAtIndex:0];
}

// A font with widths of 500 (space 250), ascent 800 and descent -200: at size 10 a glyph is 5 by 10.
static inline NSString *font(NSString *entries)
{
    NSMutableString *widths = [NSMutableString string];
    for (int code = 0; code < 256; code++)
        [widths appendString:code == 32 ? @"250 " : @"500 "];
    return [NSString stringWithFormat:@"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /FirstChar 0 "
        @"/LastChar 255 /Widths [%@] /FontDescriptor << /Ascent 800 /Descent -200 >> %@ >>", widths, entries];
}

static inline PDFPage *textPage(NSString *content)
{
    return pageWith(content, @"/Font << /F1 5 0 R >>", NO,
        [NSArray arrayWithObject:font(@"/Encoding /WinAnsiEncoding")]);
}


// A document with a page for each content stream; entries go into every page.
static inline PDFDocument *documentOf(Class class, NSArray *contents, NSString *entries)
{
    NSMutableString *kids = [NSMutableString string];
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:@"<< /Type /Catalog /Pages 2 0 R >>", @"",
        font(@"/Encoding /WinAnsiEncoding"), nil];
    for (NSString *content in contents) {
        NSUInteger number = [objects count] + 1;
        [kids appendFormat:@"%lu 0 R ", (unsigned long)number];
        [objects addObject:[NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] "
            @"/Resources << /Font << /F1 3 0 R >> >> /Contents %lu 0 R %@ >>", (unsigned long)number + 1, entries]];
        [objects addObject:stream(@"", content)];
    }
    [objects replaceObjectAtIndex:1 withObject:[NSString stringWithFormat:@"<< /Type /Pages /Kids [%@] /Count %lu >>",
        kids, (unsigned long)[contents count]]];
    return [[[class alloc] initWithData:fileWithObjects(objects)] autorelease];
}
