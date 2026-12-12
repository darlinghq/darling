// CFLAGS: -framework Foundation -framework AppKit -framework WebKit
// Copyright (C) 2026 Lubos Dolezel
//
// A program of either slice links WebKit, creates a web view, loads an HTML string and runs its
// run loop briefly without crashing. macOS 10.14 ships WebKit.framework for i386 as well as
// x86_64, and 32-bit applications use the WebView API of WebKitLegacy through it; the 64-bit
// slice is checked with WKWebView, which is not available to 32-bit programs. With Darling's
// real WebKit, the i386 slice of WebKit.framework is the stub, which renders nothing, so only
// loading and the run loop are checked there.
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <stdio.h>

static void runRunLoop(NSTimeInterval seconds)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while ([end timeIntervalSinceNow] > 0)
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode
		                         beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
}

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSString *html = @"<html><body><p>hello</p></body></html>";
#ifdef __i386__
		WebView *webView = [[WebView alloc] initWithFrame:NSMakeRect(0, 0, 320, 200)
		                                         frameName:nil
		                                         groupName:nil];
		if (!webView) {
			printf("FAIL: WebView is not created\n");
			failures++;
		}
		[[webView mainFrame] loadHTMLString:html baseURL:nil];
		runRunLoop(0.5);
		[webView close];
#else
		WKWebView *webView = [[WKWebView alloc] initWithFrame:NSMakeRect(0, 0, 320, 200)];
		if (!webView) {
			printf("FAIL: WKWebView is not created\n");
			failures++;
		}
		[webView loadHTMLString:html baseURL:nil];
		runRunLoop(0.5);
#endif
	}
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
