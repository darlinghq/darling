// CFLAGS: -framework Foundation -framework AppKit -framework WebKit
//
// Private WebKitLegacy classes that Mail links. Also passes on macOS 26.7.3.
// Prints PASS, or the failures with a non-zero exit status.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

@interface NSObject (WebKitLegacy)
+ (NSArray *)statistics;
+ (void)empty;
+ (void)setDisabled:(BOOL)disabled;
+ (BOOL)isDisabled;
+ (id)sharedPolicyDelegate;
- (void)webView:(id)view decidePolicyForMIMEType:(NSString *)type request:(NSURLRequest *)request frame:(id)frame decisionListener:(id)listener;
- (void)webView:(id)view decidePolicyForNavigationAction:(NSDictionary *)action request:(NSURLRequest *)request frame:(id)frame decisionListener:(id)listener;
- (void)webView:(id)view decidePolicyForNewWindowAction:(NSDictionary *)action request:(NSURLRequest *)request newFrameName:(NSString *)name decisionListener:(id)listener;
+ (id)standardWorld;
+ (id)world;
- (void)unregisterWorld;
+ (NSArray *)arrayWithIFURLsWithTitlesPboardType;
+ (void)writeURLs:(NSArray *)URLs andTitles:(NSArray *)titles toPasteboard:(NSPasteboard *)pasteboard;
+ (NSArray *)titlesFromPasteboard:(NSPasteboard *)pasteboard;
+ (NSArray *)URLsFromPasteboard:(NSPasteboard *)pasteboard;
- (BOOL)allowsHorizontalScrolling;
- (BOOL)allowsVerticalScrolling;
- (void)setAllowsHorizontalScrolling:(BOOL)allows;
- (void)setAlwaysHideVerticalScroller:(BOOL)hide;
@end

// Remembers the decision
@interface Listener : NSObject {
@public
	const char *decision;
}
@end
@implementation Listener
- (void)use { decision = "use"; }
- (void)ignore { decision = "ignore"; }
- (void)download { decision = "download"; }
@end

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static const char *forType(id view, NSString *type, NSString *url)
{
	Listener *listener = [[Listener new] autorelease];
	NSURLRequest *request = [NSURLRequest requestWithURL: [NSURL URLWithString: url]];
	[[NSClassFromString(@"WebDefaultPolicyDelegate") sharedPolicyDelegate] webView: view decidePolicyForMIMEType: type request: request
		frame: nil decisionListener: listener];
	return listener->decision ? listener->decision : "nothing";
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];

		Class cache = NSClassFromString(@"WebCache");
		CHECK(![cache isDisabled]);
		[cache setDisabled: YES];
		CHECK([cache isDisabled]);
		[cache setDisabled: NO];
		[cache empty];
		NSArray *statistics = [cache statistics];
		CHECK([statistics count] == 4 && [[statistics objectAtIndex: 3] isEqual: @{ @"CSS": @0, @"Images": @0, @"JavaScript": @0, @"XSL": @0 }]);

		id policy = [NSClassFromString(@"WebDefaultPolicyDelegate") sharedPolicyDelegate];
		CHECK(policy != nil && policy == [NSClassFromString(@"WebDefaultPolicyDelegate") sharedPolicyDelegate]);
		id view = [[[NSClassFromString(@"WebView") alloc] initWithFrame: NSMakeRect(0, 0, 100, 100)] autorelease];
		NSString *web = @"http://example.com/a";
		for (NSString *type in @[ @"text/html", @"text/plain", @"TEXT/HTML", @"image/png", @"image/tiff", @"application/pdf", @"application/xhtml+xml", @"application/json", @"text/unknown", @"image/svg+xml" ]) {
			const char *decision = forType(view, type, web);
			if (strcmp(decision, "use") != 0) {
				printf("FAIL %s: %s\n", [type UTF8String], decision);
				failures++;
			}
		}
		for (NSString *type in @[ @"application/zip", @"application/octet-stream", @"text/calendar", @"text/vcard", @"text/rtf", @"image/unknown", @"" ]) {
			const char *decision = forType(view, type, web);
			if (strcmp(decision, "ignore") != 0) {
				printf("FAIL %s: %s\n", [type UTF8String], decision);
				failures++;
			}
		}
		CHECK(strcmp(forType(view, @"text/html", @"file:///usr"), "ignore") == 0); // a directory
		CHECK(strcmp(forType(view, @"text/html", @"file:///etc/hosts"), "use") == 0);
		CHECK(strcmp(forType(view, @"text/html", @"file:///missing.html"), "ignore") == 0);

		Listener *listener = [[Listener new] autorelease];
		NSURLRequest *request = [NSURLRequest requestWithURL: [NSURL URLWithString: web]];
		NSDictionary *decisions = @{ web: @"use", @"applewebdata://x/y": @"use", @"blob:http://a.b/1": @"use", @"about:blank": @"use",
			@"x-none-darling:a": @"ignore", @"javascript:1": @"ignore" };
		for (NSString *url in decisions) {
			listener->decision = "nothing";
			[policy webView: view decidePolicyForNavigationAction: @{} request: [NSURLRequest requestWithURL: [NSURL URLWithString: url]]
				frame: nil decisionListener: listener];
			if (strcmp(listener->decision, [[decisions objectForKey: url] UTF8String]) != 0) {
				printf("FAIL %s: %s\n", [url UTF8String], listener->decision);
				failures++;
			}
		}
		listener->decision = NULL;
		[policy webView: view decidePolicyForNewWindowAction: @{} request: request newFrameName: @"new" decisionListener: listener];
		CHECK(listener->decision && strcmp(listener->decision, "use") == 0);

		Class world = NSClassFromString(@"WebScriptWorld");
		CHECK([world standardWorld] != nil && [world standardWorld] == [world standardWorld]);
		CHECK([[world world] isMemberOfClass: world] && [world world] != [world standardWorld]);
		[[world world] unregisterWorld];

		Class board = NSClassFromString(@"WebURLsWithTitles");
		NSArray *types = [board arrayWithIFURLsWithTitlesPboardType];
		CHECK([types isEqual: @[ @"WebURLsWithTitlesPboardType" ]]);
		NSPasteboard *pasteboard = [NSPasteboard pasteboardWithName: @"org.darlinghq.test.titles"];
		NSArray *URLs = @[ [NSURL URLWithString: @"http://a.b/c%20d"], [NSURL URLWithString: @"http://x.y"] ];
		[pasteboard declareTypes: @[ @"public.utf8-plain-text" ] owner: nil];
		[board writeURLs: URLs andTitles: @[ @"one", @"two" ] toPasteboard: pasteboard];
		CHECK([board URLsFromPasteboard: pasteboard] == nil && [board titlesFromPasteboard: pasteboard] == nil);
		[pasteboard declareTypes: types owner: nil];
		[board writeURLs: URLs andTitles: @[ @" one\n", @"two" ] toPasteboard: pasteboard];
		CHECK([[board URLsFromPasteboard: pasteboard] isEqual: URLs]);
		CHECK([[board titlesFromPasteboard: pasteboard] isEqual: (@[ @"one", @"two" ])]);
		[board writeURLs: URLs andTitles: @[ @"only" ] toPasteboard: pasteboard];
		CHECK([[board titlesFromPasteboard: pasteboard] isEqual: (@[ @"", @"" ])]);

		[board writeURLs: @[] andTitles: @[] toPasteboard: pasteboard]; // changes nothing
		CHECK([[board URLsFromPasteboard: pasteboard] isEqual: URLs]);

		id scroll = [[[NSClassFromString(@"WebDynamicScrollBarsView") alloc] initWithFrame: NSMakeRect(0, 0, 100, 100)] autorelease];
		CHECK([scroll isKindOfClass: [NSScrollView class]] && ![scroll hasVerticalScroller] && ![scroll hasHorizontalScroller]);
		CHECK([scroll allowsHorizontalScrolling] && [scroll allowsVerticalScrolling]);
		[scroll setDocumentView: [[[NSView alloc] initWithFrame: NSMakeRect(0, 0, 500, 500)] autorelease]];
		[scroll tile];
		[scroll reflectScrolledClipView: [scroll contentView]];
		CHECK([scroll hasVerticalScroller] && [scroll hasHorizontalScroller]);
		[scroll setAllowsHorizontalScrolling: NO];
		[scroll reflectScrolledClipView: [scroll contentView]];
		CHECK(![scroll allowsHorizontalScrolling] && [scroll hasVerticalScroller] && ![scroll hasHorizontalScroller]);
		[scroll setAlwaysHideVerticalScroller: YES];
		CHECK(![scroll hasVerticalScroller]);
		CHECK([NSClassFromString(@"WebTextIterator") superclass] == [NSObject class]);
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
