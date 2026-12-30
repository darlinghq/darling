/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <WebKit/WKFrameInfo.h>
#import <WebKit/WKSecurityOrigin.h>

@class WKWebView;

#if __LP64__
@interface WKFrameInfo ()
- (instancetype)_initWithRequest:(NSURLRequest *)request mainFrame:(BOOL)mainFrame webView:(WKWebView *)webView;
@end
#endif

@interface WKSecurityOrigin ()
- (instancetype)_initWithURL:(NSURL *)URL;
@end
