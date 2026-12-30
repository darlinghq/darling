/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKDownload.h>

#if __LP64__ && __BLOCKS__

@interface WKDownload ()
- (instancetype)_initWithRequest:(nullable NSURLRequest *)request webView:(nullable WKWebView *)webView
    frame:(nullable WKFrameInfo *)frame userInitiated:(BOOL)userInitiated
    cancelHandler:(void (^ _Nullable)(void (^)(NSData * _Nullable)))cancelHandler;
@end


@implementation WKDownload {
    void (^_cancelDownload)(void (^)(NSData *));
    NSProgress *_progress;
}

- (instancetype)init {
    return [self _initWithRequest:nil webView:nil frame:nil userInitiated:NO cancelHandler:nil];
}

- (instancetype)_initWithRequest:(NSURLRequest *)request webView:(WKWebView *)webView
    frame:(WKFrameInfo *)frame userInitiated:(BOOL)userInitiated
    cancelHandler:(void (^)(void (^)(NSData *)))cancelHandler {
    if ((self = [super init])) {
        _originalRequest = [request copy];
        _webView = webView;
        _originatingFrame = frame;
        _userInitiated = userInitiated;
        _cancelDownload = [cancelHandler copy];
        _progress = [NSProgress progressWithTotalUnitCount:-1];
    }
    return self;
}

- (NSProgress *)progress {
    return _progress;
}

- (void)cancel:(void (^)(NSData *))completionHandler {
    dispatch_async(dispatch_get_main_queue(), ^{
        void (^cancel)(void (^)(NSData *)) = _cancelDownload;
        _cancelDownload = nil;
        if (cancel) {
            cancel(^(NSData *resumeData) {
                if (completionHandler) {
                    dispatch_async(dispatch_get_main_queue(), ^{ completionHandler(resumeData); });
                }
            });
        } else if (completionHandler) {
            completionHandler(nil);
        }
    });
}

@end

#endif
