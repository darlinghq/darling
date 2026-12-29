// CFLAGS: -fno-objc-arc -framework Foundation -framework AppKit -framework PDFKit
// -[PDFPage thumbnailOfSize:forBox:]: the size fits the asked one with the page's aspect ratio, the page is
// upright on white, turned by its rotation and cut to the box, and a size without an area gives an empty image.
// The documentation does not say how the size is used; the sizes expected here are this implementation's reading.
// The private -[PDFPage imageOfSize:forBox:withOptions:] gives the same image, whatever the options.
// Prints OK, or the failures with a non-zero exit status.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <math.h>
#include <stdio.h>

@interface PDFPage (Private)
- (NSImage *)imageOfSize:(NSSize)size forBox:(PDFDisplayBox)box withOptions:(NSDictionary *)options;
@end

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static NSData *buildPDF(NSArray *objects)
{
	NSMutableData *data = [NSMutableData dataWithData:[@"%PDF-1.4\n" dataUsingEncoding:NSASCIIStringEncoding]];
	NSMutableString *table = [NSMutableString stringWithFormat:@"xref\n0 %lu\n0000000000 65535 f \n", (unsigned long)[objects count] + 1];
	for (NSUInteger i = 0; i < [objects count]; i++) {
		[table appendFormat:@"%010lu 00000 n \n", (unsigned long)[data length]];
		[data appendData:[[NSString stringWithFormat:@"%lu 0 obj\n%@\nendobj\n", (unsigned long)i + 1,
			[objects objectAtIndex:i]] dataUsingEncoding:NSASCIIStringEncoding]];
	}
	[table appendFormat:@"trailer\n<< /Size %lu /Root 1 0 R >>\nstartxref\n%lu\n%%%%EOF\n",
		(unsigned long)[objects count] + 1, (unsigned long)[data length]];
	[data appendData:[table dataUsingEncoding:NSASCIIStringEncoding]];
	return data;
}

static NSString *stream(NSString *content)
{
	return [NSString stringWithFormat:@"<< /Length %lu >>\nstream\n%@\nendstream", (unsigned long)[content length] + 1, content];
}

static BOOL hasSize(NSImage *image, CGFloat width, CGFloat height)
{
	NSSize size = [image size];
	if (image != nil && size.width == width && size.height == height)
		return YES;
	printf("size is %g x %g, expected %g x %g\n", size.width, size.height, width, height);
	return NO;
}

// One pixel per point. x and y count from the top left.
static BOOL isColor(NSImage *image, NSInteger x, NSInteger y, BOOL red)
{
	NSBitmapImageRep *rep = [[image representations] count] ? [[image representations] objectAtIndex:0] : nil;
	if (![rep isKindOfClass:[NSBitmapImageRep class]] || [rep pixelsWide] != [image size].width ||
	    [rep pixelsHigh] != [image size].height)
		return NO;
	NSColor *color = [rep colorAtX:x y:y];
	CGFloat other = red ? 0 : 1;
	return [color alphaComponent] > 0.9 && [color redComponent] > 0.9 &&
	       fabs([color greenComponent] - other) < 0.1 && fabs([color blueComponent] - other) < 0.1;
}

int main(void)
{
	@autoreleasepool {
		if (![PDFPage instancesRespondToSelector:@selector(thumbnailOfSize:forBox:)]) {
			printf("FAIL: PDFPage lacks thumbnailOfSize:forBox:\n");
			return 1;
		}
		// A portrait page, a landscape one, a turned one and a cropped one.
		NSData *data = buildPDF([NSArray arrayWithObjects:
			@"<< /Type /Catalog /Pages 2 0 R >>",
			@"<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R 6 0 R] /Count 4 >>",
			@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 200] /Contents 7 0 R >>",
			@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 100] >>",
			@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 200] /Rotate 90 /Contents 8 0 R >>",
			@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 200] /CropBox [50 50 150 100] /Contents 9 0 R >>",
			stream(@"1 0 0 rg 10 10 40 40 re f"),
			stream(@"1 0 0 rg 0 0 20 40 re f"),
			stream(@"1 0 0 rg 50 50 20 20 re f"),
			nil]);
		PDFDocument *document = [[[PDFDocument alloc] initWithData:data] autorelease];
		CHECK([document pageCount] == 4);
		if ([document pageCount] != 4)
			return 1;
		PDFPage *portrait = [document pageAtIndex:0], *landscape = [document pageAtIndex:1];
		PDFPage *turned = [document pageAtIndex:2], *cropped = [document pageAtIndex:3];
		PDFDisplayBox media = kPDFDisplayBoxMediaBox, crop = kPDFDisplayBoxCropBox;

		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(50, 50) forBox:media], 25, 50));
		CHECK(hasSize([landscape thumbnailOfSize:NSMakeSize(50, 50) forBox:media], 50, 25));
		CHECK(hasSize([landscape thumbnailOfSize:NSMakeSize(400, 400) forBox:media], 400, 200));

		// The square is at the lower left, neither mirrored nor upside down.
		NSImage *image = [portrait thumbnailOfSize:NSMakeSize(100, 200) forBox:media];
		CHECK(hasSize(image, 100, 200));
		CHECK(isColor(image, 30, 170, YES));
		CHECK(isColor(image, 30, 30, NO));
		CHECK(isColor(image, 70, 170, NO));

		// Turned clockwise, the lower left of the page is at the top left.
		image = [turned thumbnailOfSize:NSMakeSize(200, 200) forBox:media];
		CHECK(hasSize(image, 200, 100));
		CHECK(isColor(image, 20, 10, YES));
		CHECK(isColor(image, 20, 90, NO));
		CHECK(isColor(image, 180, 10, NO));

		image = [cropped thumbnailOfSize:NSMakeSize(100, 100) forBox:crop];
		CHECK(hasSize(image, 100, 50));
		CHECK(isColor(image, 10, 40, YES));
		CHECK(isColor(image, 10, 10, NO));
		CHECK(isColor(image, 90, 40, NO));
		CHECK(hasSize([cropped thumbnailOfSize:NSMakeSize(100, 100) forBox:media], 100, 100));

		// instancesRespondToSelector: tells the method from PDFKit's stub, which answers every other selector.
		CHECK([PDFPage instancesRespondToSelector:@selector(imageOfSize:forBox:withOptions:)]);
		image = [cropped imageOfSize:NSMakeSize(100, 100) forBox:crop withOptions:nil];
		CHECK(hasSize(image, 100, 50));
		CHECK(isColor(image, 10, 40, YES));
		CHECK(isColor(image, 90, 40, NO));
		image = [cropped imageOfSize:NSMakeSize(100, 100) forBox:media withOptions:[NSDictionary dictionaryWithObject:@"value" forKey:@"key"]];
		CHECK(hasSize(image, 100, 100));

		[portrait setRotation:90];
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(50, 50) forBox:media], 50, 25));

		// Half a turn puts the square at the top right, three quarters at the bottom right.
		[portrait setRotation:180];
		image = [portrait thumbnailOfSize:NSMakeSize(200, 200) forBox:media];
		CHECK(hasSize(image, 100, 200));
		CHECK(isColor(image, 70, 30, YES));
		CHECK(isColor(image, 30, 170, NO));
		[portrait setRotation:270];
		image = [portrait thumbnailOfSize:NSMakeSize(200, 200) forBox:media];
		CHECK(hasSize(image, 200, 100));
		CHECK(isColor(image, 170, 70, YES));
		CHECK(isColor(image, 30, 30, NO));
		[portrait setRotation:0];

		NSSize empty[] = { { 0, 0 }, { 0, 50 }, { -50, 50 }, { 50, -INFINITY }, { NAN, 50 }, { 50, NAN } };
		for (size_t i = 0; i < sizeof(empty) / sizeof(empty[0]); i++)
			CHECK(hasSize([portrait thumbnailOfSize:empty[i] forBox:media], 0, 0));
		// Sides are truncated, and there is no image below one pixel (macOS 26.7.3).
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(33, 33) forBox:media], 16, 33));
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(99, 99) forBox:media], 49, 99));
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(2, 2) forBox:media], 1, 2));
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(1.5, 1.5) forBox:media], 0, 0));
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(0.25, 0.25) forBox:media], 0, 0));
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(INFINITY, 50) forBox:media], 25, 50));
		// No side is longer than 4096.
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(1e9, 1e9) forBox:media], 2048, 4096));
		CHECK(hasSize([portrait thumbnailOfSize:NSMakeSize(INFINITY, INFINITY) forBox:media], 2048, 4096));

		// A page without content is blank, with the bounds boundsForBox: gives.
		PDFPage *blank = [[[PDFPage alloc] init] autorelease];
		image = [blank thumbnailOfSize:NSMakeSize(612, 612) forBox:media];
		CHECK(hasSize(image, 472, 612));
		CHECK(isColor(image, 236, 306, NO));
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
