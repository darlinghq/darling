/*
 * The bundle of catalyst_legacy_webkit.m, built for macOS.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <Foundation/Foundation.h>
#import <WebKit/WebKit.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			printf("FAIL: line %d: %s\n", __LINE__, #condition); \
			failures++; \
		} \
	} while (0)

@interface LegacyWebKitCheck : NSObject
@end

@implementation LegacyWebKitCheck

+ (int)failures
{
	WebPreferences *standard = [WebPreferences standardPreferences];
	CHECK(standard != nil);
	CHECK(standard == [WebPreferences standardPreferences]);

	WebPreferences *preferences = [[WebPreferences alloc] initWithIdentifier:@"catalyst_legacy_webkit"];
	CHECK([[preferences identifier] isEqualToString:@"catalyst_legacy_webkit"]);
	[preferences setDefaultFontSize:21];
	CHECK([preferences defaultFontSize] == 21);
	[preferences setJavaScriptEnabled:NO];
	CHECK(![preferences isJavaScriptEnabled]);
	[preferences setJavaScriptEnabled:YES];
	CHECK([preferences isJavaScriptEnabled]);
	[preferences setStandardFontFamily:@"Helvetica"];
	CHECK([[preferences standardFontFamily] isEqualToString:@"Helvetica"]);

	WebView *view = [[WebView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100) frameName:@"frame" groupName:@"group"];
	CHECK(view != nil);
	CHECK([[view groupName] isEqualToString:@"group"]);
	CHECK([view preferences] == standard);
	[view setPreferences:preferences];
	CHECK([view preferences] == preferences);
	CHECK([[view preferencesIdentifier] isEqualToString:@"catalyst_legacy_webkit"]);
	[view setFrameLoadDelegate:self];
	CHECK([view frameLoadDelegate] == (id)self);
	[view setCustomUserAgent:@"agent"];
	CHECK([[view customUserAgent] isEqualToString:@"agent"]);
	CHECK(![view isLoading]);
	CHECK(![view canGoBack]);
	CHECK([view mainFrame] != nil);
	CHECK([[view mainFrame] webView] == view);
	CHECK([[[view mainFrame] name] isEqualToString:@"frame"]);
	CHECK([[[view mainFrame] childFrames] count] == 0);
	CHECK([[view mainFrame] findFrameNamed:@"_self"] == [view mainFrame]);

	NSURL *URL = [NSURL URLWithString:@"http://example.com/a"];
	WebHistoryItem *item = [[WebHistoryItem alloc] initWithURLString:[URL absoluteString] title:@"title"
		lastVisitedTimeInterval:5];
	CHECK([[item URLString] isEqualToString:[URL absoluteString]]);
	CHECK([[item title] isEqualToString:@"title"]);

	NSData *data = [@"<p>a</p>" dataUsingEncoding:NSUTF8StringEncoding];
	WebResource *resource = [[WebResource alloc] initWithData:data URL:URL MIMEType:@"text/html"
		textEncodingName:@"UTF-8" frameName:nil];
	WebArchive *archive = [[WebArchive alloc] initWithMainResource:resource subresources:nil subframeArchives:nil];
	WebArchive *copy = [[WebArchive alloc] initWithData:[archive data]];
	CHECK([[[copy mainResource] data] isEqualToData:data]);
	CHECK([[[copy mainResource] MIMEType] isEqualToString:@"text/html"]);

	for (NSString *name in @[@"WebFrameView", @"WebDataSource", @"WebHistory", @"WebBackForwardList", @"WebDownload",
			@"WebCache", @"DOMObject", @"DOMNode", @"DOMDocument", @"DOMHTMLElement", @"DOMRange"]) {
		CHECK(NSClassFromString(name) != Nil);
	}

	// In a Catalyst process the classes are not those of the macOS framework, and WebView is no view.
	const char *forced = getenv("DYLD_FORCE_PLATFORM");
	if (forced != NULL && strcmp(forced, "6") == 0) {
		CHECK(strstr(class_getImageName([WebView class]), "/System/iOSSupport/") != NULL);
		CHECK(NSClassFromString(@"WebPolicyDecisionListener") != Nil);
		CHECK(![view isKindOfClass:NSClassFromString(@"UIView")]);
		CHECK(![view isKindOfClass:NSClassFromString(@"NSView")]);
	}

	[archive release];
	[copy release];
	[resource release];
	[item release];
	[view release];
	[preferences release];
	return failures;
}

@end
