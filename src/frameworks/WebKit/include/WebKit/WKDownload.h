/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>

@class WKFrameInfo, WKWebView;
@protocol WKDownloadDelegate;

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(11.3), ios(14.5))
@interface WKDownload : NSObject <NSProgressReporting>
@property (nonatomic, readonly, nullable) NSURLRequest *originalRequest;
@property (nonatomic, readonly, weak) WKWebView *webView;
@property (nonatomic, weak) id<WKDownloadDelegate> delegate;
@property (nonatomic, readonly, getter=isUserInitiated) BOOL userInitiated API_AVAILABLE(macos(15.2), ios(18.2));
@property (nonatomic, readonly) WKFrameInfo *originatingFrame API_AVAILABLE(macos(15.2), ios(18.2));
#if __BLOCKS__
- (void)cancel:(void (^ _Nullable)(NSData * _Nullable resumeData))completionHandler;
#endif
@end

NS_ASSUME_NONNULL_END
