// Copyright (C) 2026 Lubos Dolezel

#import <UIKit/UIApplication.h>
#import <UIKit/UIApplicationDelegate.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIScrollView.h>
#import <UIKit/UIViewController.h>
#import <UIKit/UIWindow.h>
#import <WebKit/WKNavigationAction.h>
#import <WebKit/WKNavigationDelegate.h>
#import <WebKit/WKWebpagePreferences.h>
#import <WebKit/WKScriptMessage.h>
#import <WebKit/WKScriptMessageHandler.h>
#import <WebKit/WKWebView.h>
#include "WKRProtocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static BOOL showsPage(UIImage *snapshot)
{
	CGImageRef image = snapshot.CGImage;
	if (!image || CGImageGetWidth(image) == 0 || CGImageGetHeight(image) == 0)
		return NO;
	unsigned char pixel[4] = { 0 };
	CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixel, 1, 1, 8, 4, colors, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
	CGColorSpaceRelease(colors);
	if (!context)
		return NO;
	CGContextDrawImage(context, CGRectMake(-12, -12, CGImageGetWidth(image), CGImageGetHeight(image)), image);
	CGContextRelease(context);
	return pixel[0] > 170 && pixel[1] < 85 && pixel[2] < 85;
}

@interface RunnerTestDelegate : UIResponder <UIApplicationDelegate, WKNavigationDelegate, WKScriptMessageHandler>
@property (nonatomic, strong) UIWindow *window;
@property (nonatomic, strong) WKWebView *webView;
@property (nonatomic, strong) NSDate *deadline;
@property (nonatomic) BOOL finished;
@property (nonatomic) BOOL receivedMessage;
@property (nonatomic) BOOL snapshotPending;
@property (nonatomic) BOOL sawSnapshot;
@property (nonatomic) BOOL askedPolicy;
@end

@implementation RunnerTestDelegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	self.deadline = [NSDate dateWithTimeIntervalSinceNow:30];
	WKWebViewConfiguration *configuration = [WKWebViewConfiguration new];
	[configuration.userContentController addScriptMessageHandler:self name:@"native"];
	self.webView = [[WKWebView alloc] initWithFrame:CGRectMake(0, 0, 260, 145) configuration:configuration];
	self.webView.navigationDelegate = self;

	UIViewController *controller = [UIViewController new];
	[controller.view addSubview:self.webView];
	self.window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 260, 145)];
	self.window.rootViewController = controller;
	[self.window makeKeyAndVisible];
	[self.webView loadHTMLString:@"<!doctype html><title>Catalyst runner</title>"
		"<body style='background:#e11;height:1600px;margin:0'>"
		"<script>window.webkit.messageHandlers.native.postMessage('ready')</script></body>"
		baseURL:nil];

	[NSTimer scheduledTimerWithTimeInterval:0.1 target:self selector:@selector(checkPage:) userInfo:nil repeats:YES];
	return YES;
}

- (void)webView:(WKWebView *)webView decidePolicyForNavigationAction:(WKNavigationAction *)action
	preferences:(WKWebpagePreferences *)preferences
	decisionHandler:(void (^)(WKNavigationActionPolicy, WKWebpagePreferences *))handler
{
	self.askedPolicy = preferences != nil;
	handler(WKNavigationActionPolicyAllow, preferences);
}

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation
{
	self.finished = YES;
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
	fprintf(stderr, "FAIL: %s\n", error.localizedDescription.UTF8String);
	exit(1);
}

- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
	[self webView:webView didFailProvisionalNavigation:navigation withError:error];
}

- (void)userContentController:(WKUserContentController *)controller didReceiveScriptMessage:(WKScriptMessage *)message
{
	self.receivedMessage = message.webView == self.webView && [message.body isEqual:@"ready"] && NSThread.isMainThread;
}

- (void)checkPage:(NSTimer *)timer
{
	BOOL titleMatches = [self.webView.title isEqualToString:@"Catalyst runner"];
	BOOL contentSizeMatches = self.webView.scrollView.contentSize.height >= 1600;
	if (self.finished && titleMatches && self.receivedMessage && contentSizeMatches && self.sawSnapshot && self.askedPolicy) {
		puts("PASS: Catalyst runner delivered a title, script message, scroll geometry and rendered snapshot");
		exit(0);
	}
	if (self.deadline.timeIntervalSinceNow <= 0) {
		fprintf(stderr, "FAIL: finished=%d title=%d script=%d scroll=%d snapshot=%d policy=%d\n",
			self.finished, titleMatches, self.receivedMessage, contentSizeMatches, self.sawSnapshot, self.askedPolicy);
		exit(1);
	}
	if (self.finished && !self.snapshotPending && !self.sawSnapshot) {
		self.snapshotPending = YES;
		[self.webView takeSnapshotWithConfiguration:nil completionHandler:^(UIImage *snapshot, NSError *error) {
			self.snapshotPending = NO;
			self.sawSnapshot = NSThread.isMainThread && !error && showsPage(snapshot);
		}];
	}
}

@end

int main(int argc, char **argv)
{
	if (access(WKR_RUNNER_PATH, X_OK) != 0) {
		puts("SKIP: WebKit runner is absent");
		return 77;
	}
	return UIApplicationMain(argc, argv, nil, @"RunnerTestDelegate");
}
