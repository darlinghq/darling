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

#import <WebKit/WKScriptMessage.h>
#import <WebKit/WKFrameInfo.h>
#import "WKWebViewBackend.h"
#import "WKNavigationValues.h"
#import "WKStubForwarding.h"

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

@implementation WKScriptMessage {
    id _body;
    NSString *_name;
    __weak WKWebView *_webView;
    WKFrameInfo *_frameInfo;
}

@synthesize body = _body;
@synthesize name = _name;
@synthesize webView = _webView;
@synthesize frameInfo = _frameInfo;

- (instancetype)initWithBody:(id)body name:(NSString *)name webView:(WKWebView *)webView {
    if ((self = [super init])) {
        _body = [body copy];
        NSURL *URL = webView.URL ?: [NSURL URLWithString:@"about:blank"];
        _frameInfo = [[WKFrameInfo alloc] _initWithRequest:[NSURLRequest requestWithURL:URL]
            mainFrame:YES webView:webView];
        _name = [name copy];
        _webView = webView;
    }
    return self;
}

- (void)wkr_setFrameInfo:(WKFrameInfo *)frameInfo { _frameInfo = frameInfo; }

- (WKContentWorld *)world { return [WKContentWorld pageWorld]; }

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#import <objc/runtime.h>

static char kBody, kName, kWebView, kFrameInfo;

@implementation WKScriptMessage

- (instancetype)initWithBody:(id)body name:(NSString *)name webView:(WKWebView *)webView {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &kBody, body, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(self, &kName, name, OBJC_ASSOCIATION_COPY_NONATOMIC);
        // weak on macOS; the fragile runtime has no zeroing weak references
        objc_setAssociatedObject(self, &kWebView, webView, OBJC_ASSOCIATION_ASSIGN);
    }
    return self;
}

- (id)body { return objc_getAssociatedObject(self, &kBody); }
- (NSString *)name { return objc_getAssociatedObject(self, &kName); }
- (WKWebView *)webView { return objc_getAssociatedObject(self, &kWebView); }
- (WKFrameInfo *)frameInfo { return objc_getAssociatedObject(self, &kFrameInfo); }
- (void)wkr_setFrameInfo:(WKFrameInfo *)frameInfo {
    objc_setAssociatedObject(self, &kFrameInfo, frameInfo, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (WKContentWorld *)world { return [WKContentWorld pageWorld]; }

@end

#endif
