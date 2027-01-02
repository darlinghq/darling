// A WKURLSchemeHandler of a Mac Catalyst process serves a page, the page's own
// requests reach the same handler, errors reach the navigation delegate, and a
// task that is no longer wanted is stopped. Same results on macOS 26.7.3
// (x86_64).
#import <Foundation/Foundation.h>
#import <WebKit/WebKit.h>
#include <stdio.h>
#ifdef DARLING_WEBKIT_UIKIT
#import "WKRProtocol.h"
#include <unistd.h>
#endif

static int failures;

static void check(BOOL ok, const char *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failures++;
}

@interface Host : NSObject <WKURLSchemeHandler, WKScriptMessageHandler, WKNavigationDelegate>
@property (strong) NSString *report;
@property (strong) NSError *failure;
@property (strong) id <WKURLSchemeTask> held;
@property (strong) NSMutableArray *paths;
@property BOOL stopped;
@end

@implementation Host

- (void)webView:(WKWebView *)webView startURLSchemeTask:(id <WKURLSchemeTask>)task
{
    NSURL *URL = task.request.URL;
    [self.paths addObject:URL.path];
    if ([URL.path isEqualToString:@"/hold"]) {
        self.held = task;
        return;
    }
    if ([URL.path isEqualToString:@"/fail"]) {
        [task didFailWithError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorResourceUnavailable userInfo:nil]];
        return;
    }
    NSString *body = @"<script>fetch('data').then(r => Promise.all([r.status, r.headers.get('X-Test'), r.text()]))"
        @".then(v => webkit.messageHandlers.report.postMessage(v.join('|') + '|' + v[2].length))"
        @".catch(e => webkit.messageHandlers.report.postMessage('error ' + e))</script>";
    NSString *type = @"text/html; charset=utf-8";
    NSInteger status = 200;
    NSUInteger repeat = 1;
    if ([URL.path isEqualToString:@"/data"]) {
        // larger than one message of a split implementation
        body = [@"" stringByPaddingToLength:1000 withString:@"0123456789" startingAtIndex:0];
        type = @"text/plain";
        status = 201;
        repeat = 3000;
    }
    NSData *data = [body dataUsingEncoding:NSUTF8StringEncoding];
    NSHTTPURLResponse *response = [[NSHTTPURLResponse alloc] initWithURL:URL statusCode:status HTTPVersion:@"HTTP/1.1"
        headerFields:@{ @"Content-Type" : type, @"X-Test" : @"yes" }];
    [task didReceiveResponse:response];
    for (NSUInteger i = 0; i < repeat; i++)
        [task didReceiveData:data];
    [task didFinish];
}

- (void)webView:(WKWebView *)webView stopURLSchemeTask:(id <WKURLSchemeTask>)task
{
    self.stopped = task == self.held;
}

- (void)userContentController:(WKUserContentController *)controller didReceiveScriptMessage:(WKScriptMessage *)message
{
    // only the head of the echoed text and the length are interesting
    NSArray *parts = [[message.body description] componentsSeparatedByString:@"|"];
    self.report = parts.count == 4
        ? [NSString stringWithFormat:@"%@ %@ %@", parts[0], parts[1], parts[3]]
        : message.body;
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
    self.failure = error;
}

@end

static BOOL wait_for(BOOL (^done)(void))
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow:30];
    while (!done() && limit.timeIntervalSinceNow > 0)
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    return done();
}

int main(void)
{
#ifdef DARLING_WEBKIT_UIKIT
    if (access(WKR_RUNNER_PATH, X_OK) != 0) {
        printf("SKIP: no WebKit runner\n");
        return 77;
    }
#endif
    @autoreleasepool {
        Host *host = [Host new];
        host.paths = [NSMutableArray array];
        WKWebViewConfiguration *configuration = [WKWebViewConfiguration new];
        [configuration setURLSchemeHandler:host forURLScheme:@"test-app"];
        [configuration.userContentController addScriptMessageHandler:host name:@"report"];
        WKWebView *view = [[WKWebView alloc] initWithFrame:CGRectMake(0, 0, 300, 200)
                                             configuration:configuration];
        view.navigationDelegate = host;

        [view loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:@"test-app://host/index.html"]]];
        check(wait_for(^{ return (BOOL)(host.report != nil); }), "the page ran and reported");
        check([host.report isEqualToString:@"201 yes 3000000"], "status, header and body of a fetch");
        printf("report: %s\n", host.report.UTF8String);

        [view loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:@"test-app://host/fail"]]];
        check(wait_for(^{ return (BOOL)(host.failure != nil); })
              && host.failure.code == NSURLErrorResourceUnavailable, "the handler's error fails the navigation");

        [view loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:@"test-app://host/hold"]]];
        check(wait_for(^{ return (BOOL)(host.held != nil); }), "the held request arrived");
        [view stopLoading];
        check(wait_for(^{ return host.stopped; }), "stopLoading stops the task");
        BOOL raised = NO;
        @try {
            [host.held didFinish];
        } @catch (NSException *exception) {
            raised = [exception.name isEqualToString:NSInternalInconsistencyException];
        }
        check(raised, "a stopped task raises");
    }
    return failures != 0;
}
