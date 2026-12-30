// Copyright (C) 2026 Lubos Dolezel

#ifdef DARLING_WEBKIT_UIKIT
#import <UIKit/UIColor.h>
#else
#import <AppKit/AppKit.h>
#endif
#import <WebKit/WebKit.h>
#import <WebKit/WKContentRuleList.h>
#import <WebKit/WKContentRuleListStore.h>
#import <WebKit/WKError.h>
#import <WebKit/WKFindConfiguration.h>
#import <WebKit/WKHTTPCookieStore.h>
#import <WebKit/WKWebExtensionMatchPattern.h>
#import <WebKit/WKWebViewConfiguration.h>
#import <WebKit/WKWebView.h>
#import <WebKit/WKWebsiteDataRecord.h>
#include <stdio.h>

static int failures;

static void check(BOOL condition, const char *description)
{
	printf("%s: %s\n", condition ? "PASS" : "FAIL", description);
	if (!condition)
		failures++;
}

static void waitFor(BOOL (^finished)(void))
{
	NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
	while (!finished() && deadline.timeIntervalSinceNow > 0) {
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
	}
	check(finished(), "the operation completed");
}

API_AVAILABLE(macos(15.4), ios(18.4))
static void testValueObjects(void)
{
	WKFindConfiguration *find = [WKFindConfiguration new];
	check(!find.backwards && !find.caseSensitive && find.wraps, "find configuration starts with documented defaults");
	find.caseSensitive = YES;
	find.wraps = NO;
	WKFindConfiguration *findCopy = [find copy];
	check(findCopy != find && findCopy.caseSensitive && !findCopy.wraps, "a find configuration copies its options");

	WKWebViewConfiguration *configuration = [WKWebViewConfiguration new];
	check(configuration.allowsAirPlayForMediaPlayback && !configuration.suppressesIncrementalRendering,
	      "configuration starts with documented defaults");
	check(configuration.upgradeKnownHostsToHTTPS && configuration.writingToolsBehavior == 0
	      && configuration.preferences.javaScriptEnabled && !configuration.preferences.elementFullscreenEnabled,
	      "settings start as macOS has them");
#ifdef DARLING_WEBKIT_UIKIT
	check([configuration.applicationNameForUserAgent isEqualToString:@"Mobile/15E148"]
	      && configuration.mediaTypesRequiringUserActionForPlayback == WKAudiovisualMediaTypeAudio
	      && configuration.allowsInlineMediaPlayback && configuration.selectionGranularity == WKSelectionGranularityDynamic
	      && !configuration.preferences.javaScriptCanOpenWindowsAutomatically
	      && configuration.preferences.inactiveSchedulingPolicy == WKInactiveSchedulingPolicyNone,
	      "settings start as a Mac Catalyst program has them");
#else
	check(!configuration.applicationNameForUserAgent && configuration.preferences.javaScriptCanOpenWindowsAutomatically
	      && configuration.mediaTypesRequiringUserActionForPlayback == WKAudiovisualMediaTypeNone
	      && configuration.preferences.inactiveSchedulingPolicy == WKInactiveSchedulingPolicySuspend,
	      "settings start as a macOS program has them");
#endif
	WKWebView *view = [[WKWebView alloc] initWithFrame:CGRectMake(0, 0, 120, 80) configuration:configuration];
	CGColorRef under = view.underPageBackgroundColor.CGColor;
	const CGFloat *parts = CGColorGetComponents(under);
	check(CGColorGetNumberOfComponents(under) == 4 && parts[0] == 1 && parts[1] == 1 && parts[2] == 1 && parts[3] == 1
	      && !view.themeColor, "a view without a page is white and has no theme color");
	check([view.customUserAgent isEqualToString:@""] && [view.title isEqualToString:@""] && !view.URL
	      && view.pageZoom == 1 && view.allowsLinkPreview, "a view without a page starts as macOS has it");
	configuration.preferences.minimumFontSize = 21;
	configuration.applicationNameForUserAgent = @"Test";
	configuration.suppressesIncrementalRendering = YES;
	WKWebViewConfiguration *copy = [configuration copy];
	check(copy != configuration && copy.preferences == configuration.preferences,
	      "a configuration copy shares its preferences");
	check(copy.suppressesIncrementalRendering && [copy.applicationNameForUserAgent isEqualToString:@"Test"],
	      "a configuration copy keeps scalar and string settings");
	NSError *error = nil;
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:configuration requiringSecureCoding:YES error:&error];
	WKWebViewConfiguration *decoded = data ?
		[NSKeyedUnarchiver unarchivedObjectOfClass:WKWebViewConfiguration.class fromData:data error:&error] : nil;
	check(decoded && !error && decoded.preferences.minimumFontSize == 21
	      && [decoded.applicationNameForUserAgent isEqualToString:@"Test"], "secure coding preserves configuration properties");

	WKWebExtensionMatchPattern *pattern = [WKWebExtensionMatchPattern matchPatternWithString:@"*://*.example.test/path/*"];
	check([pattern matchesURL:[NSURL URLWithString:@"https://example.test/path/leaf"]]
	      && [pattern matchesURL:[NSURL URLWithString:@"http://sub.example.test/path/leaf"]],
	      "wildcards match HTTP and HTTPS and a domain with its subdomains");
	check(![pattern matchesURL:[NSURL URLWithString:@"https://notexample.test/path/leaf"]]
	      && ![pattern matchesURL:[NSURL URLWithString:@"https://example.test/other"]],
	      "suffix boundaries and paths restrict matching");
	check([pattern matchesURL:[NSURL URLWithString:@"https://example.test/other"]
			  options:WKWebExtensionMatchPatternOptionsIgnorePaths], "the ignore-paths option only compares scheme and host");
	check([pattern matchesPattern:[WKWebExtensionMatchPattern matchPatternWithString:@"https://example.test/path/leaf"]],
	      "a wildcard pattern matches a narrower pattern");
	error = nil;
	WKWebExtensionMatchPattern *invalid = [[WKWebExtensionMatchPattern alloc]
		initWithString:@"https://bad*host.test/*" error:&error];
	check(!invalid && [error.domain isEqualToString:WKWebExtensionMatchPatternErrorDomain]
	      && error.code == WKWebExtensionMatchPatternErrorInvalidHost, "an invalid host produces the documented error");
	WKWebExtensionMatchPattern *all = [WKWebExtensionMatchPattern allURLsMatchPattern];
	NSURL *ftp = [NSURL URLWithString:@"ftp://example.test/"];
	check([[WKWebExtensionMatchPattern matchPatternWithString:@"ftp://*/*"] matchesURL:ftp] && ![all matchesURL:ftp],
	      "an explicit FTP pattern is parsable while all URLs cover supported schemes");
	data = [NSKeyedArchiver archivedDataWithRootObject:pattern requiringSecureCoding:YES error:NULL];
	WKWebExtensionMatchPattern *decodedPattern = data ?
		[NSKeyedUnarchiver unarchivedObjectOfClass:WKWebExtensionMatchPattern.class fromData:data error:NULL] : nil;
	check([decodedPattern isEqual:pattern] && decodedPattern.hash == pattern.hash && [[pattern copy] isEqual:pattern],
	      "pattern copy and secure coding preserve identity by value");
}

@interface CookieObserver : NSObject <WKHTTPCookieStoreObserver> {
	NSUInteger _changes;
}
@property (nonatomic) NSUInteger changes;
@end

@implementation CookieObserver
@synthesize changes = _changes;
- (void)cookiesDidChangeInCookieStore:(WKHTTPCookieStore *)cookieStore
{
	check(NSThread.isMainThread, "cookie observers are called on the main thread");
	self.changes++;
}
@end

static void testCookies(void)
{
	WKWebsiteDataStore *dataStore = [WKWebsiteDataStore nonPersistentDataStore];
	WKHTTPCookieStore *store = dataStore.httpCookieStore;
	CookieObserver *observer = [CookieObserver new];
	[store addObserver:observer];
	NSHTTPCookie *cookie = [NSHTTPCookie cookieWithProperties:@{
		NSHTTPCookieName: @"k", NSHTTPCookieValue: @"v",
		NSHTTPCookieDomain: @"example.test", NSHTTPCookiePath: @"/"
	}];
	__block BOOL done = NO;
	[store setCookie:cookie completionHandler:^{
		check(NSThread.isMainThread, "cookie set completes on the main thread");
		done = YES;
	}];
	check(!done, "setting a cookie completes asynchronously");
	waitFor(^BOOL { return done; });
	// macOS may tell the observer after the completion handler, and does not promise one call a change.
	waitFor(^BOOL { return observer.changes > 0; });
	done = NO;
	[store getAllCookies:^(NSArray<NSHTTPCookie *> *cookies) {
		check(cookies.count == 1 && [cookies.firstObject.name isEqualToString:@"k"], "the cookie can be read back");
		done = YES;
	}];
	waitFor(^BOOL { return done; });
	done = NO;
	[dataStore fetchDataRecordsOfTypes:[NSSet setWithObject:WKWebsiteDataTypeCookies]
		completionHandler:^(NSArray<WKWebsiteDataRecord *> *records) {
			check(records.count == 1 && [records.firstObject.displayName isEqualToString:@"example.test"],
			      "cookie storage contributes one website data record");
			done = YES;
		}];
	waitFor(^BOOL { return done; });
	[store removeObserver:observer];
	NSUInteger changes = observer.changes;
	done = NO;
	[store deleteCookie:cookie completionHandler:^{
		[store getAllCookies:^(NSArray<NSHTTPCookie *> *cookies) {
			check(cookies.count == 0, "deleting a cookie removes it");
			done = YES;
		}];
	}];
	waitFor(^BOOL { return done; });
	check(observer.changes == changes, "a removed observer receives no more notifications");
}

static void testRuleLists(void)
{
	NSURL *directory = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString]
				    isDirectory:YES];
	WKContentRuleListStore *store = [WKContentRuleListStore storeWithURL:directory];
	__block BOOL done = NO;
	[store compileContentRuleListForIdentifier:@"rules" encodedContentRuleList:@"[{}]"
		completionHandler:^(WKContentRuleList *list, NSError *error) {
			check(NSThread.isMainThread && !list && [error.domain isEqualToString:WKErrorDomain]
			      && error.code == WKErrorContentRuleListStoreCompileFailed, "malformed rules fail on the main thread");
			done = YES;
		}];
	waitFor(^BOOL { return done; });
	done = NO;
	NSString *source = @"[{\"trigger\":{\"url-filter\":\"example\\\\.test\"},\"action\":{\"type\":\"block\"}}]";
	[store compileContentRuleListForIdentifier:@"rules" encodedContentRuleList:source
		completionHandler:^(WKContentRuleList *list, NSError *error) {
			check(!error && [list.identifier isEqualToString:@"rules"], "valid rules are stored under their identifier");
			[store getAvailableContentRuleListIdentifiers:^(NSArray<NSString *> *names) {
				check([names isEqualToArray:@[@"rules"]], "the stored identifier is listed");
				done = YES;
			}];
		}];
	waitFor(^BOOL { return done; });
	done = NO;
	[[WKContentRuleListStore storeWithURL:directory] lookUpContentRuleListForIdentifier:@"rules"
		completionHandler:^(WKContentRuleList *list, NSError *error) {
			check(!error && [list.identifier isEqualToString:@"rules"], "a second store instance can find the compiled rules");
			[store removeContentRuleListForIdentifier:@"rules" completionHandler:^(NSError *removeError) {
				check(!removeError, "the content rule list is removed");
				[store lookUpContentRuleListForIdentifier:@"rules" completionHandler:^(WKContentRuleList *removed, NSError *lookupError) {
					check(!removed && lookupError.code == WKErrorContentRuleListStoreLookUpFailed, "a removed list cannot be looked up");
					done = YES;
				}];
			}];
		}];
	waitFor(^BOOL { return done; });
	[[NSFileManager defaultManager] removeItemAtURL:directory error:NULL];
}

@interface ScriptReceiver : NSObject <WKScriptMessageHandler>
@end

@implementation ScriptReceiver
- (void)userContentController:(WKUserContentController *)controller didReceiveScriptMessage:(WKScriptMessage *)message {}
@end

static void testUserContent(void)
{
	WKUserContentController *controller = [WKUserContentController new];
	ScriptReceiver *receiver = [ScriptReceiver new];
	WKContentWorld *world = [WKContentWorld worldWithName:@"Isolated"];
	[controller addScriptMessageHandler:receiver name:@"test"];
	[controller addScriptMessageHandler:receiver contentWorld:world name:@"test"];
	BOOL duplicateRejected = NO;
	@try {
		[controller addScriptMessageHandler:receiver contentWorld:world name:@"test"];
	} @catch (NSException *exception) {
		duplicateRejected = [exception.name isEqualToString:NSInvalidArgumentException];
	}
	check(duplicateRejected, "handler names can be reused across worlds and are unique within a world");
	[controller removeAllScriptMessageHandlersFromContentWorld:world];
	[controller addScriptMessageHandler:receiver contentWorld:world name:@"test"];
	[controller removeAllScriptMessageHandlers];
	WKUserScript *script = [[WKUserScript alloc] initWithSource:@"void 0;" injectionTime:WKUserScriptInjectionTimeAtDocumentStart
		forMainFrameOnly:YES inContentWorld:world];
	[controller addUserScript:script];
	check([controller.userScripts isEqualToArray:@[script]], "the controller retains its scripts in insertion order");
	[controller removeAllUserScripts];
	check(controller.userScripts.count == 0, "scripts can be removed");
}

API_AVAILABLE(macos(15.4), ios(18.4))
int main(void)
{
	@autoreleasepool {
		testValueObjects();
		testCookies();
		testRuleLists();
		testUserContent();
	}
	return failures ? 1 : 0;
}
