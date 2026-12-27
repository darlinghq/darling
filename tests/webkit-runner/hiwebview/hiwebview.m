// Copyright (C) 2026 Lubos Dolezel
//
// WebKit's Carbon API in a 32-bit process (i386 or ppc): WebInitForCarbon, HIWebViewCreate, HIWebViewGetWebView and
// WebConvertNSImageToCGImageRef, as their headers describe them. No WebKit runner is needed: the HIView, its WebView,
// size, drawing into the HIView's context and disposal are checked, not page contents.
//
// Run with a display (Cocoa is loaded); prints a line for each check and "PASS, 0 failures" at the end.
#import <AppKit/AppKit.h>
#import <WebKit/WebView.h>
#import <WebKit/WebFrame.h>
#import <WebKit/HIWebView.h>
#import <WebKit/CarbonUtils.h>
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } \
	else printf("ok: %s\n", #c); } while (0)

// The BGRA bytes of pixel (x, y) of a 32-bit little-endian-ordered premultiplied bitmap, top row first
static const unsigned char* pixelAt(const unsigned char* data, size_t stride, int x, int y)
{
	return data + y * stride + x * 4;
}

int main(void)
{
	HIViewRef view = NULL, other = NULL;
	WebView* webView;
	Rect none = { 0, 0, 0, 0 };
	HIRect frame;
	NSAutoreleasePool* pool;
	unsigned char bits[40 * 30 * 4];
	CGColorSpaceRef rgb;
	CGContextRef ctx;
	EventRef draw;
	ControlPartCode part = kControlEntireControl;
	NSImage* image;
	CGImageRef converted;

	setvbuf(stdout, NULL, _IOLBF, 0);
	WebInitForCarbon();
	WebInitForCarbon();  // once only; a second call does nothing
	pool = [[NSAutoreleasePool alloc] init];

	CHECK(HIWebViewCreate(NULL) == paramErr);
	CHECK(HIWebViewCreate(&view) == noErr && view != NULL);
	if (view == NULL)
		return 1;
	webView = HIWebViewGetWebView(view);
	CHECK(webView != nil && [webView isKindOfClass:[WebView class]]);
	CHECK([webView window] == nil);
	CHECK([webView mainFrame] != nil && [[webView mainFrame] webView] == webView);
	CHECK([webView preferences] != nil);
	CHECK(HIWebViewGetWebView(NULL) == nil);
	CHECK(CreateUserPaneControl(NULL, &none, 0, &other) == noErr);
	CHECK(HIWebViewGetWebView(other) == nil);

	// the WebView takes the HIView's size
	frame = CGRectMake(10, 20, 40, 30);
	CHECK(HIViewSetFrame(view, &frame) == noErr);
	printf("web view frame: %g x %g\n", (double) [webView frame].size.width, (double) [webView frame].size.height);
	CHECK(NSEqualSizes([webView frame].size, NSMakeSize(40, 30)));

	// drawing: the HIView draws its WebView into the context of kEventControlDraw (a white page without a runner)
	memset(bits, 0x55, sizeof(bits));
	rgb = CGColorSpaceCreateDeviceRGB();
	ctx = CGBitmapContextCreate(bits, 40, 30, 8, 40 * 4, rgb, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGColorSpaceRelease(rgb);
	CHECK(ctx != NULL);
	CHECK(CreateEvent(NULL, kEventClassControl, kEventControlDraw, GetCurrentEventTime(), kEventAttributeNone, &draw) == noErr);
	SetEventParameter(draw, kEventParamDirectObject, typeControlRef, sizeof(view), &view);
	SetEventParameter(draw, kEventParamCGContextRef, typeCGContextRef, sizeof(ctx), &ctx);
	SetEventParameter(draw, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
	CHECK(SendEventToEventTarget(draw, GetControlEventTarget(view)) == noErr);
	ReleaseEvent(draw);
	CGContextRelease(ctx);
	{
		const unsigned char* p = pixelAt(bits, 40 * 4, 5, 5);
		const unsigned char* q = pixelAt(bits, 40 * 4, 39, 29);
		printf("drawn pixels: %02x%02x%02x%02x %02x%02x%02x%02x\n", p[0], p[1], p[2], p[3], q[0], q[1], q[2], q[3]);
		CHECK(p[0] == 0xff && p[1] == 0xff && p[2] == 0xff && p[3] == 0xff);
		CHECK(q[0] == 0xff && q[1] == 0xff && q[2] == 0xff && q[3] == 0xff);
	}
	// with drawsBackground off, nothing is drawn without a page
	[webView setDrawsBackground:NO];
	memset(bits, 0x55, sizeof(bits));
	rgb = CGColorSpaceCreateDeviceRGB();
	ctx = CGBitmapContextCreate(bits, 40, 30, 8, 40 * 4, rgb, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGColorSpaceRelease(rgb);
	CreateEvent(NULL, kEventClassControl, kEventControlDraw, GetCurrentEventTime(), kEventAttributeNone, &draw);
	SetEventParameter(draw, kEventParamCGContextRef, typeCGContextRef, sizeof(ctx), &ctx);
	CHECK(SendEventToEventTarget(draw, GetControlEventTarget(view)) == noErr);
	ReleaseEvent(draw);
	CGContextRelease(ctx);
	CHECK(pixelAt(bits, 40 * 4, 5, 5)[0] == 0x55);

	// redisplay requests of the WebView go to the HIView (which is in no window: nothing to see)
	[webView setNeedsDisplay:YES];
	[webView setNeedsDisplayInRect:NSMakeRect(1, 2, 3, 4)];

	// WebConvertNSImageToCGImageRef
	CHECK(WebConvertNSImageToCGImageRef(nil) == NULL);
	image = [[NSImage alloc] initWithSize:NSMakeSize(8, 6)];
	[image lockFocus];
	[[NSColor colorWithCalibratedRed:1 green:0 blue:0 alpha:1] set];
	NSRectFill(NSMakeRect(0, 0, 8, 6));
	[image unlockFocus];
	converted = WebConvertNSImageToCGImageRef(image);
	CHECK(converted != NULL && CGImageGetWidth(converted) == 8 && CGImageGetHeight(converted) == 6);
	if (converted != NULL)
	{
		unsigned char px[4] = { 0, 0, 0, 0 };
		rgb = CGColorSpaceCreateDeviceRGB();
		ctx = CGBitmapContextCreate(px, 1, 1, 8, 4, rgb, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
		CGColorSpaceRelease(rgb);
		CGContextDrawImage(ctx, CGRectMake(-3, -2, 8, 6), converted);
		CGContextRelease(ctx);
		printf("converted pixel: %02x%02x%02x%02x\n", px[0], px[1], px[2], px[3]);
		CHECK(px[2] > 0xf0 && px[1] < 0x10 && px[0] < 0x10 && px[3] == 0xff);
		CGImageRelease(converted);
	}
	[image release];
	image = [[NSImage alloc] initWithSize:NSMakeSize(0, 0)];
	CHECK(WebConvertNSImageToCGImageRef(image) == NULL);
	[image release];

	// disposing of the HIView releases its WebView
	[webView retain];
	DisposeControl(view);
	CHECK([webView retainCount] == 1);
	[webView release];
	DisposeControl(other);

	[pool release];
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures;
}
