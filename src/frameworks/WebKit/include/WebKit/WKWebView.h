/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>
#import <TargetConditionals.h>
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
#import <UIKit/UIView.h>
@class UIScrollView;
#else
#import <AppKit/NSView.h>
#endif
#import <WebKit/WKError.h>
#import <WebKit/WKNavigation.h>
#import <WebKit/WKNavigationDelegate.h>
#import <WebKit/WKUIDelegate.h>
#import <WebKit/WKWebViewConfiguration.h>
#import <Security/Security.h>

@class WKBackForwardList, WKBackForwardListItem, WKFrameInfo;
@class WKSnapshotConfiguration, WKPDFConfiguration, WKFindConfiguration, WKFindResult, WKDownload;
#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
@class UIImage, UIColor, UIFindInteraction;
#else
@class NSImage, NSColor, NSPrintOperation, NSPrintInfo;
#endif

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, WKMediaPlaybackState) {
    WKMediaPlaybackStateNone,
    WKMediaPlaybackStatePlaying,
    WKMediaPlaybackStatePaused,
    WKMediaPlaybackStateSuspended,
} API_AVAILABLE(macos(11.3), ios(14.5));

typedef NS_ENUM(NSInteger, WKMediaCaptureState) {
    WKMediaCaptureStateNone,
    WKMediaCaptureStateActive,
    WKMediaCaptureStateMuted,
} API_AVAILABLE(macos(12.0), ios(15.0));

typedef NS_ENUM(NSInteger, WKFullscreenState) {
    WKFullscreenStateNotInFullscreen,
    WKFullscreenStateEnteringFullscreen,
    WKFullscreenStateInFullscreen,
    WKFullscreenStateExitingFullscreen,
} API_AVAILABLE(macos(13.0), ios(16.0));

typedef NS_OPTIONS(NSUInteger, WKWebViewDataType) {
    WKWebViewDataTypeSessionStorage = 1 << 0,
} API_AVAILABLE(macos(26.0), ios(26.0));

#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
@interface WKWebView : UIView
@property (nonatomic, readonly, strong) UIScrollView *scrollView;
#else
@interface WKWebView : NSView
#endif

@property (nonatomic, readonly, copy) WKWebViewConfiguration *configuration;
@property (nullable, nonatomic, weak) id <WKNavigationDelegate> navigationDelegate;
@property (nullable, nonatomic, weak) id <WKUIDelegate> UIDelegate;
@property (nonatomic, readonly, strong) WKBackForwardList *backForwardList;

+ (BOOL)handlesURLScheme:(NSString *)urlScheme;

#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
- (instancetype)initWithFrame:(CGRect)frame configuration:(WKWebViewConfiguration *)configuration NS_DESIGNATED_INITIALIZER;
#else
- (instancetype)initWithFrame:(NSRect)frame configuration:(WKWebViewConfiguration *)configuration NS_DESIGNATED_INITIALIZER;
#endif
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;

- (nullable WKNavigation *)loadRequest:(NSURLRequest *)request;
- (nullable WKNavigation *)loadFileURL:(NSURL *)URL allowingReadAccessToURL:(NSURL *)readAccessURL;
- (nullable WKNavigation *)loadHTMLString:(NSString *)string baseURL:(nullable NSURL *)baseURL;
- (nullable WKNavigation *)loadData:(NSData *)data MIMEType:(NSString *)MIMEType characterEncodingName:(NSString *)characterEncodingName baseURL:(NSURL *)baseURL;
- (nullable WKNavigation *)goToBackForwardListItem:(WKBackForwardListItem *)item;

@property (nullable, nonatomic, readonly, copy) NSString *title;
@property (nullable, nonatomic, readonly, copy) NSURL *URL;
@property (nonatomic, readonly, getter=isLoading) BOOL loading;
@property (nonatomic, readonly) double estimatedProgress;
@property (nonatomic, readonly) BOOL hasOnlySecureContent;
@property (nonatomic, readonly, nullable) SecTrustRef serverTrust;
@property (nonatomic, readonly, copy) NSArray *certificateChain API_DEPRECATED_WITH_REPLACEMENT("serverTrust", macos(10.11, 10.12), ios(9.0, 10.0));
@property (nonatomic, readonly) BOOL canGoBack;
@property (nonatomic, readonly) BOOL canGoForward;

- (nullable WKNavigation *)goBack;
- (nullable WKNavigation *)goForward;
- (nullable WKNavigation *)reload;
- (nullable WKNavigation *)reloadFromOrigin;
- (void)stopLoading;

- (void)evaluateJavaScript:(NSString *)javaScriptString completionHandler:(void (^ _Nullable)(id _Nullable, NSError * _Nullable error))completionHandler;
- (void)evaluateJavaScript:(NSString *)javaScriptString inFrame:(nullable WKFrameInfo *)frame inContentWorld:(WKContentWorld *)contentWorld completionHandler:(void (^ _Nullable)(id _Nullable, NSError * _Nullable error))completionHandler;

@property (nonatomic) BOOL allowsBackForwardNavigationGestures;
@property (nullable, nonatomic, copy) NSString *customUserAgent;
@property (nonatomic) BOOL allowsLinkPreview;
#if !defined(DARLING_WEBKIT_UIKIT) && !TARGET_OS_MACCATALYST && !TARGET_OS_IPHONE
@property (nonatomic) BOOL allowsMagnification;
@property (nonatomic) CGFloat magnification;
- (void)setMagnification:(CGFloat)magnification centeredAtPoint:(CGPoint)point;
#endif
@property (nonatomic) CGFloat pageZoom;
@property (nonatomic, getter=isInspectable) BOOL inspectable;

- (WKNavigation *)loadFileRequest:(NSURLRequest *)request allowingReadAccessToURL:(NSURL *)readAccessURL API_AVAILABLE(macos(12.0), ios(15.0));
- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)request response:(NSURLResponse *)response responseData:(NSData *)data API_AVAILABLE(macos(12.0), ios(15.0));
- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)request responseHTMLString:(NSString *)string API_AVAILABLE(macos(12.0), ios(15.0));
- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)request withResponse:(NSURLResponse *)response responseData:(NSData *)data API_DEPRECATED_WITH_REPLACEMENT("loadSimulatedRequest:response:responseData:", macos(12.0, 12.0), ios(15.0, 15.0));
- (WKNavigation *)loadSimulatedRequest:(NSURLRequest *)request withResponseHTMLString:(NSString *)string API_DEPRECATED_WITH_REPLACEMENT("loadSimulatedRequest:responseHTMLString:", macos(12.0, 12.0), ios(15.0, 15.0));

@property (nullable, nonatomic, copy) NSString *mediaType API_AVAILABLE(macos(11.0), ios(14.0));
@property (nullable, nonatomic, copy) id interactionState API_AVAILABLE(macos(12.0), ios(15.0));
@property (nonatomic, readonly) WKFullscreenState fullscreenState API_AVAILABLE(macos(13.0), ios(16.0));
@property (nonatomic, readonly) BOOL isBlockedByScreenTime API_AVAILABLE(macos(26.0), ios(26.0));
@property (nonatomic, readonly, getter=isWritingToolsActive) BOOL writingToolsActive API_AVAILABLE(macos(15.0), ios(18.0));

#if __BLOCKS__
- (void)callAsyncJavaScript:(NSString *)functionBody arguments:(nullable NSDictionary<NSString *, id> *)arguments inFrame:(nullable WKFrameInfo *)frame inContentWorld:(WKContentWorld *)contentWorld completionHandler:(void (^ _Nullable)(id _Nullable, NSError * _Nullable))completionHandler API_AVAILABLE(macos(11.0), ios(14.0));
- (void)createPDFWithConfiguration:(nullable WKPDFConfiguration *)pdfConfiguration completionHandler:(void (^)(NSData * _Nullable, NSError * _Nullable))completionHandler API_AVAILABLE(macos(11.0), ios(14.0));
- (void)createWebArchiveDataWithCompletionHandler:(void (^)(NSData * _Nullable, NSError * _Nullable))completionHandler API_AVAILABLE(macos(11.0), ios(14.0));
- (void)findString:(NSString *)string withConfiguration:(nullable WKFindConfiguration *)configuration completionHandler:(void (^)(WKFindResult *))completionHandler API_AVAILABLE(macos(11.0), ios(14.0));
- (void)startDownloadUsingRequest:(NSURLRequest *)request completionHandler:(void (^)(WKDownload *))completionHandler API_AVAILABLE(macos(11.3), ios(14.5));
- (void)resumeDownloadFromResumeData:(NSData *)resumeData completionHandler:(void (^)(WKDownload *))completionHandler API_AVAILABLE(macos(11.3), ios(14.5));
- (void)fetchDataOfTypes:(WKWebViewDataType)dataTypes completionHandler:(void (^)(NSData * _Nullable, NSError * _Nullable))completionHandler API_AVAILABLE(macos(26.0), ios(26.0));
- (void)restoreData:(NSData *)data completionHandler:(void (^)(NSError * _Nullable))completionHandler API_AVAILABLE(macos(26.0), ios(26.0));

- (void)closeAllMediaPresentationsWithCompletionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(12.0), ios(15.0));
- (void)pauseAllMediaPlaybackWithCompletionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(12.0), ios(15.0));
- (void)setAllMediaPlaybackSuspended:(BOOL)suspended completionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(12.0), ios(15.0));
- (void)requestMediaPlaybackStateWithCompletionHandler:(void (^)(WKMediaPlaybackState))completionHandler API_AVAILABLE(macos(12.0), ios(15.0));
- (void)pauseAllMediaPlayback:(void (^ _Nullable)(void))completionHandler API_DEPRECATED_WITH_REPLACEMENT("pauseAllMediaPlaybackWithCompletionHandler:", macos(11.3, 12.0), ios(14.5, 15.0));
- (void)resumeAllMediaPlayback:(void (^ _Nullable)(void))completionHandler API_DEPRECATED_WITH_REPLACEMENT("setAllMediaPlaybackSuspended:completionHandler:", macos(11.3, 12.0), ios(14.5, 15.0));
- (void)suspendAllMediaPlayback:(void (^ _Nullable)(void))completionHandler API_DEPRECATED_WITH_REPLACEMENT("setAllMediaPlaybackSuspended:completionHandler:", macos(11.3, 12.0), ios(14.5, 15.0));
- (void)requestMediaPlaybackState:(void (^)(WKMediaPlaybackState))completionHandler API_DEPRECATED_WITH_REPLACEMENT("requestMediaPlaybackStateWithCompletionHandler:", macos(11.3, 12.0), ios(14.5, 15.0));
- (void)setCameraCaptureState:(WKMediaCaptureState)state completionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(12.0), ios(15.0));
- (void)setMicrophoneCaptureState:(WKMediaCaptureState)state completionHandler:(void (^ _Nullable)(void))completionHandler API_AVAILABLE(macos(12.0), ios(15.0));
#endif

- (void)closeAllMediaPresentations API_DEPRECATED_WITH_REPLACEMENT("closeAllMediaPresentationsWithCompletionHandler:", macos(11.3, 12.0), ios(14.5, 15.0));
@property (nonatomic, readonly) WKMediaCaptureState cameraCaptureState API_AVAILABLE(macos(12.0), ios(15.0));
@property (nonatomic, readonly) WKMediaCaptureState microphoneCaptureState API_AVAILABLE(macos(12.0), ios(15.0));

#if defined(DARLING_WEBKIT_UIKIT) || TARGET_OS_MACCATALYST || TARGET_OS_IPHONE
#if __BLOCKS__
- (void)takeSnapshotWithConfiguration:(nullable WKSnapshotConfiguration *)snapshotConfiguration completionHandler:(void (^)(UIImage * _Nullable, NSError * _Nullable))completionHandler API_AVAILABLE(ios(11.0));
#endif
@property (nonatomic, readonly, nullable) UIColor *themeColor API_AVAILABLE(ios(15.0));
@property (nonatomic, null_resettable, copy) UIColor *underPageBackgroundColor API_AVAILABLE(ios(15.0));
@property (nonatomic, readonly) UIEdgeInsets minimumViewportInset API_AVAILABLE(ios(15.5));
@property (nonatomic, readonly) UIEdgeInsets maximumViewportInset API_AVAILABLE(ios(15.5));
- (void)setMinimumViewportInset:(UIEdgeInsets)minimumViewportInset maximumViewportInset:(UIEdgeInsets)maximumViewportInset API_AVAILABLE(ios(15.5));
@property (nonatomic) UIEdgeInsets obscuredContentInsets API_AVAILABLE(ios(26.0));
@property (nonatomic, getter=isFindInteractionEnabled) BOOL findInteractionEnabled API_AVAILABLE(ios(16.0));
@property (nonatomic, nullable, readonly) UIFindInteraction *findInteraction API_AVAILABLE(ios(16.0));
#else
#if __BLOCKS__
- (void)takeSnapshotWithConfiguration:(nullable WKSnapshotConfiguration *)snapshotConfiguration completionHandler:(void (^)(NSImage * _Nullable, NSError * _Nullable))completionHandler API_AVAILABLE(macos(10.13));
#endif
- (NSPrintOperation *)printOperationWithPrintInfo:(NSPrintInfo *)printInfo API_AVAILABLE(macos(11.0));
@property (nonatomic, readonly, nullable) NSColor *themeColor API_AVAILABLE(macos(12.0));
@property (nonatomic, null_resettable, copy) NSColor *underPageBackgroundColor API_AVAILABLE(macos(12.0));
@property (nonatomic, readonly) NSEdgeInsets minimumViewportInset API_AVAILABLE(macos(13.0));
@property (nonatomic, readonly) NSEdgeInsets maximumViewportInset API_AVAILABLE(macos(13.0));
- (void)setMinimumViewportInset:(NSEdgeInsets)minimumViewportInset maximumViewportInset:(NSEdgeInsets)maximumViewportInset API_AVAILABLE(macos(13.0));
@property (nonatomic) NSEdgeInsets obscuredContentInsets API_AVAILABLE(macos(26.0));
#endif

@end

#if !defined(DARLING_WEBKIT_UIKIT) && !TARGET_OS_MACCATALYST && !TARGET_OS_IPHONE
@interface WKWebView (WKIBActions)

- (IBAction)goBack:(nullable id)sender;
- (IBAction)goForward:(nullable id)sender;
- (IBAction)reload:(nullable id)sender;
- (IBAction)reloadFromOrigin:(nullable id)sender;
- (IBAction)stopLoading:(nullable id)sender;

@end
#endif

NS_ASSUME_NONNULL_END
