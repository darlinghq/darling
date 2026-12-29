// Copyright (C) 2026 Lubos Dolezel

#import <WebKit/WKContentWorld.h>
#import <WebKit/WKDownload.h>
#import <WebKit/WKHTTPCookieStore.h>
#import <WebKit/WKWebsiteDataStore.h>
#import <WebKit/WKFindResult.h>
#import <WebKit/WKWebView.h>
#include <stdio.h>

@interface WKWebView (BackendSelection)
+ (void)_setBackendClass:(Class)backendClass;
@end

static int failures;

static void check(BOOL condition, const char *description)
{
	printf("%s: %s\n", condition ? "PASS" : "FAIL", description);
	if (!condition)
		failures++;
}

enum {
	Script, ScriptInWorld, AsyncScript, Snapshot, PDF, Archive, Find, Download, Resume, FetchData,
	RestoreData, Close, Pause, SetSuspended, PlaybackState, SetCamera, SetMicrophone,
	PauseLegacy, SuspendLegacy, ResumeLegacy, PlaybackStateLegacy, OperationCount
};

static unsigned calls[OperationCount];

static void finished(unsigned operation, BOOL expectedResult)
{
	check(NSThread.isMainThread, "completion runs on the main thread");
	check(expectedResult, "the completion reports the unavailable engine");
	calls[operation]++;
}

static BOOL hasError(id value, NSError *error, WKErrorCode code)
{
	return !value && [error.domain isEqualToString:WKErrorDomain] && error.code == code;
}

// A persistent store keeps its cookies in the application's own directory, readable by the user alone.
static void testCookieFile(void) API_AVAILABLE(macos(14.0), ios(17.0))
{
	NSUUID *identifier = [NSUUID UUID];
	WKHTTPCookieStore *store = [WKWebsiteDataStore dataStoreForIdentifier:identifier].httpCookieStore;
	NSHTTPCookie *cookie = [NSHTTPCookie cookieWithProperties:@{
		NSHTTPCookieName: @"k", NSHTTPCookieValue: @"v", NSHTTPCookieDomain: @"example.test",
		NSHTTPCookiePath: @"/", NSHTTPCookieExpires: [NSDate dateWithTimeIntervalSinceNow:3600]
	}];
	__block BOOL done = NO;
	[store setCookie:cookie completionHandler:^{ done = YES; }];
	NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
	while (!done && deadline.timeIntervalSinceNow > 0)
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
	NSFileManager *files = [NSFileManager defaultManager];
	NSString *application = [NSBundle mainBundle].bundleIdentifier ?: [NSProcessInfo processInfo].processName;
	NSString *file = [NSHomeDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat:@"Library/WebKit/%@/WebsiteData/Stores/%@/DarlingCookies.archive",
			application, identifier.UUIDString]];
	NSDictionary *attributes = [files attributesOfItemAtPath:file error:NULL];
	check(attributes != nil, "a persistent cookie is stored in the application's directory");
	check((attributes.filePosixPermissions & 0777) == 0600, "the cookie file is private");
	check(([files attributesOfItemAtPath:file.stringByDeletingLastPathComponent error:NULL].filePosixPermissions & 0777) == 0700,
	      "the cookie directory is private");
	done = NO;
	[WKWebsiteDataStore removeDataStoreForIdentifier:identifier completionHandler:^(NSError *error) { done = YES; }];
	deadline = [NSDate dateWithTimeIntervalSinceNow:5];
	while (!done && deadline.timeIntervalSinceNow > 0)
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
}

API_AVAILABLE(macos(26.0), ios(26.0))
int main(void)
{
	@autoreleasepool {
		testCookieFile();
		[WKWebView _setBackendClass:NSClassFromString(@"WKUnavailableWebViewBackend")];
		WKWebView *view = [[WKWebView alloc] initWithFrame:CGRectMake(0, 0, 120, 80)
							configuration:[WKWebViewConfiguration new]];
		NSURLRequest *request = [NSURLRequest requestWithURL:[NSURL URLWithString:@"https://example.invalid/"]];
		[view evaluateJavaScript:@"1" completionHandler:^(id value, NSError *error) {
			finished(Script, hasError(value, error, WKErrorWebContentProcessTerminated));
		}];
		[view evaluateJavaScript:@"1" inFrame:nil inContentWorld:WKContentWorld.defaultClientWorld
			completionHandler:^(id value, NSError *error) {
				finished(ScriptInWorld, hasError(value, error, WKErrorWebContentProcessTerminated));
			}];
		[view callAsyncJavaScript:@"return 1" arguments:nil inFrame:nil inContentWorld:WKContentWorld.pageWorld
			completionHandler:^(id value, NSError *error) {
				finished(AsyncScript, hasError(value, error, WKErrorWebContentProcessTerminated));
			}];
		[view takeSnapshotWithConfiguration:nil completionHandler:^(id image, NSError *error) {
			finished(Snapshot, hasError(image, error, WKErrorUnknown));
		}];
		[view createPDFWithConfiguration:nil completionHandler:^(NSData *value, NSError *error) {
			finished(PDF, hasError(value, error, WKErrorUnknown));
		}];
		[view createWebArchiveDataWithCompletionHandler:^(NSData *value, NSError *error) {
			finished(Archive, hasError(value, error, WKErrorUnknown));
		}];
		[view findString:@"term" withConfiguration:nil completionHandler:^(WKFindResult *result) {
			finished(Find, result && !result.matchFound);
		}];
		[view startDownloadUsingRequest:request completionHandler:^(WKDownload *download) {
			finished(Download, download == nil);
		}];
		[view resumeDownloadFromResumeData:[NSData data] completionHandler:^(WKDownload *download) {
			finished(Resume, download == nil);
		}];
		[view fetchDataOfTypes:WKWebViewDataTypeSessionStorage completionHandler:^(NSData *data, NSError *error) {
			finished(FetchData, hasError(data, error, WKErrorUnknown));
		}];
		[view restoreData:[NSData data] completionHandler:^(NSError *error) {
			finished(RestoreData, hasError(nil, error, WKErrorUnknown));
		}];

		[view closeAllMediaPresentationsWithCompletionHandler:^{ finished(Close, YES); }];
		[view pauseAllMediaPlaybackWithCompletionHandler:^{ finished(Pause, YES); }];
		[view setAllMediaPlaybackSuspended:YES completionHandler:^{ finished(SetSuspended, YES); }];
		[view requestMediaPlaybackStateWithCompletionHandler:^(WKMediaPlaybackState state) {
			finished(PlaybackState, state == WKMediaPlaybackStateNone);
		}];
		[view setCameraCaptureState:WKMediaCaptureStateActive completionHandler:^{
			finished(SetCamera, view.cameraCaptureState == WKMediaCaptureStateNone);
		}];
		[view setMicrophoneCaptureState:WKMediaCaptureStateActive completionHandler:^{
			finished(SetMicrophone, view.microphoneCaptureState == WKMediaCaptureStateNone);
		}];
		[view pauseAllMediaPlayback:^{ finished(PauseLegacy, YES); }];
		[view suspendAllMediaPlayback:^{ finished(SuspendLegacy, YES); }];
		[view resumeAllMediaPlayback:^{ finished(ResumeLegacy, YES); }];
		[view requestMediaPlaybackState:^(WKMediaPlaybackState state) {
			finished(PlaybackStateLegacy, state == WKMediaPlaybackStateNone);
		}];

		for (unsigned i = 0; i < OperationCount; ++i)
			check(calls[i] == 0, "completion is asynchronous");
		NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
		BOOL done = NO;
		while (!done && deadline.timeIntervalSinceNow > 0) {
			[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
			done = YES;
			for (unsigned i = 0; i < OperationCount; ++i)
				done &= calls[i] != 0;
		}
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
		for (unsigned i = 0; i < OperationCount; ++i)
			check(calls[i] == 1, "completion is called exactly once");
	}
	return failures ? 1 : 0;
}
