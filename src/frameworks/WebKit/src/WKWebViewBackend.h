/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

// The seam between WKWebView and whatever renders and runs the page. Not installed with the public
// headers. WKWebView implements the client side and owns one backend; a renderer replaces the
// default backend, which has no engine and fails every load, by registering its class with
// +[WKWebView _setBackendClass:] before views are created.
//
// All client callbacks, and all completion handlers, must be delivered on the main queue.

#import <WebKit/WKError.h>
#import <WebKit/WKNavigation.h>
#import <WebKit/WKScriptMessage.h>
#import <WebKit/WKUserContentController.h>
#import <WebKit/WKUserScript.h>
#import <WebKit/WKWebView.h>
#import <WebKit/WKWebViewConfiguration.h>

NS_ASSUME_NONNULL_BEGIN

#ifdef DARLING_WEBKIT_UIKIT
typedef UIImage WKBackendImage;
typedef UIColor WKBackendColor;
@class UIFindSession;
#else
typedef NSImage WKBackendImage;
typedef NSColor WKBackendColor;
#endif

// What a navigation was asked to load. Requests, HTML strings and data all carry the URL that the
// page would have: the request URL, the base URL, or about:blank.
@interface WKNavigation ()
@property (nonatomic, readonly, copy) NSURLRequest *request;
// Non-nil for loadHTMLString:, loadData: and loadFileURL: style navigations that have no network request.
@property (nullable, nonatomic, readonly, copy) NSData *contentData;
@property (nullable, nonatomic, readonly, copy) NSString *contentMIMEType;
@property (nullable, nonatomic, readonly, copy) NSString *contentEncodingName;
@property (nullable, nonatomic, copy) NSURL *fileReadAccessURL;
@property (nullable, nonatomic, copy) NSURLResponse *simulatedResponse;
#ifdef DARLING_WEBKIT_UIKIT
- (void)_setEffectiveContentMode:(WKContentMode)mode;
#endif
- (instancetype)initWithRequest:(NSURLRequest *)request;
- (instancetype)initWithRequest:(NSURLRequest *)request contentData:(nullable NSData *)data MIMEType:(nullable NSString *)MIMEType encodingName:(nullable NSString *)encodingName;
@end

@interface WKScriptMessage ()
- (instancetype)initWithBody:(id)body name:(NSString *)name webView:(nullable WKWebView *)webView;
- (void)wkr_setFrameInfo:(nullable WKFrameInfo *)frameInfo;
@end

// Posted when the registrations of a controller change.
#define WKRUserContentControllerDidChangeNotification @"WKRUserContentControllerDidChangeNotification"

@interface WKUserScript ()
- (nullable WKContentWorld *)_contentWorld;
@end

@interface WKUserContentController ()
// Registered handlers by name; a backend delivers a page's message to the handler of that name.
@property (nonatomic, readonly) NSDictionary<NSString *, id <WKScriptMessageHandler>> *scriptMessageHandlers;
@end

@protocol WKWebViewBackendClient <NSObject>

- (void)backendDidStartProvisionalNavigation:(WKNavigation *)navigation;
- (void)backendDidFailProvisionalNavigation:(WKNavigation *)navigation error:(NSError *)error;
- (void)backendDidCommitNavigation:(WKNavigation *)navigation URL:(nullable NSURL *)URL;
- (void)backendDidFinishNavigation:(WKNavigation *)navigation;
- (void)backendDidFailNavigation:(WKNavigation *)navigation error:(NSError *)error;
- (void)backendDidChangeTitle:(nullable NSString *)title;
- (void)backendDidChangeEstimatedProgress:(double)progress;
- (void)backendDidChangeCanGoBack:(BOOL)canGoBack canGoForward:(BOOL)canGoForward;
- (void)backendDidReceiveScriptMessageBody:(id)body name:(NSString *)name;

@optional
- (void)backendDidChangeSecureContent:(BOOL)secure trust:(nullable SecTrustRef)trust;
- (void)backendDidChangeThemeColor:(nullable WKBackendColor *)themeColor underPageColor:(nullable WKBackendColor *)underPageColor;
- (void)backendDidChangeFullscreenState:(WKFullscreenState)state API_AVAILABLE(macos(13.0), ios(16.0));
- (void)backendDidChangeCameraCaptureState:(WKMediaCaptureState)camera microphoneCaptureState:(WKMediaCaptureState)microphone API_AVAILABLE(macos(12.0), ios(15.0));
- (void)backendDidChangeWritingToolsActive:(BOOL)active;

@end

@protocol WKWebViewBackend <NSObject>

// The configuration is the web view's own copy.
- (instancetype)initWithClient:(id <WKWebViewBackendClient>)client configuration:(WKWebViewConfiguration *)configuration;

// Begins the navigation. Progress is reported through the client, asynchronously.
- (void)startNavigation:(WKNavigation *)navigation;
- (void)stopLoading;
// The navigation started, or nil when there is nothing to go back, forward or reload to.
- (nullable WKNavigation *)goBack;
- (nullable WKNavigation *)goForward;
- (nullable WKNavigation *)reload;

// The result is delivered to the handler, if any, on the main queue.
- (void)evaluateJavaScript:(NSString *)script completionHandler:(void (^ _Nullable)(id _Nullable result, NSError * _Nullable error))completionHandler;

// The web view is going away; drop anything pending and make no further client calls.
- (void)invalidate;

@optional
#ifdef DARLING_WEBKIT_UIKIT
- (nullable UIFindSession *)findSession;
#endif
- (nullable NSArray *)certificateChain;
- (nullable WKNavigation *)goToBackForwardListItem:(WKBackForwardListItem *)item;
#if __BLOCKS__
- (void)evaluateJavaScript:(NSString *)script inFrame:(nullable WKFrameInfo *)frame inContentWorld:(WKContentWorld *)world completionHandler:(void (^ _Nullable)(id _Nullable, NSError * _Nullable))completionHandler;
- (void)callAsyncJavaScript:(NSString *)body arguments:(nullable NSDictionary<NSString *, id> *)arguments inFrame:(nullable WKFrameInfo *)frame inContentWorld:(WKContentWorld *)world completionHandler:(void (^ _Nullable)(id _Nullable, NSError * _Nullable))completionHandler;
- (void)takeSnapshotWithConfiguration:(nullable WKSnapshotConfiguration *)configuration completionHandler:(void (^)(WKBackendImage * _Nullable, NSError * _Nullable))completionHandler;
- (void)createPDFWithConfiguration:(nullable WKPDFConfiguration *)configuration completionHandler:(void (^)(NSData * _Nullable, NSError * _Nullable))completionHandler;
- (void)createWebArchiveDataWithCompletionHandler:(void (^)(NSData * _Nullable, NSError * _Nullable))completionHandler;
- (void)findString:(NSString *)string withConfiguration:(nullable WKFindConfiguration *)configuration completionHandler:(void (^)(WKFindResult *))completionHandler;
- (void)startDownloadUsingRequest:(NSURLRequest *)request completionHandler:(void (^)(WKDownload * _Nullable))completionHandler API_AVAILABLE(macos(11.3), ios(14.5));
- (void)resumeDownloadFromResumeData:(NSData *)resumeData completionHandler:(void (^)(WKDownload * _Nullable))completionHandler API_AVAILABLE(macos(11.3), ios(14.5));
- (void)fetchDataOfTypes:(WKWebViewDataType)dataTypes completionHandler:(void (^)(NSData * _Nullable, NSError * _Nullable))completionHandler API_AVAILABLE(macos(26.0), ios(26.0));
- (void)restoreData:(NSData *)data completionHandler:(void (^)(NSError * _Nullable))completionHandler;

- (void)closeAllMediaPresentationsWithCompletionHandler:(void (^ _Nullable)(void))completionHandler;
- (void)pauseAllMediaPlaybackWithCompletionHandler:(void (^ _Nullable)(void))completionHandler;
- (void)setAllMediaPlaybackSuspended:(BOOL)suspended completionHandler:(void (^ _Nullable)(void))completionHandler;
- (void)requestMediaPlaybackStateWithCompletionHandler:(void (^)(WKMediaPlaybackState))completionHandler API_AVAILABLE(macos(11.3), ios(14.5));
- (void)setCameraCaptureState:(WKMediaCaptureState)state completionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(12.0), ios(15.0));
- (void)setMicrophoneCaptureState:(WKMediaCaptureState)state completionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(12.0), ios(15.0));
#endif
- (nullable id)interactionState;
- (void)setInteractionState:(nullable id)state;
- (void)setMediaType:(nullable NSString *)mediaType;
#ifndef DARLING_WEBKIT_UIKIT
- (nullable NSPrintOperation *)printOperationWithPrintInfo:(NSPrintInfo *)printInfo;
#endif
@end

#if !__LP64__ || defined(DARLING_WEBKIT_UIKIT)

// The client answers delegate questions for the out-of-process WebKit runner.
// No blocks here: the client answers a question later by its number.

@class WKFrameInfo, WKNavigationAction, WKNavigationResponse, WKWindowFeatures;

@protocol WKWebViewRemoteBackendClient <WKWebViewBackendClient>

- (void)backendDidReceiveServerRedirectForNavigation:(WKNavigation *)navigation;
// The page's URL and whether it is loading, as the engine reports them.
- (void)backendDidChangeURL:(nullable NSURL *)URL loading:(BOOL)loading;
- (void)backendDidReceiveScriptMessageBody:(id)body name:(NSString *)name frameInfo:(WKFrameInfo *)frameInfo;
- (void)backendDecidePolicyForNavigationAction:(WKNavigationAction *)action question:(uint32_t)question;
- (void)backendDecidePolicyForNavigationResponse:(WKNavigationResponse *)response canShowMIMEType:(BOOL)canShow question:(uint32_t)question;
// kind is a WKR_PANEL_* value of the runner protocol.
- (void)backendRunPanel:(uint32_t)kind message:(NSString *)message defaultText:(nullable NSString *)defaultText
                  frame:(WKFrameInfo *)frame question:(uint32_t)question;
// The new view for a window the page opens, or nil. It must not have loaded anything.
- (nullable WKWebView *)backendCreateWebViewForNavigationAction:(WKNavigationAction *)action windowFeatures:(WKWindowFeatures *)features;
- (void)backendDidClose;
- (void)backendWebContentProcessDidTerminate;

@end

@protocol WKWebViewRemoteBackend <WKWebViewBackend>

#ifndef DARLING_WEBKIT_UIKIT
- (void)drawRect:(NSRect)rect;
#endif
- (void)hostViewGeometryDidChange;
// The configuration, the content controller or the view's settings changed.
- (void)configurationDidChange;
- (void)answerPolicyQuestion:(uint32_t)question allow:(BOOL)allow;
- (void)answerPanelQuestion:(uint32_t)question ok:(BOOL)ok text:(nullable NSString *)text;

@end

// What the 32-bit client records on a navigation that is not a plain request.
@interface WKNavigation (WKRNavigationKind)
// Nonzero: go that many steps in the history.
@property (nonatomic) int wkr_steps;
// 1: reload; 2: reload from origin.
@property (nonatomic) int wkr_reload;
// Non-nil for loadFileURL:allowingReadAccessToURL:.
@property (nullable, nonatomic, copy) NSURL *wkr_readAccessURL;
@end


#endif

@interface WKWebView (WKWebViewBackendSelection)
+ (void)_setBackendClass:(nullable Class <WKWebViewBackend>)backendClass;
@end

// The backend used when no renderer is registered: no page can be loaded or scripted.
@interface WKUnavailableWebViewBackend : NSObject <WKWebViewBackend>
@end

NS_ASSUME_NONNULL_END
