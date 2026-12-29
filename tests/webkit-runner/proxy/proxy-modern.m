// Copyright (C) 2026 Lubos Dolezel
//
// WKWebView in a 32-bit Intel process through the WebKit runner: a local page is loaded with
// loadFileURL:allowingReadAccessToURL:, the navigation delegate hears that it finished, the view shows it, and
// evaluateJavaScript:completionHandler: returns the script's values. Then a data: URL and a string given to
// loadHTMLString:baseURL: are loaded and shown. Uses only WKWebView's public API.
//
// Needs the installed runner and a display. Prints a line per check and "PASS, 0 failures" at the end.
#import <AppKit/AppKit.h>
#import <WebKit/WKWebView.h>
#import <WebKit/WKWebViewConfiguration.h>
#import <WebKit/WKNavigationDelegate.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } \
	else printf("ok: %s\n", #c); } while (0)

static const int kWidth = 320, kHeight = 240;

@interface ModernTestDelegate : NSObject <WKNavigationDelegate>
{
@public
	int finished, failed;
}
@end

@implementation ModernTestDelegate
- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation
{
	finished++;
}
- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
	failed++;
}
- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
	failed++;
}
@end

static void spin(double seconds)
{
	NSDate *until = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while ([until timeIntervalSinceNow] > 0) {
		@autoreleasepool {
			[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		}
	}
}

static BOOL spinUntil(BOOL (^done)(void), double seconds)
{
	NSDate *until = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while (!done() && [until timeIntervalSinceNow] > 0) {
		spin(0.05);
	}
	return done();
}

// The title is a property to observe: it can change after the navigation finished (on macOS 26.7.3 it is not
// yet set in -webView:didFinishNavigation:).
static BOOL waitForTitle(WKWebView *webView, NSString *title)
{
	return spinUntil(^BOOL { return [webView.title isEqualToString:title]; }, 20);
}

// The result of a script, or nil (and *error) when it fails; waits for the completion handler.
static id evaluate(WKWebView *webView, NSString *script, NSError **error)
{
	__block id result = nil;
	__block NSError *failure = nil;
	__block BOOL called = NO;
	[webView evaluateJavaScript:script completionHandler:^(id value, NSError *e) {
		result = [value retain];
		failure = [e retain];
		called = YES;
	}];
	if (!spinUntil(^BOOL { return called; }, 20)) {
		printf("no completion for %s\n", [script UTF8String]);
	}
	if (error) {
		*error = [failure autorelease];
	} else {
		[failure release];
	}
	return [result autorelease];
}

static BOOL centreIs(NSView *view, int r, int g, int b)
{
	NSRect bounds = [view bounds];
	NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
		pixelsWide:(NSInteger)bounds.size.width pixelsHigh:(NSInteger)bounds.size.height bitsPerSample:8
		samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0
		bitsPerPixel:0] autorelease];
	memset([rep bitmapData], 0, [rep bytesPerRow] * [rep pixelsHigh]);
	[view cacheDisplayInRect:bounds toBitmapImageRep:rep];
	const unsigned char *p = [rep bitmapData] + (kHeight / 2) * [rep bytesPerRow] + (kWidth / 2) * 4;
	static unsigned char last[4];
	memcpy(last, p, 4);
	return abs(p[0] - r) <= 12 && abs(p[1] - g) <= 12 && abs(p[2] - b) <= 12 && p[3] == 255;
}

int main(void)
{
	@autoreleasepool {
		setvbuf(stdout, NULL, _IOLBF, 0);
		[NSApplication sharedApplication];

		char dir[] = "/tmp/wkr-modern.XXXXXX";
		if (mkdtemp(dir) == NULL) {
			perror("mkdtemp");
			return 1;
		}
		NSString *path = [NSString stringWithFormat:@"%s/modern.html", dir];
		NSString *html = @"<html><head><title>Modern</title><style>html,body{margin:0;height:100%;"
			"background:rgb(0,128,255)}</style></head><body><p id=p>text</p></body></html>";
		CHECK([html writeToFile:path atomically:NO encoding:NSUTF8StringEncoding error:NULL]);

		WKWebViewConfiguration *configuration = [[[WKWebViewConfiguration alloc] init] autorelease];
		WKWebView *webView = [[WKWebView alloc] initWithFrame:NSMakeRect(0, 0, kWidth, kHeight)
		                                        configuration:configuration];
		ModernTestDelegate *delegate = [[ModernTestDelegate alloc] init];
		webView.navigationDelegate = delegate;
		NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, kWidth, kHeight)
			styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:NO];
		[window setContentView:webView];
		[window makeKeyAndOrderFront:nil];

		NSURL *url = [NSURL fileURLWithPath:path];
		CHECK([webView loadFileURL:url allowingReadAccessToURL:[url URLByDeletingLastPathComponent]] != nil);
		CHECK(spinUntil(^BOOL { return delegate->finished > 0 || delegate->failed > 0; }, 60));
		CHECK(delegate->finished == 1 && delegate->failed == 0);
		CHECK(waitForTitle(webView, @"Modern"));
		printf("title: %s\n", webView.title ? [webView.title UTF8String] : "(nil)");
		CHECK(!webView.loading);

		NSError *error = nil;
		id number = evaluate(webView, @"6 * 7", &error);
		printf("6 * 7 -> %s\n", number ? [[number description] UTF8String] : "(nil)");
		CHECK([number isKindOfClass:[NSNumber class]] && [number intValue] == 42);
		id text = evaluate(webView, @"document.getElementById('p').textContent + ':' + document.title", &error);
		CHECK([text isEqualToString:@"text:Modern"]);
		id array = evaluate(webView, @"[1, 'two', true]", &error);
		CHECK([array isKindOfClass:[NSArray class]] && [array count] == 3 && [[array objectAtIndex:1] isEqual:@"two"]);
		error = nil;
		id thrown = evaluate(webView, @"throw new Error('boom')", &error);
		CHECK(thrown == nil && error != nil);

		BOOL shown = spinUntil(^BOOL { return centreIs(webView, 0, 128, 255); }, 20);
		CHECK(shown);

		// a data: URL (RFC 2397), with its MIME type and charset
		NSURL *data = [NSURL URLWithString:@"data:text/html;charset=utf-8,"
			"%3Ctitle%3Ed%C3%A1ta%3C%2Ftitle%3E%3Cbody%20style%3D%22background%3Argb(255%2C128%2C0)%22%3E"];
		CHECK([webView loadRequest:[NSURLRequest requestWithURL:data]] != nil);
		CHECK(spinUntil(^BOOL { return delegate->finished > 1 || delegate->failed > 0; }, 60));
		CHECK(delegate->finished == 2 && delegate->failed == 0);
		CHECK(waitForTitle(webView, [NSString stringWithUTF8String:"d\xc3\xa1ta"]));
		printf("title: %s\n", webView.title ? [webView.title UTF8String] : "(nil)");
		CHECK([[[webView URL] scheme] isEqualToString:@"data"]);
		CHECK(spinUntil(^BOOL { return centreIs(webView, 255, 128, 0); }, 20));

		CHECK([webView loadHTMLString:@"<title>String</title><body style='background:rgb(0,160,0)'>"
			baseURL:nil] != nil);
		CHECK(spinUntil(^BOOL { return delegate->finished > 2 || delegate->failed > 0; }, 60));
		CHECK(delegate->finished == 3 && delegate->failed == 0);
		CHECK(waitForTitle(webView, @"String"));
		printf("title: %s\n", webView.title ? [webView.title UTF8String] : "(nil)");
		CHECK(spinUntil(^BOOL { return centreIs(webView, 0, 160, 0); }, 20));

		// Mouse and key events reach the page of a WKWebView.
		CHECK([webView loadHTMLString:@"<title>Input</title><body style='margin:0'><input id=i "
			"style='position:fixed;left:0;top:0;width:100vw;height:100vh' onclick='window.clicks=(window.clicks||0)+1'>"
			baseURL:nil] != nil);
		CHECK(spinUntil(^BOOL { return delegate->finished > 3 || delegate->failed > 0; }, 60));
		CHECK(waitForTitle(webView, @"Input"));
		NSPoint middle = NSMakePoint(kWidth / 2, kHeight / 2);
		for (NSEventType type = NSLeftMouseDown; type <= NSLeftMouseUp; type++) {
			[window sendEvent:[NSEvent mouseEventWithType:type location:middle modifierFlags:0 timestamp:0
				windowNumber:[window windowNumber] context:nil eventNumber:0 clickCount:1 pressure:1]];
			spin(0.2);
		}
		CHECK(spinUntil(^BOOL { return [evaluate(webView, @"window.clicks", NULL) intValue] == 1; }, 20));
		for (NSEventType type = NSKeyDown; type <= NSKeyUp; type++) {
			[[window firstResponder] tryToPerform:type == NSKeyDown ? @selector(keyDown:) : @selector(keyUp:)
				with:[NSEvent keyEventWithType:type location:middle modifierFlags:0 timestamp:0
					windowNumber:[window windowNumber] context:nil characters:@"a" charactersIgnoringModifiers:@"a"
					isARepeat:NO keyCode:0]];
			spin(0.2);
		}
		CHECK(spinUntil(^BOOL { return [evaluate(webView, @"document.getElementById('i').value", NULL) isEqual:@"a"]; }, 20));

		[window close];
		[webView release];
		[delegate release];
		printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	}
	return failures;
}
