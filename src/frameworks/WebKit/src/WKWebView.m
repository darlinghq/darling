/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Marco Rolappe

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
#import "WKBackForwardListInternal.h"
#import <WebKit/WKError.h>
#import <WebKit/WKFindResult.h>
#import "WKWebViewBackend.h"
#import "WKStubForwarding.h"

#ifdef DARLING_WEBKIT_UIKIT
#import <UIKit/UIScrollView.h>
#import <UIKit/UIColor.h>
#import <AppKit/NSText.h> // UIKit text APIs use the shared writing direction type.
#import <UIKit/UIFindInteraction.h>
#import <QuartzCore/CALayer.h>
#import "proxy/WKRWebViewBackend.h"
#import "proxy/WKRUIKitInput.h"
#import <WebKit/WKWindowFeatures.h>
#include "WKRProtocol.h"
typedef CGRect WKViewRect;
typedef UIColor WKViewColor;
typedef UIEdgeInsets WKViewInsets;
#else
#import <AppKit/NSColor.h>
typedef NSRect WKViewRect;
typedef NSColor WKViewColor;
typedef NSEdgeInsets WKViewInsets;
#endif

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

// Both 64-bit views share navigation state. The fragile-runtime proxy follows below.
#if __LP64__

static Class <WKWebViewBackend> gBackendClass;

@interface WKWebView ()
- (void)backendDidChangeFullscreenState:(WKFullscreenState)state API_AVAILABLE(macos(13.0), ios(16.0));
- (void)backendDidChangeCameraCaptureState:(WKMediaCaptureState)camera microphoneCaptureState:(WKMediaCaptureState)microphone API_AVAILABLE(macos(12.0), ios(15.0));
#if __BLOCKS__
- (void)_requestMediaPlaybackStateWithCompletionHandler:(void (^)(WKMediaPlaybackState))handler API_AVAILABLE(macos(11.3), ios(14.5));
#endif
@end

@interface WKFindResult (WKWebViewResult)
- (instancetype)_initWithMatchFound:(BOOL)found;
@end

#if __BLOCKS__
static void completeWithError(void (^handler)(NSError *), WKErrorCode code) {
    if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{
            handler([NSError errorWithDomain:WKErrorDomain code:code userInfo:nil]);
        });
    }
}
#endif

#ifdef DARLING_WEBKIT_UIKIT
@interface WKWebView () <WKWebViewRemoteBackendClient, UIFindInteractionDelegate>
#else
@interface WKWebView () <WKWebViewBackendClient>
#endif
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
    NSMapTable<WKNavigation *, WKBackForwardListItem *> *_pendingHistoryItems;
    // The URL of the committed page, which is what URL reports once nothing is loading.
    NSURL *_committedURL;
    NSUInteger _pendingNavigationCount;
    WKViewColor *_underPageBackgroundColor;
    WKViewColor *_pageBackgroundColor;
    WKViewColor *_themeColor;
    BOOL _hasOnlySecureContent;
    id _serverTrust;
    NSInteger _cameraCaptureState;
    NSInteger _microphoneCaptureState;
    NSInteger _fullscreenState;
    BOOL _writingToolsActive;
    BOOL _drawsBackground;
#ifdef DARLING_WEBKIT_UIKIT
    UIView *_pageView;
    UIFindInteraction *_findInteraction;
#endif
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
#ifdef DARLING_WEBKIT_UIKIT
@synthesize scrollView = _scrollView;
#else
@synthesize allowsMagnification = _allowsMagnification;
@synthesize magnification = _magnification;
#endif
@synthesize pageZoom = _pageZoom;
@synthesize inspectable = _inspectable;

+ (void)_setBackendClass:(Class <WKWebViewBackend>)backendClass {
    gBackendClass = backendClass;
}

+ (BOOL)handlesURLScheme:(NSString *)urlScheme {
    return handlesURLScheme(urlScheme);
}

// Reached by key-value coding, as "drawsBackground". Only stored: the view draws as before.
- (BOOL)_drawsBackground { return _drawsBackground; }
- (void)_setDrawsBackground:(BOOL)flag { _drawsBackground = flag; }

- (instancetype)initWithFrame:(WKViewRect)frame configuration:(WKWebViewConfiguration *)configuration {
    if ((self = [super initWithFrame:frame])) {
        [self _setUpWithConfiguration:configuration];
    }
    return self;
}

- (instancetype)initWithFrame:(WKViewRect)frame {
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
    _drawsBackground = [[_configuration valueForKey:@"drawsBackground"] boolValue];
    _title = @"";
    // macOS reads an empty string, not nil, before a user agent is set (observed on 26.7.3).
    _customUserAgent = @"";
    _pendingHistoryItems = [NSMapTable weakToStrongObjectsMapTable];
    _allowsLinkPreview = YES;
    _pageZoom = 1.0;
#ifndef DARLING_WEBKIT_UIKIT
    _magnification = 1.0;
#endif
#ifdef DARLING_WEBKIT_UIKIT
    CGRect viewport = (CGRect){CGPointZero, self.bounds.size};
    _scrollView = [[WKRUIKitScrollView alloc] initWithFrame:viewport];
    // QUIRK: the scroll view of a web view starts with these values, not those of a plain
    // UIScrollView. Observed on macOS 26.7.3 (black box). Test: tests/src/wkwebview_catalyst.m.
    _scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentAlways;
    _scrollView.alwaysBounceVertical = YES;
    _scrollView.backgroundColor = self.underPageBackgroundColor;
    [self addSubview:_scrollView];

    _pageView = [[WKRUIKitPageView alloc] initWithFrame:viewport host:self];
    _pageView.layer.contentsGravity = kCAGravityTopLeft;
    _pageView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [_scrollView addSubview:_pageView];
#endif
    Class cls = gBackendClass;
#ifdef DARLING_WEBKIT_UIKIT
    if (!cls && [WKRWebViewBackend isAvailable]) {
        cls = [WKRWebViewBackend class];
    }
#endif
    cls = cls ?: [WKUnavailableWebViewBackend class];
    _backend = [[cls alloc] initWithClient:self configuration:_configuration];
}

- (void)dealloc {
    [_backend invalidate];
}

#ifndef DARLING_WEBKIT_UIKIT
- (BOOL)isFlipped {
    return YES;
}
#endif

#ifdef DARLING_WEBKIT_UIKIT
- (id)_wkr_backend {
    return _backend;
}

- (uint32_t)_wkr_existingViewID {
    return [_backend respondsToSelector:@selector(existingViewID)] ? [(WKRWebViewBackend *)_backend existingViewID] : 0;
}

- (void)_wkr_presentFrame:(CGImageRef)image scale:(CGFloat)scale {
    _pageView.layer.contentsScale = scale;
    _pageView.layer.contents = (__bridge id)image;
}

- (void)layoutSubviews {
    [super layoutSubviews];
    _scrollView.frame = self.bounds;
    if ([_backend respondsToSelector:@selector(hostViewGeometryDidChange)]) {
        [(id<WKWebViewRemoteBackend>)_backend hostViewGeometryDidChange];
    }
}

- (void)didMoveToWindow {
    [super didMoveToWindow];
    if ([_backend respondsToSelector:@selector(hostViewGeometryDidChange)]) {
        [(id<WKWebViewRemoteBackend>)_backend hostViewGeometryDidChange];
    }
}

- (void)setCustomUserAgent:(NSString *)userAgent {
    _customUserAgent = [userAgent copy];
    if ([_backend respondsToSelector:@selector(configurationDidChange)]) {
        [(id<WKWebViewRemoteBackend>)_backend configurationDidChange];
    }
}

- (void)setPageZoom:(CGFloat)zoom {
    _pageZoom = zoom;
    if ([_backend respondsToSelector:@selector(configurationDidChange)]) {
        [(id<WKWebViewRemoteBackend>)_backend configurationDidChange];
    }
}
#endif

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
    if ([_backend respondsToSelector:_cmd]) {
        [_backend evaluateJavaScript:javaScriptString inFrame:frame inContentWorld:contentWorld completionHandler:completionHandler];
    } else if (!frame && contentWorld == [WKContentWorld pageWorld]) {
        [self evaluateJavaScript:javaScriptString completionHandler:completionHandler];
    } else if (completionHandler) {
        completeWithError(^(NSError *error) { completionHandler(nil, error); },
            frame ? WKErrorJavaScriptInvalidFrameTarget : WKErrorWebContentProcessTerminated);
    }
}

- (BOOL)hasOnlySecureContent { return _hasOnlySecureContent; }

- (SecTrustRef)serverTrust { return (__bridge SecTrustRef)_serverTrust; }

- (NSArray *)certificateChain {
    return [_backend respondsToSelector:_cmd] ? [_backend certificateChain] ?: @[] : @[];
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
#ifdef DARLING_WEBKIT_UIKIT
    WKContentMode mode = _configuration.defaultWebpagePreferences.preferredContentMode;
    [navigation _setEffectiveContentMode:mode == WKContentModeRecommended ? WKContentModeDesktop : mode];
#endif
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
    return [self _loadFileRequest:[NSURLRequest requestWithURL:URL] allowingReadAccessToURL:readAccessURL];
}

- (WKNavigation *)loadFileRequest:(NSURLRequest *)request allowingReadAccessToURL:(NSURL *)readAccessURL {
    return [self _loadFileRequest:request allowingReadAccessToURL:readAccessURL];
}

- (WKNavigation *)_loadFileRequest:(NSURLRequest *)request allowingReadAccessToURL:(NSURL *)readAccessURL {
    WKNavigation *navigation = [[WKNavigation alloc] initWithRequest:request];
    navigation.fileReadAccessURL = readAccessURL;
    return [self _beginNavigation:navigation];
}

- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)request response:(NSURLResponse *)response responseData:(NSData *)data {
    WKNavigation *navigation = [[WKNavigation alloc] initWithRequest:request contentData:data
        MIMEType:response.MIMEType encodingName:response.textEncodingName];
    navigation.simulatedResponse = response;
    return [self _beginNavigation:navigation];
}

- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)request responseHTMLString:(NSString *)string {
    NSData *data = [string dataUsingEncoding:NSUTF8StringEncoding];
    NSURLResponse *response = [[NSURLResponse alloc] initWithURL:request.URL MIMEType:@"text/html"
        expectedContentLength:data.length textEncodingName:@"UTF-8"];
    return [self loadSimulatedRequest:request response:response responseData:data];
}

- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)request withResponse:(NSURLResponse *)response responseData:(NSData *)data {
    return [self loadSimulatedRequest:request response:response responseData:data];
}

- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)request withResponseHTMLString:(NSString *)string {
    return [self loadSimulatedRequest:request responseHTMLString:string];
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

- (WKNavigation *)_beginNavigation:(WKNavigation *)navigation returningToItem:(WKBackForwardListItem *)item {
    if (!navigation) {
        return nil;
    }
    if (item) {
        [_pendingHistoryItems setObject:item forKey:navigation];
    }
    return [self _beginNavigation:navigation];
}

- (WKNavigation *)goToBackForwardListItem:(WKBackForwardListItem *)item {
    if (![self.backForwardList _containsItem:item] || ![_backend respondsToSelector:_cmd]) {
        return nil;
    }
    return [self _beginNavigation:[_backend goToBackForwardListItem:item] returningToItem:item];
}

- (WKNavigation *)goBack {
    return [self _beginNavigation:[_backend goBack] returningToItem:self.backForwardList.backItem];
}

- (WKNavigation *)goForward {
    return [self _beginNavigation:[_backend goForward] returningToItem:self.backForwardList.forwardItem];
}

- (WKNavigation *)reload {
    return [self _beginNavigation:[_backend reload] returningToItem:self.backForwardList.currentItem];
}

- (WKNavigation *)reloadFromOrigin {
    return [self reload];
}

- (void)stopLoading {
    [_backend stopLoading];
    _pendingNavigationCount = 0;
    [_pendingHistoryItems removeAllObjects];
    [self _updateEstimatedProgress:0];
    [self _updateLoading:NO];
    [self _updateURL:_committedURL];
}

- (void)evaluateJavaScript:(NSString *)javaScriptString completionHandler:(void (^)(id, NSError *))completionHandler {
    [_backend evaluateJavaScript:javaScriptString completionHandler:completionHandler];
}

#pragma mark - Page operations

#if __BLOCKS__
- (void)callAsyncJavaScript:(NSString *)body arguments:(NSDictionary *)arguments inFrame:(WKFrameInfo *)frame inContentWorld:(WKContentWorld *)world completionHandler:(void (^)(id, NSError *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend callAsyncJavaScript:body arguments:arguments inFrame:frame inContentWorld:world completionHandler:handler];
    } else if (handler) {
        completeWithError(^(NSError *error) { handler(nil, error); }, WKErrorWebContentProcessTerminated);
    }
}

- (void)takeSnapshotWithConfiguration:(WKSnapshotConfiguration *)configuration completionHandler:(void (^)(WKBackendImage *, NSError *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend takeSnapshotWithConfiguration:configuration completionHandler:handler];
    } else if (handler) {
        completeWithError(^(NSError *error) { handler(nil, error); }, WKErrorUnknown);
    }
}

- (void)createPDFWithConfiguration:(WKPDFConfiguration *)configuration completionHandler:(void (^)(NSData *, NSError *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend createPDFWithConfiguration:configuration completionHandler:handler];
    } else if (handler) {
        completeWithError(^(NSError *error) { handler(nil, error); }, WKErrorUnknown);
    }
}

- (void)createWebArchiveDataWithCompletionHandler:(void (^)(NSData *, NSError *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend createWebArchiveDataWithCompletionHandler:handler];
    } else if (handler) {
        completeWithError(^(NSError *error) { handler(nil, error); }, WKErrorUnknown);
    }
}

- (void)findString:(NSString *)string withConfiguration:(WKFindConfiguration *)configuration completionHandler:(void (^)(WKFindResult *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend findString:string withConfiguration:configuration completionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{
            handler([[WKFindResult alloc] _initWithMatchFound:NO]);
        });
    }
}

- (void)startDownloadUsingRequest:(NSURLRequest *)request completionHandler:(void (^)(WKDownload *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend startDownloadUsingRequest:request completionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{ handler(nil); });
    }
}

- (void)resumeDownloadFromResumeData:(NSData *)resumeData completionHandler:(void (^)(WKDownload *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend resumeDownloadFromResumeData:resumeData completionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{ handler(nil); });
    }
}

- (void)fetchDataOfTypes:(WKWebViewDataType)dataTypes completionHandler:(void (^)(NSData *, NSError *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend fetchDataOfTypes:dataTypes completionHandler:handler];
    } else if (handler) {
        completeWithError(^(NSError *error) { handler(nil, error); }, WKErrorUnknown);
    }
}

- (void)restoreData:(NSData *)data completionHandler:(void (^)(NSError *))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend restoreData:data completionHandler:handler];
    } else {
        completeWithError(handler, WKErrorUnknown);
    }
}

// There is no media or active capture to change when the backend has no player.
- (void)closeAllMediaPresentationsWithCompletionHandler:(void (^)(void))handler {
    [self _closeAllMediaPresentationsWithCompletionHandler:handler];
}

- (void)_closeAllMediaPresentationsWithCompletionHandler:(void (^)(void))handler {
    if ([_backend respondsToSelector:@selector(closeAllMediaPresentationsWithCompletionHandler:)]) {
        [_backend closeAllMediaPresentationsWithCompletionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), handler);
    }
}

- (void)pauseAllMediaPlaybackWithCompletionHandler:(void (^)(void))handler {
    [self _pauseAllMediaPlaybackWithCompletionHandler:handler];
}

- (void)_pauseAllMediaPlaybackWithCompletionHandler:(void (^)(void))handler {
    if ([_backend respondsToSelector:@selector(pauseAllMediaPlaybackWithCompletionHandler:)]) {
        [_backend pauseAllMediaPlaybackWithCompletionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), handler);
    }
}

- (void)setAllMediaPlaybackSuspended:(BOOL)suspended completionHandler:(void (^)(void))handler {
    [self _setAllMediaPlaybackSuspended:suspended completionHandler:handler];
}

- (void)_setAllMediaPlaybackSuspended:(BOOL)suspended completionHandler:(void (^)(void))handler {
    if ([_backend respondsToSelector:@selector(setAllMediaPlaybackSuspended:completionHandler:)]) {
        [_backend setAllMediaPlaybackSuspended:suspended completionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), handler);
    }
}

- (void)requestMediaPlaybackStateWithCompletionHandler:(void (^)(WKMediaPlaybackState))handler {
    [self _requestMediaPlaybackStateWithCompletionHandler:handler];
}

- (void)_requestMediaPlaybackStateWithCompletionHandler:(void (^)(WKMediaPlaybackState))handler {
    if ([_backend respondsToSelector:@selector(requestMediaPlaybackStateWithCompletionHandler:)]) {
        [_backend requestMediaPlaybackStateWithCompletionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), ^{ handler(WKMediaPlaybackStateNone); });
    }
}

- (void)setCameraCaptureState:(WKMediaCaptureState)state completionHandler:(void (^)(void))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend setCameraCaptureState:state completionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), handler);
    }
}

- (void)setMicrophoneCaptureState:(WKMediaCaptureState)state completionHandler:(void (^)(void))handler {
    if ([_backend respondsToSelector:_cmd]) {
        [_backend setMicrophoneCaptureState:state completionHandler:handler];
    } else if (handler) {
        dispatch_async(dispatch_get_main_queue(), handler);
    }
}

- (void)closeAllMediaPresentations { [self _closeAllMediaPresentationsWithCompletionHandler:nil]; }
- (void)pauseAllMediaPlayback:(void (^)(void))handler { [self _pauseAllMediaPlaybackWithCompletionHandler:handler]; }
- (void)resumeAllMediaPlayback:(void (^)(void))handler { [self _setAllMediaPlaybackSuspended:NO completionHandler:handler]; }
- (void)suspendAllMediaPlayback:(void (^)(void))handler { [self _setAllMediaPlaybackSuspended:YES completionHandler:handler]; }
- (void)requestMediaPlaybackState:(void (^)(WKMediaPlaybackState))handler { [self _requestMediaPlaybackStateWithCompletionHandler:handler]; }
#endif

- (WKMediaCaptureState)cameraCaptureState {
    return _cameraCaptureState;
}

- (WKMediaCaptureState)microphoneCaptureState {
    return _microphoneCaptureState;
}

- (id)interactionState {
    return [_backend respondsToSelector:_cmd] ? _backend.interactionState : nil;
}

- (void)setInteractionState:(id)state {
    if ([_backend respondsToSelector:_cmd])
        [_backend setInteractionState:state];
}

- (WKViewColor *)themeColor { return _themeColor; }
- (WKFullscreenState)fullscreenState { return _fullscreenState; }
- (BOOL)isBlockedByScreenTime { return NO; }
- (BOOL)isWritingToolsActive { return _writingToolsActive; }

- (void)setMediaType:(NSString *)mediaType {
    _mediaType = [mediaType copy];
    if ([_backend respondsToSelector:_cmd]) {
        [_backend setMediaType:_mediaType];
    }
}

- (WKViewColor *)underPageBackgroundColor {
    // QUIRK: without a page the color is opaque white in sRGB. Observed on macOS 26.7.3 (black
    // box). Test: tests/src/wkwebview_values.m.
#ifdef DARLING_WEBKIT_UIKIT
    WKViewColor *white = [WKViewColor colorWithRed:1 green:1 blue:1 alpha:1];
#else
    WKViewColor *white = [WKViewColor colorWithSRGBRed:1 green:1 blue:1 alpha:1];
#endif
    return _underPageBackgroundColor ?: _pageBackgroundColor ?: white;
}

- (void)setUnderPageBackgroundColor:(WKViewColor *)color {
    _underPageBackgroundColor = [color copy];
#ifdef DARLING_WEBKIT_UIKIT
    _scrollView.backgroundColor = self.underPageBackgroundColor;
#endif
}

- (void)setMinimumViewportInset:(WKViewInsets)minimum maximumViewportInset:(WKViewInsets)maximum {
    if (minimum.top < 0 || minimum.left < 0 || minimum.bottom < 0 || minimum.right < 0
        || maximum.top < 0 || maximum.left < 0 || maximum.bottom < 0 || maximum.right < 0
        || minimum.top + minimum.bottom > maximum.top + maximum.bottom
        || minimum.left + minimum.right > maximum.left + maximum.right) {
        [NSException raise:NSInvalidArgumentException format:@"Viewport insets must be nonnegative and may not exceed the maximum."];
    }
    [self willChangeValueForKey:@"minimumViewportInset"];
    [self willChangeValueForKey:@"maximumViewportInset"];
    _minimumViewportInset = minimum;
    _maximumViewportInset = maximum;
    [self didChangeValueForKey:@"maximumViewportInset"];
    [self didChangeValueForKey:@"minimumViewportInset"];
}

#ifdef DARLING_WEBKIT_UIKIT
- (BOOL)isFindInteractionEnabled {
    return _findInteraction != nil;
}

- (UIFindInteraction *)findInteraction {
    return _findInteraction;
}

- (void)setFindInteractionEnabled:(BOOL)enabled {
    if (enabled == (_findInteraction != nil)) {
        return;
    }
    [self willChangeValueForKey:@"findInteraction"];
    if (enabled) {
        _findInteraction = [[UIFindInteraction alloc] initWithSessionDelegate:self];
        [self addInteraction:_findInteraction];
    } else {
        [_findInteraction dismissFindNavigator];
        [self removeInteraction:_findInteraction];
        _findInteraction = nil;
    }
    [self didChangeValueForKey:@"findInteraction"];
}

- (UIFindSession *)findInteraction:(UIFindInteraction *)interaction sessionForView:(UIView *)view {
    return [_backend respondsToSelector:@selector(findSession)] ? [_backend findSession] : nil;
}
#else
- (void)setMagnification:(CGFloat)magnification centeredAtPoint:(CGPoint)point {
    self.magnification = magnification;
}

- (NSPrintOperation *)printOperationWithPrintInfo:(NSPrintInfo *)printInfo {
    // A view without a page cannot produce a print operation.
    return [_backend respondsToSelector:_cmd] ? [_backend printOperationWithPrintInfo:printInfo] : nil;
}
#endif

#ifndef DARLING_WEBKIT_UIKIT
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
#endif

#pragma mark - WKWebViewBackendClient

- (void)backendDidStartProvisionalNavigation:(WKNavigation *)navigation {
    id <WKNavigationDelegate> delegate = self.navigationDelegate;
    if ([delegate respondsToSelector:@selector(webView:didStartProvisionalNavigation:)]) {
        [delegate webView:self didStartProvisionalNavigation:navigation];
    }
}

- (void)backendDidFailProvisionalNavigation:(WKNavigation *)navigation error:(NSError *)error {
    [_pendingHistoryItems removeObjectForKey:navigation];
    [self _endNavigationWithProgress:0];
    id <WKNavigationDelegate> delegate = self.navigationDelegate;
    if ([delegate respondsToSelector:@selector(webView:didFailProvisionalNavigation:withError:)]) {
        [delegate webView:self didFailProvisionalNavigation:navigation withError:error];
    }
}

- (void)backendDidCommitNavigation:(WKNavigation *)navigation URL:(NSURL *)URL {
    _committedURL = [URL copy];
    WKBackForwardListItem *item = [_pendingHistoryItems objectForKey:navigation];
    if (item) {
        [_pendingHistoryItems removeObjectForKey:navigation];
        [item _setURL:URL];
        [self.backForwardList _makeCurrentItem:item];
    } else if (URL) {
        item = [[WKBackForwardListItem alloc] _initWithURL:URL initialURL:navigation.request.URL ?: URL];
        [self.backForwardList _addItem:item];
    }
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
    [self.backForwardList.currentItem _setTitle:title];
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

- (void)backendDidChangeSecureContent:(BOOL)secure trust:(SecTrustRef)trust {
    if (_hasOnlySecureContent != secure) {
        [self willChangeValueForKey:@"hasOnlySecureContent"];
        _hasOnlySecureContent = secure;
        [self didChangeValueForKey:@"hasOnlySecureContent"];
    }
    id object = (__bridge id)trust;
    if (_serverTrust != object) {
        [self willChangeValueForKey:@"serverTrust"];
        _serverTrust = object;
        [self didChangeValueForKey:@"serverTrust"];
    }
}

- (void)backendDidChangeThemeColor:(WKViewColor *)themeColor underPageColor:(WKViewColor *)underPageColor {
    if (_themeColor != themeColor && ![_themeColor isEqual:themeColor]) {
        [self willChangeValueForKey:@"themeColor"];
        _themeColor = [themeColor copy];
        [self didChangeValueForKey:@"themeColor"];
    }
    if (_pageBackgroundColor != underPageColor && ![_pageBackgroundColor isEqual:underPageColor]) {
        BOOL hasOverride = _underPageBackgroundColor != nil;
        if (!hasOverride) {
            [self willChangeValueForKey:@"underPageBackgroundColor"];
        }
        _pageBackgroundColor = [underPageColor copy];
        if (!hasOverride) {
#ifdef DARLING_WEBKIT_UIKIT
            _scrollView.backgroundColor = self.underPageBackgroundColor;
#endif
            [self didChangeValueForKey:@"underPageBackgroundColor"];
        }
    }
}

- (void)backendDidChangeFullscreenState:(WKFullscreenState)state {
    if (_fullscreenState != state) {
        [self willChangeValueForKey:@"fullscreenState"];
        _fullscreenState = state;
        [self didChangeValueForKey:@"fullscreenState"];
    }
}

- (void)backendDidChangeCameraCaptureState:(WKMediaCaptureState)camera microphoneCaptureState:(WKMediaCaptureState)microphone {
    if (_cameraCaptureState != camera) {
        [self willChangeValueForKey:@"cameraCaptureState"];
        _cameraCaptureState = camera;
        [self didChangeValueForKey:@"cameraCaptureState"];
    }
    if (_microphoneCaptureState != microphone) {
        [self willChangeValueForKey:@"microphoneCaptureState"];
        _microphoneCaptureState = microphone;
        [self didChangeValueForKey:@"microphoneCaptureState"];
    }
}

- (void)backendDidChangeWritingToolsActive:(BOOL)active {
    if (_writingToolsActive != active) {
        [self willChangeValueForKey:@"writingToolsActive"];
        _writingToolsActive = active;
        [self didChangeValueForKey:@"writingToolsActive"];
    }
}

- (void)backendDidReceiveScriptMessageBody:(id)body name:(NSString *)name {
    [self _deliverScriptMessage:body name:name frameInfo:nil];
}

- (void)_deliverScriptMessage:(id)body name:(NSString *)name frameInfo:(WKFrameInfo *)frame {
    id <WKScriptMessageHandler> handler = _configuration.userContentController.scriptMessageHandlers[name];
    if (handler) {
        WKScriptMessage *message = [[WKScriptMessage alloc] initWithBody:body name:name webView:self];
        if (frame) {
            [message wkr_setFrameInfo:frame];
        }
        [handler userContentController:_configuration.userContentController didReceiveScriptMessage:message];
    }
}

#ifdef DARLING_WEBKIT_UIKIT
- (void)backendDidReceiveScriptMessageBody:(id)body name:(NSString *)name frameInfo:(WKFrameInfo *)frame {
    [self _deliverScriptMessage:body name:name frameInfo:frame];
}

- (void)backendDidChangeURL:(NSURL *)URL loading:(BOOL)loading {
    [self _updateLoading:loading];
    [self _updateURL:URL];
}

- (void)backendDidReceiveServerRedirectForNavigation:(WKNavigation *)navigation {
    id<WKNavigationDelegate> delegate = self.navigationDelegate;
    if ([delegate respondsToSelector:@selector(webView:didReceiveServerRedirectForProvisionalNavigation:)]) {
        [delegate webView:self didReceiveServerRedirectForProvisionalNavigation:navigation];
    }
}
#endif

#ifdef DARLING_WEBKIT_UIKIT
#include "WKWebViewRemoteDelegates.inc"
#endif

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
    BOOL drawsBackground;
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
    state->drawsBackground = [[state->configuration valueForKey:@"drawsBackground"] boolValue];
    objc_setAssociatedObject(self, &kState, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if (!cls && [WKRWebViewBackend isAvailable]) {
        cls = [WKRWebViewBackend class];
    }
    if (cls) {
        state->backend = [[cls alloc] initWithClient:self configuration:state->configuration];
    }
}

- (instancetype)initWithFrame:(WKViewRect)frame configuration:(WKWebViewConfiguration *)configuration {
    if ((self = [super initWithFrame:frame])) {
        [self _setUpWithConfiguration:configuration];
    }
    return self;
}

- (instancetype)initWithFrame:(WKViewRect)frame {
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
- (BOOL)_drawsBackground { return [self _state]->drawsBackground; }
- (void)_setDrawsBackground:(BOOL)flag { [self _state]->drawsBackground = flag; }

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

// The remote backend's view of this object, for the backend itself.
- (id)_wkr_backend {
    return [self _state]->backend;
}

#include "WKWebViewRemoteDelegates.inc"

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif
