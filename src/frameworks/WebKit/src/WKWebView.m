/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <WebKit/WKWebView.h>
#import <WebKit/WKBackForwardList.h>
#import <WebKit/WKError.h>
#import "WKWebViewBackend.h"
#import "WKStubForwarding.h"

// QUIRK: the schemes WebKit handles itself. The documentation names no list; this is what
// +[WKWebView handlesURLScheme:] answers YES for on macOS 10.14.4 and 26.7.3 (black box,
// tier 2). Scheme names compare without case, although macOS says NO to "FTP" and "WS".
// Test: tests/src/wkwebview_api.m.
static BOOL handlesURLScheme(NSString *urlScheme) {
    NSString *lower = [urlScheme lowercaseString];
    return lower != nil && [[NSArray arrayWithObjects:@"http", @"https", @"file", @"data", @"about",
        @"blob", @"javascript", @"ftp", @"ws", @"wss", @"applewebdata", @"webkit-fake-url",
        @"safari-extension", nil] containsObject:lower];
}

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

static Class <WKWebViewBackend> gBackendClass;

@interface WKWebView () <WKWebViewBackendClient>
@property (nullable, nonatomic, readwrite, copy) NSString *title;
@property (nullable, nonatomic, readwrite, copy) NSURL *URL;
@property (nonatomic, readwrite, getter=isLoading) BOOL loading;
@property (nonatomic, readwrite) double estimatedProgress;
@property (nonatomic, readwrite) BOOL canGoBack;
@property (nonatomic, readwrite) BOOL canGoForward;
@end

@implementation WKWebView {
    WKWebViewConfiguration *_configuration;
    id <WKWebViewBackend> _backend;
    WKBackForwardList *_backForwardList;
    // The URL of the committed page, which is what URL reports once nothing is loading.
    NSURL *_committedURL;
    NSUInteger _pendingNavigationCount;
}

@synthesize navigationDelegate = _navigationDelegate;
@synthesize UIDelegate = _UIDelegate;
@synthesize title = _title;
@synthesize URL = _URL;
@synthesize loading = _loading;
@synthesize estimatedProgress = _estimatedProgress;
@synthesize canGoBack = _canGoBack;
@synthesize canGoForward = _canGoForward;
@synthesize allowsBackForwardNavigationGestures = _allowsBackForwardNavigationGestures;
@synthesize customUserAgent = _customUserAgent;
@synthesize allowsLinkPreview = _allowsLinkPreview;
@synthesize allowsMagnification = _allowsMagnification;
@synthesize pageZoom = _pageZoom;
@synthesize inspectable = _inspectable;

+ (void)_setBackendClass:(Class <WKWebViewBackend>)backendClass {
    gBackendClass = backendClass;
}

+ (BOOL)handlesURLScheme:(NSString *)urlScheme {
    return handlesURLScheme(urlScheme);
}

- (instancetype)initWithFrame:(NSRect)frame configuration:(WKWebViewConfiguration *)configuration {
    if ((self = [super initWithFrame:frame])) {
        [self _setUpWithConfiguration:configuration];
    }
    return self;
}

- (instancetype)initWithFrame:(NSRect)frame {
    return [self initWithFrame:frame configuration:[WKWebViewConfiguration new]];
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    if ((self = [super initWithCoder:coder])) {
        [self _setUpWithConfiguration:nil];
    }
    return self;
}

- (void)_setUpWithConfiguration:(WKWebViewConfiguration *)configuration {
    _configuration = [(configuration ?: [WKWebViewConfiguration new]) copy];
    _title = @"";
    _allowsLinkPreview = YES;
    _pageZoom = 1.0;
    Class cls = gBackendClass ?: [WKUnavailableWebViewBackend class];
    _backend = [[cls alloc] initWithClient:self configuration:_configuration];
}

- (void)dealloc {
    [_backend invalidate];
}

- (BOOL)isFlipped {
    return YES;
}

- (WKWebViewConfiguration *)configuration {
    return [_configuration copy];
}

- (WKBackForwardList *)backForwardList {
    if (!_backForwardList) {
        _backForwardList = [WKBackForwardList new];
    }
    return _backForwardList;
}

// Scripts run in the page's own world of the main frame only. Any other frame or world is refused, so that a script
// meant to be isolated from the page does not run among the page's own.
- (void)evaluateJavaScript:(NSString *)javaScriptString inFrame:(WKFrameInfo *)frame inContentWorld:(WKContentWorld *)contentWorld completionHandler:(void (^)(id, NSError *))completionHandler {
    if (!frame && contentWorld == [WKContentWorld pageWorld]) {
        [self evaluateJavaScript:javaScriptString completionHandler:completionHandler];
    } else if (completionHandler) {
        void (^handler)(id, NSError *) = [completionHandler copy];
        dispatch_async(dispatch_get_main_queue(), ^{
            handler(nil, [NSError errorWithDomain:WKErrorDomain code:WKErrorUnknown userInfo:nil]);
        });
    }
}

- (BOOL)hasOnlySecureContent {
    return NO;
}

- (SecTrustRef)serverTrust {
    return NULL;
}

#pragma mark - State

// The observable properties announce a change only when the value actually changes.
- (void)_updateURL:(NSURL *)URL {
    if (_URL != URL && ![_URL isEqual:URL]) {
        self.URL = URL;
    }
}

- (void)_updateLoading:(BOOL)loading {
    if (_loading != loading) {
        self.loading = loading;
    }
}

- (void)_updateEstimatedProgress:(double)progress {
    if (_estimatedProgress != progress) {
        self.estimatedProgress = progress;
    }
}

#pragma mark - Loading

// Records a navigation as in progress: the page reports loading and the URL it is going to.
- (WKNavigation *)_beginNavigation:(WKNavigation *)navigation {
    _pendingNavigationCount++;
    [self _updateLoading:YES];
    [self _updateURL:navigation.request.URL];
    if (_estimatedProgress < 0.1) {
        [self _updateEstimatedProgress:0.1];
    }
    [_backend startNavigation:navigation];
    return navigation;
}

// Called when a navigation has ended, however it ended.
- (void)_endNavigationWithProgress:(double)progress {
    if (_pendingNavigationCount > 0) {
        _pendingNavigationCount--;
    }
    if (_pendingNavigationCount == 0) {
        [self _updateEstimatedProgress:progress];
        [self _updateLoading:NO];
        [self _updateURL:_committedURL];
    }
}

- (WKNavigation *)loadRequest:(NSURLRequest *)request {
    return [self _beginNavigation:[[WKNavigation alloc] initWithRequest:request]];
}

- (WKNavigation *)loadFileURL:(NSURL *)URL allowingReadAccessToURL:(NSURL *)readAccessURL {
    return [self _beginNavigation:[[WKNavigation alloc] initWithRequest:[NSURLRequest requestWithURL:URL]]];
}

- (WKNavigation *)loadHTMLString:(NSString *)string baseURL:(NSURL *)baseURL {
    NSData *data = [string dataUsingEncoding:NSUTF8StringEncoding];
    return [self loadData:data MIMEType:@"text/html" characterEncodingName:@"UTF-8" baseURL:baseURL];
}

- (WKNavigation *)loadData:(NSData *)data MIMEType:(NSString *)MIMEType characterEncodingName:(NSString *)characterEncodingName baseURL:(NSURL *)baseURL {
    NSURL *URL = baseURL ?: [NSURL URLWithString:@"about:blank"];
    WKNavigation *navigation = [[WKNavigation alloc] initWithRequest:[NSURLRequest requestWithURL:URL]
                                                         contentData:data
                                                            MIMEType:MIMEType
                                                        encodingName:characterEncodingName];
    return [self _beginNavigation:navigation];
}

- (WKNavigation *)goToBackForwardListItem:(WKBackForwardListItem *)item {
    return nil;
}

- (WKNavigation *)goBack {
    WKNavigation *navigation = [_backend goBack];
    return navigation ? [self _beginNavigation:navigation] : nil;
}

- (WKNavigation *)goForward {
    WKNavigation *navigation = [_backend goForward];
    return navigation ? [self _beginNavigation:navigation] : nil;
}

- (WKNavigation *)reload {
    WKNavigation *navigation = [_backend reload];
    return navigation ? [self _beginNavigation:navigation] : nil;
}

- (WKNavigation *)reloadFromOrigin {
    return [self reload];
}

- (void)stopLoading {
    [_backend stopLoading];
    _pendingNavigationCount = 0;
    [self _updateEstimatedProgress:0];
    [self _updateLoading:NO];
    [self _updateURL:_committedURL];
}

- (void)evaluateJavaScript:(NSString *)javaScriptString completionHandler:(void (^)(id, NSError *))completionHandler {
    [_backend evaluateJavaScript:javaScriptString completionHandler:completionHandler];
}

#pragma mark - Actions

- (IBAction)goBack:(id)sender {
    [self goBack];
}

- (IBAction)goForward:(id)sender {
    [self goForward];
}

- (IBAction)reload:(id)sender {
    [self reload];
}

- (IBAction)reloadFromOrigin:(id)sender {
    [self reloadFromOrigin];
}

- (IBAction)stopLoading:(id)sender {
    [self stopLoading];
}

#pragma mark - WKWebViewBackendClient

- (void)backendDidStartProvisionalNavigation:(WKNavigation *)navigation {
    id <WKNavigationDelegate> delegate = self.navigationDelegate;
    if ([delegate respondsToSelector:@selector(webView:didStartProvisionalNavigation:)]) {
        [delegate webView:self didStartProvisionalNavigation:navigation];
    }
}

- (void)backendDidFailProvisionalNavigation:(WKNavigation *)navigation error:(NSError *)error {
    [self _endNavigationWithProgress:0];
    id <WKNavigationDelegate> delegate = self.navigationDelegate;
    if ([delegate respondsToSelector:@selector(webView:didFailProvisionalNavigation:withError:)]) {
        [delegate webView:self didFailProvisionalNavigation:navigation withError:error];
    }
}

- (void)backendDidCommitNavigation:(WKNavigation *)navigation URL:(NSURL *)URL {
    _committedURL = [URL copy];
    [self _updateURL:_committedURL];
    id <WKNavigationDelegate> delegate = self.navigationDelegate;
    if ([delegate respondsToSelector:@selector(webView:didCommitNavigation:)]) {
        [delegate webView:self didCommitNavigation:navigation];
    }
}

- (void)backendDidFinishNavigation:(WKNavigation *)navigation {
    [self _endNavigationWithProgress:1.0];
    id <WKNavigationDelegate> delegate = self.navigationDelegate;
    if ([delegate respondsToSelector:@selector(webView:didFinishNavigation:)]) {
        [delegate webView:self didFinishNavigation:navigation];
    }
}

- (void)backendDidFailNavigation:(WKNavigation *)navigation error:(NSError *)error {
    [self _endNavigationWithProgress:0];
    id <WKNavigationDelegate> delegate = self.navigationDelegate;
    if ([delegate respondsToSelector:@selector(webView:didFailNavigation:withError:)]) {
        [delegate webView:self didFailNavigation:navigation withError:error];
    }
}

- (void)backendDidChangeTitle:(NSString *)title {
    NSString *newTitle = title ?: @"";
    if (![_title isEqual:newTitle]) {
        self.title = newTitle;
    }
}

- (void)backendDidChangeEstimatedProgress:(double)progress {
    [self _updateEstimatedProgress:progress];
}

- (void)backendDidChangeCanGoBack:(BOOL)canGoBack canGoForward:(BOOL)canGoForward {
    if (_canGoBack != canGoBack) {
        self.canGoBack = canGoBack;
    }
    if (_canGoForward != canGoForward) {
        self.canGoForward = canGoForward;
    }
}

- (void)backendDidReceiveScriptMessageBody:(id)body name:(NSString *)name {
    id <WKScriptMessageHandler> handler = _configuration.userContentController.scriptMessageHandlers[name];
    if (handler) {
        WKScriptMessage *message = [[WKScriptMessage alloc] initWithBody:body name:name webView:self];
        [handler userContentController:_configuration.userContentController didReceiveScriptMessage:message];
    }
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#import <objc/runtime.h>
#import <WebKit/WKFrameInfo.h>
#import <WebKit/WKNavigationAction.h>
#import <WebKit/WKNavigationResponse.h>
#import <WebKit/WKScriptMessage.h>
#import <WebKit/WKScriptMessageHandler.h>
#import <WebKit/WKWindowFeatures.h>
#import <AppKit/AppKit.h>
#import "proxy/WKRWebViewBackend.h"
#include "WKRProtocol.h"

@interface WKScriptMessage (WKRFrameInfo)
- (void)wkr_setFrameInfo:(WKFrameInfo *)frameInfo;
@end

// The state of one view, attached to it.
@interface WKRWebViewState : NSObject {
@public
    WKWebViewConfiguration *configuration;
    id <WKWebViewRemoteBackend> backend;   // nil without a runner: the view stays a stub
    id navigationDelegate;                 // assigned: no zeroing weak references here
    id UIDelegate;
    WKBackForwardList *backForwardList;
    NSString *title;
    NSURL *URL;
    NSString *customUserAgent;
    double estimatedProgress;
    double pageZoom;
    BOOL loading;
    BOOL canGoBack;
    BOOL canGoForward;
    BOOL allowsGestures;
    BOOL allowsLinkPreview;
    BOOL allowsMagnification;
    BOOL inspectable;
}
@end

@implementation WKRWebViewState

- (void)dealloc {
    [backend invalidate];
    [backend release];
    [configuration release];
    [backForwardList release];
    [title release];
    [URL release];
    [customUserAgent release];
    [super dealloc];
}

@end

static char kState;
static Class <WKWebViewBackend> gBackendClass;

@interface WKWebView () <WKWebViewRemoteBackendClient>
@end

@implementation WKWebView

+ (void)_setBackendClass:(Class <WKWebViewBackend>)backendClass {
    gBackendClass = backendClass;
}

+ (BOOL)handlesURLScheme:(NSString *)urlScheme {
    return handlesURLScheme(urlScheme);
}

- (WKRWebViewState *)_state {
    return objc_getAssociatedObject(self, &kState);
}

- (void)_setUpWithConfiguration:(WKWebViewConfiguration *)configuration {
    WKRWebViewState *state = [[[WKRWebViewState alloc] init] autorelease];
    Class cls = gBackendClass;
    state->configuration = configuration ? [configuration copy] : [[WKWebViewConfiguration alloc] init];
    state->title = @"";
    state->pageZoom = 1.0;
    state->allowsLinkPreview = YES;
    objc_setAssociatedObject(self, &kState, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if (!cls && [WKRWebViewBackend isAvailable]) {
        cls = [WKRWebViewBackend class];
    }
    if (cls) {
        state->backend = [[cls alloc] initWithClient:self configuration:state->configuration];
    }
}

- (instancetype)initWithFrame:(NSRect)frame configuration:(WKWebViewConfiguration *)configuration {
    if ((self = [super initWithFrame:frame])) {
        [self _setUpWithConfiguration:configuration];
    }
    return self;
}

- (instancetype)initWithFrame:(NSRect)frame {
    WKWebViewConfiguration *none = nil;
    return [self initWithFrame:frame configuration:none];
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    if ((self = [super initWithCoder:coder])) {
        [self _setUpWithConfiguration:nil];
    }
    return self;
}

- (void)dealloc {
    WKRWebViewState *state = [self _state];
    if (state) {
        [state->backend invalidate];
    }
    [super dealloc];
}

- (BOOL)isFlipped {
    return YES;
}

- (void)drawRect:(NSRect)rect {
    [[NSColor whiteColor] set];
    NSRectFill(rect);
    [[self _state]->backend drawRect:rect];
}

- (void)setFrameSize:(NSSize)newSize {
    [super setFrameSize:newSize];
    [[self _state]->backend hostViewGeometryDidChange];
}

- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    [[self _state]->backend hostViewGeometryDidChange];
}

#pragma mark - Properties

- (WKWebViewConfiguration *)configuration { return [[[self _state]->configuration copy] autorelease]; }
- (id <WKNavigationDelegate>)navigationDelegate { return [self _state]->navigationDelegate; }
- (void)setNavigationDelegate:(id <WKNavigationDelegate>)delegate { [self _state]->navigationDelegate = delegate; }
- (id <WKUIDelegate>)UIDelegate { return [self _state]->UIDelegate; }
- (void)setUIDelegate:(id <WKUIDelegate>)delegate { [self _state]->UIDelegate = delegate; }

- (WKBackForwardList *)backForwardList {
    WKRWebViewState *state = [self _state];
    if (!state->backForwardList) {
        state->backForwardList = [[WKBackForwardList alloc] init];
    }
    return state->backForwardList;
}

- (BOOL)hasOnlySecureContent { return NO; }
- (SecTrustRef)serverTrust { return NULL; }

// The setters are private; they exist so that key-value observers hear of changes. Each is only
// called when the value changes.
- (NSString *)title { return [[[self _state]->title retain] autorelease]; }
- (void)setTitle:(NSString *)title {
    NSString *copy = [title copy];
    [[self _state]->title release];
    [self _state]->title = copy;
}
- (NSURL *)URL { return [[[self _state]->URL retain] autorelease]; }
- (void)setURL:(NSURL *)URL {
    NSURL *copy = [URL copy];
    [[self _state]->URL release];
    [self _state]->URL = copy;
}
- (BOOL)isLoading { return [self _state]->loading; }
- (void)setLoading:(BOOL)loading { [self _state]->loading = loading; }
- (double)estimatedProgress { return [self _state]->estimatedProgress; }
- (void)setEstimatedProgress:(double)progress { [self _state]->estimatedProgress = progress; }
- (BOOL)canGoBack { return [self _state]->canGoBack; }
- (void)setCanGoBack:(BOOL)flag { [self _state]->canGoBack = flag; }
- (BOOL)canGoForward { return [self _state]->canGoForward; }
- (void)setCanGoForward:(BOOL)flag { [self _state]->canGoForward = flag; }

- (BOOL)allowsBackForwardNavigationGestures { return [self _state]->allowsGestures; }
- (void)setAllowsBackForwardNavigationGestures:(BOOL)flag { [self _state]->allowsGestures = flag; }
- (BOOL)allowsLinkPreview { return [self _state]->allowsLinkPreview; }
- (void)setAllowsLinkPreview:(BOOL)flag { [self _state]->allowsLinkPreview = flag; }
- (BOOL)allowsMagnification { return [self _state]->allowsMagnification; }
- (void)setAllowsMagnification:(BOOL)flag { [self _state]->allowsMagnification = flag; }
- (BOOL)isInspectable { return [self _state]->inspectable; }
- (void)setInspectable:(BOOL)flag { [self _state]->inspectable = flag; }

- (NSString *)customUserAgent { return [[[self _state]->customUserAgent retain] autorelease]; }
- (void)setCustomUserAgent:(NSString *)userAgent {
    NSString *copy = [userAgent copy];
    [[self _state]->customUserAgent release];
    [self _state]->customUserAgent = copy;
    [[self _state]->backend configurationDidChange];
}

- (CGFloat)pageZoom { return (CGFloat)[self _state]->pageZoom; }
- (void)setPageZoom:(CGFloat)zoom {
    [self _state]->pageZoom = zoom;
    [[self _state]->backend configurationDidChange];
}

#pragma mark - State

- (void)_updateURL:(NSURL *)URL {
    NSURL *old = [self _state]->URL;
    if (old != URL && ![old isEqual:URL]) {
        [self setURL:URL];
    }
}

- (void)_updateLoading:(BOOL)loading {
    if ([self _state]->loading != loading) {
        [self setLoading:loading];
    }
}

- (void)_updateEstimatedProgress:(double)progress {
    if ([self _state]->estimatedProgress != progress) {
        [self setEstimatedProgress:progress];
    }
}

#pragma mark - Loading

- (WKNavigation *)_beginNavigation:(WKNavigation *)navigation {
    WKRWebViewState *state = [self _state];
    if (!state->backend) {
        return nil;
    }
    [self _updateLoading:YES];
    if ([[navigation request] URL]) {
        [self _updateURL:[[navigation request] URL]];
    }
    [state->backend startNavigation:navigation];
    return navigation;
}

- (WKNavigation *)loadRequest:(NSURLRequest *)request {
    return [self _beginNavigation:[[[WKNavigation alloc] initWithRequest:request] autorelease]];
}

- (WKNavigation *)loadFileURL:(NSURL *)URL allowingReadAccessToURL:(NSURL *)readAccessURL {
    WKNavigation *navigation = [[[WKNavigation alloc] initWithRequest:[NSURLRequest requestWithURL:URL]] autorelease];
    [navigation setWkr_readAccessURL:readAccessURL];
    return [self _beginNavigation:navigation];
}

- (WKNavigation *)loadHTMLString:(NSString *)string baseURL:(NSURL *)baseURL {
    NSData *data = [string dataUsingEncoding:NSUTF8StringEncoding];
    return [self loadData:data MIMEType:@"text/html" characterEncodingName:@"UTF-8" baseURL:baseURL];
}

- (WKNavigation *)loadData:(NSData *)data MIMEType:(NSString *)MIMEType characterEncodingName:(NSString *)characterEncodingName baseURL:(NSURL *)baseURL {
    NSURL *URL = baseURL ? baseURL : [NSURL URLWithString:@"about:blank"];
    return [self _beginNavigation:[[[WKNavigation alloc] initWithRequest:[NSURLRequest requestWithURL:URL]
                                                              contentData:data
                                                                 MIMEType:MIMEType
                                                             encodingName:characterEncodingName] autorelease]];
}

- (WKNavigation *)goToBackForwardListItem:(WKBackForwardListItem *)item {
    return nil;
}

- (WKNavigation *)goBack {
    WKNavigation *navigation = [[self _state]->backend goBack];
    return navigation ? [self _beginNavigation:navigation] : nil;
}

- (WKNavigation *)goForward {
    WKNavigation *navigation = [[self _state]->backend goForward];
    return navigation ? [self _beginNavigation:navigation] : nil;
}

- (WKNavigation *)reload {
    WKNavigation *navigation = [[self _state]->backend reload];
    return navigation ? [self _beginNavigation:navigation] : nil;
}

- (WKNavigation *)reloadFromOrigin {
    WKNavigation *navigation = [[self _state]->backend reload];
    [navigation setWkr_reload:2];
    return navigation ? [self _beginNavigation:navigation] : nil;
}

- (void)stopLoading {
    [[self _state]->backend stopLoading];
}

- (void)evaluateJavaScript:(NSString *)javaScriptString completionHandler:(void (^)(id, NSError *))completionHandler {
    WKRWebViewState *state = [self _state];
    if (state->backend) {
        [state->backend evaluateJavaScript:javaScriptString completionHandler:completionHandler];
    } else if (completionHandler) {
        dispatch_async(dispatch_get_main_queue(), ^{
            completionHandler(nil, [NSError errorWithDomain:WKErrorDomain code:WKErrorWebContentProcessTerminated userInfo:nil]);
        });
    }
}

#pragma mark - Actions

- (IBAction)goBack:(id)sender { [self goBack]; }
- (IBAction)goForward:(id)sender { [self goForward]; }
- (IBAction)reload:(id)sender { [self reload]; }
- (IBAction)reloadFromOrigin:(id)sender { [self reloadFromOrigin]; }
- (IBAction)stopLoading:(id)sender { [self stopLoading]; }

#pragma mark - Backend client

- (void)backendDidStartProvisionalNavigation:(WKNavigation *)navigation {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webView:didStartProvisionalNavigation:)]) {
        [delegate webView:self didStartProvisionalNavigation:navigation];
    }
}

- (void)backendDidReceiveServerRedirectForNavigation:(WKNavigation *)navigation {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webView:didReceiveServerRedirectForProvisionalNavigation:)]) {
        [delegate webView:self didReceiveServerRedirectForProvisionalNavigation:navigation];
    }
}

- (void)backendDidFailProvisionalNavigation:(WKNavigation *)navigation error:(NSError *)error {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webView:didFailProvisionalNavigation:withError:)]) {
        [delegate webView:self didFailProvisionalNavigation:navigation withError:error];
    }
}

- (void)backendDidCommitNavigation:(WKNavigation *)navigation URL:(NSURL *)URL {
    id delegate = [self navigationDelegate];
    [self _updateURL:URL];
    if ([delegate respondsToSelector:@selector(webView:didCommitNavigation:)]) {
        [delegate webView:self didCommitNavigation:navigation];
    }
}

- (void)backendDidFinishNavigation:(WKNavigation *)navigation {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webView:didFinishNavigation:)]) {
        [delegate webView:self didFinishNavigation:navigation];
    }
}

- (void)backendDidFailNavigation:(WKNavigation *)navigation error:(NSError *)error {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webView:didFailNavigation:withError:)]) {
        [delegate webView:self didFailNavigation:navigation withError:error];
    }
}

- (void)backendDidChangeURL:(NSURL *)URL loading:(BOOL)loading {
    [self _updateURL:URL];
    [self _updateLoading:loading];
}

- (void)backendDidChangeTitle:(NSString *)title {
    NSString *newTitle = title ? title : @"";
    if (![[self _state]->title isEqual:newTitle]) {
        [self setTitle:newTitle];
    }
}

- (void)backendDidChangeEstimatedProgress:(double)progress {
    [self _updateEstimatedProgress:progress];
}

- (void)backendDidChangeCanGoBack:(BOOL)canGoBack canGoForward:(BOOL)canGoForward {
    if ([self _state]->canGoBack != canGoBack) {
        [self setCanGoBack:canGoBack];
    }
    if ([self _state]->canGoForward != canGoForward) {
        [self setCanGoForward:canGoForward];
    }
}

- (void)backendDidReceiveScriptMessageBody:(id)body name:(NSString *)name {
    WKFrameInfo *none = nil;
    [self backendDidReceiveScriptMessageBody:body name:name frameInfo:none];
}

- (void)backendDidReceiveScriptMessageBody:(id)body name:(NSString *)name frameInfo:(WKFrameInfo *)frameInfo {
    WKUserContentController *controller = [[self _state]->configuration userContentController];
    id <WKScriptMessageHandler> handler = [[controller scriptMessageHandlers] objectForKey:name];
    if (handler) {
        WKScriptMessage *message = [[[WKScriptMessage alloc] initWithBody:body name:name webView:self] autorelease];
        [message wkr_setFrameInfo:frameInfo];
        [handler userContentController:controller didReceiveScriptMessage:message];
    }
}

// The decision handlers answer the runner's question; the block keeps the view alive until then.

- (void)backendDecidePolicyForNavigationAction:(WKNavigationAction *)action question:(uint32_t)question {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webView:decidePolicyForNavigationAction:decisionHandler:)]) {
        [delegate webView:self decidePolicyForNavigationAction:action decisionHandler:^(WKNavigationActionPolicy policy) {
            [[self _state]->backend answerPolicyQuestion:question allow:(policy == WKNavigationActionPolicyAllow)];
        }];
    } else {
        [[self _state]->backend answerPolicyQuestion:question allow:YES];
    }
}

- (void)backendDecidePolicyForNavigationResponse:(WKNavigationResponse *)response canShowMIMEType:(BOOL)canShow question:(uint32_t)question {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webView:decidePolicyForNavigationResponse:decisionHandler:)]) {
        [delegate webView:self decidePolicyForNavigationResponse:response decisionHandler:^(WKNavigationResponsePolicy policy) {
            [[self _state]->backend answerPolicyQuestion:question allow:(policy == WKNavigationResponsePolicyAllow)];
        }];
    } else {
        [[self _state]->backend answerPolicyQuestion:question allow:canShow];
    }
}

- (void)backendRunPanel:(uint32_t)kind message:(NSString *)message defaultText:(NSString *)defaultText
                  frame:(WKFrameInfo *)frame question:(uint32_t)question {
    id delegate = [self UIDelegate];
    if (kind == WKR_PANEL_ALERT
        && [delegate respondsToSelector:@selector(webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:completionHandler:)]) {
        [delegate webView:self runJavaScriptAlertPanelWithMessage:message initiatedByFrame:frame completionHandler:^{
            [[self _state]->backend answerPanelQuestion:question ok:YES text:nil];
        }];
    } else if (kind == WKR_PANEL_CONFIRM
        && [delegate respondsToSelector:@selector(webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:completionHandler:)]) {
        [delegate webView:self runJavaScriptConfirmPanelWithMessage:message initiatedByFrame:frame completionHandler:^(BOOL result) {
            [[self _state]->backend answerPanelQuestion:question ok:result text:nil];
        }];
    } else if (kind == WKR_PANEL_PROMPT
        && [delegate respondsToSelector:@selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:completionHandler:)]) {
        [delegate webView:self runJavaScriptTextInputPanelWithPrompt:message defaultText:defaultText initiatedByFrame:frame
              completionHandler:^(NSString *result) {
            [[self _state]->backend answerPanelQuestion:question ok:(result != nil) text:result];
        }];
    } else {
        // without the delegate method: an alert is dismissed, a confirm or prompt cancelled
        [[self _state]->backend answerPanelQuestion:question ok:NO text:nil];
    }
}

- (WKWebView *)backendCreateWebViewForNavigationAction:(WKNavigationAction *)action windowFeatures:(WKWindowFeatures *)features {
    id delegate = [self UIDelegate];
    if (![delegate respondsToSelector:@selector(webView:createWebViewWithConfiguration:forNavigationAction:windowFeatures:)]) {
        return nil;
    }
    return [delegate webView:self createWebViewWithConfiguration:[[[self _state]->configuration copy] autorelease]
         forNavigationAction:action windowFeatures:features];
}

- (void)backendDidClose {
    id delegate = [self UIDelegate];
    if ([delegate respondsToSelector:@selector(webViewDidClose:)]) {
        [delegate webViewDidClose:self];
    }
}

- (void)backendWebContentProcessDidTerminate {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webViewWebContentProcessDidTerminate:)]) {
        [delegate webViewWebContentProcessDidTerminate:self];
    }
}

// The remote backend's view of this object, for the backend itself.
- (id)_wkr_backend {
    return [self _state]->backend;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif
