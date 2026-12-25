// CFLAGS: -fobjc-arc -framework AppKit -framework WebKit
// Copyright (C) 2026 Lubos Dolezel
//
// WKWebView with Darling's real WebKit (x86_64): a web view in a window loads an HTML string,
// the navigation delegate is told the navigation finished, script runs in the page, and a
// snapshot of the view shows what the page drew. A data: URL (RFC 2397) loads too.
//
// The page is rendered by WebKit's web content process, which WebKit starts as an XPC service
// embedded in WebKit.framework (XPCServices/com.apple.WebKit.WebContent.xpc); the test fails if
// that service can't be reached or started.
//
// Needs a display (Xvfb with a window manager, or a Wayland compositor). Prints PASS or FAIL
// lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

@interface Delegate : NSObject <WKNavigationDelegate>
@property BOOL finished;
@property BOOL failed;
@property BOOL terminated;
@end

@implementation Delegate
- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation
{
	self.finished = YES;
}
- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
	printf("navigation failed: %s\n", error.description.UTF8String);
	self.failed = YES;
}
- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
	printf("provisional navigation failed: %s\n", error.description.UTF8String);
	self.failed = YES;
}
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView
{
	printf("web content process terminated\n");
	self.terminated = YES;
}
@end

static BOOL runUntil(NSTimeInterval seconds, BOOL (^done)(void))
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while (!done() && [end timeIntervalSinceNow] > 0) {
		@autoreleasepool {
			NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny
			                                    untilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]
			                                       inMode:NSDefaultRunLoopMode
			                                      dequeue:YES];
			if (event)
				[NSApp sendEvent:event];
		}
	}
	return done();
}

// The colour of the snapshot at (x, y) from the top left, in device RGB, 0-255.
static BOOL pixelAt(NSImage *image, double fx, double fy, int rgb[3])
{
	CGImageRef cg = [image CGImageForProposedRect:NULL context:nil hints:nil];
	if (!cg)
		return NO;
	size_t w = CGImageGetWidth(cg), h = CGImageGetHeight(cg);
	if (!w || !h)
		return NO;
	unsigned char px[4] = { 0 };
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef ctx = CGBitmapContextCreate(px, 1, 1, 8, 4, space,
	                                         kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
	CGColorSpaceRelease(space);
	if (!ctx)
		return NO;
	size_t x = (size_t)(fx * w), y = (size_t)(fy * h);
	// Draw the image so that pixel (x, y) from the top lands on the 1x1 context.
	CGContextDrawImage(ctx, CGRectMake(-(CGFloat)x, (CGFloat)y + 1 - (CGFloat)h, w, h), cg);
	CGContextRelease(ctx);
	rgb[0] = px[0];
	rgb[1] = px[1];
	rgb[2] = px[2];
	return YES;
}

static BOOL near(int rgb[3], int r, int g, int b)
{
	return abs(rgb[0] - r) <= 24 && abs(rgb[1] - g) <= 24 && abs(rgb[2] - b) <= 24;
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

		NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 320, 240)
		                                               styleMask:NSWindowStyleMaskTitled
		                                                 backing:NSBackingStoreBuffered
		                                                   defer:NO];
		WKWebView *webView = [[WKWebView alloc] initWithFrame:NSMakeRect(0, 0, 320, 240)];
		Delegate *delegate = [Delegate new];
		webView.navigationDelegate = delegate;
		window.contentView = webView;
		[window makeKeyAndOrderFront:nil];

		// Left half red, right half blue.
		NSString *html = @"<html><head><title>wk-test</title><style>"
		                  "html,body{margin:0;height:100%}"
		                  "#l{position:fixed;left:0;top:0;width:50%;height:100%;background:#ff0000}"
		                  "#r{position:fixed;right:0;top:0;width:50%;height:100%;background:#0000ff}"
		                  "</style></head><body><div id=l></div><div id=r></div></body></html>";
		[webView loadHTMLString:html baseURL:nil];

		BOOL done = runUntil(60, ^{ return (BOOL)(delegate.finished || delegate.failed || delegate.terminated); });
		expect(done && delegate.finished && !delegate.failed && !delegate.terminated,
		      "loadHTMLString: finishes the navigation");
		// the title can be set after the navigation finished, as on macOS
		expect(runUntil(10, ^{ return [webView.title isEqualToString:@"wk-test"]; }), "the title comes from the page");

		__block id jsResult = nil;
		__block NSError *jsError = nil;
		__block BOOL jsDone = NO;
		[webView evaluateJavaScript:@"6 * 7" completionHandler:^(id result, NSError *error) {
			jsResult = result;
			jsError = error;
			jsDone = YES;
		}];
		runUntil(30, ^{ return jsDone; });
		expect(jsDone && !jsError && [jsResult isKindOfClass:[NSNumber class]] && [jsResult intValue] == 42,
		      "evaluateJavaScript: returns the script's value");

		// Let the page paint, then take a snapshot.
		runUntil(1, ^{ return NO; });
		__block NSImage *snapshot = nil;
		__block NSError *snapError = nil;
		__block BOOL snapDone = NO;
		[webView takeSnapshotWithConfiguration:nil completionHandler:^(NSImage *image, NSError *error) {
			snapshot = image;
			snapError = error;
			snapDone = YES;
		}];
		runUntil(30, ^{ return snapDone; });
		expect(snapDone && snapshot && !snapError, "takeSnapshotWithConfiguration: gives an image");

		int left[3] = { -1, -1, -1 }, right[3] = { -1, -1, -1 };
		BOOL gotLeft = snapshot && pixelAt(snapshot, 0.25, 0.5, left);
		BOOL gotRight = snapshot && pixelAt(snapshot, 0.75, 0.5, right);
		printf("snapshot %gx%g, left %d,%d,%d, right %d,%d,%d\n", snapshot.size.width, snapshot.size.height,
		       left[0], left[1], left[2], right[0], right[1], right[2]);
		expect(gotLeft && near(left, 255, 0, 0), "the snapshot's left half is red");
		expect(gotRight && near(right, 0, 0, 255), "the snapshot's right half is blue");

		delegate.finished = NO;
		NSURL *data = [NSURL URLWithString:@"data:text/html;charset=utf-8;base64,"
		                                    "PHRpdGxlPmRhdGEtdXJsPC90aXRsZT5vaw=="];
		[webView loadRequest:[NSURLRequest requestWithURL:data]];
		done = runUntil(60, ^{ return (BOOL)(delegate.finished || delegate.failed || delegate.terminated); });
		expect(done && delegate.finished && !delegate.failed && !delegate.terminated,
		       "a data: URL: finishes the navigation");
		expect(runUntil(10, ^{ return [webView.title isEqualToString:@"data-url"]; }),
		       "a data: URL: the title comes from the page");

		[window orderOut:nil];
	}
	if (failures) {
		printf("FAILED %d\n", failures);
		return 1;
	}
	printf("ALL PASSED\n");
	return 0;
}
