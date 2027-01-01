// Copyright (C) 2026 Lubos Dolezel
//
// Printing and PDF data of the WebKit 1 API of a 32-bit process through the WebKit runner. The same source builds
// natively on macOS, against the system's WebKit:
//
//   clang -w -o proxy-printing proxy-printing.m -framework WebKit -framework AppKit
//
//   proxy-printing <check>...    checks: views data print script (or all)
//
// Nothing goes to a printer: the operations save PDF files, without panels. Prints a line per check and "PASS, 0
// failures" at the end; the exit status is the number of failures.
//
// Written for manual reference counting and GCC (the ppc slice): no blocks, no literals, no properties.
#import <AppKit/AppKit.h>
#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <WebKit/WebDocument.h>
#import <WebKit/WebFrameView.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Declared by Apple's WebView.h; Darling's header leaves it out.
@interface WebView (ProxyTestAPI)
- (NSString *)stringByEvaluatingJavaScriptFromString:(NSString *)script;
@end

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } \
	else printf("ok: %s\n", #c); } while (0)

static char gDir[256];

// A document of 300 x 2000: a red block of 100 points, then blue, with a green block at 1000 to 1100.
static NSString* const kPage = @"<html><head><style>html,body{margin:0}div{width:300px;-webkit-print-color-adjust:exact}"
	"</style></head><body><div style='height:100px;background:rgb(255,0,0)'></div>"
	"<div style='height:900px;background:rgb(0,0,255)'></div><div style='height:100px;background:rgb(0,255,0)'></div>"
	"<div style='height:900px;background:rgb(0,0,255)'></div></body></html>";

@interface PrintingDelegate : NSObject
{
@public
	int finished, failed;
	int headers, footers, prints;
	NSRect headerRect, footerRect;
	WebFrameView* printed;
	BOOL hasHeader;
}
@end

@implementation PrintingDelegate
- (void)webView:(WebView*)sender didFinishLoadForFrame:(WebFrame*)frame
{
	if (frame == [sender mainFrame])
		finished++;
}
- (void)webView:(WebView*)sender didFailProvisionalLoadWithError:(NSError*)error forFrame:(WebFrame*)frame
{
	failed++;
}
- (void)webView:(WebView*)sender printFrameView:(WebFrameView*)frameView
{
	prints++;
	printed = frameView;
}
- (float)webViewHeaderHeight:(WebView*)sender
{
	return hasHeader ? 20 : 0;
}
- (float)webViewFooterHeight:(WebView*)sender
{
	return hasHeader ? 30 : 0;
}
- (void)webView:(WebView*)sender drawHeaderInRect:(NSRect)rect
{
	headers++;
	headerRect = rect;
	[[NSColor colorWithDeviceRed:1 green:0 blue:1 alpha:1] set];
	NSRectFill(rect);
}
- (void)webView:(WebView*)sender drawFooterInRect:(NSRect)rect
{
	footers++;
	footerRect = rect;
}
@end

// --- helpers ------------------------------------------------------------------------------------

static void turn(void)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
	[pool release];
}

#define WAIT(condition, seconds) do { \
	NSDate* waitUntil = [NSDate dateWithTimeIntervalSinceNow:(seconds)]; \
	while (!(condition) && [waitUntil timeIntervalSinceNow] > 0) \
		turn(); \
	} while (0)

static WebView* loadedView(PrintingDelegate* d)
{
	WebView* webView = [[WebView alloc] initWithFrame:NSMakeRect(0, 0, 320, 240) frameName:nil groupName:nil];
	[webView setFrameLoadDelegate:(id) d];
	[webView setUIDelegate:(id) d];
	[[webView mainFrame] loadHTMLString:kPage baseURL:nil];
	WAIT(d->finished != 0 || d->failed != 0, 20);
	CHECK(d->finished == 1);
	return webView;
}

static size_t pageCount(NSData* data)
{
	CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) data);
	CGPDFDocumentRef document = provider != NULL ? CGPDFDocumentCreateWithProvider(provider) : NULL;
	size_t count = document != NULL ? CGPDFDocumentGetNumberOfPages(document) : 0;
	CGPDFDocumentRelease(document);
	CGDataProviderRelease(provider);
	return count;
}

static CGRect pageBox(NSData* data, size_t number)
{
	CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) data);
	CGPDFDocumentRef document = provider != NULL ? CGPDFDocumentCreateWithProvider(provider) : NULL;
	CGPDFPageRef page = document != NULL ? CGPDFDocumentGetPage(document, number) : NULL;
	CGRect box = page != NULL ? CGPDFPageGetBoxRect(page, kCGPDFMediaBox) : CGRectZero;
	CGPDFDocumentRelease(document);
	CGDataProviderRelease(provider);
	return box;
}

// The colour at the point of a page, from its top left corner, as 0xRRGGBB; white where nothing is drawn.
static unsigned colourAt(NSData* data, size_t number, int x, int y)
{
	CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) data);
	CGPDFDocumentRef document = provider != NULL ? CGPDFDocumentCreateWithProvider(provider) : NULL;
	CGPDFPageRef page = document != NULL ? CGPDFDocumentGetPage(document, number) : NULL;
	unsigned colour = 0xBAD;
	if (page != NULL) {
		CGRect box = CGPDFPageGetBoxRect(page, kCGPDFMediaBox);
		int width = (int) box.size.width, height = (int) box.size.height, i, value = 0;
		unsigned char* pixels = calloc(width * height, 4);
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, width * 4, space,
			kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
		CGContextSetRGBFillColor(context, 1, 1, 1, 1);
		CGContextFillRect(context, CGRectMake(0, 0, width, height));
		CGContextTranslateCTM(context, -box.origin.x, -box.origin.y);
		CGContextDrawPDFPage(context, page);
		CGContextFlush(context);
		for (i = 0; i < 3 && y < height && x < width; i++) {
			int level = pixels[(y * width + x) * 4 + i];
			value = value << 8 | (level > 200 ? 255 : level < 55 ? 0 : level);
		}
		colour = value;
		CGContextRelease(context);
		CGColorSpaceRelease(space);
		free(pixels);
	}
	CGPDFDocumentRelease(document);
	CGDataProviderRelease(provider);
	return colour;
}

static int isPDF(NSData* data)
{
	return [data length] > 5 && memcmp([data bytes], "%PDF-", 5) == 0;
}

// --- checks -------------------------------------------------------------------------------------

static void checkViews(void)
{
	PrintingDelegate* d = [[PrintingDelegate alloc] init];
	WebView* webView = loadedView(d);
	WebFrameView* frameView = [[webView mainFrame] frameView];
	NSView* documentView = (NSView*) [frameView documentView];

	printf("== views\n");
	CHECK(frameView != nil && [frameView webFrame] == [webView mainFrame]);
	CHECK([[webView mainFrame] frameView] == frameView);
	CHECK(documentView != nil && [frameView documentView] == (id) documentView);
	CHECK([documentView isKindOfClass:[NSView class]] && [documentView isFlipped]);
	CHECK([documentView conformsToProtocol:@protocol(WebDocumentView)]);
	printf("document: %g x %g\n", [documentView bounds].size.width, [documentView bounds].size.height);
	CHECK([documentView bounds].size.height == 2000);
	CHECK([frameView canPrintHeadersAndFooters]);
	CHECK(![frameView documentViewShouldHandlePrint]);
	[webView close];
	[webView release];
}

static void checkData(void)
{
	PrintingDelegate* d = [[PrintingDelegate alloc] init];
	WebView* webView = loadedView(d);
	NSView* documentView = (NSView*) [[[webView mainFrame] frameView] documentView];
	NSData* data;

	printf("== data\n");
	// what the view shows
	data = [webView dataWithPDFInsideRect:[webView bounds]];
	CHECK(isPDF(data) && pageCount(data) == 1);
	CHECK(pageBox(data, 1).size.width == 320 && pageBox(data, 1).size.height == 240);
	CHECK(colourAt(data, 1, 50, 50) == 0xFF0000);
	CHECK(colourAt(data, 1, 50, 150) == 0x0000FF);
	// any part of the document
	data = [documentView dataWithPDFInsideRect:NSMakeRect(10, 950, 100, 200)];
	CHECK(isPDF(data) && pageCount(data) == 1);
	CHECK(pageBox(data, 1).size.width == 100 && pageBox(data, 1).size.height == 200);
	CHECK(colourAt(data, 1, 50, 25) == 0x0000FF);
	CHECK(colourAt(data, 1, 50, 100) == 0x00FF00);
	CHECK(colourAt(data, 1, 50, 175) == 0x0000FF);
	[webView close];
	[webView release];
}

static NSData* printed(WebView* webView, const char* name)
{
	NSString* path = [NSString stringWithFormat:@"%s/%s.pdf", gDir, name];
	NSPrintInfo* info = [[[NSPrintInfo alloc] initWithDictionary:[NSDictionary dictionaryWithObjectsAndKeys:
		NSPrintSaveJob, NSPrintJobDisposition, path, NSPrintSavePath, nil]] autorelease];
	NSPrintOperation* operation;
	[info setPaperSize:NSMakeSize(400, 500)];
	[info setLeftMargin:50];
	[info setRightMargin:50];
	[info setTopMargin:40];
	[info setBottomMargin:60];
	[info setHorizontallyCentered:NO];
	[info setVerticallyCentered:NO];
	operation = [[[webView mainFrame] frameView] printOperationWithPrintInfo:info];
	CHECK(operation != nil);
	[operation setShowsPrintPanel:NO];
	[operation setShowsProgressPanel:NO];
	CHECK([operation runOperation]);
	return [NSData dataWithContentsOfFile:path];
}

static void checkPrint(void)
{
	PrintingDelegate* d = [[PrintingDelegate alloc] init];
	WebView* webView = loadedView(d);
	NSData* data;
	size_t pages, plain;

	printf("== print\n");
	data = printed(webView, "plain");
	plain = pageCount(data);
	printf("pages: %d\n", (int) plain);
	CHECK(isPDF(data));
	CHECK(plain == 4 || plain == 5);          // 2000 points on pages of 400, which WebKit may shrink to fit
	CHECK(pageBox(data, 1).size.width == 400 && pageBox(data, 1).size.height == 500);
	CHECK(colourAt(data, 1, 20, 60) == 0xFFFFFF);          // the margins
	CHECK(colourAt(data, 1, 100, 20) == 0xFFFFFF);
	CHECK(colourAt(data, 1, 100, 60) == 0xFF0000);
	CHECK(colourAt(data, 1, 100, 300) == 0x0000FF);
	CHECK(colourAt(data, 1, 100, 470) == 0xFFFFFF);
	CHECK(colourAt(data, 2, 100, 60) == 0x0000FF);
	CHECK(d->headers == (int) plain && d->headerRect.size.height == 0);
	d->headers = d->footers = 0;

	// the delegate's header and footer make the pages shorter
	d->hasHeader = YES;
	data = printed(webView, "headers");
	pages = pageCount(data);
	printf("pages: %d, header %g,%g %gx%g, footer %g,%g %gx%g\n", (int) pages, d->headerRect.origin.x, d->headerRect.origin.y,
		d->headerRect.size.width, d->headerRect.size.height, d->footerRect.origin.x, d->footerRect.origin.y,
		d->footerRect.size.width, d->footerRect.size.height);
	CHECK(pages >= plain);
	CHECK(d->headers == (int) pages && d->footers == (int) pages);
	CHECK(NSEqualRects(d->headerRect, NSMakeRect(50, 440, 300, 20)));
	CHECK(NSEqualRects(d->footerRect, NSMakeRect(50, 60, 300, 30)));
	CHECK(colourAt(data, 1, 100, 50) == 0xFF00FF);         // the header
	CHECK(colourAt(data, 1, 100, 80) == 0xFF0000);
	CHECK(colourAt(data, 1, 100, 425) == 0xFFFFFF);        // the footer
	[webView close];
	[webView release];
}

// A page prints itself through the UI delegate.
static void checkScript(void)
{
	PrintingDelegate* d = [[PrintingDelegate alloc] init];
	WebView* webView = loadedView(d);

	printf("== script\n");
	[webView stringByEvaluatingJavaScriptFromString:@"window.print()"];
	WAIT(d->prints != 0, 10);
	CHECK(d->prints == 1);
	CHECK(d->printed == [[webView mainFrame] frameView]);
	[webView close];
	[webView release];
}

int main(int argc, char** argv)
{
	static const struct {
		const char* name;
		void (*run)(void);
	} checks[] = { { "views", checkViews }, { "data", checkData }, { "print", checkPrint }, { "script", checkScript } };
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	int i, j, all = argc < 2;

	setvbuf(stdout, NULL, _IOLBF, 0);
	[NSApplication sharedApplication];
	strcpy(gDir, "/tmp/wkr-printing.XXXXXX");
	if (mkdtemp(gDir) == NULL) {
		perror("mkdtemp");
		return 1;
	}
	for (i = 1; i < argc; i++)
		if (strcmp(argv[i], "all") == 0)
			all = 1;
	for (i = 0; i < (int) (sizeof(checks) / sizeof(checks[0])); i++) {
		int want = all;
		for (j = 1; j < argc; j++)
			if (strcmp(argv[j], checks[i].name) == 0)
				want = 1;
		if (want)
			checks[i].run();
	}
	[[NSFileManager defaultManager] removeFileAtPath:[NSString stringWithUTF8String:gDir] handler:nil];
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	[pool release];
	return failures;
}
